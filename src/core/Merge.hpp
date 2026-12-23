#pragma once
#include "Types.hpp"
#include <atomic>

namespace i2e {
enum class Strategy { PixelGrid, RowRuns, Greedy, Layered, Best };

// maxSpan: largest rectangle side in cells. cancel may be null.
// Returns an empty rect list if cancelled.
Artwork merge(Indexed const& img, Strategy strategy, int maxSpan,
              std::atomic<bool> const* cancel = nullptr);
}
