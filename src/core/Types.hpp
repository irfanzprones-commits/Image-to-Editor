#pragma once
#include <cstdint>
#include <vector>

// Platform-independent data model. Nothing in core/ includes Geode or Cocos.
namespace i2e {

struct Rgb { std::uint8_t r = 0, g = 0, b = 0; bool operator==(Rgb const&) const = default; };

struct Image {                       // 8-bit RGBA, row 0 = top
    int width = 0, height = 0;
    std::vector<std::uint8_t> rgba;
};

struct Indexed {                     // quantized image; index -1 = culled (transparent)
    int width = 0, height = 0;
    std::vector<Rgb> palette;
    std::vector<int> index;
};

struct Rect {                        // in cells, row 0 = top
    int x = 0, y = 0, w = 1, h = 1;
    int color = 0;                   // palette index
    int layer = 0;                   // paint order: higher draws on top
};

struct Artwork {
    int width = 0, height = 0;
    std::vector<Rgb> palette;
    std::vector<Rect> rects;         // sorted by layer
};

}
