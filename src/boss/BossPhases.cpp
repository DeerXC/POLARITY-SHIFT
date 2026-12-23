// What the boss does in each of its three phases, the transitions between them, and its end.
#include "boss/BossInternal.h"
#include "rogue/Balance.h"
#include "rogue/Modules.h"
#include "game/GameEffect.h"
#include "core/GameAudio.h"
#include <algorithm>
#include <cmath>

namespace BossInternal
{
constexpr float DYING_RATE = 0.25f; // phase 3: under this much of its life the shell breaks for good ...
constexpr int FRENZY_FRAMES = 480;  // ... and the drones fire twice as often for this long
constexpr int TRANS_1_TO_2 = 110;
constexpr int TRANS_2_TO_3 = 130;
int g_DefeatBlastIndex = 0;
float g_PodFromX[2] = {0, 0}; // where the gunboats left the hull
float g_PodFromY[2] = {0, 0};

// ------------------------------------------------------------------ transitions
void BeginTransition(int toPhase)
{
    Mod::LogEvent("boss_phase", toPhase == 2 ? "2" : "3");
    Mod::OnPhaseStart(true);
    g_State = State::Transition;
    g_TransTo = toPhase;
    g_TransT = 0;
    g_Phase = toPhase;
    g_FlashAlpha = 1.0f;
    g_HitStopRequest = std::max(g_HitStopRequest, 7);
    // the change of phase: a batch of big crystals out of the hull, with the stop-frame (the player is held / nothing is being dodged in a transition)
    GameEffect::SpawnCrystals(g_X, g_Y, 16, 0.085f, GameEffect::CrystalTint::Mixed, 0.0f, 3.1415926f, 0.012f, 0.030f, 28, 40);
    ConvertBoltsToMotes();
    ResetScheduler(40);
    g_Vent = 0;
    g_Berserk = false;
    g_BannerT = 175;
    g_BannerPhase = toPhase;
    GameAudio::SetBossPhase(toPhase); // the music of the new phase starts now, on the flash (before the sound, so the sound does not count the phase again)
    GameAudio::Play(GameSound::BossPhase);
    Mod::HealPlayer(Balance::BOSS_PHASE_HEAL); // a breather between the phases
    if (toPhase == 2)
    {
        g_P2Hp = P2_BODY_HP;
        for (int i = 0; i < 2; ++i)
        {
            g_Ship[i].hp = g_Ship[i].maxHp = DroneHp();
            g_Ship[i].alive = true;
            g_Ship[i].respawn = 0;
            g_Ship[i].fireTimer = 90 + 30 * i;
            g_Ship[i].volley = 0;
        }
        g_Ship[0].polarity = Polarity::Red;
        g_Ship[1].polarity = Polarity::Blue; // (drone 1 is white; its texture is the blue one, drawn pale)
        // (the sparks and shards come at the moment the turrets let go, see UpdateTransition)
    }
    else
    {
        g_CoreScale = 0.0f;
        g_MoveT = 0.0f;
        g_Laser.state = 0;
        g_WhiteWarn = g_WhiteHold = g_WhiteDefer = g_BeamQuiet = 0;
        for (int i = 0; i < 2; ++i) // the drones come along into phase 3, rebuilt
        {
            if (!g_Ship[i].alive) ReviveShip(i);
            g_Ship[i].hp = g_Ship[i].maxHp = DroneHp();
            g_Ship[i].fireTimer = 120 + 30 * i;
            g_Ship[i].volley = 0;
        }
    }
}

void UpdateTransition()
{
    ++g_TransT;
    const int t = g_TransT;

    if (g_TransTo == 2)
    {
        // 1. the clamps let go: the hull trembles, sparks jump at the turret rings
        if (t < UNDOCK_AT)
        {
            SyncShipsToBody();
            if (t % 6 == 0)
            {
                for (int i = 0; i < 2; ++i)
                {
                    float x, y;
                    TurretPoint(i, x, y);
                    BurstSparks(x, y, 3, 0.012f, 1.0f, 0.90f, 0.70f);
                }
            }
        }
        // 2. the guns go in, the relays light up and the drones are called in: they fly in from beyond the right edge, one above, one below
        if (t == UNDOCK_AT)
        {
            for (int i = 0; i < 2; ++i)
            {
                float x, y;
                TurretPoint(i, x, y);
                g_PodFromX[i] = 1.35f;
                g_PodFromY[i] = i == 0 ? 0.95f : -0.95f;
                g_Ship[i].x = g_PodFromX[i];
                g_Ship[i].y = g_PodFromY[i];
                float r, g, b;
                Colour(g_Ship[i].polarity, r, g, b);
                SpawnShock(x, y, r, g, b, 0.30f, 30); // (the relay switches on)
                BurstSparks(x, y, 6, 0.016f, r, g, b);
            }
            float pr, pg, pb;
            PhaseAccent(2, pr, pg, pb);
            SpawnShock(g_X, g_Y, pr, pg, pb, 0.90f, 52);
            GameAudio::Play(GameSound::BossCannonBreak);
            PushShake(Shake::Blow);
            g_FlashAlpha = 0.35f;
        }
        if (t > UNDOCK_AT)
        {
            const float k = EaseOut(static_cast<float>(t - UNDOCK_AT) / 56.0f);
            for (int i = 0; i < 2; ++i)
            {
                g_Ship[i].x = Lerp(g_PodFromX[i], POD_X, k);
                g_Ship[i].y = Lerp(g_PodFromY[i], (i == 0 ? POD_Y : -POD_Y), k);
            }
            g_X = Lerp(g_X, HULL_P2_X, 0.05f); // the empty hull falls back and drifts to the right edge
            g_Y = Lerp(g_Y, 0.0f, 0.08f);
        }
        if (t >= TRANS_1_TO_2)
        {
            g_State = State::Battle;
            ResetScheduler(48);
        }
        return;
    }

    // 2 -> 3: the empty hull comes back, the wrecks burn out, the armour blows off and the reactor lights up (berserk)
    g_X = Lerp(g_X, CORE_BASE_X, 0.05f);
    g_Y = Lerp(g_Y, 0.0f, 0.06f);
    for (int i = 0; i < 2; ++i) // the drones take their places around the core
    {
        float tx, ty;
        DroneHome(i, tx, ty);
        g_Ship[i].x += (tx - g_Ship[i].x) * 0.06f;
        g_Ship[i].y += (ty - g_Ship[i].y) * 0.06f;
    }
    if (t % 9 == 0 && t < 60)
    {
        float x, y;
        HullPoint(RndRange(0.30f, 0.90f), RndRange(0.10f, 0.90f), x, y);
        BurstSparks(x, y, 3, 0.02f, 1.0f, 0.65f, 0.25f);
    }
    if (t == 40) // the wing plates go first
    {
        float x, y;
        HullPoint(240.0f / 602.0f, 140.0f / 684.0f, x, y); // (the tear in the upper blade)
        SpawnShock(x, y, 1.0f, 0.70f, 0.30f, 0.50f, 34);
        BurstShards(x, y, 14, 0.030f, 0.11f);
        HullPoint(240.0f / 602.0f, 544.0f / 684.0f, x, y);
        SpawnShock(x, y, 1.0f, 0.70f, 0.30f, 0.50f, 34);
        BurstShards(x, y, 14, 0.030f, 0.11f);
        PushShake(Shake::Blow);
        GameAudio::Play(GameSound::BossCannonBreak);
    }
    if (t == 62) // the reactor ignites (the berserk hull is drawn from here on)
    {
        g_FlashAlpha = 1.0f;
        SpawnShock(WeakX(), g_Y, 1.0f, 1.0f, 1.0f, 1.0f, 52);
        BurstShards(WeakX(), g_Y, 20, 0.030f, 0.11f);
        GameAudio::Play(GameSound::BossPhase);
        g_HitStopRequest = std::max(g_HitStopRequest, 5);
    }
    if (t == 92)
    {
        float x, y;
        TurretPoint(0, x, y);
        SpawnShock(x, y, GameColor::RED.r, GameColor::RED.g, GameColor::RED.b, 0.60f, 40); // the empty sockets spark: red above ...
    }
    if (t == 112)
    {
        float x, y;
        TurretPoint(1, x, y);
        SpawnShock(x, y, GameColor::BLUE.r, GameColor::BLUE.g, GameColor::BLUE.b, 0.60f, 40); // ... blue below
    }
    g_CoreScale = EaseOut(static_cast<float>(t - 62) / 62.0f);
    if (t >= TRANS_2_TO_3)
    {
        g_State = State::Battle;
        g_CoreScale = 1.0f;
        g_Berserk = true; // phase 3 IS the berserk phase
        GameAudio::Play(GameSound::BossBerserk);
        SpawnShock(WeakX(), g_Y, 1.0f, 0.55f, 0.20f, 0.90f, 50);
        PushShake(Shake::Heavy);
        ResetScheduler(44);
    }
}

void BeginDefeat()
{
    g_State = State::Defeated;
    g_DefeatTimer = DEFEAT_FRAMES;
    g_DefeatBlastIndex = 0;
    g_FinalBlast = false;
    g_Beam[0].active = g_Beam[1].active = false;
    g_AState = AtkState::Idle;
    g_Id = AtkId::None;
    g_HitStopRequest = std::max(g_HitStopRequest, 12);
    for (auto& b : g_Bolts)
    {
        if (!b.active) continue;
        BurstSparks(b.x, b.y, 2, 0.01f, 1.0f, 0.9f, 0.6f);
        b.active = false;
    }
    GameAudio::Play(GameSound::BossExplosion);
}

void UpdateDefeat()
{
    if (g_DefeatTimer > 0) --g_DefeatTimer;
    const int t = DEFEAT_FRAMES - g_DefeatTimer;
    if (t > 4 && t < 120 && t % 8 == 0)
    {
        float x, y;
        HullPoint(RndRange(0.14f, 0.96f), RndRange(0.08f, 0.92f), x, y); // the whole hull comes apart
        GameEffect::SpawnExplosion(x, y, RndRange(0.08f, 0.15f));
        ++g_DefeatBlastIndex;
    }
    if (t > 4 && t < 120 && t % 22 == 0)
    {
        float r, g, b;
        Colour((t / 22) % 2 == 0 ? Polarity::Red : Polarity::Blue, r, g, b);
        SpawnShock(WeakX(), g_Y, r, g, b, 0.50f, 34);
    }
    if (t == 128 && !g_FinalBlast)
    {
        g_FinalBlast = true;
        g_FlashAlpha = 1.0f;
        GameEffect::SpawnExplosion(WeakX(), g_Y, 0.30f);
        SpawnShock(WeakX(), g_Y, 1.0f, 1.0f, 1.0f, 1.40f, 64);
        SpawnShock(WeakX(), g_Y, 1.0f, 0.62f, 0.22f, 1.00f, 50);
        BurstShards(WeakX(), g_Y, 30, 0.035f, 0.12f);
        GameAudio::Play(GameSound::BossFinalExplosion);
    }
}

// ------------------------------------------------------------------ motion
float MotionScale()
{
    if (g_AState == AtkState::Vent) return 0.0f;
    // it does not hang in the air while it charges: the weak point drifts, the beam has to follow it
    if (g_AState == AtkState::Telegraph && g_Id == AtkId::OverloadBeam) return 0.60f;
    if (g_AState == AtkState::Telegraph || g_AState == AtkState::Fire) return 0.45f;
    return 1.0f;
}

void UpdatePhaseOne()
{
    if (RamActive())
    {
        UpdateRamMotion();
        SyncShipsToBody();
        return;
    }
    g_MoveT += 0.0105f * MotionScale();
    g_Y = Lerp(g_Y, 0.38f * std::sin(g_MoveT), 0.12f); // (it eases back after a ram instead of jumping)
    g_X = Lerp(g_X, BATTLE_X + 0.015f * std::sin(static_cast<float>(g_Tick) * 0.02f), 0.1f);
    SyncShipsToBody();
}

void UpdatePhaseTwo()
{
    const float t = static_cast<float>(g_Tick);
    if (RamActive() && g_Id == AtkId::Ram)
    {
        UpdateRamMotion(); // the hull rams
    }
    else if (SweepActive())
    {
        UpdateSweepMotion(); // the hull glides
    }
    else
    {
        // the empty hull idles at the right edge
        g_X = Lerp(g_X, HULL_P2_X + 0.010f * std::sin(t * 0.017f), 0.05f);
        g_Y = Lerp(g_Y, 0.04f * std::sin(t * 0.011f), 0.05f);
    }
}

void UpdatePhaseThree()
{
    // DYING: under DYING_RATE of its life the shell breaks for good and the drones go wild for a while
    if (!g_Dying && g_P3Hp <= P3_HP * DYING_RATE)
    {
        g_Dying = true;
        g_Frenzy = FRENZY_FRAMES;
        for (int i = 0; i < 2; ++i)
            if (!g_Ship[i].alive) ReviveShip(i);
        g_AttackCount = 0;
        SpawnShock(WeakX(), g_Y, 1.0f, 0.55f, 0.20f, 1.0f, 50);
        BurstShards(WeakX(), g_Y, 24, 0.030f, 0.11f);
        PushShake(Shake::Heavy);
        g_HitStopRequest = std::max(g_HitStopRequest, 8);
        GameAudio::Play(GameSound::BossBerserk);
        Mod::LogEvent("boss_dying", "");
    }
    if (RamActive())
    {
        UpdateRamMotion();
        return;
    }
    g_MoveT += 0.0155f * MotionScale() * (1.0f + 0.2f * P3Heat());
    g_Y = Lerp(g_Y, 0.40f * std::sin(g_MoveT), 0.12f);
    g_X = Lerp(g_X, CORE_BASE_X + 0.03f * std::sin(static_cast<float>(g_Tick) * 0.03f), 0.12f);
    if (g_Tick % 12 == 0) // embers rise from the two holes in the wings
    {
        float x, y;
        HullPoint(240.0f / 602.0f, 140.0f / 684.0f, x, y); // (the tear in the upper blade)
        SpawnDebris(x, y, 2, RndRange(-0.001f, 0.001f), 0.002f, 0.05f, 26.0f, 1.0f, 0.70f, 0.30f, 0.0f);
        HullPoint(240.0f / 602.0f, 544.0f / 684.0f, x, y);
        SpawnDebris(x, y, 2, RndRange(-0.001f, 0.001f), -0.002f, 0.05f, 26.0f, 1.0f, 0.70f, 0.30f, 0.0f);
    }
}

void UpdateBattle()
{
    if (g_Vent > 0) --g_Vent;
    if (g_Beam[0].active || g_Beam[1].active) ++g_BeamT;
    if (g_Phase == 1)
        UpdatePhaseOne();
    else if (g_Phase == 2)
        UpdatePhaseTwo();
    else
        UpdatePhaseThree();
    UpdateDrones();
    TickScheduler();
}
} // namespace BossInternal
