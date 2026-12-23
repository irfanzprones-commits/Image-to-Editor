#pragma once
#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/file.hpp>
#include "../editor/Convert.hpp"

namespace i2e {
class ImportPopup : public geode::Popup {
public:
    static ImportPopup* create(EditorUI* ui);

protected:
    bool init(EditorUI* ui);
    void onClose(cocos2d::CCObject* sender) override;

private:
    geode::TextInput* addInput(char const* title, float x, float y, std::string const& value,
                               geode::CommonFilter filter);
    void addButton(char const* text, float x, float y, geode::Function<void()> fn);
    void readInputs();
    void refresh();
    void status(std::string const& text);
    void showSummary();   // pixel, object and channel counts of the last conversion
    void chooseFile();
    void convert();
    void place();
    void exportAs(char const* ext);

    EditorUI* m_ui = nullptr;
    ImportSettings m_s;
    std::shared_ptr<Artwork> m_art;
    std::shared_ptr<Job> m_job;
    cocos2d::CCMenu* m_menu = nullptr;
    cocos2d::CCLabelBMFont *m_source = nullptr, *m_status = nullptr,
                           *m_presetText = nullptr, *m_modeText = nullptr;
    geode::TextInput *m_colors = nullptr, *m_maxSize = nullptr, *m_cell = nullptr,
                     *m_offX = nullptr, *m_offY = nullptr, *m_alpha = nullptr;
    geode::async::TaskHolder<geode::utils::file::PickResult> m_pick;
};
}
