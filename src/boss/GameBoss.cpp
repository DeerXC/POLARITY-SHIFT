// ARBITER - the three-phase boss of the last stage.
//   The boss is a twin-hull DREADNOUGHT seen from above (assets/textures/boss/hull*.png). Everything that is not a weak point is ARMOUR: a player bullet that
//   hits it stops with sparks and does no damage (the silhouette is a bitmap, see BossMask.h). Phase 1 and 2 resist a part of every shot (Balance::BOSS_RESIST).
//   The fight is built from COMBOS and the OVERLOAD. Attacks come in pairs (the first one pushes the ship to a place or a colour, the second one punishes it);
//   after a round of four attacks the boss charges the OVERLOAD, a long lit-up charge. A piercing beam on the weak point while it charges BREAKS it: the beam is
//   cancelled, the bullets in the air become energy and the boss is staggered (it resists nothing for a while). Left alone, it fires a white beam that takes
//   30 % of the HP of the ship. Every phase asks one question:
//   Phase 1  AWAKENING : the colour - colour lanes, fans, the comb and the ram. Weak point: the command citadel.
//   Phase 2  SPLIT     : the place - the two turrets undock as DRONES (a red / blue one and a white one with a laser); they come back after they are shot down.
//                        The hull glides and rams; its own bar ends the phase.
//   Phase 3  CORE      : the timing - the reactor is exposed but SHELLED while a drone is up; downing both drones (or an overload) opens it. Under 25 % of its
//                        life the shell breaks for good and the drones go wild.
#include "boss/GameBoss.h"
#include "boss/BossInternal.h"
#include "rogue/Balance.h"
#include "rogue/Modules.h"
#include "core/Collision.h"
#include "game/GameEffect.h"
#include "core/GameAudio.h"
#include "game/GamePlayer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace BossInternal
{
constexpr int WARNING_FRAMES = 120;
constexpr float START_X = 1.45f;
constexpr float ENTER_SPEED = 0.0065f;
constexpr float CORE_OPEN_MUL = 1.5f; // phase 3: the core takes this much more while both drones are down
constexpr float TOTAL_HP = P1_HP + P2_BODY_HP + P3_HP;

// damage model
constexpr float SPECIAL_SCALE = 3.0f; // the special beam hits harder than a normal shot

// OVERLOAD / BREAK: after a round of attacks the boss charges a finisher (the overload), and plates stand round its weak point. Plain shots take them down one by one, the full
// piercing beam all at once: with the last one the finisher is cancelled, the boss is staggered (VENT_FRAMES: it does not resist a shot) and the bullets it had out become
// energy. Plates that are left when the charge is over make the beam: the fewer, the thinner and weaker.
constexpr float BREAK_MIN_HALF_H = 0.05f; // only the full piercing beam breaks all the plates at once (it is 0.10 high, 0.06 with LANCE); the thin beam of PRISM (0.045) does not

// ------------------------------------------------------------------ state
State g_State = State::Inactive;
int g_StateTimer = 0;
int g_Phase = 1;
int g_Tick = 0;
float g_X = START_X;
float g_Y = 0.0f;
float g_PrevX = START_X;
float g_PrevY = 0.0f;
float g_MoveT = 0.0f;
float g_P1Hp = P1_HP;
float g_P2Hp = P2_BODY_HP;
float g_P3Hp = P3_HP;
bool g_Berserk = false;
int g_Vent = 0;
int g_BodyFlash = 0;
int g_CoreFlash = 0;
Ship g_Ship[2]{};
DroneLaser g_Laser{};
int g_WhiteWarn = 0;         // drone 1: frames that the warning of its next volley of needles has run (0 = no warning)
float g_WhiteAim = 0.0f;     // ... the direction of the volley (it follows the ship, then it is locked)
int g_WhiteHold = 0;         // ... frames that a finished warning has waited for the end of an attack
int g_WhiteDefer = 0;        // frames that a warning has waited to begin
int g_BeamQuiet = 0;         // frames since a laser or a beam of the boss was last on (BeamAllowed / the laser of the drone wait for it to run out)
int g_Frenzy = 0;            // phase 3, dying: frames left of the frenzy of the drones
bool g_Dying = false;        // phase 3: under DYING_RATE of its life
bool g_ShellWasOpen = false; // (the run log notes when the shell opens and closes)
int g_ShellFlash = 0;        // a shot on the closed shell

// transition / defeat
int g_TransT = 0;
int g_TransTo = 2;
float g_CoreScale = 0.0f;
float g_FlashAlpha = 0.0f;
int g_BannerT = 0;
int g_BannerPhase = 0;
int g_DefeatTimer = 0;
bool g_FinalBlast = false;

// attack scheduler
AtkState g_AState = AtkState::Idle;
AtkId g_Id = AtkId::None;
AtkId g_LastId = AtkId::None;
int g_ATimer = 0;
int g_AT = 0;
int g_StatOverloads = 0; // overloads charged / broken in this fight (tools/balance_sim reads them)
int g_StatBreaks = 0;
Polarity g_APol = Polarity::Red;
float g_AFa = 0.0f;
float g_AFb = 0.0f;
float g_RailXl = 0.0f, g_RailXl2 = 0.0f; // the columns of the two lanes of the rail strike
float g_RamM = 0.0f;                     // the ram: the steepest slope that it may have (0 = always straight)
float g_RamSlope = 0.0f;                 // ... the slope it has now (the lane leans towards the middle of the screen, see TrackRamLane)
float g_RamXL = -0.85f;                  // ... the column of the ship that the lane passes through
int g_AttackCount = 0;
int g_BagPhase = 0;
int g_LastCombo = -1; // the combo that ended the last bag
Beam g_Beam[2]{};
float g_BeamHalf = BEAM_HALF_H; // half height of the beam that is on (the rail strike is thinner than the overload beam)
int g_BeamLen = 62;             // frames the beam stays on, and how many frames it has been on
int g_BeamT = 0;
float g_FlipAlpha = 0.0f;
Bolt g_Bolts[BOLT_MAX]{};
Debris g_Debris[DEBRIS_MAX]{};
Mote g_Motes[MOTE_MAX]{};
Shock g_Shocks[SHOCK_MAX]{};
float g_PX = -0.75f;
float g_PY = 0.0f;

// one-shot request queues polled by RunStep
int g_HitStopRequest = 0;
int g_AbsorbBonus = 0; // homing bolts that were absorbed (they give more energy): ConsumeAbsorbBonus
int g_ShakeCount = 0;
int g_ShakeDuration[4]{};
float g_ShakeStrength[4]{};
int g_EnergyReward = 0;
int g_HitSoundCooldown = 0;
int g_FlipSoundCooldown = 0;
char g_LastHitSource[40] = "boss";
int g_LastHitDamage = Balance::DMG_BOSS_BOLT; // what the last hit that CheckPlayerCollision reported takes away

// A beam is a line from the weak point of the boss through its lane (the point at the column of the ship that the telegraph showed): it has an ANGLE, the beam of the
// boss is aimed, and the ship can leave it sideways as well as up and down.
float g_PlateHp[Balance::OVERLOAD_PLATES] = {};
int g_PlateFlash[Balance::OVERLOAD_PLATES] = {};
float g_RailExt = 0.0f; // 0 = the rail gun is in its pod, 1 = it is out

void PlayHitSound(bool armored)
{
    if (g_HitSoundCooldown > 0) return;
    g_HitSoundCooldown = 4;
    GameAudio::Play(armored ? GameSound::BossArmor : GameSound::BossHit);
}

// is the core of phase 3 open to shots? (both drones down, an overload charging, staggered by a broken one, or dying)
bool CoreExposed()
{
    if (g_Phase != 3) return true;
    return g_Dying || g_Vent > 0 || ShipsAlive() == 0 || (g_AState == AtkState::Telegraph && g_Id == AtkId::OverloadBeam);
}

// what a hit does: a drone takes it in full; the body of phase 1 and 2 resists a part of it (not while it is staggered by a broken overload)
float DamageMultiplier(int ship, Polarity bulletPolarity, bool special)
{
    float m = 1.0f;
    if (ship == 0 && !special && bulletPolarity != g_Ship[0].polarity) m *= Balance::COUNTER_MUL; // the coloured drone: the other colour goes deeper (drone 1 is white)
    if (ship < 0 && g_Phase < 3 && g_Vent <= 0) m *= Mod::BossResistFactor();
    if (ship < 0 && g_Phase == 3 && !g_Dying && ShipsAlive() == 0) m *= CORE_OPEN_MUL; // the reward for taking both drones down
    return m;
}

// ship = -1 for body / core. Returns true when this hit kills the boss.
bool HitBoss(int ship, float amount, Polarity bulletPolarity, bool special, float hx, float hy)
{
    if (g_State != State::Battle) return false;
    if (g_Phase == 3 && ship < 0 && !CoreExposed())
    {
        // the shell of the core: the shot stops on it (sparks, a cold ring)
        PlayHitSound(true);
        BurstSparks(hx, hy, 2, 0.012f, 0.80f, 0.90f, 1.00f);
        g_ShellFlash = 6;
        return false;
    }
    const bool armored = false;
    const float dmg = amount * DamageMultiplier(ship, bulletPolarity, special);
    Mod::NoteDamage(dmg); // (the streak counts the damage on the boss too)
    // the run report: what the shot did (a beam is `special`), and what the resistance of the body in phase 1 and 2 would have taken of it (BREACH goes through)
    Mod::NoteDealt(dmg, (ship < 0 && g_Phase < 3 && g_Vent <= 0) ? Balance::BOSS_RESIST : 0.0f, special);
    PlayHitSound(armored);
    if (armored)
    {
        BurstSparks(hx, hy, 2, 0.012f, 0.80f, 0.90f, 1.00f);
    }
    else
    {
        GameEffect::SpawnHit(hx, hy, true);
    }

    if (g_Phase == 1)
    {
        g_P1Hp -= dmg;
        g_BodyFlash = 4;
        if (g_P1Hp <= 0.0f)
        {
            g_P1Hp = 0.0f;
            BeginTransition(2);
        }
        return false;
    }
    if (ship >= 0)
    {
        // a drone (phase 2 and 3)
        if (!g_Ship[ship].alive) return false;
        g_Ship[ship].hp -= dmg;
        g_Ship[ship].flash = 4;
        if (g_Ship[ship].hp <= 0.0f) KillShip(ship);
        return false;
    }
    if (g_Phase == 2)
    {
        {
            // the hull: its own bar ends the phase, whatever is left of the gunboats
            g_P2Hp -= dmg;
            g_BodyFlash = 4;
            if (g_P2Hp <= 0.0f)
            {
                g_P2Hp = 0.0f;
                BeginTransition(3);
            }
            return false;
        }
    }
    g_P3Hp -= dmg;
    g_CoreFlash = 4;
    if (g_P3Hp <= 0.0f)
    {
        g_P3Hp = 0.0f;
        BeginDefeat();
        return true;
    }
    return false;
}

void ResetAll()
{
    g_State = State::Inactive;
    g_StateTimer = 0;
    g_Phase = 1;
    g_Tick = 0;
    g_X = START_X;
    g_Y = 0.0f;
    g_PrevX = START_X;
    g_PrevY = 0.0f;
    g_MoveT = 0.0f;
    g_P1Hp = P1_HP;
    g_P2Hp = P2_BODY_HP;
    g_P3Hp = P3_HP;
    g_Berserk = false;
    g_Vent = 0;
    g_StatOverloads = g_StatBreaks = 0;
    g_AbsorbBonus = 0;
    g_BodyFlash = g_CoreFlash = 0;
    for (int i = 0; i < 2; ++i)
    {
        g_Ship[i] = {};
        g_Ship[i].hp = g_Ship[i].maxHp = P1_HP;
        g_Ship[i].alive = true;
        g_Ship[i].polarity = (i == 0) ? Polarity::Red : Polarity::Blue;
    }
    g_Laser = DroneLaser{};
    g_WhiteWarn = g_WhiteHold = g_WhiteDefer = g_BeamQuiet = 0;
    g_Frenzy = 0;
    g_Dying = false;
    g_ShellWasOpen = true;
    g_ShellFlash = 0;
    g_RailExt = 0.0f;
    g_TransT = 0;
    g_TransTo = 2;
    g_CoreScale = 0.0f;
    g_FlashAlpha = 0.0f;
    g_BeamHalf = BEAM_HALF_H;
    g_BeamLen = 62;
    g_BeamT = 0;
    g_BannerT = 0;
    g_BannerPhase = 0;
    g_DefeatTimer = 0;
    g_FinalBlast = false;
    g_LastId = AtkId::None;
    g_FlipAlpha = 0.0f;
    g_HitStopRequest = 0;
    g_ShakeCount = 0;
    g_EnergyReward = 0;
    g_HitSoundCooldown = 0;
    g_FlipSoundCooldown = 0;
    ResetScheduler(60);
    ClearBolts();
    ClearEffects();
    SyncShipsToBody();
}
}

