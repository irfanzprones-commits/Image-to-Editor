#pragma once
#include <Geode/Geode.hpp>
#include "../core/Merge.hpp"
#include <string>

namespace i2e {
struct Preset { char const* name; Strategy strategy; int colors; };
inline constexpr Preset kPresets[] = {
    {"Pixel grid", Strategy::PixelGrid, 64},
    {"Balanced", Strategy::Greedy, 32},
    {"Fewest objects", Strategy::Best, 16},
};

struct ImportSettings {
    std::string source;          // UTF-8 path of the last image
    int preset = 2;
    int colors = 16;             // 1..256
    int maxSize = 128;           // longest side in pixels after downscaling
    float cell = 7.5f;           // level units per pixel
    float offsetX = 0.f;         // blocks from screen center
    float offsetY = 0.f;
    int alpha = 128;             // below this alpha a pixel is culled
    bool hsv = true;             // one channel + HSV, or one channel per color

    void sanitize();
};

ImportSettings loadSettings(GJGameLevel* level);
void saveSettings(GJGameLevel* level, ImportSettings const& s);
}
