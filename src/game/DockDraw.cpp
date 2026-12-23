// The picture of wave 1: the launch tunnel of the dock, its outer door, and the fields of light across it.
#include "core/GameTimer.h"
#include "core/Renderer2D.h"
#include "game/Dock.h"
#include "game/DockInternal.h"
#include "game/FieldSigns.h"
#include "game/GamePlayer.h"
#include "game/GameState.h"
#include "game/GameVfx.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace
{
using namespace DockInternal;
using GameVfx::ASPECT;
using GameVfx::Hash;

constexpr float EDGE_Y = 0.900f; // the inner edge of the floor and of the ceiling
constexpr float DOOR_WIDTH = 0.13f;
constexpr float BAY = 0.58f; // of the wall far behind
constexpr float WINDOW_TOP = 0.44f, WINDOW_BOTTOM = -0.34f;
constexpr float SEEN = 0.80f; // the distance from which the ring round the ship shows

float g_Alpha = 1.0f; // of the whole dock
float g_End = 9.0f;   // the tunnel ends here

// a wall from x0 to x1, cut off at the end of the tunnel
void Wall(float x0, float x1, float top, float bottom, float lightTop, float lightBottom)
{
    x1 = (std::min)(x1, g_End);
    if (x1 <= x0 || x0 > 1.1f || x1 < -1.1f) return;
    const auto corner = [](float x, float y, float light) { return Renderer2DVertex{x, y, 0.092f * light, 0.104f * light, 0.136f * light, g_Alpha}; };
    const Renderer2DVertex v[4] = {corner(x0, top, lightTop), corner(x1, top, lightTop), corner(x1, bottom, lightBottom), corner(x0, bottom, lightBottom)};
    Renderer2D_SetBlendMode(Renderer2DBlendMode::Alpha);
    Renderer2D_DrawPolygon(v, 4);
}

void Edge(float x0, float y0, float x1, float y1, float width, float light)
{
    if (x0 > g_End) return;
    GameVfx::DrawBar(x0, y0, (std::min)(x1, g_End), y1, width, 0.66f, 0.74f, 0.90f, light * g_Alpha);
}

// a ship of the fleet that is still in its berth: a dark outline with one lit edge
void DrawBerth(float x, float y, int seed)
{
    const float s = 0.85f + 0.35f * Hash(seed);
    const float p[6][2] = {{-0.19f, 0.030f}, {-0.15f, 0.085f}, {0.02f, 0.105f}, {0.19f, 0.020f}, {0.05f, -0.055f}, {-0.16f, -0.045f}};
    if (x + 0.20f * s > g_End) return;
    for (int i = 1; i < 5; ++i)
    {
        const float light = 0.250f - 0.036f * static_cast<float>(i);
        GameVfx::DrawTri(x + p[0][0] * s, y + p[0][1] * s, x + p[i][0] * s, y + p[i][1] * s, x + p[i + 1][0] * s, y + p[i + 1][1] * s, light * 0.80f, light * 0.90f, light * 1.15f,
                         g_Alpha, false);
    }
    for (int i = 0; i < 3; ++i)
        Edge(x + p[i][0] * s, y + p[i][1] * s, x + p[i + 1][0] * s, y + p[i + 1][1] * s, 0.0030f, 0.62f);
    for (int i = 0; i < 4; ++i) // windows along the hull
        Edge(x + (-0.11f + 0.045f * static_cast<float>(i)) * s, y + 0.030f * s, x + (-0.09f + 0.045f * static_cast<float>(i)) * s, y + 0.030f * s, 0.0040f, 0.50f);
    for (const float hook : {-0.09f, 0.03f})
        Edge(x + hook * s, y + 0.095f * s, x + hook * s, WINDOW_TOP + 0.12f, 0.0026f, 0.30f);
}

// the wall far behind: panels, windows to space, and ships in their berths
void DrawBays(float scroll)
{
    const float far = scroll * 0.35f + 0.02f * GamePlayer::GetRenderX(GameState::player);
    const int first = static_cast<int>(std::floor((far - 1.1f) / BAY));
    for (int i = first; i <= first + 5; ++i)
    {
        const float x0 = static_cast<float>(i) * BAY - far, x1 = x0 + BAY;
        const bool window = ((i % 3) + 3) % 3 != 1;
        Wall(x0, x1, 1.0f, WINDOW_TOP, 0.26f, 0.62f);
        Wall(x0, x1, WINDOW_BOTTOM, -1.0f, 0.66f, 0.24f);
        if (window)
            Edge(x0, WINDOW_TOP, x1, WINDOW_TOP, 0.0026f, 0.26f);
        else
        {
            Wall(x0, x1, WINDOW_TOP, WINDOW_BOTTOM, 0.40f, 0.52f);
            DrawBerth(x0 + BAY * 0.5f, 0.02f, 6000 + i);
        }
        if (window) Edge(x0, WINDOW_BOTTOM, x1, WINDOW_BOTTOM, 0.0026f, 0.34f);
        for (int k = 0; k < 6; ++k) // small lights of the decks
        {
            const float wx = x0 + 0.05f + 0.085f * static_cast<float>(k);
            if (Hash(6100 + i * 13 + k) > 0.45f) Edge(wx, 0.60f, wx + 0.022f, 0.60f, 0.0036f, 0.16f);
            if (Hash(6200 + i * 13 + k) > 0.55f) Edge(wx, -0.52f, wx + 0.022f, -0.52f, 0.0036f, 0.16f);
        }
        // the frame between two bays
        Wall(x0 - 0.016f, x0 + 0.016f, 1.0f, -1.0f, 0.95f, 0.78f);
        Edge(x0 - 0.016f, 0.90f, x0 - 0.016f, -0.90f, 0.0020f, 0.18f);
    }
}

// the ribs of the tunnel, nearer: they rush by and show the speed
void DrawRibs(float scroll)
{
    constexpr float STEP = 0.84f;
    const float near = scroll * 1.15f + 0.04f * GamePlayer::GetRenderX(GameState::player);
    const int first = static_cast<int>(std::floor((near - 1.2f) / STEP));
    for (int i = first; i <= first + 3; ++i)
    {
        const float x = static_cast<float>(i) * STEP - near;
        for (const float side : {1.0f, -1.0f})
        {
            const float light = side > 0.0f ? 0.80f : 0.62f;
            if (x + 0.05f > g_End) continue;
            // an arm that leans in from the edge
            GameVfx::DrawTri(x - 0.060f, side * 0.92f, x + 0.050f, side * 0.92f, x - 0.004f, side * 0.62f, 0.092f * light, 0.104f * light, 0.136f * light, g_Alpha, false);
            Edge(x - 0.060f, side * 0.92f, x - 0.004f, side * 0.62f, 0.0028f, 0.42f);
            GameVfx::DrawRound(GameVfx::Sprite::Glow, x - 0.004f, side * 0.61f, 0.10f, 0.90f, 0.93f, 1.0f, 0.22f * g_Alpha);
            GameVfx::DrawDiamond(x - 0.004f, side * 0.61f, 0.0050f, 0.0f, 0.95f, 0.97f, 1.0f, 0.75f * g_Alpha);
        }
    }
}

// floor and ceiling, with the lights that run to the way out
void DrawRails(float scroll)
{
    constexpr float PANEL = 0.24f;
    const int first = static_cast<int>(std::floor((scroll * 1.5f - 1.1f) / PANEL));
    const float time = GameTimer::WorldTime();
    for (const float side : {1.0f, -1.0f})
    {
        for (int i = first; i <= first + 10; ++i)
        {
            const float x0 = static_cast<float>(i) * PANEL - scroll * 1.5f;
            const float light = 1.05f + 0.35f * Hash(6300 + i);
            if (side > 0.0f)
                Wall(x0, x0 + PANEL, 1.02f, EDGE_Y, light * 0.55f, light);
            else
                Wall(x0, x0 + PANEL, -EDGE_Y, -1.02f, light * 1.25f, light * 0.55f);
            if (x0 < g_End) GameVfx::DrawBar(x0, side * EDGE_Y, x0, side * 1.0f, 0.0022f, 0.010f, 0.012f, 0.018f, 0.80f * g_Alpha, false);
            // (a wave of light that is faster than the tunnel, to the right)
            const float wave = std::fmod(static_cast<float>(i) * 0.22f - time * 0.030f, 1.0f);
            const float lit = 0.18f + 0.70f * std::pow(wave < 0.0f ? wave + 1.0f : wave, 5.0f);
            Edge(x0 + 0.07f, side * (EDGE_Y + 0.030f), x0 + 0.17f, side * (EDGE_Y + 0.030f), 0.0050f, lit);
        }
        Edge(-1.0f, side * EDGE_Y, 1.0f, side * EDGE_Y, 0.0040f, side > 0.0f ? 0.42f : 0.75f);
    }
}

// the mouth of the tunnel: a heavy frame, it is what is left when the door has opened
void DrawMouth()
{
    if (g_End > 1.2f) return;
    const float x = g_End;
    g_End = 9.0f;
    Wall(x - 0.075f, x, 1.02f, -1.02f, 1.15f, 0.85f);
    Wall(x, x + 0.022f, 1.02f, -1.02f, 0.45f, 0.35f);
    Edge(x - 0.075f, 1.0f, x - 0.075f, -1.0f, 0.0030f, 0.45f);
    Edge(x, 1.0f, x, -1.0f, 0.0050f, 0.90f);
    for (int k = -4; k <= 4; ++k)
        Edge(x - 0.058f, 0.21f * static_cast<float>(k), x - 0.018f, 0.21f * static_cast<float>(k), 0.0080f, 0.55f);
    g_End = x;
}

void DrawDoor(float x)
{
    if (x > 1.2f) return;
    const float gap = g_Gap * g_Gap * (3.0f - 2.0f * g_Gap);
    const float back = x + DOOR_WIDTH;
    g_End = 9.0f;
    for (const float side : {1.0f, -1.0f})
    {
        const float seam = side * gap * 1.05f, outer = side * 1.05f + side * gap;
        const float top = (std::max)(seam, outer), bottom = (std::min)(seam, outer);
        Wall(x, back, top, bottom, side > 0.0f ? 1.05f : 1.45f, side > 0.0f ? 1.45f : 0.90f);
        Wall(back, back + 0.03f, top, bottom, 0.50f, 0.40f); // its thick side, in the shade
        // braces
        for (int k = 0; k < 3; ++k)
        {
            const float y0 = seam + side * (0.17f + 0.26f * static_cast<float>(k));
            GameVfx::DrawBar(x + 0.018f, y0, back - 0.018f, y0 + side * 0.15f, 0.0120f, 0.060f, 0.068f, 0.090f, g_Alpha, false);
            Edge(x + 0.018f, y0, back - 0.018f, y0 + side * 0.15f, 0.0020f, 0.40f);
            Edge(x, y0 - side * 0.045f, back, y0 - side * 0.045f, 0.0022f, 0.26f);
        }
        GameVfx::DrawBar(x, seam, x, outer, 0.0052f, 0.66f, 0.74f, 0.90f, 0.90f * g_Alpha);
        GameVfx::DrawBar(back, seam, back, outer, 0.0024f, 0.66f, 0.74f, 0.90f, 0.35f * g_Alpha);
        GameVfx::DrawBar(x, seam, back, seam, 0.0050f, 0.80f, 0.86f, 0.96f, 0.80f * g_Alpha);
    }
    if (g_Gap > 0.0f && g_Gap < 1.0f)
    {
        // the light of the stars falls in through the gap
        const float light = 1.0f - g_Gap;
        // (it widens into the tunnel and fades)
        const float reach = x - 1.15f, wide = (std::min)(EDGE_Y, gap + 0.45f);
        const Renderer2DVertex v[4] = {{x, gap, 0.62f, 0.72f, 0.95f, 0.42f * light},
                                       {x, -gap, 0.62f, 0.72f, 0.95f, 0.42f * light},
                                       {reach, -wide, 0.62f, 0.72f, 0.95f, 0.0f},
                                       {reach, wide, 0.62f, 0.72f, 0.95f, 0.0f}};
        Renderer2D_SetBlendMode(Renderer2DBlendMode::Additive);
        Renderer2D_DrawPolygon(v, 4);
        GameVfx::DrawRound(GameVfx::Sprite::Glow, x + 0.05f, 0.0f, 0.35f + 0.5f * g_Gap, 0.80f, 0.88f, 1.0f, 0.65f * light);
    }
    if (g_Stage != Stage::Door) return;
    if (g_ToField < CHARGE && Dock::AtDoor())
    {
        // the next field gathers on the door
        const float t = 1.0f - static_cast<float>(g_ToField) / static_cast<float>(CHARGE);
        float r, g, b;
        GameVfx::GetPolarityColor(g_Next == Polarity::Red, r, g, b);
        for (const float side : {1.0f, -1.0f})
        {
            GameVfx::DrawBar(x - 0.004f, side * EDGE_Y, x - 0.004f, side * EDGE_Y * (1.0f - t), 0.004f + 0.008f * t, r, g, b, 0.35f + 0.60f * t);
            GameVfx::DrawRound(GameVfx::Sprite::Glow, x, side * EDGE_Y * (1.0f - t), 0.10f, r, g, b, 0.60f * t);
        }
    }
    // the lock: it shrinks with what is left of it
    const float life = static_cast<float>(g_LockHp) / static_cast<float>(Balance::DOCK_LOCK_HP * Balance::HP_UNIT);
    const float beat = 0.5f + 0.5f * std::sin(GameTimer::WorldTime() * 0.12f), flash = static_cast<float>(g_LockFlash) / 4.0f;
    GameVfx::DrawDiamond(x, 0.0f, 0.066f, 0.0f, 0.150f + 0.5f * flash, 0.168f + 0.5f * flash, 0.212f + 0.5f * flash, 1.0f, false);
    GameVfx::DrawDiamond(x, 0.0f, 0.050f, 0.0f, 0.020f, 0.024f, 0.034f, 1.0f, false);
    GameVfx::DrawRound(GameVfx::Sprite::Glow, x, 0.0f, 0.15f, 1.0f, 0.86f, 0.62f, 0.25f + 0.20f * beat + 0.3f * flash);
    GameVfx::DrawDiamond(x, 0.0f, 0.014f + 0.026f * life, 0.0f, 1.0f, 0.92f, 0.76f, 0.95f);
    if (Dock::AtDoor()) FieldSigns::Corners(x, 0.0f, 0.082f, 0.146f, beat);
}

void DrawField(const Field& field, bool next)
{
    float x = GameTimer::Blend(field.prevX, field.x);
    float r, g, b;
    GameVfx::GetPolarityColor(field.colour == Polarity::Red, r, g, b);
    const float shipY = GamePlayer::GetRenderY(GameState::player);
    const bool held = next && g_Held > 0;
    const float beat = 0.5f + 0.5f * std::sin(GameTimer::WorldTime() * 0.16f);
    const int frame = static_cast<int>(GameTimer::WorldTime());
    // where it holds the ship it gives way a little
    const auto bend = [&](float y) { return held ? 0.045f * std::exp(-(y - shipY) * (y - shipY) * 14.0f) * (0.75f + 0.25f * beat) : 0.0f; };
    for (float y = ROW_TOP; y >= -ROW_TOP - 0.001f; y -= ROW_STEP)
    {
        if (y - ROW_STEP >= -ROW_TOP - 0.001f)
        {
            GameVfx::DrawBar(x + bend(y), y, x + bend(y - ROW_STEP), y - ROW_STEP, 0.0045f, r, g, b, held ? 0.55f + 0.40f * beat : 0.55f);
            GameVfx::DrawBar(x + bend(y), y, x + bend(y - ROW_STEP), y - ROW_STEP, 0.0200f, r, g, b, held ? 0.10f + 0.16f * beat : 0.10f);
        }
        GameVfx::DrawEnemyBullet(x + bend(y), y, 3.14159265f, field.colour == Polarity::Red, false, frame, 0.010f);
    }
    // the rails hold its ends
    for (const float side : {1.0f, -1.0f})
    {
        GameVfx::DrawTri(x - 0.030f, side * EDGE_Y, x + 0.030f, side * EDGE_Y, x, side * (EDGE_Y - 0.055f), 0.16f, 0.18f, 0.23f, 1.0f, false);
        GameVfx::DrawBar(x - 0.030f, side * EDGE_Y, x, side * (EDGE_Y - 0.055f), 0.0030f, r, g, b, 0.90f);
        GameVfx::DrawBar(x + 0.030f, side * EDGE_Y, x, side * (EDGE_Y - 0.055f), 0.0030f, r, g, b, 0.90f);
    }
}
}

