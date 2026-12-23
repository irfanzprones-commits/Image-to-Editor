#include "Inserter.hpp"
#include <chrono>
#include <cmath>

using namespace geode::prelude;

namespace i2e {
namespace {
constexpr std::size_t kChunk = 64;

GJEffectManager* levelColors(LevelEditorLayer* layer) {
    return layer->m_levelSettings->m_effectManager;
}

void applyChannels(LevelEditorLayer* layer, std::vector<ChannelDef> const& defs) {
    for (auto const& d : defs) {
        ccColor3B c{d.color.r, d.color.g, d.color.b};
        auto set = [&](GJEffectManager* em) {
            auto action = ColorAction::create(c, c, 0.f, 0.0, false);   // blending off
            action->m_colorID = d.id;
            em->setColorAction(action, d.id);
        };
        set(levelColors(layer));
        if (layer->m_effectManager && layer->m_effectManager != levelColors(layer))
            set(layer->m_effectManager);
    }
    layer->updateLevelColors();
}

Result<> startInsert(EditorUI* ui, std::vector<std::string> objects, std::vector<ChannelDef> const& colors) {
    if (InsertOverlay::busy()) return Err("An import is already running");
    auto layer = ui->m_editorLayer;
    if (objects.empty()) return Err("No objects to place");
    applyChannels(layer, colors);
    ui->deselectAll();
    InsertOverlay::create(ui, std::move(objects))->show();
    return Ok();
}

cocos2d::CCPoint viewOrigin(EditorUI* ui) {
    auto win = CCDirector::get()->getWinSize();
    return ui->m_editorLayer->m_objectLayer->convertToNodeSpace({win.width / 2.f, win.height / 2.f});
}

float snap(float v) { return std::floor(v / tune::kSnapUnits) * tune::kSnapUnits; }

int firstChannel() { return int(Mod::get()->getSettingValue<int64_t>("first-color-channel")); }
}

Result<Placement> planPlacement(EditorUI* ui, Artwork const& art, ImportSettings const& s) {
    auto layer = ui->m_editorLayer;
    PlaceOptions o;
    o.objectId = int(Mod::get()->getSettingValue<int64_t>("base-object-id"));
    if (auto probe = GameObject::createWithKey(o.objectId))
        if (probe->getContentSize().width > 0) o.objectSize = probe->getContentSize().width;
    o.cell = s.cell;
    o.bleed = float(Mod::get()->getSettingValue<double>("seam-bleed"));
    o.editorLayer = std::max<int>(0, layer->m_currentLayer);
    auto center = viewOrigin(ui);
    o.originX = snap(center.x - art.width * s.cell / 2.f + s.offsetX * 30.f) + tune::kNudgeX;
    o.originY = snap(center.y - tune::kGroundOffsetY - art.height * s.cell / 2.f + s.offsetY * 30.f)
              + tune::kNudgeY;

    auto colors = assignChannels(art, scanChannels(layer->getLevelString()), s.hsv,
                                 firstChannel(),
                                 float(Mod::get()->getSettingValue<double>("color-tolerance")));
    if (!colors.ok)
        return Err("All color channels 1-999 are in use. Free one and try again");
    o.hsvMode = colors.hsv;
    o.channels = colors.channels;
    return Ok(Placement{std::move(o), std::move(colors)});
}

Result<> placeArtwork(EditorUI* ui, Artwork const& art, ImportSettings const& s) {
    GEODE_UNWRAP_INTO(auto p, planPlacement(ui, art, s));
    GEODE_UNWRAP(startInsert(ui, buildObjects(art, p.options), p.colors.create));
    if (p.colors.fellBack)
        Notification::create(
            fmt::format("{} new color channels needed, {} free: used 1 channel + HSV",
                        p.colors.needed, p.colors.available),
            NotificationIcon::Warning, 4.f)->show();
    else
        Notification::create(fmt::format("Color channels: {} new, {} reused",
                                         p.colors.create.size(), p.colors.reused))->show();
    return Ok();
}

Result<> placeLevelString(EditorUI* ui, std::string const& level) {
    auto layer = ui->m_editorLayer;
    auto source = usedChannels(level);
    std::vector<Rgb> wanted;
    for (auto const& d : source) wanted.push_back(d.color);
    // Exact matches only: an imported file keeps its colors as they are.
    auto plan = planChannels(wanted, scanChannels(layer->getLevelString()), firstChannel(), 0.f);
    if (plan.missing)
        return Err("Color channels 1-999 are full: {} colors in this file have no free channel",
                   plan.missing);
    std::map<int, int> remap;
    for (std::size_t i = 0; i < source.size(); ++i) remap[source[i].id] = plan.ids[i];
    auto center = viewOrigin(ui);
    auto moved = relocate(level, snap(center.x) + 15.f + tune::kNudgeX,
                          snap(center.y - tune::kGroundOffsetY) + 15.f + tune::kNudgeY,
                          std::max<int>(0, layer->m_currentLayer), remap);
    return startInsert(ui, std::move(moved), plan.create);
}

InsertOverlay* InsertOverlay::create(EditorUI* ui, std::vector<std::string> objects) {
    auto ret = new InsertOverlay();
    if (ret->init(ui, std::move(objects))) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool InsertOverlay::init(EditorUI* ui, std::vector<std::string> objects) {
    if (!Popup::init(260.f, 110.f)) return false;
    m_ui = ui;
    m_objects = std::move(objects);
    m_created = CCArray::create();
    this->setTitle("Placing objects");
    m_label = CCLabelBMFont::create("0%", "bigFont.fnt");
    m_label->setScale(0.5f);
    m_label->setPosition({130.f, 45.f});
    m_mainLayer->addChild(m_label);
    s_busy = true;
    this->scheduleUpdate();
    return true;
}

void InsertOverlay::update(float) {
    using clock = std::chrono::steady_clock;
    auto budget = std::chrono::milliseconds(Mod::get()->getSettingValue<int64_t>("insert-budget-ms"));
    auto start = clock::now();
    auto layer = m_ui->m_editorLayer;
    while (m_next < m_objects.size()) {
        std::string chunk;
        for (auto end = std::min(m_next + kChunk, m_objects.size()); m_next < end; ++m_next)
            chunk += m_objects[m_next] + ";";
        // noUndo = true: one combined undo entry is added in finish().
        // noLimit = true: place everything, whatever the level's object count.
        if (auto made = layer->createObjectsFromString(chunk, true, true))
            m_created->addObjectsFromArray(made);
        if (clock::now() - start >= budget) break;
    }
    m_label->setString(fmt::format("{} / {}", m_next, m_objects.size()).c_str());
    if (m_next >= m_objects.size()) this->finish();
}

void InsertOverlay::finish() {
    this->unscheduleUpdate();
    if (m_created->count() > 0) {
        auto undo = UndoObject::createWithArray(m_created, UndoCommand::Paste);
        m_ui->m_editorLayer->addToUndoList(undo, false);
    }
    m_ui->updateButtons();
    m_ui->updateObjectInfoLabel();
    if (m_created->count() < m_objects.size())
        Notification::create(fmt::format("Placed only {} of {} objects", m_created->count(),
                                         m_objects.size()), NotificationIcon::Warning, 4.f)->show();
    else
        Notification::create(fmt::format("Placed {} objects", m_created->count()),
                             NotificationIcon::Success)->show();
    s_busy = false;
    Popup::onClose(nullptr);
}

void InsertOverlay::onClose(CCObject* sender) {
    this->unscheduleUpdate();
    for (auto obj : CCArrayExt<GameObject*>(m_created))
        m_ui->m_editorLayer->removeObject(obj, true);
    m_created->removeAllObjects();
    s_busy = false;
    Popup::onClose(sender);
}

void InsertOverlay::onExit() {   // also covers a forced scene change
    s_busy = false;
    Popup::onExit();
}
}
