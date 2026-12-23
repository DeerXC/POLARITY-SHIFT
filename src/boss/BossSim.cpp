// What the tests and the simulator (tools/balance_sim) read from the boss. The game does not use it.
#include "boss/BossInternal.h"
#include "boss/GameBoss.h"
#include <algorithm>
#include <cmath>

using namespace BossInternal;

int GameBoss::GetBoltsForSim(SimBolt* out, int capacity)
{
    int n = 0;
    for (const Bolt& b : g_Bolts)
    {
        if (!b.active || n >= capacity) continue;
        float vx, vy;
        Velocity(b.heading, b.speed, vx, vy);
        out[n++] = SimBolt{b.x, b.y, vx, vy, b.halfWidth, b.halfHeight, IsRed(b.polarity), b.white};
    }
    return n;
}

void GameBoss::GetPodsForSim(SimPod out[2])
{
    for (int i = 0; i < 2; ++i)
    {
        out[i] = SimPod{g_Ship[i].x, g_Ship[i].y, IsRed(g_Ship[i].polarity), g_Ship[i].alive};
    }
}

bool GameBoss::IsCoreExposedForSim()
{
    return CoreExposed();
}

int GameBoss::GetDroneRespawnForSim(int i)
{
    return (i >= 0 && i < 2 && !g_Ship[i].alive) ? g_Ship[i].respawn : 0;
}

int GameBoss::GetDroneVolleysForSim(int i)
{
    return (i >= 0 && i < 2) ? g_Ship[i].volley : 0;
}

int GameBoss::GetLaserStateForSim()
{
    return g_Laser.state;
}

bool GameBoss::GetHullForSim(float& x, float& y)
{
    x = WeakX();
    y = g_Y;
    return true;
}

int GameBoss::GetAttackForSim()
{
    return static_cast<int>(g_Id);
}

float GameBoss::GetLaneSlopeForSim()
{
    if (g_Id == AtkId::Ram) return g_RamSlope;
    const float dx = g_Beam[0].xl - BeamOriginX();
    if ((g_Beam[0].active || g_Id == AtkId::OverloadBeam || g_Id == AtkId::RailShot) && std::fabs(dx) > 0.05f) return (g_Beam[0].y - g_Y) / dx;
    return 0.0f;
}

bool GameBoss::GetInterruptWindowForSim(int& framesLeft)
{
    framesLeft = Interruptible() ? g_ATimer : 0;
    return Interruptible();
}

void GameBoss::GetBreakStatsForSim(int& overloads, int& breaks)
{
    overloads = g_StatOverloads;
    breaks = g_StatBreaks;
}

int GameBoss::GetLanesForSim(SimLane* out, int capacity)
{
    int n = 0;
    auto add = [&](float y, float half, int frames, float chase = 0.0f, bool mirror = false, float minAbs = 0.0f)
    {
        if (n < capacity) out[n++] = SimLane{y, half, frames, chase, mirror, minAbs};
    };
    if (g_State != State::Battle) return 0;
    for (int k = 0; k < 2; ++k)
    {
        if (g_Beam[k].active) add(BeamLineY(g_Beam[k].y, g_Beam[k].xl, g_PX), g_BeamHalf * BeamSlantScale(g_Beam[k].y, g_Beam[k].xl), 0);
    }
    if (g_AState == AtkState::Telegraph && g_Id == AtkId::OverloadBeam)
    {
        add(g_Beam[0].y, OverloadHalfHeight(), g_ATimer, 0.0045f, false, TwinBeams() ? BEAM_MIN_SEP : 0.0f);
        if (TwinBeams()) add(g_Beam[1].y, OverloadHalfHeight(), g_ATimer, 0.0045f, true, BEAM_MIN_SEP);
    }
    if (g_Id == AtkId::Ram && (g_AState == AtkState::Telegraph || g_AState == AtkState::Fire))
    {
        const float half = RamLaneHalf();
        const int hold = RamHold();
        if (g_AState == AtkState::Telegraph)
        {
            // the lane follows the ship until it is locked; it hurts when the body reaches the ship's column (about RAM_WIND + 60 % of the dash)
            if (n < capacity) out[n++] = SimLane{RamLaneY(g_PX), half, (std::max)(0, g_ATimer - RAM_LOCK), RAM_CHASE, false, 0.0f, RAM_LOCK + RAM_WIND + RAM_DASH * 6 / 10};
        }
        else if (g_AT < RAM_WIND + RAM_DASH + hold)
        {
            add(RamLaneY(g_PX), half, 0);
        }
    }
    if (g_Laser.state != 0) // the laser of drone 1, where it crosses the column of the ship
    {
        const float c = std::cos(g_Laser.heading), sn = std::sin(g_Laser.heading);
        if (c < -0.05f)
        {
            const float y = g_Laser.y0 + (g_PX - g_Laser.x0) * (sn / c) / ASPECT;
            const float half = LASER_HALF / ASPECT / std::fabs(c);
            add(y, half, g_Laser.state == 1 ? std::max(0, LASER_WARN[g_Phase >= 3 ? 1 : 0] - g_Laser.t) : 0);
        }
    }
    if (g_Id == AtkId::RailShot)
    {
        if (g_AState == AtkState::Telegraph)
            add(BeamLineY(g_AFa, g_RailXl, g_PX), RAIL_HALF_H * BeamSlantScale(g_AFa, g_RailXl), g_ATimer);
        else if (g_AState == AtkState::Fire && g_AT >= 17 && g_AT < 48)
            add(BeamLineY(g_AFb, g_RailXl2, g_PX), RAIL_HALF_H * BeamSlantScale(g_AFb, g_RailXl2), 48 - g_AT);
    }
    return n;
}