// =====================================================================================
//  public API : logic
// =====================================================================================
using namespace BossInternal;

void GameBoss::Initialize()
{
    ResetAll();
    // what the last fight left behind: the second run of a session is a new one like the first
    g_BagPhase = 0;
    g_LastCombo = -1;
}

void GameBoss::Start()
{
    if (g_State != State::Inactive) return;
    ResetAll();
    g_State = State::Warning;
    g_StateTimer = WARNING_FRAMES;
    GameAudio::Play(GameSound::BossWarning);
}

void GameBoss::Update(const Player& player)
{
    g_PX = player.x;
    g_PY = player.y;
    g_PrevX = g_X;
    g_PrevY = g_Y;
    for (auto& s : g_Ship)
    {
        s.prevX = s.x; // (render interpolation)
        s.prevY = s.y;
    }
    for (auto& b : g_Bolts)
    {
        b.prevX = b.x;
        b.prevY = b.y;
    }
    ++g_Tick;
    UpdateEffects();

    switch (g_State)
    {
    case State::Inactive:
        break;
    case State::Warning:
        if (--g_StateTimer <= 0) g_State = State::Entering;
        break;
    case State::Entering:
        g_X -= ENTER_SPEED;
        SyncShipsToBody();
        if (g_X <= BATTLE_X)
        {
            g_X = BATTLE_X;
            g_State = State::Battle;
            g_BannerT = 175;
            g_BannerPhase = 1;
            ResetScheduler(70);
        }
        break;
    case State::Battle:
        UpdateBattle();
        UpdateBolts();
        break;
    case State::Transition:
        UpdateTransition();
        UpdateBolts();
        break;
    case State::Defeated:
        UpdateDefeat();
        break;
    }
}

