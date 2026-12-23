#pragma once
#include "Tuning.hpp"
#include "Types.hpp"
#include <map>
#include <set>
#include <string>

namespace i2e {
struct ChannelDef { int id = 0; Rgb color; };
struct Hsv { float h = 0, s = 0, v = 0; };      // h: -180..180, s and v: multipliers

struct PlaceOptions {
    int objectId = tune::kObjectId;
    float objectSize = tune::kObjectSide;     // unscaled side of the object, read from the game
    float cell = 7.5f;           // level units per image pixel (30 = one block)
    float originX = 0.f;         // level-string coords of the artwork's bottom-left
    float originY = 0.f;
    float bleed = 0.f;           // extra units per side to hide hairline seams
    int editorLayer = 0;
    int zLayer = tune::kZLayer;
    int zBase = tune::kZOrderBase;
    int zStep = tune::kZOrderStep;
    bool hsvMode = true;
    std::vector<int> channels;   // hsvMode: 1 red base channel; else 1 per color
};

Hsv hsvFromRed(Rgb c);           // HSV adjustment that turns pure red into c
std::vector<std::string> buildObjects(Artwork const& art, PlaceOptions const& opt);

inline int zOrderFor(int layer, PlaceOptions const& o) { return o.zBase + layer * o.zStep; }

// Level string = "header;obj;obj;..."
std::string buildHeaderWithColors(std::string header, std::vector<ChannelDef> const& defs);
std::map<int, Rgb> headerColors(std::string const& header);

// Custom channels are 1..999; every id from 1000 up belongs to the game (BG,
// ground, line, object, 3DL, player colors and so on).
inline constexpr int kLastChannel = 999;
struct ChannelScan {
    std::set<int> taken;          // must not be overwritten
    std::map<int, Rgb> reusable;  // static solid channels that new objects may share
};
ChannelScan scanChannels(std::string const& levelString);
// Custom channels the objects use, with their colors, in order of first use.
std::vector<ChannelDef> usedChannels(std::string const& levelString);
// Moves objects so their lower-left anchor lands on (originX, originY) and
// renumbers color channels listed in `remap` (old id -> new id).
std::vector<std::string> relocate(std::string const& levelString, float originX, float originY,
                                  int editorLayer, std::map<int, int> const& remap);
}
