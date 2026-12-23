// The picture of the cruiser of wave 4: the hull along the lower edge, the towers behind it, the turrets, the bridge with its reactor.
#include "core/GameColor.h"
#include "core/GameTimer.h"
#include "core/Renderer2D.h"
#include "game/Cruiser.h"
#include "game/CruiserInternal.h"
#include "game/GamePlayer.h"
#include "game/GameState.h"
#include "game/GameVfx.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace
{
using namespace CruiserInternal;
using GameVfx::ASPECT;
using GameVfx::Hash;

constexpr float BLOCK = 0.26f; // the hull is built of blocks this wide

// While it goes down the hull breaks in two: the middle sags.
constexpr float BREAK_X = -0.05f;
float Sag(float x)
{
    const float sink = GameTimer::Blend(g_PrevSink, g_Sink);
    return -(std::min)(0.55f, sink * 1.1f) * (std::max)(0.0f, 1.0f - std::fabs(x - BREAK_X) * 1.3f);
}

struct Shade
{
    float r, g, b;
};
Shade Hull(float light)
{
    return {0.092f * light, 0.104f * light, 0.136f * light};
}

// a wall with a level top, brighter above than below
void Wall(float x0, float x1, float top0, float top1, float bottom, float lightTop, float lightBottom, float alpha)
{
    const Shade a = Hull(lightTop), b = Hull(lightBottom);
    const Renderer2DVertex v[4] = {{x0, top0 + Sag(x0), a.r, a.g, a.b, alpha},
                                   {x1, top1 + Sag(x1), a.r, a.g, a.b, alpha},
                                   {x1, bottom + Sag(x1), b.r, b.g, b.b, alpha},
                                   {x0, bottom + Sag(x0), b.r, b.g, b.b, alpha}};
    Renderer2D_SetBlendMode(Renderer2DBlendMode::Alpha);
    Renderer2D_DrawPolygon(v, 4);
}

void Edge(float x0, float y0, float x1, float y1, float width, float light)
{
    GameVfx::DrawBar(x0, y0 + Sag(x0), x1, y1 + Sag(x1), width, 0.66f, 0.74f, 0.90f, light);
}

// the towers of the far side of the deck: half as fast as the deck
void DrawTowers(float scroll, float deck)
{
    const float far = scroll * 0.5f + 0.03f * GamePlayer::GetRenderX(GameState::player);
    const int first = static_cast<int>(std::floor((far - 1.3f) / BLOCK));
    for (int i = first; i <= first + 12; ++i)
    {
        const float h = Hash(5200 + i * 7), k = Hash(5201 + i * 7);
        if (h < 0.35f) continue;
        const float x = static_cast<float>(i) * BLOCK - far;
        const float w = 0.10f + 0.08f * k, top = deck + 0.08f + 0.17f * h;
        Wall(x, x + w, top, top - 0.03f * k, deck - 0.05f, 0.50f, 0.34f, 1.0f);
        Edge(x, top, x + w, top - 0.03f * k, 0.0018f, 0.20f);
        GameVfx::DrawBar(x + w * 0.3f, top + Sag(x), x + w * 0.3f, top + 0.05f + 0.05f * k + Sag(x), 0.0020f, 0.66f, 0.74f, 0.90f, 0.16f);
        for (int n = 0; n < 3; ++n)
            if (Hash(5300 + i * 11 + n) > 0.55f)
                Edge(x + 0.015f + 0.028f * static_cast<float>(n), top - 0.05f, x + 0.030f + 0.028f * static_cast<float>(n), top - 0.05f, 0.0030f, 0.22f);
    }
}

void DrawDeck(float scroll, float deck)
{
    const int first = static_cast<int>(std::floor((scroll - 1.3f) / BLOCK));
    for (int i = first; i <= first + 11; ++i)
    {
        const float x0 = static_cast<float>(i) * BLOCK - scroll, x1 = x0 + BLOCK;
        const float h = Hash(5000 + i * 5), k = Hash(5001 + i * 5);
        const float step = -0.028f * h; // (never above the deck: the turrets stand on it)
        // the side of the hull: an upper belt in the light, armour below it
        Wall(x0, x1, deck + step, deck + step, deck - 0.075f, 1.75f, 1.05f, 1.0f);
        Wall(x0, x1, deck - 0.075f, deck - 0.075f, -1.90f, 0.66f, 0.10f, 1.0f);
        Edge(x0, deck + step, x1, deck + step, 0.0042f, 0.80f);
        Edge(x0, deck - 0.075f, x1, deck - 0.075f, 0.0022f, 0.30f);
        GameVfx::DrawBar(x0, deck + step + Sag(x0), x0, deck - 0.075f + Sag(x0), 0.0022f, 0.010f, 0.012f, 0.018f, 0.80f, false);
        GameVfx::DrawBar(x0 + 0.05f * k, deck - 0.075f + Sag(x0), x0 + 0.05f * k + 0.03f, -1.0f + Sag(x0), 0.0018f, 0.66f, 0.74f, 0.90f, 0.10f);
        // windows (below the life bar of the ship) and hatches
        for (int n = 0; n < 5; ++n)
        {
            const float wx = x0 + 0.030f + 0.042f * static_cast<float>(n);
            const bool on = Hash(5400 + i * 13 + n) > 0.62f;
            Edge(wx, deck - 0.228f, wx + 0.020f, deck - 0.228f, 0.0040f, on ? 0.50f : 0.12f);
        }
        if (k > 0.5f)
        {
            Wall(x0 + 0.07f, x0 + 0.17f, deck + step + 0.020f, deck + step + 0.020f, deck + step, 2.10f, 1.60f, 1.0f);
            Edge(x0 + 0.07f, deck + step + 0.020f, x0 + 0.17f, deck + step + 0.020f, 0.0022f, 0.45f);
        }
    }
}

// the bridge: a tower in steps, with a platform for every turret and a recess for the reactor
void DrawBridge(float x, float deck)
{
    if (x > 1.3f) return;
    const float base = deck - DECK_Y; // (it goes down with the hull)
    struct Step
    {
        float x0, bottom, top;
    };
    constexpr Step STEPS[] = {{0.05f, DECK_Y, -0.385f}, {0.16f, -0.385f, 0.02f}, {0.05f, -0.015f, 0.28f}, {0.085f, 0.28f, 0.60f}, {0.20f, 0.60f, 0.74f}};
    for (const Step& s : STEPS)
    {
        Wall(x + s.x0, 1.6f, s.top + base, s.top + base, s.bottom + base, 1.25f, 0.70f, 1.0f);
        Edge(x + s.x0, s.top + base, 1.1f, s.top + base, 0.0030f, 0.45f);
        GameVfx::DrawBar(x + s.x0, s.bottom + base + Sag(x), x + s.x0, s.top + base + Sag(x), 0.0040f, 0.66f, 0.74f, 0.90f, 0.70f);
        for (int row = 0; row < 3; ++row)
            for (int n = 0; n < 6; ++n)
            {
                const float wy = s.bottom + 0.06f + 0.075f * static_cast<float>(row), wx = x + s.x0 + 0.11f + 0.035f * static_cast<float>(n);
                if (wy < s.top - 0.03f && Hash(5600 + row * 17 + n * 5 + static_cast<int>(s.x0 * 1000.0f)) > 0.45f) Edge(wx, wy + base, wx + 0.018f, wy + base, 0.0042f, 0.30f);
            }
    }
    // the platforms
    for (const float y : {-0.375f, -0.015f, 0.315f})
    {
        const float x0 = x - 0.055f;
        Wall(x0, x + 0.18f, y + base, y + base, y - 0.030f + base, 2.0f, 1.2f, 1.0f);
        Edge(x0, y + base, x + 0.18f, y + base, 0.0034f, 0.80f);
    }
    GameVfx::DrawBar(x + 0.27f, 0.74f + base, x + 0.27f, 0.90f + base, 0.0030f, 0.66f, 0.74f, 0.90f, 0.45f);
}

// what the blasts have left on the hull that goes down: fire, and the glow of the place where it breaks
void DrawFires(float deck)
{
    if (g_BridgeX > 2.0f || g_CoreHp > 0) return;
    const float time = GameTimer::WorldTime();
    for (int n = 0; n <= SINK_BLASTS; ++n)
    {
        if (g_Stage == Stage::Sinking && g_Time < n * BLAST_GAP) break;
        const float x = BlastX(n), y = deck + Sag(x), size = 0.75f + 0.5f * Hash(5700 + n);
        for (int i = 0; i < 4; ++i)
        {
            const float t = std::fmod(time * 0.018f + 0.25f * static_cast<float>(i) + Hash(5710 + n), 1.0f);
            GameVfx::DrawRound(GameVfx::Sprite::Glow, x + 0.018f * std::sin(6.0f * t + static_cast<float>(n + i)), y + 0.20f * t * size, (0.055f * (1.0f - t) + 0.012f) * size,
                               1.0f, 0.62f - 0.25f * t, 0.26f, 0.75f * (1.0f - t));
        }
    }
    const float open = (std::min)(1.0f, GameTimer::Blend(g_PrevSink, g_Sink) * 5.0f);
    if (open <= 0.0f) return;
    const float y = deck + Sag(BREAK_X);
    GameVfx::DrawRound(GameVfx::Sprite::Glow, BREAK_X, y, 0.26f * open, 1.0f, 0.58f, 0.24f, 0.65f * open);
    GameVfx::DrawTri(BREAK_X - 0.040f * open, y, BREAK_X + 0.034f * open, y, BREAK_X + 0.010f, y - 0.42f, 1.0f, 0.80f, 0.52f, 0.95f);
}

void DrawTurret(const Turret& turret, float base)
{
    const float x = GameTimer::Blend(turret.prevX, turret.x), y = turret.y + base + Sag(x);
    const float foot = y - TURRET_H;
    float r, g, b;
    GameVfx::GetPolarityColor(turret.polarity == Polarity::Red, r, g, b);
    const float f = 0.75f * static_cast<float>(turret.flash) / 4.0f;
    const auto tri = [f](float x0, float y0, float x1, float y1, float x2, float y2, float light)
    {
        const Shade s = Hull(light);
        GameVfx::DrawTri(x0, y0, x1, y1, x2, y2, s.r + f, s.g + f, s.b + f, 1.0f, false);
    };
    const float w = 0.052f;
    if (turret.dead)
    {
        // a stump: torn metal and a little fire
        tri(x - w, foot, x + w, foot, x - w * 0.45f, foot + 0.055f, 1.1f);
        tri(x - w * 0.10f, foot, x + w, foot, x + w * 0.60f, foot + 0.040f, 0.8f);
        const float time = GameTimer::WorldTime();
        for (int i = 0; i < 3; ++i)
        {
            const float t = std::fmod(time * 0.014f + 0.33f * static_cast<float>(i), 1.0f);
            GameVfx::DrawRound(GameVfx::Sprite::Glow, x + 0.012f * static_cast<float>(i - 1) + 0.02f * t, foot + 0.05f + 0.13f * t, 0.030f * (1.0f - t) + 0.008f, 1.0f, 0.55f,
                               0.25f, 0.45f * (1.0f - t));
        }
        return;
    }
    const float kick = static_cast<float>(turret.kick) / 8.0f;
    const float c = std::cos(turret.angle), s = std::sin(turret.angle);
    // two barrels, with the light of the colour between them
    for (const float side : {-1.0f, 1.0f})
    {
        const float ox = -s * 0.0095f * side, oy = c * 0.0095f * side / ASPECT, reach = 0.074f - 0.018f * kick;
        const Shade barrel = Hull(2.6f);
        GameVfx::DrawBar(x + ox, y + oy, x + ox + c * reach, y + oy + s * reach / ASPECT, 0.0105f, barrel.r + f, barrel.g + f, barrel.b + f, 1.0f, false);
        GameVfx::DrawBar(x + ox * 1.5f, y + oy * 1.5f, x + ox * 1.5f + c * reach, y + oy * 1.5f + s * reach / ASPECT, 0.0020f, 0.75f, 0.82f, 0.95f, 0.60f);
    }
    GameVfx::DrawBar(x, y, x + c * 0.060f, y + s * 0.060f / ASPECT, 0.0045f, r, g, b, 0.85f);
    // foot and dome
    tri(x - w, foot, x + w, foot, x - w * 0.70f, foot + 0.045f, 1.3f);
    tri(x + w, foot, x + w * 0.70f, foot + 0.045f, x - w * 0.70f, foot + 0.045f, 1.1f);
    const float dome[5][2] = {{-0.043f, -0.020f}, {-0.030f, 0.046f}, {0.012f, 0.062f}, {0.042f, 0.020f}, {0.040f, -0.034f}};
    for (int i = 0; i < 4; ++i)
        tri(x - 0.036f, y - 0.040f, x + dome[i][0], y + dome[i][1], x + dome[i + 1][0], y + dome[i + 1][1], 2.5f - 0.45f * static_cast<float>(i));
    for (int i = 0; i < 4; ++i)
        GameVfx::DrawBar(x + dome[i][0], y + dome[i][1], x + dome[i + 1][0], y + dome[i + 1][1], 0.0036f, r, g, b, 0.95f - 0.15f * static_cast<float>(i));
    const float life = static_cast<float>(turret.hp) / static_cast<float>(turret.maxHp);
    GameVfx::DrawDiamond(x, y, 0.010f + 0.007f * life, 0.0f, r, g, b, 1.0f);
    GameVfx::DrawDiamond(x, y, 0.005f + 0.004f * life, 0.0f, 1.0f, 1.0f, 1.0f, 0.85f);
    // it is about to fire
    const bool charging = turret.toFire <= CHARGE && turret.toFire > 0 && turret.shots == 0;
    if (!charging) return;
    const float t = 1.0f - static_cast<float>(turret.toFire) / static_cast<float>(CHARGE);
    const float mx = x + c * 0.082f, my = y + s * 0.082f / ASPECT;
    GameVfx::DrawRound(GameVfx::Sprite::Glow, mx, my, 0.03f + 0.10f * t, r, g, b, 0.75f * t);
    GameVfx::DrawDiamond(mx, my, 0.004f + 0.012f * t, 0.0f, 1.0f, 1.0f, 1.0f, 0.3f + 0.7f * t);
}

void DrawReactor(float bridgeX, float base)
{
    using GameColor::GOLD;
    using GameColor::SHIELD;
    const float x = bridgeX + CORE_DX, y = CORE_Y + base + Sag(bridgeX);
    if (x > 1.2f) return;
    const float time = GameTimer::WorldTime();
    const float beat = 0.5f + 0.5f * std::sin(time * (g_Shield ? 0.06f : 0.22f));
    const bool gone = g_Stage == Stage::Sinking || g_CoreHp <= 0;
    // a dark housing, with a light that shows how much is left of it
    GameVfx::DrawDiamond(x, y, CORE_RADIUS * 1.15f, 0.7854f, 0.020f, 0.024f, 0.034f, 1.0f, false);
    if (gone)
    {
        GameVfx::DrawRound(GameVfx::Sprite::Glow, x, y, 0.22f, 1.0f, 0.62f, 0.30f, 0.70f);
        return;
    }
    const float flash = static_cast<float>(g_CoreFlash) / 4.0f;
    const float life = static_cast<float>(g_CoreHp) / static_cast<float>((std::max)(1, g_CoreMax));
    const float power = g_Shield ? 0.45f : 1.0f;
    GameVfx::DrawRound(GameVfx::Sprite::Glow, x, y, 0.13f + 0.04f * beat, 1.0f, 0.86f, 0.66f, power * (0.35f + 0.25f * beat) + 0.4f * flash);
    GameVfx::DrawDiamond(x, y, CORE_RADIUS * (0.40f + 0.45f * life), time * 0.012f, 1.0f, 0.90f, 0.74f, power * 0.75f);
    GameVfx::DrawDiamond(x, y, CORE_RADIUS * (0.24f + 0.26f * life), -time * 0.020f, 1.0f, 1.0f, 1.0f, power * 0.95f);
    if (g_Shield)
    {
        const float a = 0.50f + 0.50f * static_cast<float>(g_ShieldFlash) / 8.0f, radius = CORE_RADIUS * 1.55f;
        for (int i = 0; i < 6; ++i)
        {
            const float a0 = 1.0472f * static_cast<float>(i), a1 = a0 + 1.0472f;
            GameVfx::DrawBar(x + std::cos(a0) * radius, y + std::sin(a0) * radius / ASPECT, x + std::cos(a1) * radius, y + std::sin(a1) * radius / ASPECT, 0.0040f, SHIELD.r,
                             SHIELD.g, SHIELD.b, a);
        }
        // threads to the turrets that hold it
        for (const Turret& turret : g_Turrets)
            if (turret.active && turret.bridge && !turret.dead)
                GameVfx::DrawBar(x - radius * 0.5f, y, GameTimer::Blend(turret.prevX, turret.x) + 0.02f, turret.y + base, 0.0024f, SHIELD.r, SHIELD.g, SHIELD.b,
                                 0.30f + 0.15f * beat);
        return;
    }
    const float w = CORE_RADIUS * 1.55f, h = CORE_RADIUS * 1.55f / ASPECT, len = 0.024f, k = 0.75f + 0.25f * beat;
    for (const float sx : {-1.0f, 1.0f})
        for (const float sy : {-1.0f, 1.0f})
        {
            GameVfx::DrawBar(x + sx * w, y + sy * h, x + sx * (w - len), y + sy * h, 0.0044f, GOLD.r, GOLD.g, GOLD.b, 0.9f * k);
            GameVfx::DrawBar(x + sx * w, y + sy * h, x + sx * w, y + sy * (h - len / ASPECT), 0.0044f, GOLD.r, GOLD.g, GOLD.b, 0.9f * k);
        }
}
}

void Cruiser::DrawHull()
{
    if (g_Stage == Stage::None) return;
    const Renderer2DBlendMode previous = Renderer2D_GetBlendMode();
    const float scroll = GameTimer::Blend(g_PrevScroll, g_Scroll);
    const float deck = DeckY() + g_Sink - GameTimer::Blend(g_PrevSink, g_Sink);
    DrawTowers(scroll, deck);
    DrawBridge(GameTimer::Blend(g_PrevBridgeX, g_BridgeX), deck);
    DrawDeck(scroll, deck);
    DrawFires(deck);
    Renderer2D_SetBlendMode(previous);
}

void Cruiser::DrawGuns()
{
    if (g_Stage == Stage::None) return;
    const float base = DeckY() + g_Sink - GameTimer::Blend(g_PrevSink, g_Sink) - DECK_Y;
    if (g_BridgeX < 2.0f) DrawReactor(GameTimer::Blend(g_PrevBridgeX, g_BridgeX), base);
    for (const Turret& turret : g_Turrets)
        if (turret.active) DrawTurret(turret, base);
}