bool GameBoss::CheckPlayerBullets(Bullet bullets[], int bulletCount)
{
    if (g_State != State::Battle) return false;
    for (int i = 0; i < bulletCount; ++i)
    {
        Bullet& bullet = bullets[i];
        if (!bullet.active) continue;
        int hitShip = -2;
        const float hx = bullet.x + bullet.halfWidth;
        const float hy = bullet.y;
        // 1. the drones (phase 2 and 3) are in front of the hull, then the weak points (the citadel, the reactor)
        if (g_Phase >= 2)
        {
            for (int s = 0; s < 2; ++s)
            {
                if (!g_Ship[s].alive) continue;
                if (Collision::CheckAABB(bullet.x, bullet.y, bullet.halfWidth, bullet.halfHeight, ShipHitX(s), g_Ship[s].y, SHIP_HALF_W, SHIP_HALF_H))
                {
                    hitShip = s;
                    break;
                }
            }
        }
        if (hitShip == -2 && g_Phase == 1)
        {
            if (Collision::CheckAABB(bullet.x, bullet.y, bullet.halfWidth, bullet.halfHeight, BodyX(), g_Y, BODY_HALF_W, BODY_HALF_H))
            {
                hitShip = -1;
            }
        }
        else if (hitShip == -2 && g_Phase == 3 && Collision::CheckAABB(bullet.x, bullet.y, bullet.halfWidth, bullet.halfHeight, WeakX(), g_Y, CoreHalfW(), CoreHalfH()))
        {
            hitShip = -1;
        }
        if (hitShip == -2)
        {
            // 2. the whole hull can be hurt (in phase 3 only while the core is open: HitBoss stops the shot on the shell otherwise)
            if (!(HullSolidAt(hx, hy) || HullSolidAt(bullet.x, hy))) continue;
            hitShip = -1;
        }
        bullet.active = false;
        const float dealt = Mod::DamageMul() * Mod::OnShotHit(1001 + hitShip); // AFTERGLOW, FOCUS (the core / the hull: 1000, a drone: 1001 / 1002)
        if (hitShip < 0) HitPlates(dealt, hy);
        if (HitBoss(hitShip, dealt, bullet.polarity, false, hx, hy)) return true;
        if (g_State != State::Battle) return false;
    }
    return false;
}

