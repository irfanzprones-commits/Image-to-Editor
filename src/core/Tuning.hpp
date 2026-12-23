#pragma once
// Every constant that may need adjusting after an in-game check lives here.
namespace i2e::tune {
// Placement
inline constexpr float kGroundOffsetY = 90.f;  // editor layer y minus level-string y
inline constexpr float kNudgeX = 0.f;          // extra units, + moves right
inline constexpr float kNudgeY = 0.f;          // extra units, + moves up
inline constexpr float kSnapUnits = 30.f;      // artwork origin snaps to this grid

// HSV tint (applied to a pure red base channel)
inline constexpr float kHueOffset = 0.f;       // degrees
inline constexpr float kSatScale = 1.f;
inline constexpr float kValScale = 1.f;

// Draw order: layer n gets Z order kZOrderBase + n * kZOrderStep
inline constexpr int kZLayer = 3;              // ZLayer::B1
inline constexpr int kZOrderBase = 1;
inline constexpr int kZOrderStep = 2;
inline constexpr int kMaxLayers = 256;         // highest Z order is 511

// Object and culling defaults (also mod.json settings)
inline constexpr int kObjectId = 211;          // colorable square
inline constexpr float kObjectSide = 30.f;     // fallback if the game reports none
inline constexpr float kMaxSpanUnits = 240.f;  // longest side of one object
}
