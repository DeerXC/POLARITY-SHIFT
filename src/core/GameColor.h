#pragma once

// GameColor: the colours that MEAN something. Every sign of the fight, the HUD and the menus takes them from here, so one meaning has one colour everywhere:
//   RED, BLUE   polarity, and nothing else in a fight
//   WHITE       from an enemy: it cannot be absorbed. On an object: it was just hit
//   GOLD        a chance or a reward of the player: shoot this, the bar is full, it worked
//   SHIELD      a shield that holds a shot off (always a hexagon)
//   GREEN       HP that comes back
// Danger has no colour: a low HP takes the light away from the edges (postfx.hlsli). Fire and debris are free, they say nothing. The flat inks of the logo are in Wordmark.
namespace GameColor
{
struct Tone
{
    float r, g, b;
};
inline constexpr Tone RED{1.00f, 0.30f, 0.20f};
inline constexpr Tone BLUE{0.20f, 0.70f, 1.00f};
inline constexpr Tone WHITE{1.00f, 1.00f, 1.00f};
inline constexpr Tone GOLD{1.00f, 0.80f, 0.30f};
inline constexpr Tone SHIELD{0.70f, 0.86f, 1.00f};
inline constexpr Tone GREEN{0.45f, 1.00f, 0.64f};
}