bool GameBoss::CheckSpecialShotHit(float shotStartX, float shotEndX, float shotCenterY, float shotHalfHeight, int damage, float scale)
{
    if (g_State != State::Battle || damage <= 0) return false;
    const float shotTop = shotCenterY + shotHalfHeight;
    const float shotBottom = shotCenterY - shotHalfHeight;
    const float amount = static_cast<float>(damage) * SPECIAL_SCALE * Mod::DamageMul() * scale;
    auto overlaps = [&](float cx, float cy, float hw, float hh) { return shotEndX >= cx - hw && shotStartX <= cx + hw && shotTop >= cy - hh && shotBottom <= cy + hh; };
    const bool breaks = shotHalfHeight >= BREAK_MIN_HALF_H; // (together with Interruptible(): an overload is charging)
    // the beam hurts wherever it crosses the hull (phase 3: only while the core is open, see HitBoss); it breaks an overload when it reaches the weak point
    float hitX = 0.0f;
    const bool onHull = HullInBand(shotStartX, shotEndX, shotCenterY, shotHalfHeight, hitX);
    if (g_Phase >= 2)
    {
        for (int s = 0; s < 2 && g_State == State::Battle; ++s)
        {
            if (!g_Ship[s].alive) continue;
            if (overlaps(ShipHitX(s), g_Ship[s].y, SHIP_HALF_W, SHIP_HALF_H))
                HitBoss(s, amount, Polarity::Red, true, ShipHitX(s) - SHIP_HALF_W, Clamp(shotCenterY, g_Ship[s].y - SHIP_HALF_H, g_Ship[s].y + SHIP_HALF_H));
        }
    }
    if (g_State != State::Battle) return false;
    const float weakW = g_Phase == 3 ? CoreHalfW() : BODY_HALF_W;
    const float weakH = g_Phase == 3 ? CoreHalfH() : BODY_HALF_H;
    const bool weak = overlaps(WeakX(), g_Y, weakW, weakH);
    if (!weak && !onHull) return false;
    if (weak && breaks && Interruptible())
        BreakOverload(WeakX() - weakW, g_Y);
    else
        HitPlates(amount, shotCenterY); // (a thin beam, or one that only touches the hull: it wears them down like shots do)
    const float fxX = weak ? WeakX() - weakW : hitX;
    const bool killed = HitBoss(-1, amount, Polarity::Red, true, fxX, Clamp(shotCenterY, g_Y - weakH, g_Y + weakH));
    return g_Phase == 2 ? false : killed;
}

