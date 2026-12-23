#pragma once
#include "Types.hpp"

namespace i2e {
// Area-average downscale so that max(width, height) <= maxDim. Never upscales.
Image downscale(Image const& src, int maxDim);
// Alpha-threshold culling + median cut + k-means refinement. Lossless if the
// image already has <= maxColors distinct colors.
Indexed quantize(Image const& src, int maxColors, int alphaThreshold);
}
