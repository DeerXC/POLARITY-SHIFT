#include "game/TideGate.h"

#include "core/GameTimer.h"
#include "core/Renderer2D.h"
#include "game/GamePlayer.h"
#include "game/GameState.h"
#include "game/GameVfx.h"

#include <algorithm>
#include <cmath>

namespace
{
using GameVfx::ASPECT;

enum class Phase
{
    None,
    Far,
    Docked,
    Passing
};

constexpr int FRAMES = 3;
constexpr float DEPTH[FRAMES] = {0.0f, 0.9f, 2.4f}; // of a frame behind the first one
constexpr float START = 17.0f;                      // the distance of the first frame when the wave begins ...
constexpr float WAIT = 3.6f;                        // ... that it nears while the first ships fly ...
constexpr float DOCK = 1.0f;                        // ... and at the emitters. A frame at distance 1 has its true size
constexpr float NEAREST = 0.22f;                    // a frame closer than this is behind the camera
constexpr float PASS_PULL = 0.0016f;                // the camera gains this much speed a step
constexpr float VANISH_X = 0.19f;                   // the point the gate comes from
constexpr float HALF_W = 1.14f, HALF_H = 0.98f;     // of a frame at distance 1, in half heights of the screen
constexpr float INNER = 0.86f;                      // the inner edge of a frame
constexpr int LAMPS = 5;                            // of one half of a frame: one on every side

Phase g_Phase = Phase::None;
float g_Distance = START, g_PrevDistance = START;
float g_Speed = 0.0f;
bool g_Broken[2] = {}; // 0 the upper half, 1 the lower one
float g_Drift[2] = {}; // how far a broken half has drifted off, 0..1
Polarity g_Colour[2] = {Polarity::Red, Polarity::Red};
float g_Charge = 0.0f;
bool g_Dark = true;

// the outline of the upper half, from the left to the right: a frame with cut corners
constexpr float OUTLINE[LAMPS + 1][2] = {{-1.0f, 0.02f}, {-1.0f, 0.60f}, {-0.64f, 1.0f}, {0.64f, 1.0f}, {1.0f, 0.60f}, {1.0f, 0.02f}};

struct Point
{
    float x, y;
};

// a point of a half of a frame on the screen
Point Place(int corner, float inset, int half, float scale, float centreX, float centreY)
{
    const float side = half == 0 ? 1.0f : -1.0f;
    float x = OUTLINE[corner][0] * inset * HALF_W;
    float y = OUTLINE[corner][1] * (corner == 0 || corner == LAMPS ? 1.0f : inset) * HALF_H;
    const float turn = 0.20f * g_Drift[half];
    const float rx = x * std::cos(turn) - y * std::sin(turn);
    y = x * std::sin(turn) + y * std::cos(turn) + 0.30f * g_Drift[half];
    return {centreX + rx * scale * ASPECT, centreY + y * side * scale};
}

void DrawHalf(int half, int frame, float scale, float centreX, float centreY, float alpha)
{
    Renderer2DVertex v[4];
    float r, g, b;
    GameVfx::GetPolarityColor(g_Colour[half] == Polarity::Red, r, g, b);
    // the light runs from the far frame to the near one
    const float lit = std::clamp(g_Charge * static_cast<float>(FRAMES) - static_cast<float>(FRAMES - 1 - frame), 0.0f, 1.0f);
    const bool dark = g_Dark || g_Broken[half];
    for (int i = 0; i < LAMPS; ++i)
    {
        const Point o0 = Place(i, 1.0f, half, scale, centreX, centreY), o1 = Place(i + 1, 1.0f, half, scale, centreX, centreY);
        const Point i0 = Place(i, INNER, half, scale, centreX, centreY), i1 = Place(i + 1, INNER, half, scale, centreX, centreY);
        const float shade = i == 2 ? 1.25f : (i % 2 != 0 ? 1.0f : 0.80f); // (every side catches the light of the stars in its own way)
        const float hull[3] = {0.066f * shade, 0.074f * shade, 0.100f * shade};
        const Point corner[4] = {o0, o1, i1, i0};
        for (int k = 0; k < 4; ++k)
            v[k] = {corner[k].x, corner[k].y, hull[0], hull[1], hull[2], 0.92f * alpha};
        Renderer2D_SetBlendMode(Renderer2DBlendMode::Alpha);
        Renderer2D_DrawPolygon(v, 4);
        GameVfx::DrawBar(o0.x, o0.y, o1.x, o1.y, 0.0026f, 0.55f, 0.62f, 0.78f, 0.50f * alpha);
        if (dark)
        {
            GameVfx::DrawBar(i0.x, i0.y, i1.x, i1.y, 0.0018f, 0.55f, 0.62f, 0.78f, 0.24f * alpha);
            continue;
        }
        GameVfx::DrawBar(i0.x, i0.y, i1.x, i1.y, 0.0028f + 0.0026f * lit, r, g, b, (0.28f + 0.42f * lit) * alpha);
        const float lampX = (o0.x + o1.x + i0.x + i1.x) * 0.25f, lampY = (o0.y + o1.y + i0.y + i1.y) * 0.25f;
        GameVfx::DrawDiamond(lampX, lampY, (0.014f + 0.006f * lit) * scale, 0.0f, r, g, b, (0.45f + 0.40f * lit) * alpha);
    }
}
}

