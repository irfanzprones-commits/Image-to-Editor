// Core tests and the benchmark behind the comparison table. No Geode needed.
#include "../src/codec/ImageCodec.hpp"
#include "../src/core/Channels.hpp"
#include "../src/core/Formats.hpp"
#include "../src/core/LevelString.hpp"
#include "../src/core/Merge.hpp"
#include "../src/core/Quantize.hpp"
#include <chrono>
#include <algorithm>
#include <cmath>
#include <random>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>

using namespace i2e;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

static Image make(int w, int h, auto fn) {
    Image img{w, h, std::vector<std::uint8_t>(std::size_t(w) * h * 4)};
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            std::array<int, 4> c = fn(x, y);
            for (int i = 0; i < 4; ++i) img.rgba[(std::size_t(y) * w + x) * 4 + i] = std::uint8_t(c[i]);
        }
    return img;
}

static bool exact(Indexed const& in, Artwork const& art) {
    auto img = rasterize(art);
    for (std::size_t i = 0; i < in.index.size(); ++i) {
        auto* p = &img.rgba[i * 4];
        if (in.index[i] < 0) { if (p[3] != 0) return false; }
        else if (p[3] != 255 || !(Rgb{p[0], p[1], p[2]} == in.palette[in.index[i]])) return false;
    }
    return true;
}

