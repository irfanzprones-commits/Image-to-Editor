#include "Convert.hpp"
#include "../codec/ImageCodec.hpp"
#include "../core/Quantize.hpp"
#include <Geode/utils/file.hpp>
#include <thread>

using namespace geode::prelude;

namespace i2e {
std::shared_ptr<Job> startConversion(ImportSettings s, int maxSpan, float tolerance, ConvertDone done) {
    auto job = std::make_shared<Job>();
    job->done = std::move(done);
    // Detached on purpose: joining a thread while the game unloads can deadlock.
    // The worker never touches Cocos, the Mod object's settings or any node.
    std::thread([job, s = std::move(s), maxSpan, tolerance]() mutable {
        std::string error;
        std::shared_ptr<Artwork> art;
        try {
            auto bytes = file::readBinary(asp::fs::Path(s.source));
            if (bytes.isErr()) error = "Could not read the image file";
            else {
                auto decoded = decodeImage(bytes.unwrap());
                if (!decoded.error.empty()) error = decoded.error;
                else if (!job->cancel) {
                    auto indexed = quantize(downscale(decoded.image, s.maxSize), s.colors, s.alpha);
                    mergeSimilarColors(indexed, tolerance);
                    art = std::make_shared<Artwork>(
                        merge(indexed, kPresets[s.preset].strategy, maxSpan, &job->cancel));
                    if (art->rects.empty()) error = "Nothing to place: every pixel was culled";
                }
            }
        } catch (std::exception const& e) {
            error = e.what();
        }
        // Move the job so its last reference is released on the main thread.
        geode::queueInMainThread([job = std::move(job), error = std::move(error), art = std::move(art)] {
            if (!job->cancel && job->done) job->done(error, art);
            job->done = nullptr;
        });
    }).detach();
    return job;
}
}
