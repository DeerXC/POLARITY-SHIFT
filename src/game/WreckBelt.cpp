#include "game/WreckBelt.h"

#include "core/GameColor.h"
#include "core/GameTimer.h"
#include "core/Renderer2D.h"
#include "game/GamePlayer.h"
#include "game/GameState.h"
#include "game/GameVfx.h"
#include "game/Wrecks.h"

#include <algorithm>
#include <cmath>

namespace
{
using GameVfx::ASPECT;
using GameVfx::Hash;

constexpr int FAR_COUNT = 9, NEAR_COUNT = 6;
constexpr float FADE_IN = 0.006f, FADE_OUT = 0.014f; // of the whole belt, a step
constexpr float RUSH = 0.35f;                        // how much faster it gets every step while the ship leaves
constexpr int FLASH_MAX = 24, FLASH_STEPS = 22;

bool g_Shown = false, g_Passing = false;
float g_In = 0.0f;
float g_Travel = 0.0f, g_PrevTravel = 0.0f; // how far the belt has drifted, in steps at normal speed
float g_Rush = 1.0f;

struct FlashLight
{
    int left = 0;
    float x = 0.0f, y = 0.0f;
};
FlashLight g_Flashes[FLASH_MAX];

struct Point
{
    float x, y;
};

// what is left of a hull: a wing, an engine block, a bow, a deck. The left side is whole, the right side is torn
struct Outline
{
    int count;
    Point p[9];
};
constexpr int OUTLINE_COUNT = 4;
constexpr Outline OUTLINES[OUTLINE_COUNT] = {
    {8, {{-1.08f, -0.12f}, {-0.58f, 0.56f}, {0.36f, 0.74f}, {0.96f, 0.40f}, {0.58f, 0.10f}, {0.92f, -0.24f}, {0.28f, -0.64f}, {-0.52f, -0.60f}}},
    {9, {{-0.94f, -0.48f}, {-0.94f, 0.36f}, {-0.62f, 0.66f}, {0.44f, 0.66f}, {0.78f, 0.26f}, {0.46f, 0.02f}, {0.90f, -0.32f}, {0.52f, -0.70f}, {-0.64f, -0.72f}}},
    {8, {{-1.14f, 0.04f}, {-0.22f, 0.66f}, {0.74f, 0.70f}, {0.46f, 0.26f}, {0.88f, 0.02f}, {0.54f, -0.30f}, {0.76f, -0.66f}, {-0.18f, -0.60f}}},
    {8, {{-0.98f, -0.30f}, {-0.86f, 0.52f}, {-0.10f, 0.62f}, {0.10f, 0.82f}, {0.62f, 0.60f}, {0.50f, -0.08f}, {0.94f, -0.44f}, {-0.30f, -0.76f}}}};

float Wrap(float value, float low, float range)
{
    value = std::fmod(value - low, range);
    return low + (value < 0.0f ? value + range : value);
}

// The dead cruiser: a long hull that is broken in the middle; its bow has turned away. Flat dark shapes with one lit edge.
void DrawCruiser(float x, float y, float alpha)
{
    const auto part = [x, y, alpha](const Point* p, int count, float turn, float ox, float oy)
    {
        Renderer2DVertex v[8];
        const float c = std::cos(turn), s = std::sin(turn);
        for (int i = 0; i < count; ++i)
        {
            const float px = p[i].x * c - p[i].y * s + ox, py = p[i].x * s + p[i].y * c + oy;
            const float light = 0.75f + 0.55f * std::clamp(p[i].y * 6.0f, -0.5f, 1.0f);
            v[i] = {x + px, y + py / ASPECT, 0.052f * light, 0.060f * light, 0.084f * light, alpha};
        }
        Renderer2D_SetBlendMode(Renderer2DBlendMode::Alpha);
        Renderer2D_DrawPolygon(v, count);
        for (int i = 0; i < count; ++i)
        {
            const Renderer2DVertex &a = v[i], &b = v[(i + 1) % count];
            if (a.y + b.y > 2.0f * y + 2.0f * oy / ASPECT) GameVfx::DrawBar(a.x, a.y, b.x, b.y, 0.0020f, 0.55f, 0.62f, 0.78f, 0.30f * alpha);
        }
        // rows of windows, all dark but a few
        for (int i = 0; i < 9; ++i)
        {
            const float wx = 0.03f + 0.045f * static_cast<float>(i), wy = 0.012f;
            const float qx = wx * c - wy * s + ox, qy = wx * s + wy * c + oy;
            GameVfx::DrawBar(x + qx, y + qy / ASPECT, x + qx + 0.018f, y + qy / ASPECT, 0.0022f, 0.70f, 0.78f, 0.92f, (i % 4 == 1 ? 0.30f : 0.10f) * alpha);
        }
    };
    constexpr Point STERN[7] = {{0.00f, -0.060f}, {0.40f, -0.085f}, {0.52f, -0.050f}, {0.54f, 0.030f}, {0.44f, 0.095f}, {0.12f, 0.070f}, {0.03f, 0.030f}};
    constexpr Point TOWER[4] = {{0.20f, 0.060f}, {0.36f, 0.075f}, {0.32f, 0.150f}, {0.25f, 0.140f}};
    constexpr Point BOW[6] = {{0.00f, 0.000f}, {0.14f, -0.055f}, {0.50f, -0.060f}, {0.44f, -0.010f}, {0.53f, 0.045f}, {0.20f, 0.055f}};
    part(TOWER, 4, -0.05f, 0.06f, 0.0f);
    part(STERN, 7, -0.05f, 0.06f, 0.0f);
    part(BOW, 6, 0.20f, -0.60f, -0.06f);
}
}

