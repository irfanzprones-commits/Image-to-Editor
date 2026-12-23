# Image to Editor

Turn an image into objects inside the Geometry Dash level editor, using as few objects as possible.

By **irfannazril@AI**. Windows 64-bit, Geometry Dash 2.2091, Geode 6.1.0 or newer.

## Features
- Opens PNG, JPG, BMP, WebP (still) and GIF (first frame).
- Color quantization, transparency culling and greedy rectangle merging in every preset.
- Converts on a background thread; places objects over several frames with a progress window.
- One undo step removes a whole import.
- Exports GMD, GMD2, I2EB blueprint, SVG and PNG. Re-imports all of them.
- Remembers your settings per level.

## Use
1. Open a level in the editor.
2. Press **IMG** on the Blocks, Spikes or Triggers tab, or open the Image to Editor tab.
3. **Open file**, adjust the settings, press **Convert**, check the object count, press **Place**.

## Presets
| Preset | Method | Colors |
|---|---|---|
| Detailed | greedy rectangles | 64 |
| Balanced | greedy rectangles | 32 |
| Fewest objects | best of greedy and layered overlap | 16 |

## Color channels
- **1 channel + HSV** (default): every object uses one pure red channel and its own HSV shift.
- **1 channel per color:** colors share channels that already match in the level. If the free channels are not enough, the import uses HSV instead and says so.
- Channels that a trigger recolors, or that blend, fade or copy another color, are never shared.
- A shared channel is shared for real: recoloring it also recolors the imported art.

## Limits
- There is no object cap. Very large imports can lag or exceed what the game handles; lower "Max pixels" or colors if so.
- Undo removes the objects but keeps the color channels the import set up.
- SVG import reads only files written by this mod.
- GMD export uses the selected objects if there are any, otherwise the last conversion.
- Importing a GMD moves its objects and remaps custom color channels. Group IDs are kept as they are.

## Dependencies
Node IDs 1.25.1+, Editor Tab API 3.0.3+, Editor Level ID API 2.1.0+.

## Build
Install Visual Studio 2022 (Desktop development with C++), CMake and the Geode CLI, then:

```
geode sdk install
geode sdk install-binaries
geode build
```

Core tests (any platform):

```
cmake -S tests -B build-tests
cmake --build build-tests --config Release
```

## Third-party code
stb_image and stb_image_write (public domain or MIT), libwebp (BSD 3-Clause).
