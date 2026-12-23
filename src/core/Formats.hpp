#pragma once
#include "Types.hpp"
#include <optional>
#include <string>

namespace i2e {
std::vector<std::uint8_t> encodeBlueprint(Artwork const& art);
std::optional<Artwork> decodeBlueprint(std::vector<std::uint8_t> const& bytes);

std::string toSvg(Artwork const& art);
// Reads only SVG written by toSvg (marked data-i2e="1"); not a general SVG renderer.
std::optional<Artwork> fromSvg(std::string const& svg);

Image rasterize(Artwork const& art);   // 1 pixel per cell
bool validArtwork(Artwork const& art);
}
