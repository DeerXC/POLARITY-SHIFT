#include "game/FieldSigns.h"

#include "core/GameColor.h"
#include "game/GamePlayer.h"
#include "game/GameState.h"
#include "game/GameVfx.h"

#include <cmath>
#include <initializer_list>

using GameVfx::ASPECT;

void FieldSigns::Answer(Polarity colour, float near)
{
    const float shipX = GamePlayer::GetRenderX(GameState::player), shipY = GamePlayer::GetRenderY(GameState::player);
    const float radius = 0.085f + 0.20f * (1.0f - near);
    float r, g, b;
    GameVfx::GetPolarityColor(colour == Polarity::Red, r, g, b);
    constexpr int PARTS = 4, STEPS = 9; // four arcs with a gap between them
    for (int k = 0; k < PARTS * STEPS; ++k)
    {
        const float a0 = 6.2831853f * (static_cast<float>(k / STEPS) + 0.10f + 0.80f * static_cast<float>(k % STEPS) / STEPS) / PARTS;
        const float a1 = a0 + 6.2831853f * 0.80f / (PARTS * STEPS);
        GameVfx::DrawBar(shipX + std::cos(a0) * radius, shipY + std::sin(a0) * radius / ASPECT, shipX + std::cos(a1) * radius, shipY + std::sin(a1) * radius / ASPECT,
                         0.0035f + 0.0045f * near, r, g, b, 0.25f + 0.70f * near);
    }
}

void FieldSigns::Sweep(float wallX, float top, float bottom, Polarity colour, float t)
{
    const float eased = t * t;
    const float shipX = GamePlayer::GetRenderX(GameState::player), shipY = GamePlayer::GetRenderY(GameState::player);
    float r, g, b;
    GameVfx::GetPolarityColor(colour == Polarity::Red, r, g, b);
    for (const float end : {top, bottom})
    {
        const float x = wallX + (shipX - wallX) * eased, y = end + (shipY - end) * eased; // the head
        GameVfx::DrawBar(x, y, shipX, shipY, 0.016f, r, g, b, 0.35f);
        GameVfx::DrawBar(x, y, shipX, shipY, 0.006f, r, g, b, 0.95f);
        GameVfx::DrawBar(x, y, shipX, shipY, 0.002f, 1.0f, 1.0f, 1.0f, 0.80f);
        GameVfx::DrawDiamond(x, y, 0.016f, 0.0f, 1.0f, 1.0f, 1.0f, 0.95f);
        GameVfx::DrawRound(GameVfx::Sprite::Glow, x, y, 0.11f, r, g, b, 0.60f);
    }
}

void FieldSigns::Corners(float x, float y, float halfWidth, float halfHeight, float beat)
{
    using GameColor::GOLD;
    constexpr float LENGTH = 0.025f, THICK = 0.0043f;
    const float alpha = 0.66f + 0.22f * beat;
    for (const float sx : {-1.0f, 1.0f})
        for (const float sy : {-1.0f, 1.0f})
        {
            const float cx = x + sx * halfWidth, cy = y + sy * halfHeight;
            GameVfx::DrawBar(cx, cy, cx - sx * LENGTH, cy, THICK, GOLD.r, GOLD.g, GOLD.b, alpha);
            GameVfx::DrawBar(cx, cy, cx, cy - sy * LENGTH / ASPECT, THICK, GOLD.r, GOLD.g, GOLD.b, alpha);
        }
}
