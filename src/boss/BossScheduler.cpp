// Which attack comes next, and when: the bag of combos, the overload after every round, the telegraph / fire / break clock, and how an overload is broken.
#include "boss/BossInternal.h"
#include "core/Rng.h"
#include "rogue/Modules.h"
#include "core/GameAudio.h"
#include <algorithm>
#include <cmath>

namespace BossInternal
{
// The OVERLOAD is the boss's own move (no other enemy has one): it comes after a ROUND of attacks - two combos - every time, never at random
// (about once in 15 seconds of the fight).
constexpr int OVERLOAD_EVERY = 4;      // attacks of a round, between two overloads (phase 2 with both gunboats: two turns of each gunboat)
constexpr float RAM_SLANT_MIN = 0.10f; // a ram leans (its lane is a slanted line through the ship): the steepest slope is chosen between these two ...
constexpr float RAM_SLANT_MAX = 0.24f; // ... and it always leans towards the middle of the screen, so the body does not start far outside it

// The colours of one attack never meet in the same place at the same time: a colour holds long enough to switch to it (the switch locks for 18 frames)
// and to move, and a change of colour is announced by the muzzle first.
// Beams: after a beam attack (the rail shot or the overload) the next beam waits for at least this many other attacks (phase 3 asks for more
// than the others), and phase 3 takes a breath of BEAM_BREATH frames after each one.
constexpr int BEAM_SPACING = 1;
constexpr int BEAM_SPACING_P3 = 2;
constexpr int BEAM_BREATH = 26;
constexpr int HEAVY_BREATH = 14; // phase 3: the rest after a heavy attack (the rings of NOVA, the COLLAPSE)
int g_AStep = 0;
int g_SinceBeam = 99; // attacks since the last beam attack (the rail shot or the overload)
AtkId g_Bag[8]{};
int g_BagSize = 0;
int g_BagPos = 0;

// ------------------------------------------------------------------ attack tables
// An overload that goes off with all its plates takes this share of the maximum HP of the ship (a bit less than a third of it): AEGIS stops the beam, BACKUP CORE and the healing are what
// carry the ship through a failure. (The piercing beam does not make the ship invulnerable.)
int OverloadDamage(float rate)
{
    return std::max(1, static_cast<int>(std::lround(static_cast<float>(Mod::MaxHp()) * rate)));
}

// what a hit takes away: phase 3 hits harder
int ScaledHit(int damage, float phase3Mul)
{
    return g_Phase >= 3 ? static_cast<int>(std::lround(static_cast<float>(damage) * phase3Mul)) : damage;
}

const char* AtkName(int id)
{
    static const char* const NAMES[] = {"none",      "twin_burst",    "polarity_fan",   "color_lanes", "cross_wall", "comb_sweep", "double_spiral", "prism_ring",
                                        "rail_shot", "overload_beam", "polarity_storm", "nova_rings",  "ram",        "sweep",      "collapse"};
    return (id >= 0 && id < static_cast<int>(sizeof(NAMES) / sizeof(NAMES[0]))) ? NAMES[id] : "boss";
}

int TelegraphFrames(AtkId id)
{
    switch (id)
    {
    case AtkId::TwinBurst:
        return 26;
    case AtkId::PolarityFan:
        return 30;
    case AtkId::ColorHelix:
        return 40;
    case AtkId::SplitBloom:
        return 36;
    case AtkId::Ram:
        return 60;
    case AtkId::Sweep:
        return 40;
    case AtkId::DoubleSpiral:
        return 30;
    case AtkId::PrismRing:
        return 38;
    case AtkId::RailShot:
        return 34;
    case AtkId::OverloadBeam:
        return Balance::OVERLOAD_CHARGE_FRAMES;
    case AtkId::PolarityStorm:
    case AtkId::CombSweep:
        return 34;
    case AtkId::NovaRings:
        return 42;
    case AtkId::Collapse:
        return 46;
    default:
        return 30;
    }
}

int IdleFrames()
{
    // The pauses between two attacks are short on purpose (the log of the player said the fight was too calm): one attack is hardly over when the next one is lit.
    float base = 13.0f;
    if (g_Phase == 1)
    {
        base = (13.0f - 4.0f * (1.0f - g_P1Hp / P1_HP)) * 0.75f;
    }
    else if (g_Phase == 2)
    {
        base = 11.0f * 0.75f;
    }
    else
    {
        // the rhythm of phase 3 is pressure, rest, pressure: the pauses are short, but they are pauses. The heavy attacks add their own rest (FinishAttack).
        base = 13.0f - 5.0f * P3Heat();
        return static_cast<int>((base + static_cast<float>(Rng::Next() % 6)) * 0.85f);
    }
    return static_cast<int>(base) + Rng::Next() % 6;
}

// the attacks that fill the screen or ask for the most (phase 3 never runs two of them one after the other: it takes a longer breath after each, see FinishAttack)
bool IsHeavyAttack(AtkId id)
{
    return id == AtkId::Collapse || id == AtkId::NovaRings || id == AtkId::OverloadBeam;
}

// The bag holds COMBOS: two attacks that belong together (the first one pushes the ship to a place or a colour, the second one punishes it). The order of the
// three combos of a phase is shuffled, and the combo that ended the last bag does not open the next one.
void FillBag()
{
    struct Combo
    {
        AtkId a, b;
    };
    static const Combo p1[4] = {
        {AtkId::ColorHelix, AtkId::SplitBloom}, {AtkId::PolarityFan, AtkId::CombSweep}, {AtkId::TwinBurst, AtkId::Ram}, {AtkId::PolarityStorm, AtkId::PolarityFan}};
    static const Combo p2[4] = {{AtkId::Ram, AtkId::PolarityStorm}, {AtkId::Sweep, AtkId::DoubleSpiral}, {AtkId::Ram, AtkId::NovaRings}, {AtkId::Sweep, AtkId::PolarityStorm}};
    static const Combo p3[3] = {{AtkId::DoubleSpiral, AtkId::RailShot}, {AtkId::PrismRing, AtkId::Collapse}, {AtkId::NovaRings, AtkId::Ram}};
    const Combo* src = g_Phase == 1 ? p1 : (g_Phase == 2 ? p2 : p3);
    const int count = g_Phase == 3 ? 3 : 4;
    int order[4] = {0, 1, 2, 3};
    // shuffle until the order is fit: the combo that ended the last bag does not open this one, the first attack is not the one that has just run, and
    // no attack runs twice in a row where two combos meet (the end of one is the start of the next)
    for (int attempt = 0; attempt < 40; ++attempt)
    {
        for (int i = count - 1; i > 0; --i)
            std::swap(order[i], order[Rng::Next() % (i + 1)]);
        bool fit = order[0] != g_LastCombo && src[order[0]].a != g_LastId;
        if (g_Phase >= 3 && IsHeavyAttack(g_LastId) && IsHeavyAttack(src[order[0]].a)) fit = false;
        for (int i = 0; i + 1 < count && fit; ++i)
        {
            fit = src[order[i]].b != src[order[i + 1]].a;
            // (a heavy attack never meets another one where two combos join)
            if (g_Phase >= 3 && IsHeavyAttack(src[order[i]].b) && IsHeavyAttack(src[order[i + 1]].a)) fit = false;
        }
        if (fit) break;
    }
    g_LastCombo = order[count - 1];
    g_BagSize = count * 2;
    for (int i = 0, slot = 0; i < count; ++i, slot += 2)
    {
        g_Bag[slot] = src[order[i]].a;
        g_Bag[slot + 1] = src[order[i]].b;
    }
    g_BagPos = 0;
    g_BagPhase = g_Phase;
}

bool IsBeamAttack(AtkId id)
{
    return id == AtkId::RailShot || id == AtkId::OverloadBeam;
}

// may a beam attack (the rail shot, the overload) start now? Not before BEAM_SPACING (phase 3: BEAM_SPACING_P3) other attacks have passed since the last one
bool BodyBeamBusy()
{
    return ((g_Id == AtkId::RailShot || g_Id == AtkId::OverloadBeam) && g_AState != AtkState::Idle) || g_Beam[0].active || g_Beam[1].active;
}

// the rail shot (it is in the bag of attacks): not while a laser is up or about to start or has just been, nor while a volley of needles is announced
bool BeamAllowed()
{
    return g_SinceBeam >= (g_Phase >= 3 ? BEAM_SPACING_P3 : BEAM_SPACING) && g_Laser.state == 0 && g_BeamQuiet <= 0 && g_WhiteWarn == 0 && !DroneLaserSoon();
}

// the overload (it comes on a count, every OVERLOAD_EVERY attacks: it is what the player breaks, so it must not be starved): only not while a laser is up. A laser that is
// about to start, or a volley that is announced, give way to it (the drones are silent while it charges: the announcement is called off, the laser waits).
bool OverloadAllowed()
{
    return g_SinceBeam >= (g_Phase >= 3 ? BEAM_SPACING_P3 : BEAM_SPACING) && g_Laser.state == 0;
}

AtkId NextFromBag()
{
    if (g_BagPhase != g_Phase || g_BagPos >= g_BagSize) FillBag();
    if (!BeamAllowed() && IsBeamAttack(g_Bag[g_BagPos]))
    {
        // a beam is next but it is too soon after the last one: the next attack of the bag that is not a beam (and is not the one that has just run) goes first ...
        for (int j = g_BagPos + 1; j < g_BagSize; ++j)
        {
            if (!IsBeamAttack(g_Bag[j]) && g_Bag[j] != g_LastId)
            {
                std::swap(g_Bag[g_BagPos], g_Bag[j]);
                return g_Bag[g_BagPos++];
            }
        }
        // ... and when the bag has none left, a filler takes the place (not the last attack, not the one that follows); the beam stays in the bag
        static const AtkId FILLERS[4] = {AtkId::NovaRings, AtkId::PrismRing, AtkId::Ram, AtkId::DoubleSpiral};
        for (AtkId filler : FILLERS)
        {
            if (filler != g_LastId && filler != g_Bag[g_BagPos]) return filler;
        }
        return AtkId::NovaRings;
    }
    return g_Bag[g_BagPos++];
}

void ResetScheduler(int idleFrames)
{
    g_AState = AtkState::Idle;
    g_Id = AtkId::None;
    g_ATimer = idleFrames;
    g_AT = 0;
    g_AStep = 0;
    g_AttackCount = 0;
    g_SinceBeam = 0; // (a new phase, or a new start: the first beam comes after a few other attacks)
    g_BagPos = g_BagSize = 0;
    g_Beam[0].active = g_Beam[1].active = false;
}

void BeginAttack(AtkId id)
{
    g_Id = id;
    if (id == AtkId::OverloadBeam)
    {
        ++g_StatOverloads;
        for (int i = 0; i < Balance::OVERLOAD_PLATES; ++i)
        {
            g_PlateHp[i] = Balance::OVERLOAD_PLATE_HP;
            g_PlateFlash[i] = 0;
        }
        PushShake(Shake::Tick);
    }
    g_AState = AtkState::Telegraph;
    g_ATimer = TelegraphFrames(id);
    g_AT = 0;
    g_AStep = 0;
    g_AFa = g_AFb = 0.0f;
    g_APol = (Rng::Next() % 2 == 0) ? Polarity::Red : Polarity::Blue;

    switch (id)
    {
    case AtkId::RailShot:
        g_AFa = Clamp(g_PY, -0.62f, 0.62f);
        g_RailXl = g_PX;
        GameAudio::Play(GameSound::BossDashWarning);
        break;
    case AtkId::ColorHelix:
    case AtkId::SplitBloom:
        GameAudio::Play(GameSound::BossCannonCharge);
        break;
    case AtkId::OverloadBeam:
        g_Beam[0].y = Clamp(g_PY, -0.62f, 0.62f);
        TrackBeamLane(0.0f, true);
        GameAudio::Play(GameSound::OverloadAlarm); // (the alarm: what the player has to break; not the charge of a laser)
        break;
    case AtkId::PrismRing:
    case AtkId::NovaRings:
        GameAudio::Play(GameSound::BossLaserCharge);
        break;
    case AtkId::CombSweep:
        g_AFa = RndRange(0.0f, TWO_PI); // where in its swing the comb starts
        GameAudio::Play(GameSound::BossCannonCharge);
        break;
    case AtkId::Ram:
        g_AFa = Clamp(g_Y, -RAM_LANE_LIMIT, RAM_LANE_LIMIT); // the lane starts where the body is and then follows the ship
        g_RamM = (Rng::Next() % 100 < 55) ? RndRange(RAM_SLANT_MIN, RAM_SLANT_MAX) : 0.0f;
        g_RamXL = g_PX;
        g_RamSlope = 0.0f;
        GameAudio::Play(GameSound::BossDashWarning);
        break;
    case AtkId::Collapse:
        GameAudio::Play(GameSound::BossLaserCharge);
        break;
    case AtkId::Sweep:
        g_AFa = (Rng::Next() % 2 == 0) ? 1.0f : -1.0f; // +1: from the top to the bottom
        GameAudio::Play(GameSound::BossDashWarning);
        break;
    default:
        GameAudio::Play(GameSound::BossCannonCharge);
        break;
    }
}

void StartVent()
{
    g_AState = AtkState::Vent;
    g_ATimer = VENT_FRAMES;
    g_Vent = VENT_FRAMES;
    g_AttackCount = 0;
    g_Id = AtkId::None;
    g_SinceBeam = 0;
    g_Beam[0].active = g_Beam[1].active = false;
}

// The stagger, step by step: the charge that has nowhere to go goes off inside the hull and tears a piece out of it, the lights are out and the hull hangs there, and in the end the
// engines catch again. All of it lies inside the window in which the boss resists nothing.
void UpdateStagger()
{
    const int age = VENT_FRAMES - g_ATimer;
    float x, y;
    if (age == VENT_BACKFIRE)
    {
        HullPoint(0.24f, 0.5f, x, y); // (the rail gun is still out)
        GameEffect::SpawnExplosion(x, y, 0.15f);
        BurstSparks(x, y, 12, 0.026f, 1.0f, 0.80f, 0.45f);
        BurstShards(x, y, 10, 0.024f, 0.08f);
        g_RailExt = 0.0f;
        g_X += 0.045f; // thrown back
        TearNext();
        BreakRing(g_RingBroken + 2);
        PushShake(Shake::Blow);
        GameAudio::Play(GameSound::BossCannonBreak);
    }
    if (age == 22) GameAudio::Play(GameSound::BossVent);
    if (age > 14 && g_ATimer > VENT_RESTART && age % 13 == 0) // sparks out of the dead hull
    {
        HullPoint(RndRange(0.30f, 0.90f), RndRange(0.36f, 0.64f), x, y);
        BurstSparks(x, y, 4, 0.013f, 1.0f, 0.85f, 0.55f);
    }
    if (g_ATimer == VENT_RESTART)
    {
        for (float v : NOZZLE_V)
        {
            HullPoint(NOZZLE_U, v, x, y);
            SpawnShock(x, y, 0.90f, 0.94f, 1.0f, 0.24f, 20);
        }
        GameAudio::Play(GameSound::BossRestart);
    }
}

// a plate comes apart: its two halves fly off
void ShatterPlate(int i)
{
    float x, y, angle;
    PlatePoint(i, x, y, angle);
    for (int half = -1; half <= 1; half += 2)
    {
        const float side = static_cast<float>(half);
        LoosePart* part = NewLoose(LOOSE_PLATE, 0.0f, 0.0f, -0.010f - 0.004f * RndRange(0.0f, 1.0f), side * 0.012f + std::sin(angle) * 0.010f, side * RndRange(0.10f, 0.22f), 34);
        if (part == nullptr) return;
        part->x = part->prevX = x - std::sin(angle) * side * 0.026f;
        part->y = part->prevY = y + std::cos(angle) * side * 0.026f / ASPECT;
        part->rot = part->prevRot = angle + PI * 0.5f;
    }
    g_X += 0.008f; // (the hull feels it)
}

void FinishAttack()
{
    const AtkId finished = g_Id;
    g_LastId = finished;
    g_Id = AtkId::None;
    g_Beam[0].active = g_Beam[1].active = false;
    const bool finisher = (finished == AtkId::OverloadBeam);
    if (finisher)
    {
        Mod::LogEvent("overload", "boss_fired");
        g_AttackCount = 0; // the overload went off: the next combo starts, the finisher is not one of the attacks of a combo
    }
    else
    {
        ++g_AttackCount;
    }
    if (IsBeamAttack(finished))
        g_SinceBeam = 0;
    else if (g_SinceBeam < 99)
        ++g_SinceBeam;
    g_AState = AtkState::Idle;
    // after a beam the boss takes a breath (phase 3 a longer one): the ship gets the time to come back, to switch and to see the next question
    g_ATimer = IdleFrames() + (finisher ? 26 : 0) + (IsBeamAttack(finished) && g_Phase >= 3 ? BEAM_BREATH : 0);
    if (g_Phase >= 3 && !finisher && IsHeavyAttack(finished)) g_ATimer += HEAVY_BREATH; // (the overload has its own, longer rest)
}

// Is the overload charging, so that it can be broken?
bool Interruptible()
{
    return g_State == State::Battle && g_AState == AtkState::Telegraph && g_Id == AtkId::OverloadBeam;
}

// The last plate is gone while the overload charged (shot down, or all at once by a piercing beam on the weak point): the finisher is cancelled, the boss is staggered, and what it had fired becomes energy.
void BreakOverload(float hx, float hy)
{
    ++g_StatBreaks;
    Mod::LogEvent("overload", "boss_break");
    g_LastId = g_Id;
    for (int i = 0; i < Balance::OVERLOAD_PLATES; ++i) // (a piercing beam takes all that still stand at once)
    {
        if (g_PlateHp[i] > 0.0f) ShatterPlate(i);
        g_PlateHp[i] = 0.0f;
    }
    StartVent(); // the window: VENT_FRAMES without resistance (it also clears the finisher and the beams)
    ConvertBoltsToMotes();
    SpawnShock(hx, hy, 1.0f, 1.0f, 1.0f, 0.95f, 40);
    SpawnShock(hx, hy, GameColor::GOLD.r, GameColor::GOLD.g, GameColor::GOLD.b, 0.55f, 30);
    BurstShards(hx, hy, 18, 0.026f, 0.10f);
    PushShake(Shake::Heavy);
    g_HitStopRequest = std::max(g_HitStopRequest, 10);
    GameAudio::Play(GameSound::OverloadBreak);
}

// ---- the plates
int PlatesLeft()
{
    int left = 0;
    for (float hp : g_PlateHp)
        left += hp > 0.0f ? 1 : 0;
    return left;
}

// how much of the beam the plates that still stand are worth: 1 = all of it
float OverloadShare()
{
    return static_cast<float>(PlatesLeft()) / static_cast<float>(Balance::OVERLOAD_PLATES);
}

float OverloadHalfHeight()
{
    return BEAM_HALF_H * (Balance::OVERLOAD_THIN + (1.0f - Balance::OVERLOAD_THIN) * OverloadShare());
}

// where a plate stands: on an arc in front of the weak point, from the top to the bottom. They come out of the wings one after the other and lock in their places.
void PlatePoint(int i, float& x, float& y, float& angle)
{
    const float age = static_cast<float>(TelegraphFrames(AtkId::OverloadBeam) - g_ATimer);
    const float radius = 0.185f + 0.16f * (1.0f - EaseOut(Clamp01((age - static_cast<float>(i * PLATE_STEP)) / static_cast<float>(PLATE_LOCK))));
    angle = PI + (static_cast<float>(i) - 0.5f * static_cast<float>(Balance::OVERLOAD_PLATES - 1)) * 0.62f;
    x = WeakX() + std::cos(angle) * radius;
    y = g_Y + std::sin(angle) * radius / ASPECT;
}

// A shot has hit the hull at the height hy while the overload charges: the plate next to it takes the damage, and what is left over goes on to the next one.
void HitPlates(float amount, float hy)
{
    if (!Interruptible()) return;
    amount *= Mod::PlateFactor();
    while (amount > 0.0f)
    {
        int near = -1;
        float nearX = 0.0f, nearY = 0.0f, best = 9.0f;
        for (int i = 0; i < Balance::OVERLOAD_PLATES; ++i)
        {
            float x, y, angle;
            PlatePoint(i, x, y, angle);
            if (g_PlateHp[i] <= 0.0f || std::fabs(y - hy) >= best) continue;
            best = std::fabs(y - hy);
            near = i;
            nearX = x;
            nearY = y;
        }
        if (near < 0) return;
        const float taken = std::min(amount, g_PlateHp[near]);
        amount -= taken;
        g_PlateHp[near] -= taken;
        g_PlateFlash[near] = 5;
        if (g_PlateHp[near] > 0.001f)
        {
            BurstSparks(nearX, nearY, 2, 0.012f, 1.0f, 0.90f, 0.60f);
            return;
        }
        ShatterPlate(near);
        g_PlateHp[near] = 0.0f;
        if (PlatesLeft() == 0)
        {
            BreakOverload(nearX, nearY);
            return;
        }
        BurstShards(nearX, nearY, 7, 0.018f, 0.06f);
        SpawnShock(nearX, nearY, GameColor::GOLD.r, GameColor::GOLD.g, GameColor::GOLD.b, 0.26f, 18);
        PushShake(Shake::Tick);
        GameAudio::PlayStep(GameSound::PlateBreak, Balance::OVERLOAD_PLATES - 1 - PlatesLeft()); // (every plate a note higher: the last one is near)
    }
}

void ChooseNextAttack()
{
    if (g_Phase == 1)
    {
        if (g_AttackCount >= OVERLOAD_EVERY && OverloadAllowed())
        {
            BeginAttack(AtkId::OverloadBeam);
            return;
        }
        BeginAttack(NextFromBag());
        return;
    }
    if (g_Dying) // the end: no more overloads, the core rams, collapses and fires rings without a pause
    {
        // (the two heavy attacks are never next to each other: the ram is between them)
        static const AtkId FINALE[4] = {AtkId::Ram, AtkId::Collapse, AtkId::Ram, AtkId::NovaRings};
        BeginAttack(FINALE[g_AttackCount % 4]);
        return;
    }
    // (too soon after a beam, or right after a heavy attack: the overload is due, it waits for its turn)
    if (g_AttackCount >= OVERLOAD_EVERY && OverloadAllowed() && !IsHeavyAttack(g_LastId))
    {
        BeginAttack(AtkId::OverloadBeam);
        return;
    }
    BeginAttack(NextFromBag());
}

void FireTick()
{
    switch (g_Id)
    {
    case AtkId::Ram:
        FireRam();
        break;
    case AtkId::Sweep:
        FireSweep();
        break;
    case AtkId::TwinBurst:
        FireTwinBurst();
        break;
    case AtkId::PolarityFan:
        FirePolarityFan();
        break;
    case AtkId::ColorHelix:
        FireColorHelix();
        break;
    case AtkId::SplitBloom:
        FireSplitBloom();
        break;
    case AtkId::DoubleSpiral:
        FireDoubleSpiral();
        break;
    case AtkId::PrismRing:
        FirePrismRing();
        break;
    case AtkId::RailShot:
        FireRailShot();
        break;
    case AtkId::OverloadBeam:
        FireOverloadBeam();
        break;
    case AtkId::PolarityStorm:
        FirePolarityStorm();
        break;
    case AtkId::CombSweep:
        FireCombSweep();
        break;
    case AtkId::NovaRings:
        FireNovaRings();
        break;
    case AtkId::Collapse:
        FireCollapse();
        break;
    default:
        FinishAttack();
        break;
    }
}

void TickScheduler()
{
    switch (g_AState)
    {
    case AtkState::Idle:
        if (--g_ATimer <= 0) ChooseNextAttack();
        break;
    case AtkState::Telegraph:
    {
        if (g_Id == AtkId::OverloadBeam) TrackBeamLane(0.0045f, true); // the lane follows the ship while the beam charges
        if (g_Id == AtkId::Ram) TrackRamLane();
        if (--g_ATimer <= 0)
        {
            g_AState = AtkState::Fire;
            g_AT = 0;
            g_AStep = 0;
        }
        break;
    }
    case AtkState::Fire:
        ++g_AT;
        FireTick();
        break;
    case AtkState::Vent:
        UpdateStagger();
        if (g_Phase == 1 && g_ATimer % 6 == 0)
        {
            SpawnDebris(WeakX(), g_Y + 0.05f, 2, RndRange(-0.002f, 0.001f), 0.004f, 0.06f, 28.0f, GameColor::GOLD.r, GameColor::GOLD.g, GameColor::GOLD.b, 0.0f);
            SpawnDebris(WeakX(), g_Y - 0.05f, 2, RndRange(-0.002f, 0.001f), -0.004f, 0.06f, 28.0f, GameColor::GOLD.r, GameColor::GOLD.g, GameColor::GOLD.b, 0.0f);
        }
        if (g_Phase == 3 && g_ATimer % 6 == 0)
        {
            SpawnDebris(WeakX(), g_Y, 2, RndRange(-0.003f, 0.003f), RndRange(-0.006f, 0.006f), 0.07f, 28.0f, GameColor::GOLD.r, GameColor::GOLD.g, GameColor::GOLD.b, 0.0f);
        }
        if (--g_ATimer <= 0)
        {
            g_AState = AtkState::Idle;
            g_ATimer = IdleFrames();
        }
        break;
    }
}
} // namespace BossInternal
