// The picture of wave 5: the two halves of the sky, the crack between them, and the dial that it turns on.
#include "core/GameTimer.h"
#include "core/Renderer2D.h"
#include "game/FieldSigns.h"
#include "game/GameState.h"
#include "game/GameVfx.h"
#include "game/Rift.h"
#include "game/RiftInternal.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace
{
using namespace RiftInternal;
using GameVfx::ASPECT;
using GameVfx::Hash;

constexpr float REACH = 1.40f; // of the crack, from the pivot: past every corner of the screen
constexpr float DIAL = 0.470f; // its radius
constexpr int TICKS = 72;
constexpr float TAU = 6.2831853f;

float g_Drawn = 0.0f; // the angle in this frame

// a point given along the crack and away from it
void Point(float along, float away, float& x, float& y)
{
    x = PIVOT_X + along * std::cos(g_Drawn) - away * std::sin(g_Drawn);
    y = (along * std::sin(g_Drawn) + away * std::cos(g_Drawn)) / ASPECT;
}

void Bar(float along0, float away0, float along1, float away1, float width, float r, float g, float b, float a)
{
    float x0, y0, x1, y1;
    Point(along0, away0, x0, y0);
    Point(along1, away1, x1, y1);
    GameVfx::DrawBar(x0, y0, x1, y1, width, r, g, b, a);
}

struct Light
{
    float r, g, b;
};

Light LightOf(float side)
{
    Light light{};
    GameVfx::GetPolarityColor(side > 0.0f, light.r, light.g, light.b);
    return light;
}

// A band of light along the crack, from one distance to another. Its two ends fade out over `tip` (0: they are off the screen).
void Band(float from, float to, float reach, float tip, const Light& light, float alphaFrom, float alphaTo)
{
    const float stops[4] = {-reach, -reach + tip, reach - tip, reach};
    Renderer2D_SetBlendMode(Renderer2DBlendMode::Additive);
    for (int part = tip > 0.0f ? 0 : 1; part < (tip > 0.0f ? 3 : 2); ++part)
    {
        const float left = part == 0 ? 0.0f : 1.0f, right = part == 2 ? 0.0f : 1.0f;
        const float along[4] = {stops[part], stops[part + 1], stops[part + 1], stops[part]}, away[4] = {from, from, to, to};
        const float alpha[4] = {alphaFrom * left, alphaFrom * right, alphaTo * right, alphaTo * left};
        Renderer2DVertex v[4]{};
        for (int i = 0; i < 4; ++i)
        {
            Point(along[i], away[i], v[i].x, v[i].y);
            v[i].r = light.r, v[i].g = light.g, v[i].b = light.b, v[i].a = alpha[i];
        }
        Renderer2D_DrawPolygon(v, 4);
    }
}

// what drifts in the halves has the shape of its colour: red is pointed, blue is round
void DrawMotes(float look)
{
    const float time = GameTimer::WorldTime();
    for (int i = 0; i < 46; ++i)
    {
        const float size = 0.006f + 0.010f * Hash(7102 + i * 3);
        float x = std::fmod(Hash(7100 + i * 3) * 2.3f - time * (0.0006f + 0.10f * size), 2.3f);
        if (x < 0.0f) x += 2.3f;
        x -= 1.15f;
        const float y = Hash(7101 + i * 3) * 1.9f - 0.95f;
        float along, away;
        ToCrack(g_Drawn, x, y, along, away);
        float r, g, b;
        GameVfx::GetPolarityColor(away > 0.0f, r, g, b);
        const float alpha = 0.24f * look * (std::min)(1.0f, std::fabs(away) * 12.0f);
        if (away > 0.0f)
            GameVfx::DrawDiamond(x, y, size * 0.8f, 0.0f, r, g, b, alpha);
        else
            GameVfx::DrawRound(GameVfx::Sprite::Ring, x, y, size * 2.2f, r, g, b, alpha * 1.3f);
    }
}

// The dial: thin marks in a circle. Before the crack turns they light up, from its two ends on, the way it is going to go.
void DrawDial(float look)
{
    const bool omen = g_Stage == Stage::Duel && g_Speed <= 0.0f && g_Rest > 0 && g_Rest <= OMEN;
    const float lit = omen ? 1.0f - static_cast<float>(g_Rest) / OMEN : 0.0f;
    for (int i = 0; i < TICKS; ++i)
    {
        const float a = TAU * static_cast<float>(i) / TICKS;
        const float c = std::cos(a), s = std::sin(a);
        const bool major = i % 6 == 0;
        float ahead = std::fmod(a - g_Drawn, TAU * 0.5f); // how far the crack has to turn to this mark
        if (ahead < 0.0f) ahead += TAU * 0.5f;
        const bool on = omen && ahead < lit * TAU * 0.25f;
        const float inner = DIAL - (major ? 0.022f : 0.010f);
        GameVfx::DrawBar(PIVOT_X + c * inner, s * inner / ASPECT, PIVOT_X + c * DIAL, s * DIAL / ASPECT, on ? 0.0042f : 0.0022f, 0.80f, 0.86f, 1.0f,
                         (on ? 0.80f : (major ? 0.30f : 0.15f)) * look);
    }
}

// Cracks run out of the great one, like in glass.
void DrawSplinters(float open, float look)
{
    for (int i = 0; i < 18; ++i)
    {
        const float at = REACH * (Hash(7300 + i * 5) * 2.0f - 1.0f);
        if (std::fabs(at) > open * REACH) continue;
        const float side = i % 2 == 0 ? 1.0f : -1.0f;
        const float lean = Hash(7301 + i * 5) * 1.6f - 0.8f, length = 0.035f + 0.085f * Hash(7302 + i * 5);
        const float midAlong = at + lean * length * 0.5f, midAway = side * length * 0.55f;
        float r, g, b;
        GameVfx::GetPolarityColor(side > 0.0f, r, g, b);
        r = 0.45f + 0.55f * r, g = 0.45f + 0.55f * g, b = 0.45f + 0.55f * b;
        Bar(at, 0.0f, midAlong, midAway, 0.0026f, r, g, b, 0.50f * look);
        Bar(midAlong, midAway, midAlong - lean * length * 0.3f, side * length, 0.0016f, r, g, b, 0.30f * look);
    }
}

void DrawCrack(float open, float look)
{
    const float reach = REACH * open, tip = open < 1.0f ? (std::min)(0.22f, reach) : 0.0f;
    const float flash = static_cast<float>(g_Flash) / 30.0f;
    const bool turning = g_Stage == Stage::Duel && (g_Rest == 0 || g_Speed > 0.0f);
    const float power = (turning ? 1.0f : 0.72f) * look;
    for (const float side : {1.0f, -1.0f})
    {
        // (soft edges: a hard line at a small angle shows its steps)
        const Light light = LightOf(side);
        Band(0.0f, side * (0.045f + 0.10f * flash), reach, tip, light, (0.34f + 0.40f * flash) * power, 0.0f);
        Band(0.0f, side * 0.0075f, reach, tip, light, 0.95f * power, 0.0f);
        Band(0.0f, side * (0.0026f + 0.006f * flash), reach, tip, Light{1.0f, 1.0f, 1.0f}, 0.95f * power, 0.0f);
    }
    for (const Touch& touch : g_Touches) // where a bullet has just gone through
    {
        if (touch.left <= 0) continue;
        const float t = static_cast<float>(touch.left) / TOUCH_LIFE, half = 0.012f + 0.035f * (1.0f - t);
        Bar(touch.along - half, 0.0f, touch.along + half, 0.0f, 0.0070f * t, 1.0f, 1.0f, 1.0f, 0.80f * t * look);
    }
    // the two hands on the dial, and the pivot: half red, half blue
    for (const float at : {-DIAL, 0.0f, DIAL})
    {
        if (std::fabs(at) > reach) continue;
        const float size = at == 0.0f ? 0.022f : 0.015f;
        for (const float side : {1.0f, -1.0f})
        {
            float r, g, b, x0, y0, x1, y1, x2, y2;
            GameVfx::GetPolarityColor(side > 0.0f, r, g, b);
            Point(at - size, 0.0f, x0, y0);
            Point(at, side * size, x1, y1);
            Point(at + size, 0.0f, x2, y2);
            GameVfx::DrawTri(x0, y0, x1, y1, x2, y2, r, g, b, 0.90f * look, false);
        }
    }
}
}