// BACKUP CORE: the blast of the revive takes this much of the life of the phase the boss is in (no resistance, no break)
bool GameBoss::DamagePhaseShare(float share)
{
    if (g_State != State::Battle || share <= 0.0f) return false;
    const float life = g_Phase == 1 ? P1_HP : (g_Phase == 2 ? P2_BODY_HP : P3_HP);
    const float raw = life * share;
    const float m = DamageMultiplier(-1, Polarity::Red, true);
    return HitBoss(-1, m > 0.0f ? raw / m : raw, Polarity::Red, true, WeakX(), g_Y);
}

bool GameBoss::TakeDamage(int damage)
{
    if (g_State != State::Battle || damage <= 0) return false;
    int ship = -1;
    if (g_Phase == 3 && !CoreExposed()) // the damage of a module goes to a drone while the shell of the core is closed
        ship = g_Ship[0].alive ? 0 : 1;
    const float dealt = static_cast<float>(damage) * Mod::DamageMul();
    if (ship < 0) HitPlates(dealt, g_Y);
    return HitBoss(ship, dealt, Polarity::Red, true, g_X, g_Y);
}

BossBulletHitResult GameBoss::CheckPlayerCollision(const Player& player, bool playerIsInvincible)
{
    if (g_State != State::Battle) return BossBulletHitResult::None;

    // beams
    for (const Beam& beam : g_Beam)
    {
        if (!beam.active) continue;
        const float hurtHalfHeight = GamePlayer::GetHurtHalfHeight(player);
        const float lineY = BeamLineY(beam.y, beam.xl, player.x);
        const float half = g_BeamHalf * BeamSlantScale(beam.y, beam.xl);
        const bool overlap = (player.y + hurtHalfHeight >= lineY - half) && (player.y - hurtHalfHeight <= lineY + half) && player.x < BeamOriginX();
        if (overlap && !playerIsInvincible)
        {
            g_LastHitDamage = (g_Id == AtkId::OverloadBeam) ? OverloadDamage(Balance::OVERLOAD_BEAM_HP_RATE * OverloadShare())
                                                            : ScaledHit(Balance::DMG_BOSS_BEAM, Balance::BOSS_P3_HIT_MUL);
            std::snprintf(g_LastHitSource, sizeof g_LastHitSource, "boss_beam_%s", AtkName(static_cast<int>(g_Id)));
            return BossBulletHitResult::Damaged;
        }
    }

    // the laser of drone 1
    if (g_Laser.state == 2 && !playerIsInvincible && LaserDistance(player.x, player.y) < LASER_HALF + GamePlayer::GetHurtHalfHeight(player) * ASPECT)
    {
        g_LastHitDamage = ScaledHit(Balance::DMG_BOSS_BEAM, Balance::BOSS_P3_HIT_MUL);
        std::snprintf(g_LastHitSource, sizeof g_LastHitSource, "boss_beam_drone_laser");
        return BossBulletHitResult::Damaged;
    }

    // bullets
    for (auto& b : g_Bolts)
    {
        if (!b.active) continue;
        // same colour: absorbed by the whole ship box. Other colour (and a white needle): only the small hurt box hurts.
        const bool same = !b.white && (player.polarity == b.polarity || Mod::TwinBothColours()); // (TWIN: the two-colour beam absorbs either colour)
        const float boxHalfWidth = same ? player.halfWidth : GamePlayer::GetHurtHalfWidth(player);

        const float boxHalfHeight = same ? player.halfHeight : GamePlayer::GetHurtHalfHeight(player);
        if (!Collision::CheckAABB(player.x, player.y, boxHalfWidth, boxHalfHeight, b.x, b.y, b.halfWidth, b.halfHeight)) continue;
        b.active = false;
        if (same)
        {
            if (b.homing) ++g_AbsorbBonus;
            return BossBulletHitResult::Absorbed;
        }
        if (playerIsInvincible) return BossBulletHitResult::None;
        g_LastHitDamage = b.damage > 0 ? b.damage : ScaledHit(Balance::DMG_BOSS_BOLT, Balance::BOSS_P3_BOLT_MUL);
        if (b.white)
            std::snprintf(g_LastHitSource, sizeof g_LastHitSource, "white_boss_drone");
        else
            std::snprintf(g_LastHitSource, sizeof g_LastHitSource, "boss_%s", AtkName(b.atk));
        return BossBulletHitResult::Damaged;
    }

    // body contact: the weak point, a drone, or any hull (flying into the ship hurts)
    if (!playerIsInvincible)
    {
        const float hw = GamePlayer::GetHurtHalfWidth(player);
        const float hh = GamePlayer::GetHurtHalfHeight(player);
        bool touch = false;
        if (g_Phase == 1)
        {
            touch = Collision::CheckAABB(player.x, player.y, hw, hh, BodyX(), g_Y, BODY_HALF_W, BODY_HALF_H);
        }
        else if (g_Phase == 3)
        {
            touch = Collision::CheckAABB(player.x, player.y, hw, hh, WeakX(), g_Y, CoreHalfW(), CoreHalfH());
        }
        for (int s = 0; s < 2 && g_Phase >= 2; ++s)
        {
            if (g_Ship[s].alive && Collision::CheckAABB(player.x, player.y, hw, hh, ShipHitX(s), g_Ship[s].y, SHIP_HALF_W, SHIP_HALF_H)) touch = true;
        }
        if (!touch)
        {
            // five points of the hurt box against the silhouette of the hull

            const float sx = hw * 0.6f;
            const float sy = hh * 0.6f;
            touch = HullSolidAt(player.x, player.y) || HullSolidAt(player.x - sx, player.y - sy) || HullSolidAt(player.x + sx, player.y - sy)
                    || HullSolidAt(player.x - sx, player.y + sy) || HullSolidAt(player.x + sx, player.y + sy);
        }
        if (touch)
        {
            g_LastHitDamage = ScaledHit(Balance::DMG_BOSS_BODY, Balance::BOSS_P3_HIT_MUL);
            std::snprintf(g_LastHitSource, sizeof g_LastHitSource, "boss_body_%s", AtkName(static_cast<int>(g_Id)));
            return BossBulletHitResult::Damaged;
        }
    }
    return BossBulletHitResult::None;
}

