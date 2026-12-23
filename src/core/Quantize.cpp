#include "Quantize.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <numeric>

namespace i2e {

namespace {
std::array<float, 3> lab(Rgb c) {
    auto lin = [](std::uint8_t v) {
        float s = v / 255.f;
        return s <= 0.04045f ? s / 12.92f : std::pow((s + 0.055f) / 1.055f, 2.4f);
    };
    float r = lin(c.r), g = lin(c.g), b = lin(c.b);
    auto f = [](float t) { return t > 0.008856f ? std::cbrt(t) : 7.787f * t + 16.f / 116.f; };
    float x = f((0.4124f * r + 0.3576f * g + 0.1805f * b) / 0.95047f);
    float y = f(0.2126f * r + 0.7152f * g + 0.0722f * b);
    float z = f((0.0193f * r + 0.1192f * g + 0.9505f * b) / 1.08883f);
    return {116.f * y - 16.f, 500.f * (x - y), 200.f * (y - z)};
}
}

float colorDistance(Rgb a, Rgb b) {
    if (a == b) return 0.f;
    auto p = lab(a), q = lab(b);
    return std::hypot(p[0] - q[0], p[1] - q[1], p[2] - q[2]);
}

void mergeSimilarColors(Indexed& img, float tolerance) {
    if (tolerance <= 0.f || img.palette.size() < 2) return;
    std::vector<std::size_t> uses(img.palette.size(), 0);
    for (int c : img.index) if (c >= 0) ++uses[c];
    std::vector<int> order(img.palette.size());
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return uses[a] > uses[b]; });

    std::vector<Rgb> kept;                 // most common color of each group, unchanged
    std::vector<int> remap(img.palette.size(), 0);
    for (int i : order) {
        int best = -1; float bestD = tolerance;
        for (int k = 0; k < int(kept.size()); ++k)
            if (float d = colorDistance(img.palette[i], kept[k]); d <= bestD) { bestD = d; best = k; }
        if (best < 0) { best = int(kept.size()); kept.push_back(img.palette[i]); }
        remap[i] = best;
    }
    for (int& c : img.index) if (c >= 0) c = remap[c];
    img.palette = std::move(kept);
}

Image downscale(Image const& src, int maxDim) {
    int longest = std::max(src.width, src.height);
    if (maxDim <= 0 || longest <= maxDim) return src;
    double f = double(longest) / maxDim;
    Image out;
    out.width = std::max(1, int(std::lround(src.width / f)));
    out.height = std::max(1, int(std::lround(src.height / f)));
    out.rgba.assign(std::size_t(out.width) * out.height * 4, 0);
    for (int y = 0; y < out.height; ++y) {
        int y0 = y * src.height / out.height, y1 = std::max(y0 + 1, (y + 1) * src.height / out.height);
        for (int x = 0; x < out.width; ++x) {
            int x0 = x * src.width / out.width, x1 = std::max(x0 + 1, (x + 1) * src.width / out.width);
            double r = 0, g = 0, b = 0, a = 0;
            for (int sy = y0; sy < y1; ++sy)
                for (int sx = x0; sx < x1; ++sx) {
                    auto* p = &src.rgba[(std::size_t(sy) * src.width + sx) * 4];
                    r += p[0] * p[3]; g += p[1] * p[3]; b += p[2] * p[3]; a += p[3];
                }
            auto* d = &out.rgba[(std::size_t(y) * out.width + x) * 4];
            if (a > 0) {  // premultiplied average: hidden RGB does not bleed into edges
                d[0] = std::uint8_t(std::lround(r / a));
                d[1] = std::uint8_t(std::lround(g / a));
                d[2] = std::uint8_t(std::lround(b / a));
            }
            d[3] = std::uint8_t(std::lround(a / double((x1 - x0) * (y1 - y0))));
        }
    }
    return out;
}

namespace {
struct Entry { std::array<int, 3> c; std::int64_t n; };
struct Box { std::size_t begin, end; };

int dist2(std::array<int, 3> const& a, std::array<int, 3> const& b) {
    int dr = a[0] - b[0], dg = a[1] - b[1], db = a[2] - b[2];
    return 2 * dr * dr + 4 * dg * dg + 3 * db * db;   // cheap perceptual weighting
}
}

