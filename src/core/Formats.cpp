#include "Formats.hpp"
#include "Tuning.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace i2e {
namespace {
constexpr int kMaxSide = 4096;
constexpr std::size_t kMaxRects = 1'000'000;

void put16(std::vector<std::uint8_t>& o, unsigned v) { o.push_back(v & 255); o.push_back((v >> 8) & 255); }

struct Reader {
    std::vector<std::uint8_t> const& d; std::size_t p = 0; bool ok = true;
    unsigned u8() { if (p >= d.size()) { ok = false; return 0; } return d[p++]; }
    unsigned u16() { unsigned a = u8(); return a | (u8() << 8); }
    unsigned u32() { unsigned a = u16(); return a | (u16() << 16); }
};

std::optional<std::string> attr(std::string const& tag, char const* name) {
    std::string needle = std::string(" ") + name + "=\"";
    auto a = tag.find(needle);
    if (a == std::string::npos) return std::nullopt;
    a += needle.size();
    auto b = tag.find('"', a);
    if (b == std::string::npos) return std::nullopt;
    return tag.substr(a, b - a);
}

int paletteIndex(std::vector<Rgb>& pal, Rgb c) {
    for (int i = 0; i < int(pal.size()); ++i) if (pal[i] == c) return i;
    pal.push_back(c);
    return int(pal.size()) - 1;
}
}

bool validArtwork(Artwork const& a) {
    if (a.width < 1 || a.height < 1 || a.width > kMaxSide || a.height > kMaxSide) return false;
    if (a.rects.size() > kMaxRects || a.palette.size() > 999) return false;
    long long area = 0;                       // bounds rasterize() cost
    for (auto const& r : a.rects) {
        if (r.x < 0 || r.y < 0 || r.w < 1 || r.h < 1 || r.x > a.width - r.w || r.y > a.height - r.h) return false;
        if (r.color < 0 || r.color >= int(a.palette.size()) || r.layer < 0 || r.layer >= tune::kMaxLayers) return false;
        area += (long long)r.w * r.h;
        if (area > 256'000'000) return false;
    }
    return true;
}

std::vector<std::uint8_t> encodeBlueprint(Artwork const& a) {
    std::vector<std::uint8_t> o{'I', '2', 'E', 'B'};
    put16(o, 1);
    put16(o, a.width); put16(o, a.height); put16(o, unsigned(a.palette.size()));
    for (auto c : a.palette) { o.push_back(c.r); o.push_back(c.g); o.push_back(c.b); }
    auto n = std::uint32_t(a.rects.size());
    put16(o, n & 0xffff); put16(o, n >> 16);
    for (auto const& r : a.rects)
        for (int v : {r.x, r.y, r.w, r.h, r.color, r.layer}) put16(o, unsigned(v));
    return o;
}

std::optional<Artwork> decodeBlueprint(std::vector<std::uint8_t> const& bytes) {
    if (bytes.size() < 4 || std::string(bytes.begin(), bytes.begin() + 4) != "I2EB") return std::nullopt;
    Reader in{bytes, 4};
    if (in.u16() != 1) return std::nullopt;
    Artwork a;
    a.width = in.u16(); a.height = in.u16();
    unsigned colors = in.u16();
    for (unsigned i = 0; i < colors && in.ok; ++i) {
        auto r = std::uint8_t(in.u8()); auto g = std::uint8_t(in.u8()); auto b = std::uint8_t(in.u8());
        a.palette.push_back({r, g, b});
    }
    std::uint32_t n = in.u32();
    if (!in.ok || n > kMaxRects || std::size_t(n) * 12 > bytes.size() - in.p) return std::nullopt;
    for (std::uint32_t i = 0; i < n; ++i) {
        Rect r;
        r.x = in.u16(); r.y = in.u16(); r.w = in.u16(); r.h = in.u16();
        r.color = in.u16(); r.layer = in.u16();
        a.rects.push_back(r);
    }
    if (!in.ok || !validArtwork(a)) return std::nullopt;
    return a;
}

std::string toSvg(Artwork const& a) {
    std::string s = "<svg xmlns=\"http://www.w3.org/2000/svg\" data-i2e=\"1\" width=\"" + std::to_string(a.width)
        + "\" height=\"" + std::to_string(a.height) + "\" viewBox=\"0 0 " + std::to_string(a.width) + " "
        + std::to_string(a.height) + "\" shape-rendering=\"crispEdges\">\n";
    for (auto const& r : a.rects) {           // already in paint order
        auto c = a.palette[r.color];
        char line[192];
        std::snprintf(line, sizeof line,
            "<rect x=\"%d\" y=\"%d\" width=\"%d\" height=\"%d\" fill=\"#%02x%02x%02x\" data-layer=\"%d\"/>\n",
            r.x, r.y, r.w, r.h, c.r, c.g, c.b, r.layer);
        s += line;
    }
    return s + "</svg>\n";
}

std::optional<Artwork> fromSvg(std::string const& s) {
    auto start = s.find("<svg");
    if (start == std::string::npos) return std::nullopt;
    auto root = s.substr(start, s.find('>', start) - start);
    if (attr(root, "data-i2e").value_or("") != "1") return std::nullopt;
    Artwork a;
    a.width = std::atoi(attr(root, "width").value_or("0").c_str());
    a.height = std::atoi(attr(root, "height").value_or("0").c_str());
    for (auto p = s.find("<rect"); p != std::string::npos; p = s.find("<rect", p + 5)) {
        auto end = s.find('>', p);
        if (end == std::string::npos || a.rects.size() >= kMaxRects) return std::nullopt;
        auto tag = s.substr(p, end - p);
        auto num = [&](char const* n) { return std::atoi(attr(tag, n).value_or("0").c_str()); };
        auto fill = attr(tag, "fill").value_or("");
        if (fill.size() != 7 || fill[0] != '#') return std::nullopt;
        auto v = std::strtoul(fill.c_str() + 1, nullptr, 16);
        Rgb c{std::uint8_t(v >> 16), std::uint8_t((v >> 8) & 255), std::uint8_t(v & 255)};
        a.rects.push_back({num("x"), num("y"), num("width"), num("height"), paletteIndex(a.palette, c), num("data-layer")});
        if (a.palette.size() > 999) return std::nullopt;
    }
    std::stable_sort(a.rects.begin(), a.rects.end(), [](Rect const& l, Rect const& r) { return l.layer < r.layer; });
    if (!validArtwork(a)) return std::nullopt;
    return a;
}

Image rasterize(Artwork const& a) {
    Image img{a.width, a.height, std::vector<std::uint8_t>(std::size_t(a.width) * a.height * 4, 0)};
    for (auto const& r : a.rects) {
        auto c = a.palette[r.color];
        for (int y = r.y; y < r.y + r.h; ++y)
            for (int x = r.x; x < r.x + r.w; ++x) {
                auto* p = &img.rgba[(std::size_t(y) * a.width + x) * 4];
                p[0] = c.r; p[1] = c.g; p[2] = c.b; p[3] = 255;
            }
    }
    return img;
}

}
