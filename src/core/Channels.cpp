#include "Channels.hpp"
#include "Quantize.hpp"
#include <algorithm>

namespace i2e {

ChannelPlan planChannels(std::vector<Rgb> const& wanted, ChannelScan const& scan,
                         int first, float tolerance) {
    ChannelPlan plan;
    first = std::clamp(first, 1, kLastChannel);
    auto pool = scan.reusable;
    std::set<int> used = scan.taken, shared;
    int step = 0;                                 // channels examined so far
    auto nextFree = [&] {
        while (step < kLastChannel) {
            int id = (first - 1 + step++) % kLastChannel + 1;
            if (!used.count(id)) return id;
        }
        return 0;
    };
    for (Rgb c : wanted) {
        int best = 0; float bestD = 0.f;
        for (auto const& [id, have] : pool) {
            float d = colorDistance(c, have);
            if (d <= tolerance && (!best || d < bestD)) { best = id; bestD = d; }
        }
        if (best) {
            if (scan.reusable.count(best)) shared.insert(best);
        } else if ((best = nextFree())) {
            used.insert(best);
            pool[best] = c;
            plan.create.push_back({best, c});
        } else {
            ++plan.missing;
        }
        plan.ids.push_back(best);
    }
    plan.reused = int(shared.size());
    return plan;
}

ArtChannels assignChannels(Artwork const& art, ChannelScan const& scan, bool hsv,
                           int first, float tolerance) {
    ArtChannels out;
    if (!hsv) {
        std::vector<char> drawn(art.palette.size(), 0);
        for (auto const& r : art.rects) drawn[r.color] = 1;
        std::vector<Rgb> wanted;                  // only colors that are really drawn
        for (std::size_t i = 0; i < drawn.size(); ++i)
            if (drawn[i]) wanted.push_back(art.palette[i]);
        auto plan = planChannels(wanted, scan, first, tolerance);
        if (!plan.missing) {
            out.ok = true;
            out.channels.assign(art.palette.size(), 0);
            for (std::size_t i = 0, k = 0; i < drawn.size(); ++i)
                if (drawn[i]) out.channels[i] = plan.ids[k++];
            out.create = std::move(plan.create);
            out.reused = plan.reused;
            return out;
        }
        out.fellBack = true;
        out.needed = int(plan.create.size()) + plan.missing;
        out.available = int(plan.create.size());
    }
    // One pure red channel carries every color through per-object HSV (exact match only).
    auto plan = planChannels({Rgb{255, 0, 0}}, scan, first, 0.f);
    out.ok = !plan.missing;
    out.hsv = true;
    out.channels = std::move(plan.ids);
    out.create = std::move(plan.create);
    out.reused = plan.reused;
    return out;
}

}