void Rift::DrawBack()
{
    const float look = Look();
    if (look <= 0.0f) return;
    g_Drawn = GameTimer::Blend(g_PrevAngle, g_Angle);
    const float open = g_Stage == Stage::Closing ? look : (std::min)(1.0f, look * 1.6f); // the crack is there first, then the colours run out of it
    const float flood = g_Stage == Stage::Opening ? (std::clamp)(look * 1.6f - 0.6f, 0.0f, 1.0f) : look;
    const Renderer2DBlendMode previous = Renderer2D_GetBlendMode();
    if (flood > 0.0f)
        for (const float side : {1.0f, -1.0f})
        {
            const float middle = 0.30f * flood, far = 0.30f + 1.30f * flood;
            Band(0.0f, side * middle, REACH, 0.0f, LightOf(side), 0.150f * flood, 0.070f * flood);
            Band(side * middle, side * far, REACH, 0.0f, LightOf(side), 0.070f * flood, 0.040f * flood);
        }
    DrawMotes(flood);
    DrawDial(flood);
    DrawSplinters(open, look);
    DrawCrack(open, (std::min)(1.0f, look * 3.0f));
    Renderer2D_SetBlendMode(previous);
}

void Rift::DrawFront()
{
    int steps = 0;
    Polarity colour = Polarity::Red;
    if (GameState::playerHp > 0 && Crossing(steps, colour) && colour != GameState::player.polarity) FieldSigns::Answer(colour, 1.0f - static_cast<float>(steps) / SEEN);
}
