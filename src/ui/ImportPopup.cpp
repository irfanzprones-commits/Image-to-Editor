#include "ImportPopup.hpp"
#include "../editor/Files.hpp"
#include "../editor/Inserter.hpp"
#include "../core/Formats.hpp"
#include <Geode/utils/string.hpp>

using namespace geode::prelude;

namespace i2e {
namespace {
void alert(std::string const& text) {
    FLAlertLayer::create("Image to Editor", text, "OK")->show();
}
float toFloat(std::string const& s, float fallback) {
    return numFromString<float>(s).unwrapOr(fallback);
}
int toInt(std::string const& s, int fallback) {
    return numFromString<int>(s).unwrapOr(fallback);
}
}

ImportPopup* ImportPopup::create(EditorUI* ui) {
    auto ret = new ImportPopup();
    if (ret->init(ui)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

TextInput* ImportPopup::addInput(char const* title, float x, float y, std::string const& value,
                                 CommonFilter filter) {
    auto label = CCLabelBMFont::create(title, "goldFont.fnt");
    label->setScale(0.45f);
    label->setPosition({x, y + 19.f});
    m_mainLayer->addChild(label);
    auto input = TextInput::create(90.f, "0");
    input->setCommonFilter(filter);
    input->setString(value);
    input->setScale(0.8f);
    input->setPosition({x, y});
    m_mainLayer->addChild(input);
    return input;
}

void ImportPopup::addButton(char const* text, float x, float y, geode::Function<void()> fn) {
    auto sprite = ButtonSprite::create(text, "bigFont.fnt", "GJ_button_01.png");
    auto button = CCMenuItemExt::createSpriteExtra(sprite, [fn = std::move(fn)](auto*) mutable { fn(); });
    button->setScale(0.55f);
    button->m_baseScale = 0.55f;
    button->setPosition({x, y});
    m_menu->addChild(button);
}

bool ImportPopup::init(EditorUI* ui) {
    if (!Popup::init(380.f, 280.f)) return false;
    m_ui = ui;
    m_s = loadSettings(ui->m_editorLayer->m_level);
    this->setTitle("Image to Editor");

    m_menu = CCMenu::create();
    m_menu->setPosition({0.f, 0.f});
    m_mainLayer->addChild(m_menu);

    auto text = [this](float y, float scale) {
        auto l = CCLabelBMFont::create("", "chatFont.fnt");
        l->setScale(scale);
        l->setPosition({190.f, y});
        m_mainLayer->addChild(l);
        return l;
    };
    m_source = text(240.f, 0.55f);
    m_status = text(68.f, 0.65f);

    addButton("Open file", 100.f, 218.f, [this] { chooseFile(); });
    addButton("Next preset", 280.f, 218.f, [this] {
        readInputs();
        m_s.preset = (m_s.preset + 1) % 3;
        m_s.colors = kPresets[m_s.preset].colors;
        m_colors->setString(std::to_string(m_s.colors));
        refresh();
    });
    m_presetText = text(199.f, 0.6f);

    m_colors = addInput("Colors", 75.f, 164.f, std::to_string(m_s.colors), CommonFilter::Uint);
    m_maxSize = addInput("Max pixels", 190.f, 164.f, std::to_string(m_s.maxSize), CommonFilter::Uint);
    m_cell = addInput("Units/pixel", 305.f, 164.f, fmt::format("{}", m_s.cell), CommonFilter::UFloat);
    m_offX = addInput("Offset X", 75.f, 122.f, fmt::format("{}", m_s.offsetX), CommonFilter::Float);
    m_offY = addInput("Offset Y", 190.f, 122.f, fmt::format("{}", m_s.offsetY), CommonFilter::Float);
    m_alpha = addInput("Alpha cut", 305.f, 122.f, std::to_string(m_s.alpha), CommonFilter::Uint);

    addButton("Color mode", 75.f, 94.f, [this] { m_s.hsv = !m_s.hsv; refresh(); showSummary(); });
    m_modeText = text(94.f, 0.6f);
    addButton("Convert", 130.f, 46.f, [this] { convert(); });
    addButton("Place", 250.f, 46.f, [this] { place(); });

    float x = 50.f;
    for (auto ext : {"gmd", "gmd2", "i2eb", "svg", "png"}) {
        addButton(ext, x, 18.f, [this, ext] { exportAs(ext); });
        x += 70.f;
    }
    refresh();
    return true;
}

void ImportPopup::readInputs() {
    m_s.colors = toInt(m_colors->getString(), m_s.colors);
    m_s.maxSize = toInt(m_maxSize->getString(), m_s.maxSize);
    m_s.cell = toFloat(m_cell->getString(), m_s.cell);
    m_s.offsetX = toFloat(m_offX->getString(), m_s.offsetX);
    m_s.offsetY = toFloat(m_offY->getString(), m_s.offsetY);
    m_s.alpha = toInt(m_alpha->getString(), m_s.alpha);
    m_s.sanitize();
    saveSettings(m_ui->m_editorLayer->m_level, m_s);
}

void ImportPopup::refresh() {
    auto name = m_s.source.substr(m_s.source.find_last_of("/\\") + 1);
    m_source->setString(name.empty() ? "No image chosen" : name.c_str());
    m_presetText->setString(kPresets[m_s.preset].name);
    m_modeText->setString(m_s.hsv ? "1 channel + HSV" : "1 channel per color");
}

void ImportPopup::status(std::string const& text) {
    m_status->setString(text.c_str());
    m_status->limitLabelWidth(360.f, 0.65f, 0.2f);
}

void ImportPopup::showSummary() {
    if (!m_art) return;
    auto image = rasterize(*m_art);
    std::size_t pixels = 0;
    for (std::size_t i = 3; i < image.rgba.size(); i += 4) pixels += image.rgba[i] != 0;
    auto channels = m_s.hsv || m_art->palette.size() == 1
        ? std::string("1 color channel")
        : fmt::format("up to {} color channels", m_art->palette.size());
    status(fmt::format("{}x{}: {} px -> {} objects, {}", m_art->width, m_art->height,
                       pixels, m_art->rects.size(), channels));
}

void ImportPopup::chooseFile() {
    file::FilePickOptions options{
        std::nullopt,
        {{"Images and artwork", {"*.png", "*.jpg", "*.jpeg", "*.bmp", "*.gif", "*.webp",
                                 "*.gmd", "*.gmd2", "*.i2eb", "*.svg"}}}};
#ifdef GEODE_IS_IOS
    // Geode's iOS picker reads "*.png" as a literal extension, which greys out
    // real files. With no filter it allows any file; the content is checked on load.
    options.filters.clear();
#endif
    m_pick.spawn(file::pick(file::PickMode::OpenFile, options), [this](file::PickResult res) {
        if (res.isErr()) return alert("The file dialog failed to open");
        auto picked = res.unwrap();
        if (!picked) return;                       // cancelled
        auto ext = extensionOf(*picked);
        if (ext == "gmd" || ext == "gmd2" || ext == "i2eb" || ext == "svg") {
            readInputs();
            if (auto r = importFrom(*picked, m_ui, m_s); r.isErr()) alert(r.unwrapErr());
            else this->onClose(nullptr);
            return;
        }
        m_s.source = picked->string();
        m_art.reset();
        refresh();
        readInputs();
        status("Press Convert");
    });
}

void ImportPopup::convert() {
    readInputs();
    if (m_s.source.empty()) return status("Open an image first");
    if (m_job) m_job->cancel = true;
    m_art.reset();
    status("Converting...");
    auto span = float(Mod::get()->getSettingValue<double>("max-object-span"));
    int cells = std::max(1, int(span / m_s.cell));
    auto tolerance = float(Mod::get()->getSettingValue<double>("color-tolerance"));
    m_job = startConversion(m_s, cells, tolerance,
                            [weak = WeakRef(this)](std::string error, std::shared_ptr<Artwork> art) {
        auto self = weak.lock();
        if (!self) return;
        if (!error.empty()) return self->status(error);
        self->m_art = std::move(art);
        self->showSummary();
    });
}

void ImportPopup::place() {
    readInputs();
    if (!m_art) return status("Convert an image first");
    if (auto r = placeArtwork(m_ui, *m_art, m_s); r.isErr()) alert(r.unwrapErr());
    else this->onClose(nullptr);
}

void ImportPopup::exportAs(char const* ext) {
    readInputs();
    file::FilePickOptions options{
        asp::fs::Path(fmt::format("artwork.{}", ext)),
        {{fmt::format("{} file", ext), {fmt::format("*.{}", ext)}}}};
    m_pick.spawn(file::pick(file::PickMode::SaveFile, options), [this, ext](file::PickResult res) {
        if (res.isErr()) return alert("The file dialog failed to open");
        auto picked = res.unwrap();
        if (!picked) return;
        asp::fs::Path path = *picked;
        if (extensionOf(path) != ext) path = asp::fs::Path(fmt::format("{}.{}", path.string(), ext));
        if (auto r = exportTo(path, m_ui, m_art.get(), m_s); r.isErr()) alert(r.unwrapErr());
        else status("Exported");
    });
}

void ImportPopup::onClose(CCObject* sender) {
    if (m_job) m_job->cancel = true;
    Popup::onClose(sender);
}
}
