#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/IDManager.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <Geode/ui/Notification.hpp>
#include <alphalaneous.editortab_api/API.hpp>
#include "ImportPopup.hpp"
#include "../editor/Inserter.hpp"

using namespace geode::prelude;
namespace tabs = alpha::editor_tabs;

class $modify(I2EEditorUI, EditorUI) {
    static void onModify(auto& self) {
        // Editor Tab API attaches the tab bars in a LatePost init hook.
        // VeryLatePost runs after it, so getChildByID can find the bars.
        if (!self.setHookPriorityPost("EditorUI::init", Priority::VeryLatePost))
            log::warn("Could not set EditorUI::init priority");
    }

    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;
        NodeIDs::provideFor(this);   // no-op if Node IDs already ran
        this->addBuildTabButtons();
        this->addImageTab();
        return true;
    }

    void openImporter() {
        if (!i2e::InsertOverlay::busy()) i2e::ImportPopup::create(this)->show();
    }

    void addBuildTabButtons() {
        for (auto barID : {"block-tab-bar", "hazard-tab-bar", "trigger-tab-bar"}) {
            auto bar = this->getChildByID(barID);
            if (!bar) {
                log::warn("Tab bar {} not found", barID);
                continue;
            }
            // Build tabs accept only object buttons as items, so use our own menu.
            auto sprite = ButtonSprite::create("IMG", "goldFont.fnt", "GJ_button_05.png");
            auto button = CCMenuItemExt::createSpriteExtra(sprite, [this](auto*) { this->openImporter(); });
            button->setScale(0.45f);
            button->m_baseScale = 0.45f;
            auto menu = CCMenu::create();
            menu->setID("image-menu"_spr);
            menu->setPosition({14.f, bar->getContentHeight() - 10.f});
            menu->addChild(button);
            bar->addChild(menu, 10);
        }
    }

    void addImageTab() {
        auto mode = tabs::getMode(tabs::Build);
        if (!mode || mode->getTab("image-tab"_spr)) return;

        auto items = CCArray::create();
        auto add = [&](char const* frame, int bg, geode::Function<void(CCMenuItemSpriteExtra*)> fn) {
            items->addObject(tabs::createEditButton(
                CCSprite::createWithSpriteFrameName(frame), bg, std::move(fn)));
        };
        add("GJ_downloadsIcon_001.png", 1, [this](auto*) { this->openImporter(); });   // import
        add("GJ_hammerIcon_001.png", 4, [this](auto*) {                               // preset
            auto level = m_editorLayer->m_level;
            auto s = i2e::loadSettings(level);
            s.preset = (s.preset + 1) % 3;
            s.colors = i2e::kPresets[s.preset].colors;
            i2e::saveSettings(level, s);
            Notification::create(fmt::format("Preset: {}", i2e::kPresets[s.preset].name))->show();
        });
        add("GJ_shareBtn_001.png", 2, [this](auto*) { this->openImporter(); });       // export

        auto icon = CCSprite::createWithSpriteFrameName("GJ_downloadsIcon_001.png");
        icon->setScale(0.7f);
        mode->createTab("image-tab"_spr, tabs::EditorTab::create(items, 0, false), icon, 0);
    }
};

// Undo and redo are blocked while objects are still being inserted.
class $modify(I2ELevelEditorLayer, LevelEditorLayer) {
    void undoLastAction() {
        if (!i2e::InsertOverlay::busy()) LevelEditorLayer::undoLastAction();
    }
    void redoLastAction() {
        if (!i2e::InsertOverlay::busy()) LevelEditorLayer::redoLastAction();
    }
};
