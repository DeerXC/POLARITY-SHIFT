// Where the parts of the boss are: the anchors on its hull, the weak points, the beams and the rail gun, the silhouette of its armour. Also the small helpers of the boss.
#include "boss/BossInternal.h"
#include "core/Rng.h"
#include "boss/BossMask.h"
#include "game/GameVfx.h"
#include <algorithm>
#include <cmath>

namespace BossInternal
{
// anchors on the hull (u, v = texture position 0..1): turret rings, muzzles of the mounted turrets, engine nozzles
// Phase 1: a gun pokes out of the leading edge of each blade (TURRET = its base, MUZZLE = its mouth).
// Phase 2 / 3: the barrels are gone and the RELAY in the gun port (= TURRET) lights while its drone lives (DrawHullExtras).
constexpr float TURRET_U = 232.0f / 602.0f;
constexpr float TURRET_V[2] = {205.0f / 684.0f, 479.0f / 684.0f};
constexpr float MUZZLE_U = 104.0f / 602.0f;
constexpr float MUZZLE_V[2] = {205.0f / 684.0f, 479.0f / 684.0f};

// weak points, both on the centre line: the command citadel (phase 1) and the exposed reactor (phase 3)
constexpr float WEAK_DX = 0.0414f; // from the hull centre (u 0.593 on the texture)
constexpr float POD_MUZZLE_DX = -73.0f * POD_KX;

// ------------------------------------------------------------------ helpers
float Clamp(float v, float lo, float hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

float Clamp01(float v)
{
    return Clamp(v, 0.0f, 1.0f);
}

float Lerp(float a, float b, float t)
{
    return a + (b - a) * t;
}

float EaseOut(float t)
{
    const float i = 1.0f - Clamp01(t);
    return 1.0f - i * i * i;
}

float Rnd01()
{
    return static_cast<float>(Rng::Next() % 10000) / 9999.0f;
}

float RndRange(float a, float b)
{
    return a + (b - a) * Rnd01();
}

Polarity Opp(Polarity p)
{
    return p == Polarity::Red ? Polarity::Blue : Polarity::Red;
}

bool IsRed(Polarity p)
{
    return p == Polarity::Red;
}

float NormalizeAngle(float a)
{
    while (a > PI)
        a -= TWO_PI;
    while (a < -PI)
        a += TWO_PI;
    return a;
}

void Colour(Polarity p, float& r, float& g, float& b)
{
    GameVfx::GetPolarityColor(IsRed(p), r, g, b);
}

// Directions are defined in pixel space so rings are circles on screen.
void Velocity(float heading, float speed, float& vx, float& vy)
{
    vx = std::cos(heading) * speed;
    vy = std::sin(heading) * speed / ASPECT;
}

float AimAngle(float sx, float sy, float tx, float ty)
{
    return std::atan2((ty - sy) * ASPECT, tx - sx);
}

void PhaseAccent(int phase, float& r, float& g, float& b)
{
    // Only red and blue carry colour. Everything that is not a polarity is white.
    if (phase >= 3)
    {
        r = 1.00f;
        g = 1.00f;
        b = 1.00f;
    }
    else if (phase == 2)
    {
        r = 1.00f;
        g = 0.94f;
        b = 0.94f;
    }
    else
    {
        r = 0.90f;
        g = 0.93f;
        b = 1.00f;
    }
}

void PushShake(Shake shake)
{
    if (shake > g_ShakeRequest) g_ShakeRequest = shake;
}

// ------------------------------------------------------------------ geometry
// position on the hull texture (u, v in 0..1) -> world
void HullPoint(float u, float v, float& x, float& y)
{
    x = g_X + (u - 0.5f) * VIS_W;
    y = g_Y + (0.5f - v) * VIS_H;
    if (g_DrawLean == 0.0f) return;
    const float dx = x - g_X, dy = (y - g_Y) * ASPECT;
    const float c = std::cos(g_DrawLean), s = std::sin(g_DrawLean);
    x = g_X + dx * c - dy * s;
    y = g_Y + (dx * s + dy * c) / ASPECT;
}

// the centre of the turret ring (top turret = 0 = red, bottom turret = 1 = blue)
void TurretPoint(int i, float& x, float& y)
{
    HullPoint(TURRET_U, TURRET_V[i], x, y);
}

// where the mounted turret's bullets come out (a little in front of the barrels)
void ReactorPoint(int i, float& x, float& y)
{
    HullPoint(MUZZLE_U, MUZZLE_V[i], x, y);
    x -= 0.02f;
}

// the nose of the hull
void BodyTip(float& x, float& y)
{
    HullPoint(0.060f, 0.5f, x, y); // (the tips of the fork)
}

float WeakX()
{
    return g_X + WEAK_DX;
}

float BodyX()
{
    return WeakX();
}

// phase 3: 0 at its start, 1 when the core is nearly dead. It warms up (the pauses get shorter, the second beam comes in
// the second half) so that it does not begin with a step in difficulty.
float P3Heat()
{
    return g_Phase >= 3 ? Clamp01(1.0f - g_P3Hp / P3_HP) : 0.0f;
}

// the second beam of the overload (the two beams mirror each other and leave a corridor): from the middle of phase 3 on
bool TwinBeams()
{
    return g_Phase >= 3 && P3Heat() >= 0.45f;
}

float BeamOriginX()
{
    const float u = RAIL_IN_U + (EMITTER_U - RAIL_IN_U) * g_RailExt;
    return g_X + (u - 0.5f) * VIS_W; // the emitter of the rail gun
}

// the rail gun comes out for the attacks that fire a beam and goes back in when they are over
void UpdateRail()
{
    const bool beamAttack = (g_Id == AtkId::RailShot || g_Id == AtkId::OverloadBeam) && g_AState != AtkState::Idle;
    const bool want = g_State == State::Battle && (beamAttack || g_Beam[0].active || g_Beam[1].active);
    if (want)
        g_RailExt = std::min(1.0f, g_RailExt + 1.0f / 14.0f); // out in 14 frames (well inside a telegraph)
    else
        g_RailExt = std::max(0.0f, g_RailExt - 1.0f / 24.0f);
}

float BeamLineY(float lane, float laneX, float x)
{
    const float ox = BeamOriginX();
    const float dx = laneX - ox;
    if (std::fabs(dx) < 0.05f) return lane;
    return g_Y + (lane - g_Y) * (x - ox) / dx;
}

// 1 / cos of the angle on the screen: the vertical half height of a slanted band
float BeamSlantScale(float lane, float laneX)
{
    const float dx = laneX - BeamOriginX();
    if (std::fabs(dx) < 0.05f) return 1.0f;
    const float k = (lane - g_Y) / dx * ASPECT;
    return std::sqrt(1.0f + k * k);
}

float CoreHalfH()
{
    return CORE_HALF_H;
}

float CoreHalfW()
{
    return CORE_HALF_W;
}

// ---- silhouette (armour) --------------------------------------------------------
const char* const* ActiveMask()
{
    if (g_Phase == 1) return BossMask::HULL;
    if (g_Phase == 2) return BossMask::BARE;
    return BossMask::BERSERK;
}

bool MaskSolid(const char* const* rows, float u, float v)
{
    if (u < 0.0f || v < 0.0f) return false;
    const int cx = static_cast<int>(u * 602.0f / BossMask::CELL);
    const int cy = static_cast<int>(v * 684.0f / BossMask::CELL);
    if (cx >= BossMask::WIDTH || cy >= BossMask::HEIGHT) return false;
    return rows[cy][cx] == '#' && !PieceGoneAt(u * 602.0f, v * 684.0f);
}

// is there hull at this world position? (the hull of the current phase, at its current position)
bool HullSolidAt(float x, float y)
{
    const float u = (x - g_X) / VIS_W + 0.5f;
    const float v = 0.5f - (y - g_Y) / VIS_H;
    return MaskSolid(ActiveMask(), u, v);
}

// does the band [x0, x1] x [yc - hh, yc + hh] cross the hull of the current phase? (hitX: the left end of the first hull cell in it)
bool HullInBand(float x0, float x1, float yc, float hh, float& hitX)
{
    const char* const* rows = ActiveMask();
    const float cw = VIS_W * BossMask::CELL / 602.0f, ch = VIS_H * BossMask::CELL / 684.0f;
    const float left = g_X - VIS_W * 0.5f, top = g_Y + VIS_H * 0.5f;
    bool found = false;
    hitX = 0.0f;
    for (int cy = 0; cy < BossMask::HEIGHT; ++cy)
    {
        const float y1 = top - static_cast<float>(cy) * ch, y0 = y1 - ch;
        if (y1 < yc - hh || y0 > yc + hh) continue;
        for (int cx = 0; cx < BossMask::WIDTH; ++cx)
        {
            if (rows[cy][cx] != '#' || PieceGoneAt((static_cast<float>(cx) + 0.5f) * BossMask::CELL, (static_cast<float>(cy) + 0.5f) * BossMask::CELL)) continue;
            const float c0 = left + static_cast<float>(cx) * cw;
            if (c0 + cw < x0 || c0 > x1) continue;
            if (!found || c0 < hitX) hitX = c0;
            found = true;
            break; // (the first cell of the row from the left)
        }
    }
    return found;
}

// the muzzle of ship i as it is now: the mounted turret in phase 1, the gunboat in phase 2
void MuzzlePoint(int i, float& x, float& y)
{
    if (g_Phase == 2)
    {
        x = g_Ship[i].x + POD_MUZZLE_DX;
        y = g_Ship[i].y;
        return;
    }
    ReactorPoint(i, x, y);
}
} // namespace BossInternal
