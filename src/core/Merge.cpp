#include "Merge.hpp"
#include <algorithm>
#include <numeric>

namespace i2e {
namespace {

bool stopped(std::atomic<bool> const* c) { return c && c->load(std::memory_order_relaxed); }

// One cover pass. order[k] = palette index painted on layer k.
// overlap == true: a layer-k rectangle may also cover cells that a LATER layer
// repaints (painter's algorithm), which yields far fewer rectangles.
Artwork cover(Indexed const& img, std::vector<int> const& order, bool overlap,
              int maxW, int maxH, std::atomic<bool> const* cancel) {
    int W = img.width, H = img.height;
    Artwork art{W, H, img.palette, {}};
    std::vector<int> layerOf(img.palette.size(), 0);
    for (int k = 0; k < int(order.size()); ++k) layerOf[order[k]] = k;
    std::vector<int> rank(img.index.size(), -1);
    for (std::size_t i = 0; i < rank.size(); ++i)
        if (img.index[i] >= 0) rank[i] = layerOf[img.index[i]];

    // Bucket cells by layer so each pass only visits its own cells.
    std::vector<std::vector<int>> cells(order.size());
    for (int i = 0; i < W * H; ++i)
        if (rank[i] >= 0) cells[rank[i]].push_back(i);

    std::vector<char> done(rank.size(), 0);
    for (int k = 0; k < int(order.size()); ++k) {
        auto allowed = [&](int x, int y) {
            int i = y * W + x;
            if (overlap) return rank[i] >= k;
            return rank[i] == k && !done[i];
        };
        for (int i : cells[k]) {
            if (done[i]) continue;
            if (stopped(cancel)) return {};
            int x = i % W, y = i / W;

            auto widthFirst = [&] {
                int w = 1, h = 1;
                while (w < maxW && x + w < W && allowed(x + w, y)) ++w;
                while (h < maxH && y + h < H) {
                    int dx = 0;
                    while (dx < w && allowed(x + dx, y + h)) ++dx;
                    if (dx < w) break;
                    ++h;
                }
                return Rect{x, y, w, h, order[k], k};
            };
            auto heightFirst = [&] {
                int w = 1, h = 1;
                while (h < maxH && y + h < H && allowed(x, y + h)) ++h;
                while (w < maxW && x + w < W) {
                    int dy = 0;
                    while (dy < h && allowed(x + w, y + dy)) ++dy;
                    if (dy < h) break;
                    ++w;
                }
                return Rect{x, y, w, h, order[k], k};
            };
            auto gain = [&](Rect const& r) {
                int n = 0;
                for (int yy = r.y; yy < r.y + r.h; ++yy)
                    for (int xx = r.x; xx < r.x + r.w; ++xx) {
                        int j = yy * W + xx;
                        n += rank[j] == k && !done[j];
                    }
                return n;
            };
            Rect a = widthFirst(), b = heightFirst();
            Rect best = gain(b) > gain(a) ? b : a;

            int usedW = 1, usedH = 1;      // trim parts that paint nothing new
            for (int yy = 0; yy < best.h; ++yy)
                for (int xx = 0; xx < best.w; ++xx) {
                    int j = (y + yy) * W + x + xx;
                    if (rank[j] == k && !done[j]) {
                        usedW = std::max(usedW, xx + 1);
                        usedH = std::max(usedH, yy + 1);
                        done[j] = 1;
                    }
                }
            best.w = usedW; best.h = usedH;
            art.rects.push_back(best);
        }
    }
    return art;
}

std::vector<int> paintOrder(Indexed const& img, bool byBounds) {
    std::size_t n = img.palette.size();
    std::vector<long long> score(n, 0);
    std::vector<int> x0(n, img.width), y0(n, img.height), x1(n, -1), y1(n, -1);
    for (int i = 0; i < img.width * img.height; ++i) {
        int c = img.index[i];
        if (c < 0) continue;
        int x = i % img.width, y = i / img.width;
        ++score[c];
        x0[c] = std::min(x0[c], x); x1[c] = std::max(x1[c], x);
        y0[c] = std::min(y0[c], y); y1[c] = std::max(y1[c], y);
    }
    if (byBounds)
        for (std::size_t c = 0; c < n; ++c)
            score[c] = x1[c] < 0 ? 0 : (long long)(x1[c] - x0[c] + 1) * (y1[c] - y0[c] + 1);
    std::vector<int> order(n);
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return score[a] > score[b]; });
    return order;
}

}

Artwork merge(Indexed const& img, Strategy s, int maxSpan, std::atomic<bool> const* cancel) {
    maxSpan = std::max(1, maxSpan);
    auto order = paintOrder(img, false);
    switch (s) {
        case Strategy::PixelGrid: return cover(img, order, false, 1, 1, cancel);
        case Strategy::RowRuns:   return cover(img, order, false, maxSpan, 1, cancel);
        case Strategy::Greedy:    return cover(img, order, false, maxSpan, maxSpan, cancel);
        case Strategy::Layered: {
            auto a = cover(img, order, true, maxSpan, maxSpan, cancel);
            auto b = cover(img, paintOrder(img, true), true, maxSpan, maxSpan, cancel);
            if (stopped(cancel)) return {};
            return b.rects.size() < a.rects.size() ? b : a;
        }
        case Strategy::Best: {
            auto a = merge(img, Strategy::Greedy, maxSpan, cancel);
            auto b = merge(img, Strategy::Layered, maxSpan, cancel);
            if (stopped(cancel)) return {};
            return b.rects.size() < a.rects.size() ? b : a;
        }
    }
    return {};
}

}