void Dock::DrawBack()
{
    if (g_Stage == Stage::None) return;
    const Renderer2DBlendMode previous = Renderer2D_GetBlendMode();
    const float scroll = GameTimer::Blend(g_PrevScroll, g_Scroll);
    g_Alpha = g_In;
    g_End = GameTimer::Blend(g_PrevDoorX, g_DoorX) + DOOR_WIDTH * 0.5f;
    DrawBays(scroll);
    DrawRibs(scroll);
    DrawRails(scroll);
    DrawMouth();
    Renderer2D_SetBlendMode(previous);
}

void Dock::DrawFront()
{
    if (g_Taken.left > 0) FieldSigns::Sweep(g_Taken.x, ROW_TOP, -ROW_TOP, g_Taken.colour, 1.0f - static_cast<float>(g_Taken.left) / static_cast<float>(SWEEP));
    if (g_Stage == Stage::None) return;
    const Renderer2DBlendMode previous = Renderer2D_GetBlendMode();
    g_Alpha = g_In;
    DrawDoor(GameTimer::Blend(g_PrevDoorX, g_DoorX));
    const Field* next = NextField();
    for (const Field& field : g_Fields)
        if (field.active) DrawField(field, &field == next);
    if (next != nullptr && GameState::playerHp > 0 && next->colour != GameState::player.polarity)
    {
        const float away = GameTimer::Blend(next->prevX, next->x) - GameState::player.x;
        // (while it holds the ship the ring breathes on the hull)
        if (away < SEEN) FieldSigns::Answer(next->colour, g_Held > 0 ? 0.88f + 0.12f * std::sin(static_cast<float>(g_Held) * 0.10f) : std::clamp(1.0f - away / SEEN, 0.0f, 1.0f));
    }
    Renderer2D_SetBlendMode(previous);
}
