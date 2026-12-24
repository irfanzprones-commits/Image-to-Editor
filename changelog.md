# Changelog

## v1.2.0
- Added macOS, Android (32 and 64-bit) and iOS builds.
- iOS: the file picker no longer filters out supported files.

## v1.1.0
- Removed the object budget: Place inserts every converted object.
- Every preset merges same-color pixels into rectangles. "Pixel grid" is now "Detailed".
- Near-identical shades are grouped (new "Color grouping tolerance" setting).
- Imports share matching color channels already in the level and search all of 1-999 for free ones.
- Per-color mode falls back to one channel + HSV when the free channels are not enough.
- The status line shows pixels, merged objects and color channels.

## v1.0.0
- First release for Geometry Dash 2.2091 and Geode 6.1.0.
- Image import: PNG, JPG, BMP, WebP and GIF.
- Pixel grid, greedy and layered overlap strategies with fixed Z order per layer.
- HSV and per-color channel modes.
- Batched placement with a single undo step.
- GMD, GMD2, I2EB, SVG and PNG export and import.
