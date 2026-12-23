#pragma once
#include "../core/Types.hpp"
#include <string>

namespace i2e {
struct Decoded { Image image; std::string error; };
// PNG, JPEG, BMP, GIF (first frame) via stb_image; still WebP via libwebp.
Decoded decodeImage(std::vector<std::uint8_t> const& bytes);
std::vector<std::uint8_t> encodePng(Image const& img);
}