int GameBoss::ConsumeAbsorbBonus()
{
    const int v = g_AbsorbBonus;
    g_AbsorbBonus = 0;
    return v;
}

bool GameBoss::BulletAboutToHit(const Player& player, Polarity polarity, float halfWidth, float halfHeight, int frames)
{
    if (g_State != State::Battle) return false;
    for (const Bolt& b : g_Bolts)
    {
        if (!b.active || b.white || b.polarity != polarity) continue;
        float vx, vy;
        Velocity(b.heading, b.speed, vx, vy);
        if (Collision::ReachesAABB(b.x, b.y, vx, vy, b.halfWidth, b.halfHeight, player.x, player.y, halfWidth, halfHeight, frames)) return true;
    }
    return false;
}

int GameBoss::GetLastHitDamage()
{
    return g_LastHitDamage;
}

const char* GameBoss::GetLastHitSource()
{
    return g_LastHitSource;
}

bool GameBoss::IsActive()
{
    return g_State != State::Inactive;
}
bool GameBoss::IsWarning()
{
    return g_State == State::Warning;
}
bool GameBoss::IsArriving()
{
    return g_State == State::Warning || g_State == State::Entering;
}
bool GameBoss::IsBattleStarted()
{
    return g_State == State::Battle || g_State == State::Transition;
}
bool GameBoss::IsDefeated()
{
    return g_State == State::Defeated;
}
bool GameBoss::IsDefeatAnimationFinished()
{
    return g_State == State::Defeated && g_DefeatTimer <= 0;
}
bool GameBoss::IsBerserk()
{
    return g_Berserk && g_State != State::Defeated;
}
bool GameBoss::IsTransitioning()
{
    return g_State == State::Transition;
}
int GameBoss::GetPhase()
{
    return g_Phase;
}
float GameBoss::GetProgress()
{
    if (g_State == State::Defeated) return 1.0f;
    // the phases are one after the other: what is gone of the bar of the phase that runs, plus the whole life of the phases before it
    float done = 0.0f;
    if (g_Phase == 1)
        done = P1_HP - g_P1Hp;
    else if (g_Phase == 2)
        done = P1_HP + (P2_BODY_HP - g_P2Hp);
    else
        done = P1_HP + P2_BODY_HP + (P3_HP - g_P3Hp);
    return Clamp01(done / TOTAL_HP);
}