void TideGate::Reset()
{
    g_Phase = Phase::None;
    g_Distance = g_PrevDistance = START;
    g_Speed = 0.0f;
    g_Broken[0] = g_Broken[1] = false;
    g_Drift[0] = g_Drift[1] = 0.0f;
    g_Charge = 0.0f;
    g_Dark = true;
}

void TideGate::Approach()
{
    Reset();
    g_Phase = Phase::Far;
}

void TideGate::Dock()
{
    if (g_Phase == Phase::Far) g_Phase = Phase::Docked;
}

void TideGate::Pass()
{
    if (g_Phase == Phase::None || g_Phase == Phase::Passing) return;
    g_Phase = Phase::Passing;
    g_Speed = 0.0f;
    g_Dark = true;
}

void TideGate::BreakHalf(bool top)
{
    g_Broken[top ? 0 : 1] = true;
}

void TideGate::SetNext(Polarity top, Polarity bottom, float charge)
{
    g_Colour[0] = top;
    g_Colour[1] = bottom;
    g_Charge = charge;
    g_Dark = false;
}

void TideGate::SetDark()
{
    g_Dark = true;
}

bool TideGate::Visible()
{
    return g_Phase != Phase::None;
}

void TideGate::Update()
{
    if (g_Phase == Phase::None) return;
    g_PrevDistance = g_Distance;
    switch (g_Phase)
    {
    case Phase::Far:
        g_Distance += (WAIT - g_Distance) * 0.0065f;
        break;
    case Phase::Docked:
        g_Distance += (DOCK - g_Distance) * 0.060f;
        break;
    default:
        g_Speed += PASS_PULL;
        g_Distance -= g_Speed;
        if (g_Distance + DEPTH[FRAMES - 1] < NEAREST) Reset();
        break;
    }
    for (int half = 0; half < 2; ++half)
        if (g_Broken[half]) g_Drift[half] += (1.0f - g_Drift[half]) * 0.010f;
}

void TideGate::Draw()
{
    if (g_Phase == Phase::None) return;
    const Renderer2DBlendMode previous = Renderer2D_GetBlendMode();
    const float distance = GameTimer::Blend(g_PrevDistance, g_Distance);
    for (int frame = FRAMES - 1; frame >= 0; --frame)
    {
        const float away = distance + DEPTH[frame];
        if (away < NEAREST) continue;
        const float scale = 1.0f / away;
        const float alpha = std::clamp((away - NEAREST) * 2.5f, 0.0f, 1.0f)
                            * std::clamp(0.30f + 1.1f * scale, 0.0f, 1.0f); // (it comes out of the haze and does not hit the camera)
        // the ship moves a little against the frames, against the near ones more
        const float shift = -0.045f * (std::min)(scale, 1.5f);
        const float centreX = VANISH_X + shift * GamePlayer::GetRenderX(GameState::player), centreY = shift * GamePlayer::GetRenderY(GameState::player);
        for (int half = 0; half < 2; ++half)
            DrawHalf(half, frame, scale, centreX, centreY, alpha);
    }
    Renderer2D_SetBlendMode(previous);
}
