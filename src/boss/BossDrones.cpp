// The two drones of phase 2 and 3: where they hover, how they are shot down and come back, their fans, needles and the laser.
#include "boss/BossInternal.h"
#include "rogue/Modules.h"
#include "game/GameEffect.h"
#include "core/GameAudio.h"
#include <algorithm>
#include <cmath>

namespace BossInternal
{
// ---- the drones. The two turrets of the hull leave it at the start of phase 2 and stay to the end of the fight; they are the same machines in phase 2 and 3:
//   drone 0 (red / blue) fires fans of bullets of one colour, the next fan of the other colour: they can be absorbed
//   drone 1 (white)      fires white needles and, every few volleys, a slanted white laser: both can only be dodged
// A drone that is shot down comes back after DRONE_RESPAWN frames. They do not fire while the boss charges an overload (the overload is the one thing to read then).
// In phase 3 the drones hold the SHELL of the core: the core can be hurt only while both drones are down, while it charges an overload (the shell opens for the
// beam to come out), while it is staggered by a broken overload, and once it is DYING (under DYING_RATE of its life: the shell is gone, the drones go wild).
constexpr float DRONE_HP_P[2] = {60.0f, 45.0f}; // phase 2 / phase 3: the life of a drone ...
constexpr int COLOUR_PERIOD[2] = {144, 96};     // drone 0: frames between two fans ...
constexpr int COLOUR_COUNT[2] = {5, 7};         // ... the bullets of a fan
constexpr int WHITE_PERIOD[2] = {150, 110};     // drone 1: frames between two volleys of needles ...
constexpr int LASER_EVERY[2] = {4, 3};          // ... every this many volleys a laser instead ...
constexpr int WHITE_DEFER_MAX = 90;
constexpr int WHITE_HOLD_MAX = 45;
constexpr int BEAM_QUIET = 40;
constexpr float SHIP_HIT_DX = 20.0f * POD_KX;

// phase 1 / entering: the two ship slots sit in the turret rings (they only carry flash / charge values then)
// where a drone stands: phase 2 at the left of the hull (above and below), phase 3 around the core
void DroneHome(int i, float& x, float& y)
{
    const float t = static_cast<float>(g_Tick);
    if (g_Phase >= 3)
    {
        // they hover in front of the core (left of the hull, where the ship can reach them), one above it and one below it, and weave a little
        const float a = t * 0.025f + static_cast<float>(i) * PI;
        x = CORE_BASE_X - 0.30f + std::cos(a) * 0.05f; // (not on the hull: they do not ride along when the core rams)
        y = Clamp(g_Y + (i == 0 ? 0.40f : -0.40f) + std::sin(a) * 0.07f, -0.76f, 0.76f);
        return;
    }
    x = POD_X + 0.025f * std::sin(t * 0.021f + static_cast<float>(i) * 2.0f);
    y = (i == 0 ? POD_Y : -POD_Y) + 0.07f * std::sin(t * (0.020f - 0.003f * static_cast<float>(i)) + static_cast<float>(i) * 1.9f);
}

void SyncShipsToBody()
{
    for (int i = 0; i < 2; ++i)
    {
        TurretPoint(i, g_Ship[i].x, g_Ship[i].y);
    }
}

float ShipHitX(int i)
{
    return g_Ship[i].x + SHIP_HIT_DX;
}

int ShipsAlive()
{
    return (g_Ship[0].alive ? 1 : 0) + (g_Ship[1].alive ? 1 : 0);
}

// the white drone is about to start its laser (it is its turn, and the timer is nearly out): the hull keeps its beams for after it
bool DroneLaserSoon()
{
    if (g_Phase < 2 || !g_Ship[1].alive) return false;
    const int k = g_Phase >= 3 ? 1 : 0;
    const Ship& s = g_Ship[1];
    return s.volley % LASER_EVERY[k] == LASER_EVERY[k] - 1 && s.fireTimer <= 45;
}

float DroneHp()
{
    return DRONE_HP_P[g_Phase >= 3 ? 1 : 0];
}

// a drone is shot down: it falls apart and comes back after DRONE_RESPAWN frames (the drones of phase 3 come back faster)
void KillShip(int i)
{
    Ship& s = g_Ship[i];
    s.alive = false;
    s.hp = 0.0f;
    s.respawn = DRONE_RESPAWN[g_Phase >= 3 ? 1 : 0];
    GameEffect::SpawnExplosion(s.x, s.y, 0.20f);
    // (the colour drone breaks in its colour, the white one in white)
    BurstShards(s.x, s.y, 16, 0.022f, 0.10f, i == 0 ? GameEffect::TintOf(s.polarity) : GameEffect::CrystalTint::White);
    float r, g, b;
    if (i == 0)
        Colour(s.polarity, r, g, b);
    else
        r = g = b = 1.0f;
    SpawnShock(s.x, s.y, r, g, b, 0.80f, 46);
    GameAudio::Play(GameSound::BossCannonBreak);
    PushShake(Shake::Blow);
    g_HitStopRequest = std::max(g_HitStopRequest, 4);
    if (i == 1 && g_Laser.state != 0) g_Laser.state = 0;      // (a laser that was being shown dies with its drone)
    if (i == 1) g_WhiteWarn = g_WhiteHold = g_WhiteDefer = 0; // (... and so does a volley that was announced)
    // Phase 3: a drone that is down waits for the other one (its timer stands still while the other one is up), so the two can never take turns and keep the
    // shell closed for good. When the second one goes down, both come back TOGETHER after CORE_WINDOW: the core is open for that long.
    Ship& other = g_Ship[1 - i];
    if (g_Phase >= 3 && !other.alive)
    {
        s.respawn = CORE_WINDOW;
        other.respawn = CORE_WINDOW;
    }
    else if (!other.alive)
    {
        other.respawn = std::max(other.respawn, CORE_WINDOW);
    }
    Mod::LogEvent("drone_down", i == 0 ? "colour" : "white");
}

void ReviveShip(int i)
{
    Ship& s = g_Ship[i];
    s.alive = true;
    s.hp = s.maxHp = DroneHp();
    s.respawn = 0;
    s.fireTimer = 60 + 20 * i;
    s.flash = 0;
    float r, g, b;
    if (i == 0)
        Colour(s.polarity, r, g, b);
    else
        r = g = b = 1.0f;
    SpawnShock(s.x, s.y, r, g, b, 0.50f, 30);
    GameAudio::Play(GameSound::BossSwap);
}

// the white laser of drone 1: a line from the drone, in the direction that the warning showed
float LaserDistance(float px, float py)
{
    const float dx = px - g_Laser.x0;
    const float dy = (py - g_Laser.y0) * ASPECT;
    const float c = std::cos(g_Laser.heading), s = std::sin(g_Laser.heading);
    if (dx * c + dy * s < 0.0f) return 9.0f; // (behind the drone)
    return std::fabs(-dx * s + dy * c);
}

void UpdateDroneLaser()
{
    if (g_Laser.state == 0) return;
    ++g_Laser.t;
    const int k = g_Phase >= 3 ? 1 : 0;
    Ship& s = g_Ship[1];
    if (g_Laser.state == 1)
    {
        g_Laser.x0 = s.x - 0.05f;
        g_Laser.y0 = s.y;
        if (g_Laser.t < LASER_WARN[k] - 12) // it follows the ship, then it is locked for the last 12 frames
        {
            const float target = AimAngle(g_Laser.x0, g_Laser.y0, g_PX, g_PY);
            g_Laser.heading += Clamp(NormalizeAngle(target - g_Laser.heading), -0.04f, 0.04f);
        }
        if (g_Laser.t >= LASER_WARN[k])
        {
            g_Laser.state = 2;
            g_Laser.t = 0;
            GameAudio::Play(GameSound::BossLaserFire);
            PushShake(Shake::Tick);
        }
        return;
    }
    if (g_Laser.t >= LASER_FIRE) g_Laser.state = 0;
}

// The drones on their own: the scheduler of the attacks does not know them. They move to their places, fire on their own timers, and come back after they are shot down.
void UpdateDrones()
{
    if (g_Phase < 2) return;
    const int k = g_Phase >= 3 ? 1 : 0;
    const bool hold = g_State != State::Battle || (g_AState == AtkState::Telegraph && g_Id == AtkId::OverloadBeam); // (they are silent while the overload charges)
    const bool frenzy = g_Frenzy > 0;
    if (g_Frenzy > 0) --g_Frenzy;
    if (g_ShellFlash > 0) --g_ShellFlash;
    if (BodyBeamBusy() || g_Laser.state != 0)
        g_BeamQuiet = BEAM_QUIET; // (the beams and the laser keep their distance from each other)
    else if (g_BeamQuiet > 0)
        --g_BeamQuiet;
    UpdateRail();
    for (int i = 0; i < 2; ++i)
    {
        Ship& s = g_Ship[i];
        float tx, ty;
        DroneHome(i, tx, ty);
        if (!s.alive)
        {
            s.y += (i == 0 ? 1.0f : -1.0f) * 0.0006f; // the wreck drifts away ...
            s.x += 0.0008f;
            const bool waits = g_Phase >= 3 && !g_Dying && g_Ship[1 - i].alive; // (phase 3: a drone that is down waits until the other one is down too)
            if (g_State == State::Battle && !waits && --s.respawn <= 0)         // ... and a new drone flies in from its place
            {
                s.x = 1.30f; // (a new drone is called in from beyond the right edge, like the first ones)
                s.y = ty;
                ReviveShip(i);
            }
            continue;
        }
        s.x += (tx - s.x) * 0.10f;
        s.y += (ty - s.y) * 0.10f;
        s.y = Clamp(s.y, -0.78f, 0.78f);
        if (hold)
        {
            if (i == 1 && g_WhiteWarn > 0) // (the overload charges: a volley that was announced is called off, the next one comes later)
            {
                g_WhiteWarn = 0;
                g_WhiteHold = 0;
                s.fireTimer = 40;
            }
            continue;
        }
        if (i == 1 && g_WhiteWarn > 0)
        {
            ++g_WhiteWarn;
            if (s.fireTimer > 12 && g_WhiteHold == 0) // the lines follow the ship, and are locked for the last 12 frames
            {
                const float target = AimAngle(s.x - 0.07f, s.y, g_PX, g_PY);
                g_WhiteAim += Clamp(NormalizeAngle(target - g_WhiteAim), -0.05f, 0.05f);
            }
        }
        if (--s.fireTimer > 0) continue;
        const float mx = s.x - 0.07f;
        const float my = s.y;
        const float aim = AimAngle(mx, my, g_PX, g_PY);
        if (i == 0)
        {
            // a fan of one colour, the next one of the other colour
            const Polarity pol = (s.volley % 2 == 0) ? Polarity::Red : Polarity::Blue;
            s.polarity = Opp(pol); // (the glow of the drone shows the colour of the NEXT fan)
            FanShot(mx, my, aim, 0.55f + 0.05f * static_cast<float>(k), COLOUR_COUNT[k], 0.0090f + 0.0010f * static_cast<float>(k), pol);
            MuzzleFlash(mx, my, pol);
            s.fireTimer = COLOUR_PERIOD[k] / (frenzy ? 2 : 1);
        }
        else
        {
            const bool laserDue = s.volley % LASER_EVERY[k] == LASER_EVERY[k] - 1;
            if (laserDue)
            {
                // ONE laser at a time: not while the hull charges or fires a beam (or rams), not while a laser is up, not just after one
                const bool ramming = g_Id == AtkId::Ram && g_AState != AtkState::Idle;
                if (BodyBeamBusy() || ramming || g_Laser.state != 0 || g_BeamQuiet > 0)
                {
                    s.fireTimer = 10; // (it waits: the same volley is tried again)
                    continue;
                }
                g_Laser.state = 1;
                g_Laser.t = 0;
                g_Laser.x0 = mx;
                g_Laser.y0 = my;
                g_Laser.heading = aim + ((s.volley / LASER_EVERY[k]) % 2 == 0 ? 0.30f : -0.30f) * (k == 1 ? 1.3f : 1.0f); // it starts off to one side and sweeps in
                GameAudio::Play(GameSound::BossDashWarning);
                s.fireTimer = WHITE_PERIOD[k] / (frenzy ? 2 : 1);
            }
            else
            {
                if (g_WhiteWarn == 0)
                {
                    // the volley is announced first. The warning does not begin in the firing part of an attack (the player is reading a pattern then)
                    const bool busy = g_AState == AtkState::Fire || BodyBeamBusy() || g_Laser.state != 0;
                    if (busy && g_WhiteDefer < WHITE_DEFER_MAX)
                    {
                        g_WhiteDefer += 6;
                        s.fireTimer = 6;
                        continue;
                    }
                    g_WhiteDefer = 0;
                    g_WhiteHold = 0;
                    g_WhiteWarn = 1;
                    g_WhiteAim = aim;
                    GameAudio::Play(GameSound::WhiteWarn); // (the lock-on of the announcement: a sound of its own, not the sniper's)
                    s.fireTimer = WHITE_WARN[k];
                    continue;
                }
                // the warning has run out: a volley is not fired into the firing part of an attack either (it waits a little, locked)
                if ((g_AState == AtkState::Fire || BodyBeamBusy() || g_Laser.state != 0) && g_WhiteHold < WHITE_HOLD_MAX)
                {
                    ++g_WhiteHold;
                    s.fireTimer = 1;
                    continue;
                }
                for (int n = 0; n < WHITE_COUNT[k]; ++n)
                {
                    const float spread = (static_cast<float>(n) - static_cast<float>(WHITE_COUNT[k] - 1) * 0.5f) * 0.14f;
                    if (Bolt* b = NewBolt(mx, my, g_WhiteAim + spread, 0.0140f, Polarity::Blue))
                    {
                        b->white = true;
                        b->halfWidth = 0.020f;
                        b->halfHeight = 0.020f;
                    }
                }
                GameAudio::Play(GameSound::SniperFire);
                g_WhiteWarn = 0;
                g_WhiteHold = 0;
                s.fireTimer = std::max(24, WHITE_PERIOD[k] / (frenzy ? 2 : 1) - WHITE_WARN[k]); // (the warning is part of the period)
            }
        }
        s.fireFlash = 8;
        ++s.volley;
    }
    UpdateDroneLaser();
    // the run log: the shell of the core opens / closes
    if (g_Phase == 3 && g_State == State::Battle)
    {
        const bool open = CoreExposed();
        if (open != g_ShellWasOpen) Mod::LogEvent("boss_shell", open ? "open" : "closed");
        g_ShellWasOpen = open;
    }
}
} // namespace BossInternal
