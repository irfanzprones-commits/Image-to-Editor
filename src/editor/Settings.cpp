#include "Settings.hpp"
#include <cvolton.level-id-api/EditorIDs.hpp>
#include <algorithm>

using namespace geode::prelude;

void i2e::ImportSettings::sanitize() {
    preset = std::clamp(preset, 0, 2);
    colors = std::clamp(colors, 1, 256);
    maxSize = std::clamp(maxSize, 1, 512);
    cell = std::clamp(cell, 1.f, 30.f);
    offsetX = std::clamp(offsetX, -10000.f, 10000.f);
    offsetY = std::clamp(offsetY, -10000.f, 10000.f);
    alpha = std::clamp(alpha, 0, 255);
}

template <>
struct matjson::Serialize<i2e::ImportSettings> {
    static geode::Result<i2e::ImportSettings> fromJson(matjson::Value const& v) {
        i2e::ImportSettings s;
        s.source = v["source"].asString().unwrapOr(std::string{});
        s.preset = int(v["preset"].asInt().unwrapOr(s.preset));
        s.colors = int(v["colors"].asInt().unwrapOr(s.colors));
        s.maxSize = int(v["max-size"].asInt().unwrapOr(s.maxSize));
        s.cell = float(v["cell"].asDouble().unwrapOr(s.cell));
        s.offsetX = float(v["offset-x"].asDouble().unwrapOr(s.offsetX));
        s.offsetY = float(v["offset-y"].asDouble().unwrapOr(s.offsetY));
        s.alpha = int(v["alpha"].asInt().unwrapOr(s.alpha));
        s.hsv = v["hsv"].asBool().unwrapOr(s.hsv);
        s.sanitize();
        return geode::Ok(s);
    }
    static matjson::Value toJson(i2e::ImportSettings const& s) {
        return matjson::makeObject({
            {"source", s.source}, {"preset", s.preset}, {"colors", s.colors},
            {"max-size", s.maxSize}, {"cell", s.cell}, {"offset-x", s.offsetX},
            {"offset-y", s.offsetY}, {"alpha", s.alpha}, {"hsv", s.hsv},
        });
    }
};

namespace i2e {
static std::string keyFor(GJGameLevel* level) {
    return fmt::format("level-{}", EditorIDs::getID(level));
}

ImportSettings loadSettings(GJGameLevel* level) {
    ImportSettings defaults;
    defaults.cell = float(Mod::get()->getSettingValue<double>("default-cell-size"));
    return Mod::get()->getSavedValue<ImportSettings>(keyFor(level), defaults);
}

void saveSettings(GJGameLevel* level, ImportSettings const& s) {
    Mod::get()->setSavedValue(keyFor(level), s);
}
}