void WreckBelt::DrawHulk(const Hulk& hulk)
{
    const Outline& shape = OUTLINES[hulk.seed % OUTLINE_COUNT];
    const float mirror = hulk.seed / OUTLINE_COUNT % 2 == 0 ? 1.0f : -1.0f;
    const float c = std::cos(hulk.angle), s = std::sin(hulk.angle);
    const auto place = [&](float px, float py) -> Point { return {hulk.x + (px * c - py * mirror * s) * hulk.radius, hulk.y + (px * s + py * mirror * c) * hulk.radius / ASPECT}; };
    // the light comes from the upper left; every point of a plate is as bright as the side that it is on
    const auto light = [&](const Point& p)
    {
        const float facing = (-0.55f * (p.x - hulk.x) + 0.83f * (p.y - hulk.y) * ASPECT) / hulk.radius;
        return (0.70f + 0.62f * std::clamp(facing, -0.85f, 1.0f)) * hulk.tone;
    };
    const auto plate = [&](float scale, float offX, float offY, float gain)
    {
        const float f = 0.70f * hulk.flash;
        const Point mid = place(offX, offY);
        const float m = light(mid) * gain;
        Renderer2D_SetBlendMode(Renderer2DBlendMode::Alpha);
        for (int i = 0; i < shape.count; ++i)
        {
            const Point p = place(offX + shape.p[i].x * scale, offY + shape.p[i].y * scale);
            const Point q = place(offX + shape.p[(i + 1) % shape.count].x * scale, offY + shape.p[(i + 1) % shape.count].y * scale);
            const float lp = light(p) * gain, lq = light(q) * gain;
            const Renderer2DVertex v[3] = {{mid.x, mid.y, 0.150f * m + f, 0.168f * m + f, 0.212f * m + f, hulk.alpha},
                                           {p.x, p.y, 0.150f * lp + f, 0.168f * lp + f, 0.212f * lp + f, hulk.alpha},
                                           {q.x, q.y, 0.150f * lq + f, 0.168f * lq + f, 0.212f * lq + f, hulk.alpha}};
            Renderer2D_DrawPolygon(v, 3);
        }
    };
    const Renderer2DBlendMode previous = Renderer2D_GetBlendMode();
    // ribs that stick out of the torn side, under the plate
    for (int i = 0; i < 3; ++i)
    {
        const float y = -0.40f + 0.38f * static_cast<float>(i);
        const Point r0 = place(0.30f, y), r1 = place(0.92f + 0.30f * Hash(hulk.seed * 5 + i), y - 0.05f);
        GameVfx::DrawBar(r0.x, r0.y, r1.x, r1.y, hulk.radius * 0.075f, 0.150f * hulk.tone, 0.165f * hulk.tone, 0.205f * hulk.tone, hulk.alpha, false);
        GameVfx::DrawBar(r0.x, r0.y, r1.x, r1.y, hulk.radius * 0.018f, 0.72f, 0.80f, 0.94f, 0.35f * hulk.rim * hulk.alpha);
    }
    plate(1.0f, 0.0f, 0.0f, 0.85f);
    plate(0.56f, -0.16f, 0.06f, 1.25f); // the armour on top of it
    for (int i = 0; i < shape.count; ++i)
    {
        const Point &p = shape.p[i], &q = shape.p[(i + 1) % shape.count];
        const Point a = place(p.x, p.y), b = place(q.x, q.y);
        const float facing = std::clamp((light({(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f}) / hulk.tone - 0.70f) / 0.62f, 0.0f, 1.0f);
        GameVfx::DrawBar(a.x, a.y, b.x, b.y, 0.0030f, 0.72f, 0.80f, 0.94f, hulk.rim * (0.22f + 0.78f * facing) * hulk.alpha);
        const Point a2 = place(-0.16f + p.x * 0.56f, 0.06f + p.y * 0.56f), b2 = place(-0.16f + q.x * 0.56f, 0.06f + q.y * 0.56f);
        GameVfx::DrawBar(a2.x, a2.y, b2.x, b2.y, 0.0018f, 0.62f, 0.70f, 0.84f, hulk.rim * (0.10f + 0.30f * facing) * hulk.alpha);
    }
    // it was a ship: a row of dark windows
    for (int i = 0; i < 3; ++i)
    {
        const Point w0 = place(-0.50f + 0.24f * static_cast<float>(i), 0.02f), w1 = place(-0.36f + 0.24f * static_cast<float>(i), 0.02f);
        GameVfx::DrawBar(w0.x, w0.y, w1.x, w1.y, hulk.radius * 0.070f, 0.010f, 0.012f, 0.018f, 0.90f * hulk.alpha, false);
    }
    if (hulk.hurt > 0.0f)
    {
        // cracks: they grow out of the middle with the damage
        const Point heart = place(0.0f, 0.0f);
        for (int i = 0; i < 4; ++i)
        {
            const float a = 1.5708f * static_cast<float>(i) + 2.0f * Hash(hulk.seed * 7 + i);
            const float reach = 0.90f * std::clamp(hulk.hurt * 1.6f - 0.15f * static_cast<float>(i), 0.0f, 1.0f);
            if (reach <= 0.0f) continue;
            const Point mid = place(std::cos(a) * reach * 0.5f, std::sin(a) * reach * 0.5f);
            const Point end = place(std::cos(a + 0.45f) * reach, std::sin(a + 0.45f) * reach);
            GameVfx::DrawBar(heart.x, heart.y, mid.x, mid.y, 0.0040f, 1.0f, 0.92f, 0.82f, 0.75f * hulk.hurt * hulk.alpha);
            GameVfx::DrawBar(mid.x, mid.y, end.x, end.y, 0.0026f, 1.0f, 0.92f, 0.82f, 0.60f * hulk.hurt * hulk.alpha);
        }
    }
    Renderer2D_SetBlendMode(previous);
}

void WreckBelt::Reset()
{
    g_Shown = g_Passing = false;
    g_In = 0.0f;
    g_Travel = g_PrevTravel = 0.0f;
    g_Rush = 1.0f;
    for (FlashLight& flash : g_Flashes)
        flash.left = 0;
}

void WreckBelt::Approach()
{
    Reset();
    g_Shown = true;
}

void WreckBelt::Pass()
{
    g_Passing = true;
}

void WreckBelt::Update()
{
    if (!g_Shown) return;
    for (FlashLight& flash : g_Flashes)
        if (flash.left > 0) --flash.left;
    if (g_Passing)
    {
        g_Rush += RUSH;
        g_In = (std::max)(0.0f, g_In - FADE_OUT * (g_Rush > 8.0f ? 1.0f : 0.25f));
    }
    else
        g_In = (std::min)(1.0f, g_In + FADE_IN);
    g_PrevTravel = g_Travel;
    g_Travel += g_Rush;
}

void WreckBelt::Flash(float x, float y)
{
    for (FlashLight& flash : g_Flashes)
    {
        if (flash.left > 0) continue;
        flash = {FLASH_STEPS, x, y};
        return;
    }
}

void WreckBelt::Draw()
{
    if (!g_Shown || g_In <= 0.0f) return;
    const Renderer2DBlendMode previous = Renderer2D_GetBlendMode();
    const float travel = GameTimer::Blend(g_PrevTravel, g_Travel);
    const float shipX = GamePlayer::GetRenderX(GameState::player), shipY = GamePlayer::GetRenderY(GameState::player);
    DrawCruiser(0.95f - travel * 0.00042f - 0.012f * shipX, 0.40f - 0.012f * shipY, 0.95f * g_In);
    for (int i = 0; i < FAR_COUNT; ++i)
    {
        const float h1 = Hash(4100 + i * 5), h2 = Hash(4101 + i * 5), h3 = Hash(4102 + i * 5);
        const float x = Wrap(1.4f + h1 * 2.8f - travel * (0.0010f + 0.0010f * h3), -1.4f, 2.8f) - 0.03f * (0.5f + h3) * shipX;
        const float y = (h2 * 1.8f - 0.9f) - 0.03f * (0.5f + h3) * shipY;
        DrawHulk({x, y, 0.030f + 0.055f * h3, h2 * 6.0f + travel * 0.0012f * (i % 2 == 0 ? 1.0f : -1.0f), 300 + i, 0.30f + 0.12f * h3, 0.80f * g_In, 0.16f, 0.0f, 0.0f});
    }
    // close to the camera, along the edges only: they never cover the middle
    for (int i = 0; i < NEAR_COUNT; ++i)
    {
        const float h1 = Hash(4300 + i * 5), h3 = Hash(4302 + i * 5);
        const float side = i % 2 == 0 ? 1.0f : -1.0f;
        const float x = Wrap(1.6f + (static_cast<float>(i) + h1) * 0.60f - travel * (0.0052f + 0.0016f * h3), -1.8f, 3.6f) - 0.07f * shipX;
        const float y = side * (1.13f + 0.08f * h3) - 0.07f * shipY;
        DrawHulk({x, y, 0.17f + 0.07f * h3, h1 * 6.0f + travel * 0.0008f * side, 400 + i, 0.16f, 0.96f * g_In, 0.22f, 0.0f, 0.0f});
    }
    Renderer2D_SetBlendMode(previous);
}

void WreckBelt::DrawFlashes()
{
    using GameColor::GOLD;
    for (const FlashLight& flash : g_Flashes)
    {
        if (flash.left <= 0) continue;
        const float life = static_cast<float>(flash.left) / static_cast<float>(FLASH_STEPS), t = 1.0f - life;
        const float open = 1.0f - life * life * life;
        // the ring opens to where the blast reaches: what is inside of it is gone
        constexpr int SEG = 20;
        const float radius = Wrecks::BLAST_RADIUS * (0.25f + 0.75f * open);
        for (int i = 0; i < SEG; ++i)
        {
            const float a0 = 6.2831853f * static_cast<float>(i) / SEG, a1 = a0 + 6.2831853f / SEG * 0.86f;
            GameVfx::DrawBar(flash.x + std::cos(a0) * radius, flash.y + std::sin(a0) * radius / ASPECT, flash.x + std::cos(a1) * radius, flash.y + std::sin(a1) * radius / ASPECT,
                             0.002f + 0.010f * life * life, GOLD.r, GOLD.g, GOLD.b, 0.90f * life);
        }
        GameVfx::DrawRound(GameVfx::Sprite::Glow, flash.x, flash.y, 0.42f, 1.0f, 0.74f, 0.42f, 0.42f * life * life);
        if (t < 0.25f) GameVfx::DrawRound(GameVfx::Sprite::Glow, flash.x, flash.y, 0.22f, 1.0f, 1.0f, 1.0f, 0.9f * (1.0f - t * 4.0f));
    }
}
