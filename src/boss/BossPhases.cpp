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
            BreakRing(7);
            if (PiecesGone() == 0) TearNext();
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
        TearPiece(PIECE_TIP_UP);
        TearPiece(PIECE_TIP_DOWN);
        PushShake(Shake::Blow);
        GameAudio::Play(GameSound::BossCannonBreak);
    }
    if (t == 62) // the reactor ignites (the berserk hull is drawn from here on)
    {
        g_FlashAlpha = 1.0f;
        BreakRing(17);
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

// The last hit. The world stands still on it, and everything that sounds stops (BossLastHit silences the rest): the picture that stays is the core, broken.
void BeginDefeat()
{
    g_State = State::Defeated;
    g_DefeatTimer = DEFEAT_FRAMES;
    g_Beam[0].active = g_Beam[1].active = false;
    g_AState = AtkState::Idle;
    g_Id = AtkId::None;
    g_Vent = 0;
    g_Laser.state = 0;
    g_WhiteWarn = 0;
    g_HitStopRequest = std::max(g_HitStopRequest, 32);
    PushShake(Shake::Blow);
    for (auto& b : g_Bolts)
    {
        if (!b.active) continue;
        BurstSparks(b.x, b.y, 1, 0.006f, 1.0f, 0.9f, 0.6f);
        b.active = false;
    }
    GameAudio::Play(GameSound::BossLastHit);
}

// The blasts of the chain: when, where on the hull (px), and the piece that goes with it (-1: none). They come faster and run from the outside to the core.
struct ChainBlast
{
    int at;
    float px, py;
    int piece;
};
constexpr ChainBlast CHAIN[] = {{DEFEAT_CHAIN, 130, 90, PIECE_TIP_UP},
                                {52, 550, 500, PIECE_FIN_DOWN},
                                {67, 130, 600, PIECE_TIP_DOWN},
                                {79, 555, 180, PIECE_FIN_UP},
                                {88, 300, 190, -1},
                                {95, 320, 500, -1},
                                {101, 500, 350, -1},
                                {106, 180, 330, -1},
                                {110, 440, 400, -1},
                                {113, 280, 340, -1}};

// the hull is gone: eight chunks of it fly off, away from the core
void BlowApart()
{
    constexpr float CENTRE[CHUNK_COUNT][2] = {{210, 150}, {370, 200}, {210, 534}, {370, 484}, {150, 342}, {510, 342}, {530, 220}, {530, 464}};
    for (int i = 0; i < CHUNK_COUNT; ++i)
    {
        const float dx = CENTRE[i][0] - 357.0f, dy = 342.0f - CENTRE[i][1];
        const float len = std::sqrt(dx * dx + dy * dy);
        const float speed = 0.0075f + 0.003f * GameVfx::Hash(700 + i);
        NewLoose(LOOSE_CHUNK + i, CENTRE[i][0], CENTRE[i][1], dx / len * speed, dy / len * speed / ASPECT, (GameVfx::Hash(720 + i) - 0.5f) * 0.07f, DEFEAT_FRAMES - DEFEAT_BLAST);
    }
}

void UpdateDefeat()
{
    if (g_DefeatTimer > 0) --g_DefeatTimer;
    const int t = DefeatTime();
    if (t < DEFEAT_BLAST) g_Y -= 0.0006f; // it sinks
    int n = 0;
    for (const ChainBlast& blast : CHAIN)
    {
        ++n;
        if (blast.at != t) continue;
        float x, y;
        HullPoint(blast.px / 602.0f, blast.py / 684.0f, x, y);
        GameEffect::SpawnExplosion(x, y, 0.10f + 0.008f * static_cast<float>(n));
        BurstSparks(x, y, 5, 0.020f, 1.0f, 0.80f, 0.50f);
        if (blast.piece >= 0) TearPiece(blast.piece);
        PushShake(n % 2 == 1 ? Shake::Blow : Shake::Tick);
        GameAudio::PlayStep(GameSound::BossExplosion, n / 2);
    }
    if (t == DEFEAT_INHALE) GameAudio::Play(GameSound::BossInhale);
    if (t == DEFEAT_BLAST)
    {
        for (int i = 0; i < PIECE_COUNT; ++i)
            g_PieceGone[i] = true;
        BlowApart();
        BreakRing(RING_SEGMENTS);
        g_FlashAlpha = 0.8f;
        g_HitStopRequest = std::max(g_HitStopRequest, 6);
        GameEffect::SpawnExplosion(WeakX(), g_Y, 0.34f);
        SpawnShock(WeakX(), g_Y, 1.0f, 1.0f, 1.0f, 2.60f, 80);
        SpawnShock(WeakX(), g_Y, 1.0f, 0.70f, 0.34f, 1.40f, 56);
        BurstShards(WeakX(), g_Y, 24, 0.040f, 0.12f);
        BurstSparks(WeakX(), g_Y, 40, 0.045f, 1.0f, 0.82f, 0.52f);
        PushShake(Shake::Huge);
        GameAudio::Play(GameSound::BossFinalExplosion);
    }
    if (t > DEFEAT_BLAST && t < DEFEAT_FRAMES - 60 && t % 3 == 0) // embers hang in the light
    {
        const float a = RndRange(0.0f, TWO_PI), d = RndRange(0.05f, 0.55f);
        SpawnDebris(WeakX() + std::cos(a) * d, g_Y + std::sin(a) * d / ASPECT, 2, std::cos(a) * 0.0012f, std::sin(a) * 0.0012f + 0.0006f, 0.018f, 70.0f, 1.0f, 0.72f, 0.40f, 0.0f);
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
