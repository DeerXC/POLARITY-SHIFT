// The attacks of the boss, one function for each: it is called once per step while the attack fires (FireTick in BossScheduler.cpp).
#include "boss/BossInternal.h"
#include "core/GameAudio.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace BossInternal
{
constexpr int RAM_HOLD = 22;
constexpr int RAM_HOLD_CORE = 40;
constexpr int RAM_BACK = 40;
constexpr float RAM_WIND_BACK = 0.07f;
constexpr float RAM_END_HULL = -0.77f; // g_X of the hull / core at the end of the charge: its nose is at the left edge
constexpr float RAM_LANE_HULL = 0.30f;
constexpr int SWEEP_RUN = 88; // phase 2: frames of the glide of the hull
constexpr int SWEEP_BACK = 30;
constexpr float SWEEP_Y = 0.46f; // ... between +SWEEP_Y and -SWEEP_Y

// ------------------------------------------------------------------ attacks
// The lanes of the overload beam. They follow the ship while the beam charges (what the telegraph shows is where the beam will be) and are almost
// locked once it fires. In the berserk phase two beams mirror each other; the corridor between them is never narrower than BEAM_MIN_SEP.
void TrackBeamLane(float speed, bool followColumn)
{
    if (followColumn) g_Beam[0].xl = g_Beam[1].xl = g_PX;
    g_Beam[0].y += Clamp(g_PY - g_Beam[0].y, -speed, speed);
    g_Beam[0].y = Clamp(g_Beam[0].y, -0.62f, 0.62f);
    if (TwinBeams() && std::fabs(g_Beam[0].y) < BEAM_MIN_SEP) g_Beam[0].y = g_Beam[0].y < 0.0f ? -BEAM_MIN_SEP : BEAM_MIN_SEP;
    g_Beam[1].y = Clamp(-g_Beam[0].y, -0.62f, 0.62f);
}

// ---- phase 1 ------------------------------------------------------------------
void FireTwinBurst()
{
    // A series is one colour: three rounds from one turret, a pause that is long enough to switch, then three rounds from the other turret.

    constexpr int INTERVAL = 13;
    constexpr int SERIES_GAP = 30;
    constexpr int ROUNDS = 3;
    const int t = g_AT - 1;
    const int first = IsRed(g_APol) ? 0 : 1; // which turret opens
    int round = -1;
    if (t >= 0)
    {
        if (t % INTERVAL == 0 && t / INTERVAL < ROUNDS)
        {
            round = t / INTERVAL;
        }
        else
        {
            const int t2 = t - (ROUNDS * INTERVAL + SERIES_GAP);
            if (t2 >= 0 && t2 % INTERVAL == 0 && t2 / INTERVAL < ROUNDS) round = ROUNDS + t2 / INTERVAL;
        }
    }
    if (round >= 0)
    {
        const int side = round < ROUNDS ? first : 1 - first; // 0 upper (red), 1 lower (blue)
        float mx, my;
        ReactorPoint(side, mx, my);
        const float aim = AimAngle(mx, my, g_PX, g_PY);
        FanShot(mx, my, aim, 0.40f, 4, 0.0116f, side == 0 ? Polarity::Red : Polarity::Blue);
        g_Ship[side].fireFlash = 8;
        GameAudio::Play(GameSound::BossCannonFire);
    }
    if (g_AT >= INTERVAL * ROUNDS * 2 + SERIES_GAP + 14) FinishAttack();
}

void FirePolarityFan()
{
    // two fans, 43 frames apart: the second one has the other colour and is answered in time
    float mx, my;
    BodyTip(mx, my);
    if (g_AT == 1)
    {
        FanShot(mx, my, PI + 0.08f, 1.45f, 11, 0.0105f, g_APol);
        g_Ship[0].fireFlash = g_Ship[1].fireFlash = 8;
        GameAudio::Play(GameSound::BossCannonFire);
    }
    if (g_AT == 44)
    {
        FanShot(mx, my, PI - 0.08f, 1.45f, 11, 0.0105f, Opp(g_APol));
        g_Ship[0].fireFlash = g_Ship[1].fireFlash = 8;
        GameAudio::Play(GameSound::BossCannonFire);
    }
    if (g_AT >= 80) FinishAttack();
}

// The first question of the fight is "which colour is this?". Two attacks ask it in a way that cannot be answered by reading the position only.
//
// HELIX: the two guns fire arms that sweep towards each other and braid across the middle. Each arm has a colour, and on a beat the arms SWAP their
// colours. The beat is announced: the muzzles flash in their new colour for 8 frames first. A step is 4 frames, the colours swap every 8 steps.
constexpr int HELIX_STEP = 4;
constexpr int HELIX_STEPS = 26;
constexpr int HELIX_SWAP_STEPS = 8;
constexpr int HELIX_WARN = 10; // frames before a swap

Polarity HelixPol(int arm, int step)
{
    return ((arm + step / HELIX_SWAP_STEPS) % 2 == 0) ? g_APol : Opp(g_APol);
}

void FireColorHelix()
{
    const float speed = 0.0098f;
    if (g_AT >= 1 && g_AT % HELIX_STEP == 1)
    {
        const int step = g_AT / HELIX_STEP;
        if (step < HELIX_STEPS)
        {
            const float sweep = 0.80f * std::sin(static_cast<float>(step) * 0.26f);
            for (int arm = 0; arm < 2; ++arm)
            {
                float mx, my;
                MuzzlePoint(arm, mx, my);
                Shoot(mx - 0.02f, my, PI + (arm == 0 ? sweep : -sweep), speed, HelixPol(arm, step));
            }
            g_Ship[0].fireFlash = g_Ship[1].fireFlash = 3;
            if (step % 6 == 0) GameAudio::Play(GameSound::BossCannonFire);
        }
    }
    // the announcement of a swap: the muzzles light in the colours they are about to fire
    for (int swapStep = HELIX_SWAP_STEPS; swapStep < HELIX_STEPS; swapStep += HELIX_SWAP_STEPS)
    {
        const int at = swapStep * HELIX_STEP;
        if (g_AT == at - HELIX_WARN || g_AT == at - HELIX_WARN / 2)
        {
            for (int arm = 0; arm < 2; ++arm)
            {
                float mx, my;
                MuzzlePoint(arm, mx, my);
                MuzzleFlash(mx, my, HelixPol(arm, swapStep));
            }
        }
    }
    if (g_AT >= HELIX_STEPS * HELIX_STEP + 24) FinishAttack();
}

// SPLIT BLOOM: three half rings leave the nose, 28 frames apart. A ring is cut into sectors of two colours; the next ring is cut the other way round,
// so the colour in front of the ship changes from ring to ring. The speed is low on purpose: the whole ring can be read before it arrives.
void FireSplitBloom()
{
    constexpr int RINGS = 3;
    constexpr int GAP = 28;
    constexpr int COUNT = 15; // bullets of a ring: five sectors of three
    for (int ring = 0; ring < RINGS; ++ring)
    {
        if (g_AT != 1 + ring * GAP) continue;
        float mx, my;
        BodyTip(mx, my);
        for (int i = 0; i < COUNT; ++i)
        {
            const float heading = PI + (static_cast<float>(i) - static_cast<float>(COUNT - 1) * 0.5f) * 0.235f;
            const Polarity pol = ((i / 3 + ring) % 2 == 0) ? g_APol : Opp(g_APol);
            Shoot(mx, my, heading, 0.0090f, pol);
        }
        MuzzleFlash(mx, my, ring % 2 == 0 ? g_APol : Opp(g_APol));
        g_Ship[0].fireFlash = g_Ship[1].fireFlash = 6;
        GameAudio::Play(GameSound::BossCannonFire);
    }
    if (g_AT >= (RINGS - 1) * GAP + 40) FinishAttack();
}

// The comb: five streams of one colour that sweep across the screen together. The way through is between the teeth, and it moves.
void FireCombSweep()
{
    float mx, my;
    BodyTip(mx, my);
    constexpr int DURATION = 76;
    constexpr int EVERY = 6;
    if (g_AT >= 1 && g_AT <= DURATION && g_AT % EVERY == 1)
    {
        const float sweep = 0.52f * std::sin(static_cast<float>(g_AT) * 0.085f + g_AFa);
        for (int k = -2; k <= 2; ++k)
        {
            Shoot(mx, my, PI + sweep + static_cast<float>(k) * 0.24f, 0.0098f, g_APol);
        }
        g_Ship[0].fireFlash = g_Ship[1].fireFlash = 4;
        if (g_AT % 18 == 1) GameAudio::Play(GameSound::BossCannonFire);
    }
    if (g_AT >= DURATION + 20) FinishAttack();
}

// ---- phase 3 ------------------------------------------------------------------
void FireDoubleSpiral()
{
    // The two empty turret sockets fire against each other, but NOT at the same time: first the red one on its own, then the blue one, and only in the
    // last part both together (the braid). The player has seen both colours alone before they meet.
    constexpr int STEPS = 34;
    const float speed = 0.0090f + 0.0008f * P3Heat();
    const int step = g_AT / 3;
    if (g_AT % 3 == 1 && step < STEPS)
    {
        const float sweep = 0.95f * std::sin(static_cast<float>(step) * 0.30f);
        const bool red = step < 10 || step >= 24;
        const bool blue = (step >= 12 && step < 22) || step >= 24;
        float rx, ry, bx, by;
        TurretPoint(0, rx, ry);
        TurretPoint(1, bx, by);
        if (red) Shoot(rx - 0.05f, ry, PI + sweep, speed, Polarity::Red);

        if (blue) Shoot(bx - 0.05f, by, PI - sweep, speed, Polarity::Blue);
        if (g_AT % 12 == 1) GameAudio::Play(GameSound::BossCannonFire);
    }
    if (g_AT >= STEPS * 3 + 8) FinishAttack();
}

void FirePrismRing()
{
    // three fans that flip their colour at the line: the first two have the same colour, the third the other one, 37 frames apart

    if (g_AT == 1 || g_AT == 38 || g_AT == 75)
    {
        const int n = (g_AT - 1) / 37;
        const Polarity pol = (n == 2) ? Opp(g_APol) : g_APol;
        const float a0 = PI * 0.5f + 0.12f;
        const float a1 = PI * 1.5f - 0.12f;
        const int count = 13;
        for (int i = 0; i < count; ++i)
        {
            const float a = a0 + (a1 - a0) * static_cast<float>(i) / static_cast<float>(count - 1);
            Bolt* b = NewBolt(WeakX() - 0.07f, g_Y, a, 0.0085f, pol);
            if (b) b->flips = true;
        }
        GameAudio::Play(GameSound::BossCannonFire);
    }
    if (g_AT >= 98) FinishAttack();
}

void FireRailShot()
{
    // Two rail strikes. The first lane was shown during the telegraph, the second lane is shown for 22 frames after the
    // first strike and is taken from where the player is THEN. White = cannot be absorbed.
    if (g_AT == 1)
    {
        g_BeamHalf = RAIL_HALF_H;
        g_BeamLen = 16;
        g_BeamT = 0;
        g_Beam[0].active = true;
        g_Beam[0].y = g_AFa;
        g_Beam[0].xl = g_RailXl;
        g_Beam[1].active = false;
        GameAudio::Play(GameSound::BossLaserFire);
        PushShake(8, 0.006f);
    }
    if (g_AT == 17)
    {
        g_Beam[0].active = false;
        g_AFb = Clamp(g_PY, -0.62f, 0.62f);
        g_RailXl2 = g_PX;
        GameAudio::Play(GameSound::BossDashWarning);
    }
    if (g_AT == 48) // (the second lane is shown for 31 frames)
    {
        g_BeamHalf = RAIL_HALF_H;
        g_BeamLen = 16;
        g_BeamT = 0;
        g_Beam[0].active = true;
        g_Beam[0].y = g_AFb;
        g_Beam[0].xl = g_RailXl2;

        GameAudio::Play(GameSound::BossLaserFire);
        PushShake(8, 0.006f);
    }
    if (g_AT == 65) g_Beam[0].active = false;
    if (g_AT >= 70)
    {
        FanShot(WeakX() - 0.07f, g_Y, AimAngle(WeakX(), g_Y, g_PX, g_PY), 0.55f, 5, 0.0098f,
                g_APol); // a short fan after the strikes
        GameAudio::Play(GameSound::BossCannonFire);
        FinishAttack();
    }
}

void FireOverloadBeam()
{
    if (g_AT == 1)
    {
        g_BeamHalf = OverloadHalfHeight();
        g_BeamLen = 50;
        g_BeamT = 0;

        g_Beam[0].active = true;
        g_Beam[1].active = TwinBeams();
        GameAudio::Play(GameSound::BossLaserFire);
        PushShake(10, 0.006f);
    }

    TrackBeamLane(0.0008f); // nearly locked: it does not chase the ship for the whole beam
    if (g_AT >= 50) FinishAttack();
}

void FirePolarityStorm()
{
    // The storm comes in BANDS of one colour with a clear gap between them: 26 steps of red rain, a pause, 26 steps of blue ...

    const int block = g_AT / 32;
    const bool inBand = (g_AT % 32) < 26;
    const Polarity pol = (block % 2 == 0) ? g_APol : Opp(g_APol);
    if (g_AT % 4 == 0 && g_AT <= 96 && inBand)
    {
        const bool top = (g_AT / 4) % 2 == 0;
        const float x = RndRange(-0.15f, 0.95f);
        const float heading = (top ? PI * 1.25f : PI * 0.75f) + RndRange(-0.15f, 0.15f);
        Shoot(x, top ? 0.98f : -0.98f, heading, 0.0062f, pol);
    }
    if (g_AT % 16 == 8 && g_AT <= 96 && inBand)
    {
        Shoot(WeakX() - 0.08f, g_Y, AimAngle(WeakX(), g_Y, g_PX, g_PY), 0.0090f, pol);
    }
    if (g_AT % 12 == 6 && g_AT <= 96 && inBand) // ... and from the right edge of the screen: the storm comes from all sides but the ship's
    {
        Shoot(1.02f, RndRange(-0.80f, 0.80f), PI + RndRange(-0.14f, 0.14f), 0.0068f, pol);
    }
    if (g_AT == 1) GameAudio::Play(GameSound::BossCannonFire);
    if (g_AT >= 112) FinishAttack();
}

// Three rings out of the core, the colours alternate 38 frames apart. Every ring has a way through, but it is NOT where the ship stands: it is aimed
// to one side of it (the side changes from ring to ring), so the ship has to move to the gap.

void FireNovaRings()
{
    constexpr int COUNT = 30;
    if (g_AT == 1 || g_AT == 40 || g_AT == 79)
    {
        const int n = (g_AT - 1) / 39;
        const Polarity pol = (n % 2 == 0) ? g_APol : Opp(g_APol);
        const float cx = WeakX() - 0.07f;
        const float cy = g_Y;
        // a wide arc that is centred on the ship, with a gap that is next to the ship (not on it): the way through
        const float aim = AimAngle(cx, cy, g_PX, g_PY);
        constexpr float ARC = TWO_PI * 0.55f;
        const float step = ARC / static_cast<float>(COUNT - 1);
        const int gapAt = (COUNT - 1) / 2 + ((n % 2 == 0) ? 3 : -3);
        for (int i = 0; i < COUNT; ++i)
        {
            if (std::abs(i - gapAt) <= 3) continue; // seven bullets are missing
            Shoot(cx, cy, aim - ARC * 0.5f + step * static_cast<float>(i), 0.0082f, pol);
        }
        SpawnShock(cx, cy, 1.0f, 1.0f, 1.0f, 0.55f, 26);
        PushShake(6, 0.006f);
        GameAudio::Play(GameSound::BossCannonFire);
    }
    if (g_AT >= 104) FinishAttack();
}

// ---- collapse (phase 3) -----------------------------------------------------------
// The core pulls every bolt on the screen in (they slide towards it and are gone in it), then throws two rings out, one of each colour, a moment apart. Each ring has a gap of
// COLLAPSE_GAP bullets; the gap of the first ring is next to the ship on one side, the gap of the second ring on the other side: the ship has to move through both.
// The colour does not help much (half of each ring hurts whatever the ship is): this one is read by place.
constexpr int COLLAPSE_PULL = 34;  // frames of the pull
constexpr int COLLAPSE_COUNT = 30; // bullets of a ring
constexpr int COLLAPSE_GAP = 3;    // ... of which this many are missing (the way through)

void FireCollapse()
{
    const float cx = WeakX() - 0.05f;
    const float cy = g_Y;
    if (g_AT <= COLLAPSE_PULL)
    {
        for (auto& b : g_Bolts)
        {
            if (!b.active) continue;
            const float dx = cx - b.x;
            const float dy = (cy - b.y) * ASPECT;
            const float d = std::sqrt(dx * dx + dy * dy);
            if (d < 0.06f)
            {
                b.active = false;
                continue;
            }
            b.heading = std::atan2(dy, dx);
            b.speed = std::max(b.speed, 0.016f);
            b.homing = false;
            b.flips = false;
        }
        // the pull: rings that close on the core
        if (g_AT % 10 == 1) SpawnShock(cx, cy, 1.0f, 1.0f, 1.0f, 0.45f - 0.30f * static_cast<float>(g_AT) / static_cast<float>(COLLAPSE_PULL), 14);
        if (g_AT == 1) GameAudio::Play(GameSound::BossLaserCharge);
    }
    for (int n = 0; n < 2; ++n)
    {
        if (g_AT != COLLAPSE_PULL + 1 + n * 30) continue;
        const Polarity pol = (n == 0) ? g_APol : Opp(g_APol);
        const float aim = AimAngle(cx, cy, g_PX, g_PY);
        const float step = TWO_PI / static_cast<float>(COLLAPSE_COUNT);
        const int gapAt = (n == 0) ? 2 : COLLAPSE_COUNT - 2 - COLLAPSE_GAP; // a little above the line to the ship, then a little below it
        for (int i = 0; i < COLLAPSE_COUNT; ++i)
        {
            if (i >= gapAt && i < gapAt + COLLAPSE_GAP) continue;
            Shoot(cx, cy, aim + step * (static_cast<float>(i) + 0.5f), 0.0080f, pol);
        }
        SpawnShock(cx, cy, 1.0f, 1.0f, 1.0f, 0.70f, 30);
        PushShake(10, 0.010f);
        GameAudio::Play(GameSound::BossCannonFire);
    }
    if (g_AT >= COLLAPSE_PULL + 30 + 40) FinishAttack();
}

// ---- ram ------------------------------------------------------------------------
bool RamActive()
{
    return g_Id == AtkId::Ram && (g_AState == AtkState::Telegraph || g_AState == AtkState::Fire);
}

float RamHomeX()
{
    return g_Phase == 1 ? BATTLE_X : (g_Phase == 3 ? CORE_BASE_X : HULL_P2_X);
}

// where the lane of the ram is at world x: a line through (g_RamXL, g_AFa)
float RamLaneY(float x)
{
    return g_AFa + g_RamSlope * (x - g_RamXL);
}

int RamHold()
{
    return g_Phase == 3 ? RAM_HOLD_CORE : RAM_HOLD;
}

float RamLaneHalf()
{
    return RAM_LANE_HULL;
}

// the lane follows the ship until RAM_LOCK frames before the charge: what is on the screen then is where the body will go
void TrackRamLane()
{
    if (g_ATimer <= RAM_LOCK) return;
    const float limit = RAM_LANE_LIMIT; // the lane never goes to the very edge: the edge of the screen is the way out
    g_AFa += Clamp(Clamp(g_PY, -limit, limit) - g_AFa, -RAM_CHASE, RAM_CHASE);
    g_RamXL = g_PX;
    // it leans towards the middle: a lane at the top comes down from the middle of the screen, a lane at the bottom up from it
    g_RamSlope = -g_RamM * Clamp(g_AFa / 0.25f, -1.0f, 1.0f);
}

// where the body is during the telegraph (it slides into the lane) and the charge (wind-up, dash, hold, return)
void UpdateRamMotion()
{
    float& x = g_X;
    float& y = g_Y;
    const float home = RamHomeX();
    if (g_AState == AtkState::Telegraph)
    {
        y += (RamLaneY(home) - y) * 0.14f;
        x += (home - x) * 0.10f;
        return;
    }
    const float end = RAM_END_HULL;
    const float windX = home + RAM_WIND_BACK;
    const int hold = RamHold();
    const int t = g_AT;
    if (t <= RAM_WIND)
    {
        x = Lerp(home, windX, EaseOut(static_cast<float>(t) / static_cast<float>(RAM_WIND)));
    }
    else if (t <= RAM_WIND + RAM_DASH)
    {
        const float u = static_cast<float>(t - RAM_WIND) / static_cast<float>(RAM_DASH);
        x = Lerp(windX, end, u * u); // it accelerates all the way
    }
    else if (t <= RAM_WIND + RAM_DASH + hold)
    {
        x = end + 0.006f * std::sin(static_cast<float>(t) * 1.7f); // the hull rattles against the edge
    }
    else
    {
        const float u = Clamp01(static_cast<float>(t - RAM_WIND - RAM_DASH - hold) / static_cast<float>(RAM_BACK));
        x = Lerp(end, home, u * u * (3.0f - 2.0f * u));
    }
    y = RamLaneY(x);
}

void FireRam()
{
    const int hold = RamHold();
    const int tDash = RAM_WIND + 1;
    const int tImpact = RAM_WIND + RAM_DASH + 1;
    const float noseX = g_X - VIS_W * 0.42f;
    const float noseY = g_Y;
    if (g_AT == tDash)
    {
        GameAudio::Play(GameSound::BossLaserFire);
        PushShake(6, 0.005f);
    }
    if (g_AT == tImpact)
    {
        SpawnShock(noseX, noseY, 1.0f, 1.0f, 1.0f, 0.60f, 26);
        BurstSparks(noseX, noseY, 10, 0.020f, 1.0f, 0.85f, 0.45f);
        PushShake(14, 0.012f);
        GameAudio::Play(GameSound::BossCannonBreak);
        FanShot(noseX, noseY, AimAngle(noseX, noseY, g_PX, g_PY), 0.90f, 7, 0.0085f, g_APol); // the net: wherever the ship dodged to
    }
    if (g_Phase == 3 && g_AT == tImpact + 34) // the core answers with the other colour
    {
        FanShot(noseX, noseY, AimAngle(noseX, noseY, g_PX, g_PY), 0.90f, 7, 0.0085f, Opp(g_APol));
        GameAudio::Play(GameSound::BossCannonFire);
    }
    if (g_AT >= RAM_WIND + RAM_DASH + hold + RAM_BACK) FinishAttack();
}

// ---- sweep (phase 2): the hull glides down (or up) the right side of the screen and fires aimed fans from its nose --------------------------------------------
bool SweepActive()
{
    return g_Id == AtkId::Sweep && (g_AState == AtkState::Telegraph || g_AState == AtkState::Fire);
}

void UpdateSweepMotion()
{
    const float side = g_AFa;
    if (g_AState == AtkState::Telegraph)
    {
        g_Y += (side * SWEEP_Y - g_Y) * 0.10f;
        g_X += (HULL_P2_X - 0.12f - g_X) * 0.08f;
        return;
    }
    if (g_AT <= SWEEP_RUN)
    {
        const float u = Clamp01(static_cast<float>(g_AT) / static_cast<float>(SWEEP_RUN));
        const float s = u * u * (3.0f - 2.0f * u);
        g_Y = side * SWEEP_Y * (1.0f - 2.0f * s);
        g_X = Lerp(g_X, SWEEP_X + 0.06f * std::sin(u * PI), 0.12f);
    }
    else
    {
        g_Y = Lerp(g_Y, 0.0f, 0.12f);
        g_X = Lerp(g_X, HULL_P2_X, 0.10f);
    }
}

void FireSweep()
{
    if (g_AT == 1)
    {
        GameAudio::Play(GameSound::BossLaserFire);
        PushShake(6, 0.005f);
    }
    // one colour for the first half, a gap long enough to switch, the other colour for the second half
    if (g_AT <= SWEEP_RUN && g_AT % 10 == 2 && !(g_AT > 40 && g_AT < 58))
    {
        float mx, my;
        BodyTip(mx, my);
        const Polarity pol = (g_AT < SWEEP_RUN / 2) ? g_APol : Opp(g_APol);
        FanShot(mx, my, AimAngle(mx, my, g_PX, g_PY), 0.34f, 3, 0.0105f, pol);
        MuzzleFlash(mx, my, pol);
        if (g_AT % 20 == 2) GameAudio::Play(GameSound::BossCannonFire);
    }
    if (g_AT >= SWEEP_RUN + SWEEP_BACK) FinishAttack();
}
} // namespace BossInternal
