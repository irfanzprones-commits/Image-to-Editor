#include "LevelString.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>

namespace i2e {
namespace {
std::vector<std::string> split(std::string const& s, char d) {
    std::vector<std::string> out;
    std::size_t a = 0;
    while (a <= s.size()) {
        auto b = s.find(d, a);
        if (b == std::string::npos) b = s.size();
        out.push_back(s.substr(a, b - a));
        a = b + 1;
    }
    return out;
}
std::string num(float v) {       // locale-independent enough for GD (C locale)
    char b[32];
    std::snprintf(b, sizeof b, "%.4f", v);
    std::string s = b;
    s.erase(s.find_last_not_of('0') + 1);
    if (!s.empty() && s.back() == '.') s.pop_back();
    return s;
}
using Props = std::vector<std::pair<std::string, std::string>>;
Props parse(std::string const& obj) {
    auto t = split(obj, ',');
    Props p;
    for (std::size_t i = 0; i + 1 < t.size(); i += 2) p.emplace_back(t[i], t[i + 1]);
    return p;
}
std::string* find(Props& p, char const* k) {
    for (auto& [key, v] : p) if (key == k) return &v;
    return nullptr;
}
bool isCustom(int c) { return c >= 1 && c <= 999; }
}

Hsv hsvFromRed(Rgb c) {
    float r = c.r / 255.f, g = c.g / 255.f, b = c.b / 255.f;
    float mx = std::max({r, g, b}), mn = std::min({r, g, b}), d = mx - mn, h = 0;
    if (d > 0) {
        if (mx == r) h = std::fmod((g - b) / d, 6.f);
        else if (mx == g) h = (b - r) / d + 2.f;
        else h = (r - g) / d + 4.f;
        h *= 60.f;
        if (h > 180.f) h -= 360.f;
        if (h < -180.f) h += 360.f;
    }
    return {h + tune::kHueOffset, (mx > 0 ? d / mx : 0.f) * tune::kSatScale, mx * tune::kValScale};
}

std::vector<std::string> buildObjects(Artwork const& art, PlaceOptions const& o) {
    std::vector<std::string> out;
    out.reserve(art.rects.size());
    for (auto const& r : art.rects) {
        float x = o.originX + (r.x + r.w / 2.f) * o.cell;
        float y = o.originY + (art.height - r.y - r.h / 2.f) * o.cell;
        float sx = (r.w * o.cell + 2 * o.bleed) / o.objectSize;
        float sy = (r.h * o.cell + 2 * o.bleed) / o.objectSize;
        int ch = o.hsvMode ? o.channels.at(0) : o.channels.at(r.color);
        std::string s = "1," + std::to_string(o.objectId) + ",2," + num(x) + ",3," + num(y)
            + ",21," + std::to_string(ch) + ",20," + std::to_string(o.editorLayer)
            + ",24," + std::to_string(o.zLayer) + ",25," + std::to_string(zOrderFor(r.layer, o))
            + ",128," + num(sx) + ",129," + num(sy);
        if (o.hsvMode) {
            auto h = hsvFromRed(art.palette[r.color]);
            s += ",41,1,43," + num(h.h) + "a" + num(h.s) + "a" + num(h.v) + "a0a0";
        }
        s += ",64,1,67,1,121,1";   // don't fade, don't enter, no touch
        out.push_back(std::move(s));
    }
    return out;
}

namespace {
using Entry = std::map<std::string, std::string>;   // one kS38 color entry
std::map<int, Entry> headerEntries(std::string const& header) {
    std::map<int, Entry> out;
    auto t = split(header, ',');
    for (std::size_t i = 0; i + 1 < t.size(); i += 2) {
        if (t[i] != "kS38") continue;
        for (auto const& entry : split(t[i + 1], '|')) {
            auto kv = split(entry, '_');
            Entry m;
            for (std::size_t j = 0; j + 1 < kv.size(); j += 2) m[kv[j]] = kv[j + 1];
            if (m.count("6")) out[std::atoi(m["6"].c_str())] = std::move(m);
        }
    }
    return out;
}
int intOf(Entry const& e, char const* k) {
    auto it = e.find(k);
    return it == e.end() ? 0 : std::atoi(it->second.c_str());
}
Rgb colorOf(Entry const& e) {
    auto v = [&](char const* k) { return std::uint8_t(std::clamp(intOf(e, k), 0, 255)); };
    return {v("1"), v("2"), v("3")};
}
// Fixed RGB, fully opaque: no blending, player color or copied channel.
bool isStatic(Entry const& e) {
    auto opacity = e.find("7");
    bool opaque = opacity == e.end() || std::strtof(opacity->second.c_str(), nullptr) > 0.999f;
    return opaque && intOf(e, "4") <= 0 && intOf(e, "5") == 0 && intOf(e, "9") == 0;
}
}

std::map<int, Rgb> headerColors(std::string const& header) {
    std::map<int, Rgb> out;
    for (auto const& [id, e] : headerEntries(header)) out[id] = colorOf(e);
    return out;
}

ChannelScan scanChannels(std::string const& level) {
    ChannelScan scan;
    std::set<int> animated;       // recolored by triggers: never share these
    auto take = [&](int c) { if (isCustom(c)) scan.taken.insert(c); };
    auto animate = [&](int c) { if (isCustom(c)) { take(c); animated.insert(c); } };

    auto parts = split(level, ';');
    for (std::size_t i = 1; i < parts.size(); ++i) {
        auto p = parse(parts[i]);
        auto value = [&](char const* k) { auto v = find(p, k); return v ? std::atoi(v->c_str()) : 0; };
        take(value("21"));
        take(value("22"));
        take(value("50"));                      // copied color of a trigger
        animate(value("23"));                   // color trigger target
        switch (value("1")) {
            case 899: if (!find(p, "23")) animate(1); break;          // default target
            case 1006: if (value("52") != 1) animate(value("51")); break;   // pulse, channel mode
            case 221: animate(1); break;        // pre-2.0 color 1..4 triggers
            case 717: animate(2); break;
            case 718: animate(3); break;
            case 743: animate(4); break;
        }
    }

    auto entries = headerEntries(parts.front());
    for (auto const& [id, e] : entries) {
        take(intOf(e, "9"));                    // source of a copying channel
        if (!(isStatic(e) && colorOf(e) == Rgb{255, 255, 255})) take(id);   // set up by someone
    }
    // Share only channels already in use or set up; a blank one may be recolored later.
    for (auto const& [id, e] : entries)
        if (isCustom(id) && isStatic(e) && scan.taken.count(id) && !animated.count(id))
            scan.reusable[id] = colorOf(e);
    return scan;
}

std::vector<ChannelDef> usedChannels(std::string const& level) {
    auto parts = split(level, ';');
    auto colors = headerColors(parts.front());
    std::vector<ChannelDef> out;
    std::set<int> seen;
    for (std::size_t i = 1; i < parts.size(); ++i) {
        auto p = parse(parts[i]);
        for (auto k : {"21", "22"}) {
            auto v = find(p, k);
            if (!v) continue;
            int c = std::atoi(v->c_str());
            if (isCustom(c) && colors.count(c) && seen.insert(c).second) out.push_back({c, colors[c]});
        }
    }
    return out;
}

std::string buildHeaderWithColors(std::string header, std::vector<ChannelDef> const& defs) {
    if (defs.empty()) return header;
    std::set<std::string> ids;
    std::string add;
    for (auto const& d : defs) {
        ids.insert(std::to_string(d.id));
        add += "1_" + std::to_string(d.color.r) + "_2_" + std::to_string(d.color.g) + "_3_"
             + std::to_string(d.color.b) + "_4_-1_6_" + std::to_string(d.id) + "_7_1|";
    }
    auto pos = header.find("kS38,");
    if (pos == std::string::npos) return "kS38," + add + (header.empty() ? "" : "," + header);
    auto a = pos + 5, b = header.find(',', a);
    if (b == std::string::npos) b = header.size();
    std::string keep;
    for (auto const& entry : split(header.substr(a, b - a), '|')) {
        if (entry.empty()) continue;
        auto kv = split(entry, '_');
        bool replaced = false;
        for (std::size_t j = 0; j + 1 < kv.size(); j += 2)
            if (kv[j] == "6" && ids.count(kv[j + 1])) replaced = true;
        if (!replaced) keep += entry + "|";
    }
    return header.substr(0, a) + keep + add + header.substr(b);
}

std::vector<std::string> relocate(std::string const& level, float ox, float oy, int editorLayer,
                                  std::map<int, int> const& remap) {
    std::vector<std::string> out;
    auto parts = split(level, ';');
    std::vector<Props> objs;
    float minX = 1e12f, minY = 1e12f;
    for (std::size_t i = 1; i < parts.size(); ++i) {
        auto p = parse(parts[i]);
        auto x = find(p, "2"), y = find(p, "3");
        if (!find(p, "1") || !x || !y) continue;
        minX = std::min(minX, std::strtof(x->c_str(), nullptr));
        minY = std::min(minY, std::strtof(y->c_str(), nullptr));
        objs.push_back(std::move(p));
    }
    for (auto& p : objs) {
        *find(p, "2") = num(std::strtof(find(p, "2")->c_str(), nullptr) - minX + ox);
        *find(p, "3") = num(std::strtof(find(p, "3")->c_str(), nullptr) - minY + oy);
        for (auto k : {"21", "22"})
            if (auto v = find(p, k))
                if (auto it = remap.find(std::atoi(v->c_str())); it != remap.end())
                    *v = std::to_string(it->second);
        if (auto l = find(p, "20")) *l = std::to_string(editorLayer);
        else p.emplace_back("20", std::to_string(editorLayer));
        std::string s;
        for (auto const& [k, v] : p) s += (s.empty() ? "" : ",") + k + "," + v;
        out.push_back(std::move(s));
    }
    return out;
}

}
