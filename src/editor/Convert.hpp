#pragma once
#include <Geode/Geode.hpp>
#include "Settings.hpp"
#include <atomic>
#include <functional>
#include <memory>

namespace i2e {
using ConvertDone = std::function<void(std::string error, std::shared_ptr<Artwork> art)>;
struct Job {
    std::atomic<bool> cancel{false};
    ConvertDone done;            // touched only on the main thread
};
// Call from the main thread. `done` runs on the main thread unless cancelled.
std::shared_ptr<Job> startConversion(ImportSettings settings, int maxSpanCells, float colorTolerance,
                                     ConvertDone done);
}