Indexed quantize(Image const& src, int maxColors, int alphaThreshold) {
    maxColors = std::clamp(maxColors, 1, 256);
    Indexed out{src.width, src.height, {}, std::vector<int>(std::size_t(src.width) * src.height, -1)};

    std::map<std::uint32_t, std::int64_t> hist;
    auto key = [](std::uint8_t const* p) { return (std::uint32_t(p[0]) << 16) | (p[1] << 8) | p[2]; };
    for (std::size_t i = 0; i < out.index.size(); ++i) {
        auto* p = &src.rgba[i * 4];
        if (p[3] >= alphaThreshold && p[3] > 0) ++hist[key(p)];
    }
    std::vector<Entry> entries;
    entries.reserve(hist.size());
    for (auto [k, n] : hist)
        entries.push_back({{int(k >> 16), int((k >> 8) & 255), int(k & 255)}, n});
    if (entries.empty()) return out;

    std::vector<std::array<int, 3>> centers;
    if (int(entries.size()) <= maxColors) {
        for (auto const& e : entries) centers.push_back(e.c);
    } else {
        std::vector<Box> boxes{{0, entries.size()}};
        while (int(boxes.size()) < maxColors) {
            int best = -1, axis = 0; std::int64_t bestScore = 0;
            for (int i = 0; i < int(boxes.size()); ++i) {
                auto [b, e] = boxes[i];
                if (e - b < 2) continue;
                std::int64_t n = 0;
                std::array<int, 3> lo{255, 255, 255}, hi{0, 0, 0};
                for (auto j = b; j < e; ++j) {
                    n += entries[j].n;
                    for (int a = 0; a < 3; ++a) {
                        lo[a] = std::min(lo[a], entries[j].c[a]);
                        hi[a] = std::max(hi[a], entries[j].c[a]);
                    }
                }
                for (int a = 0; a < 3; ++a) {
                    std::int64_t score = std::int64_t(hi[a] - lo[a]) * n;
                    if (score > bestScore) { bestScore = score; best = i; axis = a; }
                }
            }
            if (best < 0) break;
            auto [b, e] = boxes[best];
            std::sort(entries.begin() + b, entries.begin() + e,
                      [axis](Entry const& l, Entry const& r) { return l.c[axis] < r.c[axis]; });
            std::int64_t total = 0, run = 0;
            for (auto j = b; j < e; ++j) total += entries[j].n;
            auto mid = b + 1;
            for (auto j = b; j < e - 1; ++j) {
                run += entries[j].n; mid = j + 1;
                if (run * 2 >= total) break;
            }
            boxes[best] = {b, mid};
            boxes.push_back({mid, e});
        }
        for (auto [b, e] : boxes) {
            std::array<std::int64_t, 3> s{}; std::int64_t n = 0;
            for (auto j = b; j < e; ++j) {
                n += entries[j].n;
                for (int a = 0; a < 3; ++a) s[a] += entries[j].c[a] * entries[j].n;
            }
            centers.push_back({int(s[0] / n), int(s[1] / n), int(s[2] / n)});
        }
    }

    std::vector<int> assign(entries.size(), 0);
    for (int iter = 0; iter < 5; ++iter) {
        std::vector<std::array<std::int64_t, 4>> acc(centers.size(), {0, 0, 0, 0});
        for (std::size_t i = 0; i < entries.size(); ++i) {
            int bi = 0, bd = dist2(entries[i].c, centers[0]);
            for (int c = 1; c < int(centers.size()); ++c)
                if (int d = dist2(entries[i].c, centers[c]); d < bd) { bd = d; bi = c; }
            assign[i] = bi;
            for (int a = 0; a < 3; ++a) acc[bi][a] += entries[i].c[a] * entries[i].n;
            acc[bi][3] += entries[i].n;
        }
        if (iter == 4) break;           // keep assignment consistent with centers
        for (std::size_t c = 0; c < centers.size(); ++c)
            if (acc[c][3])
                for (int a = 0; a < 3; ++a) centers[c][a] = int(acc[c][a] / acc[c][3]);
    }

    std::map<std::uint32_t, int> lookup;
    std::vector<int> remap(centers.size(), -1);   // drop unused palette slots
    for (std::size_t i = 0; i < entries.size(); ++i) {
        int c = assign[i];
        if (remap[c] < 0) {
            remap[c] = int(out.palette.size());
            out.palette.push_back({std::uint8_t(centers[c][0]), std::uint8_t(centers[c][1]), std::uint8_t(centers[c][2])});
        }
        auto const& e = entries[i].c;
        lookup[(std::uint32_t(e[0]) << 16) | (e[1] << 8) | e[2]] = remap[c];
    }
    for (std::size_t i = 0; i < out.index.size(); ++i) {
        auto* p = &src.rgba[i * 4];
        if (p[3] >= alphaThreshold && p[3] > 0) out.index[i] = lookup[key(p)];
    }
    return out;
}

}
