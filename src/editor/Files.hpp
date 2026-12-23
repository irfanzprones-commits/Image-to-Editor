#pragma once
#include <Geode/Geode.hpp>
#include "Settings.hpp"

namespace i2e {
// Export format follows the extension: gmd, gmd2, i2eb, svg, png.
geode::Result<> exportTo(asp::fs::Path const& path, EditorUI* ui,
                         Artwork const* art, ImportSettings const& s);
// Import a gmd, gmd2, i2eb or svg file and start placing it.
geode::Result<> importFrom(asp::fs::Path const& path, EditorUI* ui, ImportSettings const& s);
std::string extensionOf(asp::fs::Path const& path);   // lower case, no dot
}