BossHudInfo GameBoss::GetHudInfo()
{
    BossHudInfo info;
    info.visible = (g_State == State::Battle || g_State == State::Transition);
    info.phase = g_Phase;
    info.segmentWeight[0] = P1_HP / TOTAL_HP;
    info.segmentWeight[1] = P2_BODY_HP / TOTAL_HP;
    info.segmentWeight[2] = P3_HP / TOTAL_HP;
    info.segmentRate[0] = (g_Phase == 1) ? Clamp01(g_P1Hp / P1_HP) : 0.0f;
    float p2 = 1.0f;
    if (g_Phase == 2)
    {
        p2 = Clamp01(g_P2Hp / P2_BODY_HP);
    }
    else if (g_Phase > 2)
    {
        p2 = 0.0f;
    }
    info.segmentRate[1] = p2;
    info.segmentRate[2] = (g_Phase >= 3) ? Clamp01(g_P3Hp / P3_HP) : 1.0f;
    for (int i = 0; i < 2; ++i)
    {
        info.shipAlive[i] = (g_Phase >= 2) && g_Ship[i].alive;
        info.shipRate[i] = info.shipAlive[i] ? Clamp01(g_Ship[i].hp / DroneHp()) : 0.0f;
        info.shipRespawn[i] = (g_Phase >= 2 && !g_Ship[i].alive) ? Clamp01(1.0f - static_cast<float>(g_Ship[i].respawn) / static_cast<float>(DRONE_RESPAWN[g_Phase >= 3 ? 1 : 0]))
                                                                 : 0.0f;
    }
    info.shellClosed = g_Phase == 3 && g_State == State::Battle && !CoreExposed();
    info.vent = static_cast<float>(g_Vent) / static_cast<float>(VENT_FRAMES);
    info.overload = Interruptible();
    info.overloadShare = info.overload ? OverloadShare() : 0.0f;
    info.overloadRate = info.overload ? 1.0f - static_cast<float>(g_ATimer) / static_cast<float>(TelegraphFrames(g_Id)) : 0.0f;
    info.berserk = g_Berserk;
    info.transition = (g_State == State::Transition);
    info.breaks = g_StatBreaks;
    if (g_BannerT > 0)
    {
        info.bannerPhase = g_BannerPhase;
        const float fadeIn = Clamp01(static_cast<float>(175 - g_BannerT) / 14.0f);
        const float fadeOut = Clamp01(static_cast<float>(g_BannerT) / 30.0f);
        info.bannerAlpha = std::min(fadeIn, fadeOut);
    }
    return info;
}