int main(int argc, char** argv) {
    auto badge = make(128, 128, [](int x, int y) -> std::array<int, 4> {
        float d = std::hypot(x - 63.5f, y - 63.5f);
        if (d > 62) return {0, 0, 0, 0};
        if (std::abs(x - 64) < 8 && std::abs(y - 64) < 34) return {255, 255, 255, 255};
        if (std::abs(y - 40) < 8 && std::abs(x - 64) < 28) return {255, 255, 255, 255};
        if (d > 52) return {20, 30, 90, 255};
        if (d > 44) return {240, 190, 30, 255};
        return {40, 110, 220, 255};
    });
    auto sprite = make(64, 64, [](int x, int y) -> std::array<int, 4> {
        int cx = x / 4, cy = y / 4;
        if (std::abs(cx - 8) + std::abs(cy - 8) > 8) return {0, 0, 0, 0};
        if ((cx == 6 || cx == 10) && cy == 6) return {0, 0, 0, 255};
        if (cy == 10 && cx > 5 && cx < 11) return {150, 20, 40, 255};
        return {250, 200, 60, 255};
    });
    auto gradient = make(128, 128, [](int x, int y) -> std::array<int, 4> {
        return {x * 2, y * 2, 255 - x - y / 2, 255};
    });
    unsigned seed = 1;
    auto noise = make(128, 128, [&](int, int) -> std::array<int, 4> {
        auto n = [&] { seed = seed * 1103515245u + 12345u; return int((seed >> 16) & 255); };
        return {n(), n(), n(), 255};
    });

    struct Case { char const* name; Image const* img; int colors; };
    for (auto [name, img, colors] : {Case{"badge", &badge, 16}, Case{"sprite", &sprite, 16},
                                     Case{"gradient", &gradient, 16}, Case{"noise", &noise, 16}}) {
        auto q = quantize(*img, colors, 128);
        std::printf("%-9s %dx%d colors=%zu", name, img->width, img->height, q.palette.size());
        for (auto s : {Strategy::PixelGrid, Strategy::RowRuns, Strategy::Greedy, Strategy::Layered}) {
            auto t = std::chrono::steady_clock::now();
            auto art = merge(q, s, 32);
            auto ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count();
            CHECK(exact(q, art));               // every strategy must be pixel exact
            CHECK(validArtwork(art));
            std::printf("  %6zu (%.1f ms)", art.rects.size(), ms);
        }
        std::printf("\n");
    }

    auto q = quantize(badge, 16, 128);
    auto art = merge(q, Strategy::Best, 32);
    auto bp = decodeBlueprint(encodeBlueprint(art));
    CHECK(bp && rasterize(*bp).rgba == rasterize(art).rgba);
    auto svg = fromSvg(toSvg(art));
    CHECK(svg && rasterize(*svg).rgba == rasterize(art).rgba);
    auto png = decodeImage(encodePng(rasterize(art)));
    CHECK(png.error.empty() && png.image.rgba == rasterize(art).rgba);
    CHECK(!decodeBlueprint({'I', '2', 'E', 'B', 1, 0, 9}));
    CHECK(!decodeImage({1, 2, 3, 4}).error.empty());

    for (Rgb c : {Rgb{255, 0, 0}, Rgb{12, 200, 99}, Rgb{255, 255, 255}, Rgb{0, 0, 0}, Rgb{90, 10, 250}}) {
        auto h = hsvFromRed(c);                  // invert with the textbook HSV formula
        float hh = std::fmod(h.h + 360.f, 360.f) / 60.f, ch = h.v * h.s,
              x = ch * (1 - std::abs(std::fmod(hh, 2.f) - 1)), m = h.v - ch;
        float r[6][3] = {{ch,x,0},{x,ch,0},{0,ch,x},{0,x,ch},{x,0,ch},{ch,0,x}};
        auto* v = r[int(hh) % 6];
        CHECK(std::lround((v[0] + m) * 255) == c.r && std::lround((v[1] + m) * 255) == c.g
              && std::lround((v[2] + m) * 255) == c.b);
    }

    PlaceOptions o; o.channels = {500}; o.originX = 300; o.originY = 90;
    auto objs = buildObjects(art, o);
    CHECK(objs.size() == art.rects.size());
    std::string level = buildHeaderWithColors("kS38,1_40_2_125_3_255_6_1000_7_1|,kA13,0", {{500, {255, 0, 0}}});
    for (auto const& s : objs) level += ";" + s;
    CHECK(headerColors(level.substr(0, level.find(';'))).count(500) == 1);
    auto used = usedChannels(level);
    CHECK(used.size() == 1 && used[0].id == 500);
    auto moved = relocate(level, 0, 0, 2, {{500, 700}});
    CHECK(moved.size() == objs.size() && moved[0].find(",21,700,") != std::string::npos);

    // Near-identical shades: grouped within tolerance, never chained.
    {
        Indexed in{5, 1, {{100, 100, 100}, {101, 100, 100}, {104, 104, 104}, {108, 108, 108}, {200, 0, 0}},
                   {0, 1, 2, 3, 4}};
        auto exactCopy = in;
        mergeSimilarColors(exactCopy, 0.f);
        CHECK(exactCopy.palette == in.palette && exactCopy.index == in.index);
        auto grouped = in;
        mergeSimilarColors(grouped, 2.f);
        CHECK(grouped.palette.size() < in.palette.size() && grouped.index[0] == grouped.index[1]);
        for (int i = 0; i < 5; ++i)
            CHECK(colorDistance(in.palette[in.index[i]], grouped.palette[grouped.index[i]]) <= 2.f);
        auto q2 = quantize(gradient, 256, 128);
        auto g2 = q2;
        mergeSimilarColors(g2, 2.f);
        for (std::size_t i = 0; i < q2.index.size(); ++i)
            CHECK(colorDistance(q2.palette[q2.index[i]], g2.palette[g2.index[i]]) <= 2.f);
        CHECK(exact(g2, merge(g2, Strategy::Greedy, 32)));
        std::printf("color grouping: gradient %zu -> %zu colors\n", q2.palette.size(), g2.palette.size());
    }

    // Channel scan and reuse.
    {
        auto entry = [](int id, int r, int g, int b, char const* extra = "") {
            return "1_" + std::to_string(r) + "_2_" + std::to_string(g) + "_3_" + std::to_string(b)
                 + "_6_" + std::to_string(id) + extra + "|";
        };
        std::string lv = "kS38," + entry(1000, 1, 2, 3) + entry(1, 10, 20, 30)   // 1: set up, static
            + entry(2, 255, 0, 0)                      // 2: red but recolored by a trigger
            + entry(3, 0, 255, 0, "_5_1")              // 3: blending
            + entry(4, 0, 0, 255, "_7_0.5")            // 4: faded
            + entry(5, 255, 255, 255, "_9_6")          // 5: copies 6
            + entry(7, 255, 255, 255)                  // 7: blank
            + entry(8, 9, 9, 9, "_4_1")                // 8: player color
            + ",kA13,0;1,899,2,0,3,0,23,2;1,1006,2,0,3,0,51,9,52,0;1,1006,2,0,3,0,51,10,52,1;"
              "1,899,2,0,3,0,23,11,50,12;1,211,2,0,3,0,21,13,22,14;1,221,2,0,3,0;";
        auto scan = scanChannels(lv);
        for (int id : {1, 2, 3, 4, 5, 6, 8, 9, 11, 12, 13, 14}) CHECK(scan.taken.count(id));
        CHECK(!scan.taken.count(7) && !scan.taken.count(10) && !scan.taken.count(1000));
        CHECK(scan.reusable.empty());                 // even 1: the legacy trigger recolors it
        auto noLegacy = scanChannels(lv.substr(0, lv.find("1,221")));
        CHECK(noLegacy.reusable.count(1));

        auto plan = planChannels({{10, 20, 30}, {90, 90, 90}, {90, 90, 90}, {91, 90, 90}}, noLegacy, 500, 2.f);
        CHECK(plan.ids == (std::vector<int>{1, 500, 500, 500}));
        CHECK(plan.reused == 1 && plan.create.size() == 1 && plan.missing == 0);

        // Wraps to 1 after 999; reports missing only when everything is taken.
        ChannelScan full;
        for (int id = 1; id <= 999; ++id) if (id != 3) full.taken.insert(id);
        auto last = planChannels({{1, 2, 3}, {200, 200, 200}}, full, 500, 2.f);
        CHECK(last.ids == (std::vector<int>{3, 0}) && last.missing == 1);

        // Per-color mode, then reusing the same channels on a second import.
        Artwork pic{2, 1, {{10, 200, 30}, {200, 10, 30}, {7, 7, 7}}, {{0, 0, 1, 1, 0, 0}, {1, 0, 1, 1, 1, 0}}};
        auto first = assignChannels(pic, {}, false, 500, 2.f);
        CHECK(first.ok && !first.hsv && first.create.size() == 2);   // unused color 2 costs nothing
        auto again = buildHeaderWithColors("kS38,,kA13,0", first.create);
        PlaceOptions po; po.hsvMode = false; po.channels = first.channels;
        for (auto const& s : buildObjects(pic, po)) again += ";" + s;
        auto second = assignChannels(pic, scanChannels(again), false, 500, 2.f);
        CHECK(second.ok && second.create.empty() && second.reused == 2 && second.channels == first.channels);
        auto hsv1 = assignChannels(pic, {}, true, 500, 2.f);
        auto hsvLevel = buildHeaderWithColors("kS38,,kA13,0", hsv1.create) + ";1,211,2,0,3,0,21,500";
        auto hsv2 = assignChannels(pic, scanChannels(hsvLevel), true, 500, 2.f);
        CHECK(hsv2.create.empty() && hsv2.channels == std::vector<int>{500});

        // Not enough room for per-color: falls back to HSV. No room at all: fails.
        auto tight = assignChannels(pic, full, false, 500, 2.f);
        CHECK(tight.ok && tight.hsv && tight.fellBack && tight.needed == 2 && tight.available == 1);
        CHECK(tight.channels == std::vector<int>{3});
        full.taken.insert(3);
        CHECK(!assignChannels(pic, full, true, 500, 2.f).ok);
        CHECK(!assignChannels(pic, full, false, 500, 2.f).ok);
        std::printf("channel allocation: ok\n");
    }

    // Draw order must depend on Z order alone, never on insertion order.
    {
        auto in = quantize(gradient, 16, 128);
        auto layered = merge(in, Strategy::Layered, 32);
        auto shuffled = layered;
        std::shuffle(shuffled.rects.begin(), shuffled.rects.end(), std::mt19937(7));
        std::stable_sort(shuffled.rects.begin(), shuffled.rects.end(), [&](Rect const& a, Rect const& b) {
            return zOrderFor(a.layer, o) < zOrderFor(b.layer, o);
        });
        CHECK(exact(in, shuffled));
        for (auto const& a : layered.rects)
            for (auto const& b : layered.rects) {
                bool overlap = a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
                if (overlap && a.color != b.color) CHECK(zOrderFor(a.layer, o) != zOrderFor(b.layer, o));
            }
        std::printf("z-order independence: ok\n");
    }

    for (int i = 1; i < argc; ++i) {             // extra files: decode smoke test
        std::ifstream f(argv[i], std::ios::binary);
        std::vector<std::uint8_t> b((std::istreambuf_iterator<char>(f)), {});
        auto d = decodeImage(b);
        std::printf("%s -> %dx%d %s\n", argv[i], d.image.width, d.image.height, d.error.c_str());
        CHECK(d.error.empty());
    }
    std::printf("sample object: %s\nALL CHECKS PASSED\n", objs.front().c_str());
}
