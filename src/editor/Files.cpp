#include "Files.hpp"
#include "Inserter.hpp"
#include "../codec/ImageCodec.hpp"
#include "../core/Formats.hpp"
#include <Geode/utils/file.hpp>
#include <Geode/utils/string.hpp>

using namespace geode::prelude;

namespace i2e {
namespace {
constexpr std::size_t kMaxLevelBytes = 64u * 1024 * 1024;

// ---- .gmd / .gmd2: written directly, no dependency on the GMD API mod ----
std::string toPlist(std::string const& levelString) {
    auto level = GJGameLevel::create();
    level->m_levelName = "Image to Editor";
    level->m_levelType = GJLevelType::Editor;
    level->m_levelString = ZipUtils::compressString(levelString, false, -1, 0);
    auto dict = std::make_unique<DS_Dictionary>();
    level->encodeWithCoder(dict.get());
    return std::string(dict->saveRootSubDictToString());
}

Result<std::string> fromPlist(std::string data) {
    // Older exports lack the XML header or gjver, which DS_Dictionary needs.
    string::replaceIP(data, "<plist version=\"1.0\">", "<plist version=\"1.0\" gjver=\"2.0\">");
    if (data.rfind("<?xml", 0) != 0) {
        if (data.find("<plist") == std::string::npos)
            data = "<plist version=\"1.0\" gjver=\"2.0\"><dict><k>root</k>" + data + "</dict></plist>";
        data = "<?xml version=\"1.0\"?>" + data;
    }
    auto dict = std::make_unique<DS_Dictionary>();
    if (!dict->loadRootSubDictFromString(data)) return Err("Not a valid GMD file");
    dict->stepIntoSubDictWithKey("root");
    std::string level = dict->getStringForKey("k4");
    if (!level.empty() && level.find(';') == std::string::npos)
        level = std::string(ZipUtils::decompressString(level, false, 0));
    if (level.empty()) return Err("The file contains no level data");
    return Ok(level);
}

Result<std::string> readLevel(asp::fs::Path const& path, bool zipped) {
    std::string data;
    if (zipped) {
        GEODE_UNWRAP_INTO(auto zip, file::Unzip::create(path));
        GEODE_UNWRAP_INTO(auto bytes, zip.extract("level.data"));
        data.assign(bytes.begin(), bytes.end());
    } else {
        GEODE_UNWRAP_INTO(data, file::readString(path).mapErr([](auto const& e) { return e.toString(); }));
    }
    if (data.size() > kMaxLevelBytes) return Err("Level file is too large");
    return fromPlist(std::move(data));
}

Result<> write(asp::fs::Path const& path, ByteSpan bytes) {
    return file::writeBinarySafe(path, bytes).mapErr([](auto const& e) { return e.toString(); });
}
Result<> write(asp::fs::Path const& path, std::string const& text) {
    return file::writeStringSafe(path, text).mapErr([](auto const& e) { return e.toString(); });
}

// Selected objects win; otherwise the last converted artwork is exported.
Result<std::string> exportLevelString(EditorUI* ui, Artwork const* art, ImportSettings const& s) {
    auto layer = ui->m_editorLayer;
    std::string full = layer->getLevelString();
    std::string header = full.substr(0, full.find(';'));
    std::vector<std::string> objects;
    auto selected = ui->getSelectedObjects();
    if (selected && selected->count()) {
        for (auto obj : CCArrayExt<GameObject*>(selected))
            objects.push_back(std::string(obj->getSaveString(layer)));
    } else {
        if (!art) return Err("Convert an image or select objects first");
        auto o = placeOptions(ui, *art, s);
        if (o.channels.size() < (s.hsv ? 1u : art->palette.size()))
            return Err("Not enough free color channels");
        o.originX = 300.f;
        o.originY = 0.f;
        o.editorLayer = 0;
        objects = buildObjects(*art, o);
        header = buildHeaderWithColors(header, channelDefs(*art, o));
    }
    for (auto const& obj : objects) header += ";" + obj;
    return Ok(header + ";");
}
}

std::string extensionOf(asp::fs::Path const& path) {
    std::string p = path.string();
    auto dot = p.find_last_of('.');
    if (dot == std::string::npos || p.find_first_of("/\\", dot) != std::string::npos) return "";
    return string::toLower(p.substr(dot + 1));
}

Result<> exportTo(asp::fs::Path const& path, EditorUI* ui, Artwork const* art, ImportSettings const& s) {
    auto ext = extensionOf(path);
    if (ext == "gmd" || ext == "gmd2") {
        GEODE_UNWRAP_INTO(auto level, exportLevelString(ui, art, s));
        auto plist = toPlist(level);
        if (ext == "gmd") return write(path, plist);
        GEODE_UNWRAP_INTO(auto zip, file::Zip::create());
        GEODE_UNWRAP(zip.add("level.meta", std::string("{}")));
        GEODE_UNWRAP(zip.add("level.data", plist));
        auto bytes = zip.getData();
        return write(path, ByteSpan(bytes));
    }
    if (!art) return Err("Convert an image first");
    if (ext == "svg") return write(path, toSvg(*art));
    auto bytes = ext == "i2eb" ? encodeBlueprint(*art)
               : ext == "png" ? encodePng(rasterize(*art)) : std::vector<std::uint8_t>{};
    if (bytes.empty()) return Err("Unsupported export type");
    return write(path, ByteSpan(bytes));
}

Result<> importFrom(asp::fs::Path const& path, EditorUI* ui, ImportSettings const& s) {
    auto ext = extensionOf(path);
    if (ext == "gmd" || ext == "gmd2") {
        GEODE_UNWRAP_INTO(auto level, readLevel(path, ext == "gmd2"));
        return placeLevelString(ui, level);
    }
    std::optional<Artwork> art;
    if (ext == "i2eb") {
        GEODE_UNWRAP_INTO(auto bytes, file::readBinary(path).mapErr([](auto const& e) { return e.toString(); }));
        art = decodeBlueprint(bytes);
    } else if (ext == "svg") {
        GEODE_UNWRAP_INTO(auto text, file::readString(path).mapErr([](auto const& e) { return e.toString(); }));
        if (text.size() <= kMaxLevelBytes) art = fromSvg(text);
    }
    if (!art) return Err("Unreadable file, or an SVG not written by this mod");
    return placeArtwork(ui, *art, s);
}
}