int GameBoss::ConsumeHitStop()
{
    const int v = g_HitStopRequest;
    g_HitStopRequest = 0;
    return v;
}

bool GameBoss::ConsumeShake(int& duration, float& strength)
{
    if (g_ShakeCount <= 0) return false;
    --g_ShakeCount;
    duration = g_ShakeDuration[g_ShakeCount];
    strength = g_ShakeStrength[g_ShakeCount];
    return true;
}

void GameBoss::FreezeForResult()
{
    g_Beam[0].active = g_Beam[1].active = false;
    g_AState = AtkState::Idle;
    g_ATimer = 1000000;
    g_Id = AtkId::None;
    g_FlipAlpha = 0.0f;
}

int GameBoss::ConsumeEnergyReward()
{
    const int v = std::min(g_EnergyReward, 20);
    g_EnergyReward -= v;
    return v;
}

// =====================================================================================
//  drawing
// =====================================================================================

// ------------------------------------------------------------------ support for the roguelite modules (rogue/)
int GameBoss::AbsorbSamePolarityInZone(float centerX, float centerY, float halfWidth, float halfHeight, Polarity polarity)
{
    if (g_State != State::Battle && g_State != State::Transition) return 0;

    int absorbed = 0;
    for (auto& b : g_Bolts)
    {
        if (!b.active || b.white || b.polarity != polarity) continue;
        if (!Collision::CheckAABB(centerX, centerY, halfWidth, halfHeight, b.x, b.y, b.halfWidth, b.halfHeight)) continue;
        b.active = false;
        if (b.homing) ++g_AbsorbBonus;
        ++absorbed;
    }
    return absorbed;
}

void GameBoss::ConvertBulletsToEnergy()
{
    ConvertBoltsToMotes(); // the motes fly to the player and come back through ConsumeEnergyReward()
}

void GameBoss::ClearBullets()
{
    ClearBolts();
}

bool GameBoss::GetTargetPosition(float& x, float& y)
{
    if (g_State != State::Battle) return false;

    if (g_Phase == 3 && !CoreExposed())
    {
        // the shell is closed: the drone that is nearer to the ship is the target
        int best = -1;
        float bestD = 9.0f;
        for (int s = 0; s < 2; ++s)
        {
            if (!g_Ship[s].alive) continue;
            const float d = std::fabs(g_Ship[s].y - g_PY);
            if (d < bestD)
            {
                bestD = d;
                best = s;
            }
        }
        if (best >= 0)
        {
            x = ShipHitX(best);
            y = g_Ship[best].y;
            return true;
        }
    }
    x = WeakX(); // the citadel (phase 1), the hull (phase 2), the reactor (phase 3)
    y = g_Y;
    return true;
}
