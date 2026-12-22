// The bullets of the boss, and what flies around with them: debris, shock rings, and the motes that a broken overload turns its bullets into.
#include "boss/BossInternal.h"
#include "core/Rng.h"
#include "rogue/Balance.h"
#include "game/GameEffect.h"
#include "core/GameAudio.h"
#include <algorithm>
#include <cmath>

namespace BossInternal
{
// ------------------------------------------------------------------ pools
void ClearBolts()
{
    for (auto& b : g_Bolts)
        b = {};
}

void ClearEffects()
{
    for (auto& d : g_Debris)
        d = {};
    for (auto& m : g_Motes)
        m = {};
    for (auto& s : g_Shocks)
        s = {};
}

// Bullets that are wiped by a phase break become motes that fly to the player.
void ConvertBoltsToMotes()
{
    int converted = 0;
    for (auto& b : g_Bolts)
    {
        if (!b.active) continue;
        if (b.white)
        {
            b.active = false;
            continue;
        }
        b.active = false;
        if (converted >= 24) continue;
        for (auto& m : g_Motes)
        {
            if (m.active) continue;
            m = {};
            m.active = true;
            m.x = b.x;
            m.y = b.y;
            const float a = RndRange(0.0f, TWO_PI);
            m.vx = std::cos(a) * 0.006f;
            m.vy = std::sin(a) * 0.006f / ASPECT;
            m.delay = 10 + Rng::Next() % 10;
            m.polarity = b.polarity;
            ++converted;
            break;
        }
    }
}

Bolt* NewBolt(float x, float y, float heading, float speed, Polarity pol)
{
    for (auto& b : g_Bolts)
    {
        if (b.active) continue;
        b = {};
        b.active = true;
        b.x = x;
        b.y = y;
        b.halfWidth = 0.025f;
        b.halfHeight = 0.025f;
        b.heading = heading;
        b.speed = g_Phase >= 3 ? speed * Balance::BOSS_P3_SPEED_MUL : speed; // phase 3: faster bullets
        b.polarity = pol;
        b.prevX = x;
        b.prevY = y;
        b.atk = static_cast<int>(g_Id);
        return &b;
    }
    return nullptr;
}

void Shoot(float x, float y, float heading, float speed, Polarity pol)
{
    NewBolt(x, y, heading, speed, pol);
}

void FanShot(float x, float y, float centre, float spread, int count, float speed, Polarity pol)
{
    if (count <= 0) return;
    if (count == 1)
    {
        Shoot(x, y, centre, speed, pol);
        return;
    }
    const float start = centre - spread * 0.5f;
    const float step = spread / static_cast<float>(count - 1);
    for (int i = 0; i < count; ++i)
    {
        Shoot(x, y, start + step * static_cast<float>(i), speed, pol);
    }
}

void SpawnDebris(float x, float y, int kind, float vx, float vy, float size, float life, float r, float g, float b, float spin)
{
    for (auto& d : g_Debris)
    {
        if (d.active) continue;
        d = {};
        d.active = true;
        d.kind = kind;
        d.x = x;
        d.y = y;
        d.vx = vx;
        d.vy = vy;
        d.size = size;
        d.life = life;
        d.maxLife = life;
        d.r = r;
        d.g = g;
        d.b = b;
        d.spin = spin;
        d.rotation = RndRange(0.0f, TWO_PI);
        return;
    }
}

// The shards of the hull are CRYSTALS now (GameEffect::SpawnCrystals): two thirds of the old number (at most 16), red and blue alternately (the boss has both
// colours), 0.33 - 0.6 s of life. The pool of the crystals is shared with the enemies: it never holds more than GameEffect::CRYSTAL_MAX.
void BurstShards(float x, float y, int count, float speed, float size, GameEffect::CrystalTint tint)
{
    const int n = std::max(4, std::min(16, count * 2 / 3));
    GameEffect::SpawnCrystals(x, y, n, size * 0.80f, tint, 0.0f, 3.1415926f, speed * 0.5f, speed * 1.1f, 20, 36);
}

void BurstSparks(float x, float y, int count, float speed, float r, float g, float b)
{
    for (int i = 0; i < count; ++i)
    {
        const float a = RndRange(0.0f, TWO_PI);
        const float s = speed * RndRange(0.4f, 1.0f);
        SpawnDebris(x, y, 1, std::cos(a) * s, std::sin(a) * s / ASPECT, RndRange(0.04f, 0.09f), RndRange(12.0f, 24.0f), r, g, b, 0.0f);
    }
}

void MuzzleFlash(float x, float y, Polarity pol)
{
    float r, g, b;
    Colour(pol, r, g, b);
    SpawnDebris(x, y, 2, 0.0f, 0.0f, 0.09f, 8.0f, r, g, b, 0.0f);
}

void SpawnShock(float x, float y, float r, float g, float b, float size, int duration)
{
    for (auto& s : g_Shocks)
    {
        if (s.active) continue;
        s.active = true;
        s.x = x;
        s.y = y;
        s.r = r;
        s.g = g;
        s.b = b;
        s.size = size;
        s.timer = duration;
        s.duration = duration;
        return;
    }
}

void UpdateEffects()
{
    for (auto& d : g_Debris)
    {
        if (!d.active) continue;
        d.x += d.vx;
        d.y += d.vy;
        d.vx *= 0.985f;
        d.vy *= 0.985f;
        if (d.kind == 0) d.vy -= 0.0004f;
        d.rotation += d.spin;
        if (--d.life <= 0.0f) d.active = false;
    }
    for (auto& m : g_Motes)
    {
        if (!m.active) continue;
        if (m.delay > 0)
        {
            --m.delay;
            m.x += m.vx;
            m.y += m.vy;
            m.vx *= 0.92f;
            m.vy *= 0.92f;
            continue;
        }
        m.speed = std::min(m.speed + 0.0016f, 0.032f);
        const float dx = g_PX - m.x;
        const float dy = (g_PY - m.y) * ASPECT;
        const float len = std::sqrt(dx * dx + dy * dy);
        if (len < 0.055f)
        {
            m.active = false;
            ++g_EnergyReward;
            continue;
        }
        m.x += dx / len * m.speed;
        m.y += dy / len * m.speed / ASPECT;
    }
    for (auto& s : g_Shocks)
    {
        if (s.active && --s.timer <= 0) s.active = false;
    }
    if (g_FlashAlpha > 0.0f) g_FlashAlpha = std::max(0.0f, g_FlashAlpha - 0.035f);
    if (g_BannerT > 0) --g_BannerT;
    if (g_HitSoundCooldown > 0) --g_HitSoundCooldown;
    if (g_FlipSoundCooldown > 0) --g_FlipSoundCooldown;
    if (g_BodyFlash > 0) --g_BodyFlash;
    if (g_CoreFlash > 0) --g_CoreFlash;
    for (auto& s : g_Ship)
    {
        if (s.flash > 0) --s.flash;
        if (s.fireFlash > 0) --s.fireFlash;
    }
}

void UpdateBolts()
{
    bool anyFlip = false;
    for (auto& b : g_Bolts)
    {
        if (!b.active) continue;
        ++b.age;
        if (b.homing && b.homingTimer > 0)
        {
            const float target = AimAngle(b.x, b.y, g_PX, g_PY);
            float d = NormalizeAngle(target - b.heading);
            d = Clamp(d, -b.turnRate, b.turnRate);
            b.heading = NormalizeAngle(b.heading + d);
            if (--b.homingTimer <= 0) b.homing = false;
        }
        float vx, vy;
        Velocity(b.heading, b.speed, vx, vy);
        const float prevX = b.x;
        b.x += vx;
        b.y += vy;
        if (b.flips)
        {
            anyFlip = true;
            if (!b.flipped && prevX > FLIP_X && b.x <= FLIP_X)
            {
                b.polarity = Opp(b.polarity);
                b.flipped = true;
                float r, g, bl;
                Colour(b.polarity, r, g, bl);
                SpawnShock(b.x, b.y, r, g, bl, 0.14f, 14);
                if (g_FlipSoundCooldown <= 0)
                {
                    GameAudio::Play(GameSound::BossFlip);
                    g_FlipSoundCooldown = 6;
                }
            }
        }
        if (b.x < -1.25f || b.x > 1.45f || b.y < -1.25f || b.y > 1.25f) b.active = false;
    }
    const float target = (anyFlip || g_Id == AtkId::PrismRing) ? 1.0f : 0.0f;
    g_FlipAlpha += (target - g_FlipAlpha) * 0.12f;
}
} // namespace BossInternal
