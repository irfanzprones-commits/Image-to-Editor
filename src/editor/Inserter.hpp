#pragma once
#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include "Settings.hpp"
#include "../core/Channels.hpp"
#include <vector>

namespace i2e {
struct Placement { PlaceOptions options; ArtChannels colors; };
// Where the artwork goes and which channels it uses. Fails only if no channel is free.
geode::Result<Placement> planPlacement(EditorUI* ui, Artwork const& art, ImportSettings const& s);

// Both set up any new color channels, then insert over several frames.
geode::Result<> placeArtwork(EditorUI* ui, Artwork const& art, ImportSettings const& s);
geode::Result<> placeLevelString(EditorUI* ui, std::string const& levelString);

// Modal progress popup that inserts in time-boxed chunks on the main thread.
class InsertOverlay : public geode::Popup {
public:
    static InsertOverlay* create(EditorUI* ui, std::vector<std::string> objects);
    static bool busy() { return s_busy; }

protected:
    bool init(EditorUI* ui, std::vector<std::string> objects);
    void update(float dt) override;
    void onClose(cocos2d::CCObject* sender) override;   // cancel
    void onExit() override;

private:
    void finish();

    static inline bool s_busy = false;
    EditorUI* m_ui = nullptr;
    std::vector<std::string> m_objects;
    std::size_t m_next = 0;
    geode::Ref<cocos2d::CCArray> m_created;
    cocos2d::CCLabelBMFont* m_label = nullptr;
};
}
