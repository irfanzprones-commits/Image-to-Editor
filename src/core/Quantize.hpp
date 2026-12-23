#pragma once
#include "Types.hpp"

namespace i2e {
// Area-average downscale so that max(width, height) <= maxDim. Never upscales.
Image downscale(Image const& src, int maxDim);
// Alpha-threshold culling + median cut + k-means refinement. Lossless if the
// image already has <= maxColors distinct colors.
Indexed quantize(Image const& src, int maxColors, int alphaThreshold);
// Perceptual distance (CIE76 delta E). 0 = same color, about 2 = barely visible.
float colorDistance(Rgb a, Rgb b);
// Folds palette colors within `tolerance` of a more common color into it, so
// near-identical shades share pixels, rectangles and channels. No pixel moves
// further than `tolerance` (groups never chain). 0 changes nothing.
void mergeSimilarColors(Indexed& img, float tolerance);
}
