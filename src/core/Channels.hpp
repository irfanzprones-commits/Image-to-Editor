#pragma once
#include "LevelString.hpp"

// Decides which color channels an import uses, spending as few new ones as possible.
namespace i2e {
struct ChannelPlan {
    std::vector<int> ids;            // one per wanted color; 0 if none was free
    std::vector<ChannelDef> create;  // channels that still have to be set up
    int reused = 0;                  // distinct existing level channels shared
    int missing = 0;                 // wanted colors left without a channel
};
// Shares an existing or just-planned channel within `tolerance` (see
// colorDistance), else takes a free one from `first` to 999, then from 1.
ChannelPlan planChannels(std::vector<Rgb> const& wanted, ChannelScan const& scan,
                         int first, float tolerance);

struct ArtChannels {
    bool ok = false;                 // false: channels 1..999 are genuinely full
    bool hsv = false;                // mode actually used
    bool fellBack = false;           // per-color mode did not fit, so HSV was used
    int needed = 0, available = 0;   // set when fellBack: new channels needed / free
    std::vector<int> channels;       // hsv: the red base; else indexed like art.palette
    std::vector<ChannelDef> create;
    int reused = 0;
};
ArtChannels assignChannels(Artwork const& art, ChannelScan const& scan, bool hsv,
                           int first, float tolerance);
}
