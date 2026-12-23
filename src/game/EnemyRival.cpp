// The mini boss of wave 5: two rivals that read the ship, dodge the piercing beam, and borrow the attacks of the other enemies. Three tiers: full life, half, the last quarter.
#include "game/EnemyInternal.h"
#include "game/GameEnemy.h"
#include "core/Rng.h"
#include "game/GameEffect.h"
#include "game/GameSpecialShot.h"
#include "game/Rift.h"
#include "core/GameAudio.h"
#include "game/ScreenShake.h"
#include "game/GameState.h"
#include "rogue/Modules.h"
#include <algorithm>
#include <cmath>

namespace EnemyInternal
{
bool IsRivalPhaseTwo(const Enemy& enemy)
{
    return enemy.type == EnemyType::Rival && enemy.maxHp > 0 && enemy.hp <= enemy.maxHp / 2;
}

constexpr int RIVAL_LIFE_PERCENT = 130; // each of the twins has this much of the life in Balance::ENEMY_HP

constexpr int RIFT_EXTRA = 4; // bullets more in every volley of the rift

// the duel with two rivals (see SpawnRivalWingman)
int g_NextRivalRole = 0;        // set before Spawn: 1 = the wingman
bool g_RivalWingmanOut = false; // the wingman has joined this duel
bool g_TwinEnabled = true;      // (the tests switch the twin off to look at one rival)
bool g_RivalLogged = false;
int g_RivalsAlive = 0; // rivals on the field (counted at the start of every step)
int g_RivalFrame = -1; // the step in which the velocity of the ship was last updated (once per step, whatever the number of rivals)

// The three tiers of the duel: 1 = full life, 2 = half life (the second half), 3 = the last quarter.
int RivalTier(const Enemy& enemy)
{
    if (enemy.type != EnemyType::Rival || enemy.maxHp <= 0) return 1;
    int tier = 1;
    if (enemy.hp <= enemy.maxHp / 4)
        tier = 3;
    else if (enemy.hp <= enemy.maxHp / 2)
        tier = 2;
    if (g_RivalWingmanOut && g_RivalsAlive <= 1) tier = 3; // the one that is left on its own fights as it does in its last quarter
    return tier;
}

Polarity OppositeOf(Polarity polarity)
{
    return polarity == Polarity::Red ? Polarity::Blue : Polarity::Red;
}

// frames of warning of a move of the mini boss (SelectRivalAttack sets them, GetWarningProgress reads them). Every move that can have the colour of the glow flipped
// against the ship (all but the needles) gives the ship at least 24 frames: the colour switch locks for 18.
int RivalWarningFrames(EnemyAttackType type, int tier)
{
    switch (type)
    {
    case EnemyAttackType::Fan:
        return tier >= 3 ? 24 : (tier == 2 ? 26 : 28);
    case EnemyAttackType::Ring:
        return tier >= 3 ? 28 : (tier == 2 ? 30 : 34);
    case EnemyAttackType::HalfRing:
        return tier >= 3 ? 28 : (tier == 2 ? 30 : 32);
    case EnemyAttackType::Needles:
        return tier >= 2 ? 32 : 38; // the last 12 frames are the locked line
    case EnemyAttackType::Dash:
        return tier >= 3 ? 36 : (tier == 2 ? 40 : 44);
    case EnemyAttackType::Counter:
        return tier >= 2 ? 14 : 18;
    case EnemyAttackType::Mine:
        return tier >= 3 ? 26 : 30;
    case EnemyAttackType::Homing:
        return tier >= 3 ? 24 : 28;
    default:
        return 26;
    }
}

// velocity of the ship as the mini boss sees it (smoothed): the needles are aimed at where the ship is going, not at where it is
float g_RivalPrevPX = 0.0f;
float g_RivalPrevPY = 0.0f;
float g_RivalVelX = 0.0f;
float g_RivalVelY = 0.0f;
bool g_RivalSeen = false;

bool IsRivalInsideSpecialShot(const Enemy& enemy)
{
    if (!GameSpecialShot::IsActive())
    {
        return false;
    }

    const float shotStartX = GameSpecialShot::GetStartX();

    const float shotEndX = GameSpecialShot::GetEndX();

    const float shotCenterY = GameSpecialShot::GetCenterY();

    const float shotHalfHeight = GameSpecialShot::GetHalfHeight();

    const float enemyLeft = enemy.x - enemy.halfWidth;

    const float enemyRight = enemy.x + enemy.halfWidth;

    const float enemyTop = enemy.y + enemy.halfHeight;

    const float enemyBottom = enemy.y - enemy.halfHeight;

    const float shotTop = shotCenterY + shotHalfHeight;

    const float shotBottom = shotCenterY - shotHalfHeight;

    const bool overlapsX = enemyRight >= shotStartX && enemyLeft <= shotEndX;

    const bool overlapsY = enemyTop >= shotBottom && enemyBottom <= shotTop;

    return overlapsX && overlapsY;
}

bool TryBeginRivalEvade(Enemy& enemy)
{
    if (enemy.type != EnemyType::Rival)
    {
        return false;
    }
    if (!GameSpecialShot::IsActive())
    {
        enemy.specialShotReactionUsed = false;
        return false;
    }
    if (enemy.specialShotReactionUsed)
    {
        return false;
    }
    if (enemy.evadeCooldown > 0)
    {
        enemy.specialShotReactionUsed = true;
        return false;
    }
    if (!IsRivalInsideSpecialShot(enemy))
    {
        return false;
    }
    enemy.specialShotReactionUsed = true;
    const bool isPhaseTwo = IsRivalPhaseTwo(enemy);
    const int evadeChance = isPhaseTwo ? 75 : 55;
    const int randomValue = Rng::Next() % 100;
    if (randomValue >= evadeChance)
    {
        return false;
    }
    const float shotCenterY = GameSpecialShot::GetCenterY();
    float evadeDirection = 1.0f;
    if (enemy.y < shotCenterY)
    {
        evadeDirection = -1.0f;
    }
    else if (std::fabs(enemy.y - shotCenterY) < 0.025f)
    {
        evadeDirection = Rng::Next() % 2 == 0 ? 1.0f : -1.0f;
    }
    const float evadeDistance = isPhaseTwo ? 0.36f : 0.30f;
    enemy.targetX = ClampFloat(enemy.x + 0.05f, 0.28f, 0.72f);
    enemy.targetY = ClampFloat(enemy.y + evadeDirection * evadeDistance, -0.68f, 0.68f);
    enemy.state = EnemyState::Evade;
    enemy.warningTimer = 8;
    enemy.stateTimer = 32;
    enemy.shotTimer = 0;
    enemy.evadeCooldown = isPhaseTwo ? 105 : 150;
    // the dodge is seen and heard: a mark above the ship (DrawRivalEvadeWarning), a streak from here to the new place and the ship torn into its two
    // colours (DrawRivalFx), a dash sound and a burst of sparks where it was
    enemy.fxKind = 1;
    enemy.fxX = enemy.x;
    enemy.fxY = enemy.y;
    enemy.fxTimer = 36;
    GameAudio::PlayAt(GameSound::ChargerDash, enemy.x);
    GameEffect::SpawnHit(enemy.x, enemy.y, true);
    return true;
}

const Enemy* OtherRival(const Enemy& self)
{
    if (g_EnemyList == nullptr) return nullptr;
    for (int i = 0; i < g_EnemyListCount; ++i)
        if (&g_EnemyList[i] != &self && g_EnemyList[i].active && g_EnemyList[i].type == EnemyType::Rival) return &g_EnemyList[i];
    return nullptr;
}

void SelectRivalRepositionTarget(Enemy& enemy, const Player& player)
{
    constexpr float MIN_X = 0.28f;
    constexpr float MAX_X = 0.68f;

    constexpr float MIN_Y = -0.62f;
    constexpr float MAX_Y = 0.62f;

    const float distanceX = enemy.x - player.x;

    if (enemy.x < 0.10f)
    {
        // coming back from the end of a dash (it stands at the left wall, where the ship is): it leaves on its own side of the ship, never through it
        enemy.targetX = 0.46f;
        enemy.targetY = ClampFloat(enemy.y + (enemy.y >= player.y ? 0.30f : -0.30f), MIN_Y, MAX_Y);
        return;
    }
    if (distanceX < 0.42f)
    {
        enemy.targetX = enemy.x + 0.22f;
    }
    else if (distanceX > 1.05f)
    {
        enemy.targetX = enemy.x - 0.16f;
    }
    else
    {
        enemy.targetX = 0.42f + static_cast<float>(Rng::Next() % 4) * 0.07f;
    }

    if (enemy.targetX < MIN_X)
    {
        enemy.targetX = MIN_X;
    }

    if (enemy.targetX > MAX_X)
    {
        enemy.targetX = MAX_X;
    }

    const bool isPhaseTwo = IsRivalPhaseTwo(enemy);

    float verticalDistance = 0.28f;

    if (isPhaseTwo)
    {
        verticalDistance = 0.20f;
    }

    // A person sees the energy bar fill up: when the ship can fire its beam any moment, the rival stays out of the lane of the beam (the half height of the beam is 0.10)
    if (GameState::energy * 10 >= GameState::MAX_ENERGY * 9)
    {
        verticalDistance = 0.36f;
    }

    const bool moveAbovePlayer = Rng::Next() % 2 == 0;

    if (moveAbovePlayer)
    {
        enemy.targetY = player.y + verticalDistance;
    }
    else
    {
        enemy.targetY = player.y - verticalDistance;
    }

    const float randomOffset = static_cast<float>(Rng::Next() % 5 - 2) * 0.035f;

    enemy.targetY += randomOffset;

    if (enemy.targetY < MIN_Y)
    {
        enemy.targetY = MIN_Y;
    }

    if (enemy.targetY > MAX_Y)
    {
        enemy.targetY = MAX_Y;
    }

    // two rivals keep apart: the second one takes the other side of the first one's height
    if (const Enemy* other = OtherRival(enemy))
    {
        const float oy = (other->state == EnemyState::Reposition) ? other->targetY : other->y;
        if (std::fabs(enemy.targetY - oy) < 0.40f)
        {
            float y = enemy.targetY >= oy ? oy + 0.40f : oy - 0.40f;
            if (y > MAX_Y || y < MIN_Y) y = enemy.targetY >= oy ? oy - 0.40f : oy + 0.40f;
            enemy.targetY = ClampFloat(y, MIN_Y, MAX_Y);
        }
    }
}

// The mini boss (the rival). A duelist that has the kit of every elite the ship has met, and plays like a person:
//   TURRET   FAN       three volleys of a fan: two of one colour, then (after a pause, with the colour of its glow flipped) one of the other: A A B
//   HEAVY    RING      a ring that turns, then an aimed fan of seven (tier 3: a second ring)
//   SNIPER   NEEDLES   white needles at where the ship is GOING (not absorbable); the line follows the ship and locks for the last 12 frames
//   ORBITER  HALF RING it circles round a point and throws half rings at the ship: A A B (tier 3: A A B B)
//   CHARGER  DASH      it coils back, locks a lane, shoots a fan and rams along it; at the end of the lane it is open for a moment, then it returns
// One move is ONE colour (the flip of the glow in the middle of a fan or half ring announces itself): the bullets of a move never arrive in both colours at once. The rival READS
// the ship: it takes the colour the ship does NOT have about half of the time (the ship has to switch), and the colour the ship has the rest (a free absorb). It chooses its
// moves by how far the ship is (it closes in with the dash when the ship is far, backs off to rings when it is close), never repeats a move, keeps out of the lane of the
// beam when the ship's energy is full, dodges a beam that is already firing (and answers with a counter fan), and in the second half it sometimes chains two moves without a pause.
int RivalMoveIndex(EnemyAttackType type)
{
    switch (type)
    {
    case EnemyAttackType::Fan:
        return 0;
    case EnemyAttackType::Ring:
        return 1;
    case EnemyAttackType::Needles:
        return 2;
    case EnemyAttackType::HalfRing:
        return 3;
    case EnemyAttackType::Dash:
        return 4;
    case EnemyAttackType::Mine:
        return 5;
    case EnemyAttackType::Homing:
        return 6;
    default:
        return -1;
    }
}

// The twins have the moves of every elite: the turret (fan, with the flip of the glow, and the shot that follows the ship), the heavy (ring and fan, and the mines),
// the sniper (white needles), the half rings and the charger (the dash).
constexpr int RIVAL_MOVE_COUNT = 7;
constexpr EnemyAttackType RIVAL_MOVES[RIVAL_MOVE_COUNT] = {EnemyAttackType::Fan,  EnemyAttackType::Ring, EnemyAttackType::Needles, EnemyAttackType::HalfRing,
                                                           EnemyAttackType::Dash, EnemyAttackType::Mine, EnemyAttackType::Homing};

// percent weights of the moves (fan, ring, needles, half ring, dash, mine, homing) for a ship that is far / at a middle distance / close. The two twins have a role: the one
// that was there first (role 0) keeps its distance and fires (the turret, the heavy, the sniper), the one that comes after it (role 1) closes in (the charger, the half rings).
void RivalWeights(const Enemy& enemy, const Player& player, int tier, bool allowDash, int w[RIVAL_MOVE_COUNT])
{
    static const int FAR[RIVAL_MOVE_COUNT] = {22, 10, 28, 10, 30, 8, 14};
    static const int MID[RIVAL_MOVE_COUNT] = {28, 18, 20, 22, 12, 14, 12};
    static const int NEAR[RIVAL_MOVE_COUNT] = {20, 32, 14, 30, 4, 16, 8};
    const float distance = enemy.x - player.x;
    const int* base = distance > 1.05f ? FAR : (distance > 0.65f ? MID : NEAR);
    for (int k = 0; k < RIVAL_MOVE_COUNT; ++k)
    {
        w[k] = base[k];
    }
    if (enemy.rivalRole == 0)
    {
        w[0] += 8;  // fan
        w[2] += 8;  // needles
        w[5] += 10; // mine
        w[6] += 8;  // homing
    }
    else
    {
        w[4] += 14; // dash
        w[3] += 10; // half ring
        w[1] += 8;  // ring
    }
    if (tier >= 2)
    {
        w[4] += 10;
        w[2] += 5;
    }
    if (tier >= 3)
    {
        w[1] += 8;
    }
    if (!allowDash)
    {
        w[4] = 0;
    }
    if (const Enemy* other = OtherRival(enemy)) // one lane at a time
    {
        const bool otherDashes = (other->state == EnemyState::AttackWarning || other->state == EnemyState::Attack) && other->pendingAttackType == EnemyAttackType::Dash;
        if (otherDashes) w[4] = 0;
    }
    if (Rift::Active()) w[2] += 12; // needles: what is white is the danger that no half takes away
    const int last = RivalMoveIndex(enemy.pendingAttackType);
    if (last >= 0)
    {
        w[last] = 0; // it never repeats itself
    }
}

// the colour of the next move: the colour that the ship does not have (it has to switch) about half of the time, the colour it has otherwise
Polarity RivalColour(const Player& player, int tier)
{
    const int chanceOpposite = tier >= 3 ? 60 : (tier == 2 ? 50 : 35);
    return Rng::Next() % 100 < chanceOpposite ? OppositeOf(player.polarity) : player.polarity;
}

void SelectRivalAttack(Enemy& enemy, const Player& player, bool chained = false)
{
    const int tier = RivalTier(enemy);
    int w[RIVAL_MOVE_COUNT];
    RivalWeights(enemy, player, tier, !chained, w);
    int sum = 0;
    for (int k = 0; k < RIVAL_MOVE_COUNT; ++k)
    {
        sum += w[k];
    }
    int roll = Rng::Next() % (sum > 0 ? sum : 1);
    int pick = 0;
    for (int k = 0; k < RIVAL_MOVE_COUNT; ++k)
    {
        if (roll < w[k])
        {
            pick = k;
            break;
        }
        roll -= w[k];
    }
    const EnemyAttackType type = RIVAL_MOVES[pick];
    enemy.pendingAttackType = type;
    enemy.warningTimer = RivalWarningFrames(type, tier);
    enemy.comboLeft = chained ? 1 : 0;
    enemy.targetX = player.x;
    enemy.targetY = player.y;
    if (type != EnemyAttackType::Needles && !Rift::Active()) // (the needles are white; in the rift the place gives the colour)
    {
        const Polarity wanted = RivalColour(player, tier);
        if (wanted != enemy.polarity)
        {
            SwitchEnemyPolarity(enemy); // the glow flips, and the ring of the flip is the announcement
        }
    }
    enemy.state = EnemyState::AttackWarning;
}

// The twin: a rival of the other colour flies in from the right, on the other side of the screen. It is a rival of its own (its own life and its own moves).
// Both have RIVAL_LIFE_PERCENT of the life in the table; when one of the two is down, the other one fights as it does in its second half.
void SpawnRivalWingman(const Enemy& primary)
{
    g_RivalWingmanOut = true;
    g_NextRivalRole = 1;
    const Polarity pol = primary.polarity == Polarity::Red ? Polarity::Blue : Polarity::Red;
    const float y = ClampFloat(primary.y >= 0.0f ? -0.45f : 0.45f, -0.62f, 0.62f);
    if (!GameEnemy::Spawn(g_EnemyList, g_EnemyListCount, EnemyType::Rival, pol, y, primary.groupId)) g_NextRivalRole = 0;
    Mod::LogEvent("rival_twin", "");
    GameAudio::PlayAt(GameSound::RivalTwin, 0.6f); // (a low horn and a glass note)
}

void RivalReposition(Enemy& enemy, const Player& player, int tier)
{
    const bool two = tier >= 2;
    // (after a dash the rival is far to the left: it flies back fast)
    const float moveSpeedX = enemy.x < 0.10f ? 0.022f : (tier >= 3 ? 0.0125f : (two ? 0.0105f : 0.0080f));
    const float moveSpeedY = tier >= 3 ? 0.0155f : (two ? 0.0130f : 0.0100f);
    enemy.x = MoveTowards(enemy.x, enemy.targetX, moveSpeedX);
    enemy.y = MoveTowards(enemy.y, enemy.targetY, moveSpeedY);
    enemy.stateTimer--;
    const bool reachedX = std::fabs(enemy.targetX - enemy.x) <= 0.006f;
    const bool reachedY = std::fabs(enemy.targetY - enemy.y) <= 0.006f;
    if ((reachedX && reachedY) || enemy.stateTimer <= 0)
    {
        enemy.x = enemy.targetX;
        enemy.y = enemy.targetY;
        SelectRivalAttack(enemy, player);
    }
}

void RivalEvade(Enemy& enemy, const Player& player, int tier)
{
    const bool two = tier >= 2;
    if (enemy.warningTimer > 0)
    {
        enemy.warningTimer--;
        return;
    }
    const float evadeSpeedX = two ? 0.0140f : 0.0115f;
    const float evadeSpeedY = two ? 0.0240f : 0.0200f;
    enemy.x = MoveTowards(enemy.x, enemy.targetX, evadeSpeedX);
    enemy.y = MoveTowards(enemy.y, enemy.targetY, evadeSpeedY);
    enemy.stateTimer--;
    const bool reachedX = std::fabs(enemy.targetX - enemy.x) <= 0.006f;
    const bool reachedY = std::fabs(enemy.targetY - enemy.y) <= 0.006f;
    if ((reachedX && reachedY) || enemy.stateTimer <= 0)
    {
        enemy.x = enemy.targetX;
        enemy.y = enemy.targetY;
        // It lands with a flash and answers at once: a quick fan at where the ship is NOW, in a colour chosen by reading the ship. A dodged beam has a price.
        const Polarity wanted = RivalColour(player, tier);
        if (wanted != enemy.polarity && !Rift::Active())
        {
            SwitchEnemyPolarity(enemy);
        }
        GameEffect::SpawnAbsorb(enemy.x, enemy.y, 0.16f, enemy.polarity);
        GameAudio::PlayPolaritySwitch(enemy.polarity == Polarity::Red, enemy.x); // (the rival switches too: the same two voices)
        enemy.fxKind = 2;
        enemy.fxTimer = 16;
        enemy.pendingAttackType = EnemyAttackType::Counter;
        enemy.comboLeft = 0;
        enemy.targetX = player.x;
        enemy.targetY = player.y;
        enemy.warningTimer = RivalWarningFrames(EnemyAttackType::Counter, tier);
        enemy.state = EnemyState::AttackWarning;
        enemy.stateTimer = 0;
    }
}

// The end of a dash: it stands where the lane ended, open to shots, then it goes back.
void RivalRecover(Enemy& enemy, const Player& player)
{
    // if it ended on top of the ship (the ship did not leave the lane) it glides away from it, so that one ram is one hit, not a hit every 84 frames
    if (std::fabs(enemy.x - player.x) < 0.30f && std::fabs(enemy.y - player.y) < 0.30f)
    {
        enemy.y = ClampFloat(enemy.y + (enemy.y >= player.y ? 0.011f : -0.011f), -0.80f, 0.80f);
        enemy.x += 0.004f;
    }
    enemy.stateTimer--;
    if (enemy.stateTimer <= 0)
    {
        enemy.state = EnemyState::Observe;
        enemy.decisionTimer = 4;
    }
}

// The telegraph: the needles and the dash follow the ship until they lock. When it runs out the attack begins.
void RivalWarning(Enemy& enemy, EnemyBullet enemyBullets[], int enemyBulletCount, const Player& player, int tier)
{
    const bool two = tier >= 2;
    if (enemy.pendingAttackType == EnemyAttackType::Needles && enemy.warningTimer > NEEDLE_LOCK_FRAMES)
    {
        // the line follows the ship and aims ahead of it; the last 12 frames it is locked (what the telegraph shows is where the needles go)
        const float lead = 22.0f;
        enemy.targetX = ClampFloat(player.x + g_RivalVelX * lead, -0.92f, 0.10f);
        enemy.targetY = ClampFloat(player.y + g_RivalVelY * lead, -0.80f, 0.80f);
    }
    else if (enemy.pendingAttackType == EnemyAttackType::Dash)
    {
        // the lane follows the ship until 14 frames before the dash, then it is locked; meanwhile the rival coils back (the charger kit)
        if (enemy.warningTimer > 14)
        {
            enemy.targetX = ClampFloat(player.x, -0.92f, 0.30f);
            enemy.targetY = ClampFloat(player.y, -0.78f, 0.78f);
        }
        enemy.x = (std::min)(enemy.x + 0.0014f, 0.76f);
    }
    enemy.warningTimer--;
    if (enemy.warningTimer > 0)
    {
        return;
    }
    enemy.state = EnemyState::Attack;
    enemy.shotTimer = 1;
    enemy.attackPatternIndex = 0;
    if (enemy.pendingAttackType == EnemyAttackType::HalfRing)
    {
        // the orbit: it circles round a point that is one radius to its left (so it starts where it stands), the direction follows its colour
        enemy.targetX = enemy.x - RIVAL_ORBIT_X;
        enemy.targetY = enemy.y;
        enemy.aux = 0.0f;
        enemy.vy = enemy.polarity == Polarity::Red ? 1.0f : -1.0f;
    }
    else if (enemy.pendingAttackType == EnemyAttackType::Dash)
    {
        // the lane: from here to the locked place, and 0.10 beyond it; the rival never leaves the play field
        const float startX = enemy.x - enemy.halfWidth;
        const float dx = enemy.targetX - startX;
        const float dy = (enemy.targetY - enemy.y) * ASPECT;
        const float length = std::sqrt(dx * dx + dy * dy);
        const float speed = tier >= 3 ? 0.034f : (two ? 0.030f : 0.026f);
        if (length > 0.02f)
        {
            enemy.vx = dx / length * speed;
            enemy.vy = dy / length * speed / ASPECT;
        }
        else
        {
            enemy.vx = -speed;
            enemy.vy = 0.0f;
        }
        enemy.aux = length + 0.10f;
        const float aimed = std::atan2(enemy.targetY - enemy.y, enemy.targetX - startX);
        SpawnFanShot(enemyBullets, enemyBulletCount, startX, enemy.y, aimed, PI * 0.16f, two ? 5 : 3, 0.0090f, enemy.polarity);
        GameAudio::PlayAt(GameSound::ChargerDash, enemy.x);
        enemy.fxKind = 1;
        enemy.fxX = enemy.x;
        enemy.fxY = enemy.y;
        enemy.fxTimer = 36;
    }
}

// One step of the dash along the locked lane.
void RivalDash(Enemy& enemy, int tier)
{
    const bool two = tier >= 2;
    enemy.x += enemy.vx;
    enemy.y += enemy.vy;
    enemy.aux -= std::sqrt(enemy.vx * enemy.vx + enemy.vy * enemy.vy * ASPECT * ASPECT);
    enemy.x = ClampFloat(enemy.x, -0.84f, 0.90f);
    enemy.y = ClampFloat(enemy.y, -0.80f, 0.80f);
    const bool wall = enemy.x <= -0.84f || std::fabs(enemy.y) >= 0.80f;
    if (enemy.aux <= 0.0f || wall)
    {
        enemy.vx = enemy.vy = 0.0f;
        enemy.attackCount++;
        enemy.attackPatternIndex = 0;
        enemy.state = EnemyState::Wait;
        enemy.stateTimer = tier >= 3 ? 22 : (two ? 30 : 40);
        GameEffect::SpawnAbsorb(enemy.x, enemy.y, 0.14f, enemy.polarity);
    }
}

// One volley of the attack. True: another one follows after `nextTimer` steps.
bool RivalVolley(Enemy& enemy, EnemyBullet enemyBullets[], int enemyBulletCount, const Player& player, int tier, int& nextTimer)
{
    const bool two = tier >= 2;
    const int wide = Rift::Active() ? RIFT_EXTRA : 0; // (the crack shows when many bullets go through it, and half of them can be absorbed)
    const float startX = enemy.x - enemy.halfWidth;
    const float startY = enemy.y;
    const int index = enemy.attackPatternIndex;
    const float aimed = std::atan2(player.y - startY, player.x - startX);
    bool more = false;
    switch (enemy.pendingAttackType)
    {
    case EnemyAttackType::Fan:
    {
        // the turret kit: A, A, then the glow flips and one of B after a pause. Every volley is aimed at where the ship is NOW.
        const int count = (tier >= 3 ? 9 : (two ? 7 : 5)) + wide;
        const float speed = tier >= 3 ? 0.0096f : 0.0090f;
        if (index == 0)
        {
            SpawnFanShot(enemyBullets, enemyBulletCount, startX, startY, aimed, PI * 0.30f, count, speed, enemy.polarity);
            nextTimer = 18;
        }
        else if (index == 1)
        {
            SpawnFanShot(enemyBullets, enemyBulletCount, startX, startY, aimed + 0.10f, PI * 0.40f, count + 2, speed * 0.97f, enemy.polarity);
            if (!Rift::Active()) SwitchEnemyPolarity(enemy); // the tell: the glow flips to the colour of the next volley
            nextTimer = tier >= 3 ? 38 : (two ? 42 : 46);
        }
        else
        {
            SpawnFanShot(enemyBullets, enemyBulletCount, startX, startY, aimed - 0.10f, PI * 0.40f, count + 2, speed * 0.97f, enemy.polarity);
        }
        enemy.attackPatternIndex++;
        more = enemy.attackPatternIndex < 3;
        break;
    }
    case EnemyAttackType::Ring:
    {
        // the heavy kit: a ring that turns, then an aimed fan of seven; the last quarter adds a second ring that fills the gaps of the first. One colour all through.
        if (index == 0 || index == 2)
        {
            const int count = (two ? 18 : 16) + wide;
            const float halfStep = AIMED_RING_ARC / static_cast<float>(count - 1) * 0.5f; // the second ring fills the gaps of the first one
            SpawnAimedRing(enemyBullets, enemyBulletCount, startX, startY, count, aimed + (index == 2 ? halfStep : 0.0f), 0.0078f, enemy.polarity);
            nextTimer = tier >= 3 ? 24 : (two ? 28 : 34);
        }
        else
        {
            SpawnFanShot(enemyBullets, enemyBulletCount, startX, startY, aimed, PI * 0.42f, 7, 0.0090f, enemy.polarity);
            nextTimer = 22;
        }
        enemy.attackPatternIndex++;
        more = enemy.attackPatternIndex < (tier >= 3 ? 3 : 2);
        break;
    }
    case EnemyAttackType::HalfRing:
    {
        // the half-ring kit: half rings at the ship while it circles: A, A, B (tier 3: A, A, B, B); the glow flips before the third
        const int waves = tier >= 3 ? 4 : 3;
        const int bullets = (tier >= 3 ? 11 : 9) + wide;
        SpawnHalfRingShot(enemyBullets, enemyBulletCount, startX, startY, bullets, aimed + static_cast<float>(index - 1) * 0.12f, PI * 0.92f, 0.0078f, enemy.polarity);
        if (index == 1 && !Rift::Active())
        {
            SwitchEnemyPolarity(enemy);
        }
        enemy.attackPatternIndex++;
        more = enemy.attackPatternIndex < waves;
        nextTimer = two ? 18 : 22;
        break;
    }
    case EnemyAttackType::Mine:
    {
        // the heavy kit: two mines that bracket the ship (they burst into an arc towards it when the fuse is out; absorbed, they give three times the energy)
        SpawnMine(enemyBullets, enemyBulletCount, startX, startY, aimed + 0.26f, OppositeOf(player.polarity));
        SpawnMine(enemyBullets, enemyBulletCount, startX, startY, aimed - 0.26f, OppositeOf(player.polarity));
        if (tier >= 3) SpawnMine(enemyBullets, enemyBulletCount, startX, startY, aimed + PI, player.polarity); // (a third one that drifts past the ship from behind it)
        break;
    }
    case EnemyAttackType::Homing:
    {
        // the turret kit: shots that follow the ship (a short while); absorbed, they give twice the energy
        const int shots = tier >= 3 ? 3 : 2;
        SpawnHomingShot(enemyBullets, enemyBulletCount, startX, startY, player, 0.0078f, enemy.polarity);
        enemy.attackPatternIndex++;
        more = enemy.attackPatternIndex < shots;
        nextTimer = 20;
        break;
    }
    case EnemyAttackType::Needles:
    {
        // the sniper kit: white, fast, at the place that the telegraph locked on; each one a little off the one before (the ship cannot just step aside by a hair)
        const int shots = two || wide > 0 ? 5 : 3;
        static const float OFFSET[5] = {0.0f, 0.08f, -0.08f, 0.16f, -0.16f};
        const float angle = std::atan2(enemy.targetY + OFFSET[index % 5] - startY, enemy.targetX - startX);
        SpawnEnemyBullet(enemyBullets, enemyBulletCount, startX, startY, angle, 0.0200f, enemy.polarity, false, 0.0f, 0, true);
        enemy.attackPatternIndex++;
        more = enemy.attackPatternIndex < shots;
        nextTimer = tier >= 3 ? 6 : 8;
        break;
    }
    case EnemyAttackType::Counter:
        SpawnFanShot(enemyBullets, enemyBulletCount, startX, startY, std::atan2(enemy.targetY - startY, enemy.targetX - startX), PI * 0.30f, two ? 9 : 7, 0.0112f, enemy.polarity);
        break;
    default:
        break;
    }
    return more;
}

void RivalAttack(Enemy& enemy, EnemyBullet enemyBullets[], int enemyBulletCount, const Player& player, int tier)
{
    const bool two = tier >= 2;
    const EnemyAttackType move = enemy.pendingAttackType;
    if (move == EnemyAttackType::Dash)
    {
        RivalDash(enemy, tier);
        return;
    }
    if (move == EnemyAttackType::HalfRing)
    {
        enemy.aux += 0.060f * enemy.vy;
        enemy.x = ClampFloat(enemy.targetX + std::cos(enemy.aux) * RIVAL_ORBIT_X, 0.30f, 0.72f);
        enemy.y = ClampFloat(enemy.targetY + std::sin(enemy.aux) * RIVAL_ORBIT_Y, -0.66f, 0.66f);
    }
    enemy.shotTimer--;
    if (enemy.shotTimer > 0)
    {
        return;
    }
    int nextTimer = 0;
    const bool more = RivalVolley(enemy, enemyBullets, enemyBulletCount, player, tier, nextTimer);
    if (more)
    {
        enemy.shotTimer = nextTimer;
        return;
    }
    enemy.attackCount++;
    enemy.attackPatternIndex = 0;
    enemy.vy = 0.0f;
    // In the second half it sometimes chains a second move without a pause (never twice in a row, never a dash): the warning of the second move is still whole.
    const bool wasChained = enemy.comboLeft > 0;
    enemy.comboLeft = 0;
    if (!wasChained && tier >= 2 && move != EnemyAttackType::Counter && Rng::Next() % 100 < (tier >= 3 ? 40 : 25))
    {
        SelectRivalAttack(enemy, player, true);
        enemy.shotTimer = 0;
        return;
    }
    enemy.state = EnemyState::Observe;
    enemy.decisionTimer = tier >= 3 ? 4 + Rng::Next() % 4 : (two ? 6 + Rng::Next() % 5 : 9 + Rng::Next() % 6);
    enemy.shotTimer = 0;
    enemy.warningTimer = 0;
}

// Two rivals do not fly through each other: while they move about (not during a dash) the one pushes the other away.
void PushRivalsApart(Enemy& enemy)
{
    if (enemy.state == EnemyState::Enter || enemy.state == EnemyState::Observe || enemy.state == EnemyState::Reposition || enemy.state == EnemyState::Wait
        || enemy.state == EnemyState::Evade)
    {
        if (const Enemy* other = OtherRival(enemy))
        {
            const float dx = enemy.x - other->x;
            const float dy = enemy.y - other->y;
            if (std::fabs(dx) < (enemy.halfWidth + other->halfWidth) * 1.7f && std::fabs(dy) < (enemy.halfHeight + other->halfHeight) * 1.7f)
            {
                // (the one that is charging stands still: the other one gives way)
                const bool otherCharges = other->state == EnemyState::AttackWarning || other->state == EnemyState::Attack;
                enemy.y = ClampFloat(enemy.y + (dy >= 0.0f ? 0.020f : -0.020f) * (otherCharges ? 1.5f : 1.0f), -0.80f, 0.80f);
                enemy.x = ClampFloat(enemy.x + (dx >= 0.0f ? 0.006f : -0.006f), -0.9f, 1.2f);
            }
        }
    }
}

// Where the ship is going (the needles are aimed ahead of it).
void MeasurePlayer(const Player& player)
{
    if (!g_RivalSeen)
    {
        g_RivalSeen = true;
        g_RivalPrevPX = player.x;
        g_RivalPrevPY = player.y;
        g_RivalVelX = g_RivalVelY = 0.0f;
    }
    if (g_RivalFrame != g_UpdateFrame) // (the ship is measured once per step, not once per rival)
    {
        g_RivalFrame = g_UpdateFrame;
        g_RivalVelX = g_RivalVelX * 0.7f + (player.x - g_RivalPrevPX) * 0.3f;
        g_RivalVelY = g_RivalVelY * 0.7f + (player.y - g_RivalPrevPY) * 0.3f;
        g_RivalPrevPX = player.x;
        g_RivalPrevPY = player.y;
    }
}

// The second half and the last quarter of the duel begin with a flash: the rival stops for a moment, two shock rings run out of it, the armour cracks (DrawRivalFx).
// True in the step in which that happens.
bool BeginRivalTier(Enemy& enemy, int tier)
{
    if (!((tier >= 2 && !enemy.phaseTwoShown) || (tier >= 3 && !enemy.phaseThreeShown))) return false;
    if (tier >= 2) enemy.phaseTwoShown = true;
    if (tier >= 3) enemy.phaseThreeShown = true;
    enemy.fxKind = 3;
    enemy.fxTimer = 44;
    enemy.state = EnemyState::Observe;
    enemy.decisionTimer = 44;
    enemy.warningTimer = 0;
    GameEffect::SpawnAbsorb(enemy.x, enemy.y, 0.20f, enemy.polarity);
    GameEffect::SpawnExplosion(enemy.x, enemy.y, 0.09f);
    GameAudio::PlayAt(GameSound::BossBerserk, enemy.x);
    ScreenShake::Start(Shake::Blow);
    return true;
}

void ResetRivals()
{
    g_RivalSeen = false;
    g_RivalWingmanOut = false;
    g_RivalFrame = -1;
    g_RivalPrevPX = g_RivalPrevPY = 0.0f;
    g_RivalVelX = g_RivalVelY = 0.0f;
}

// a rival that has just been spawned
void SetUpRival(Enemy& enemy)
{
    g_RivalSeen = false;
    enemy.rivalRole = g_NextRivalRole;
    enemy.maxHp = (enemy.maxHp * RIVAL_LIFE_PERCENT) / 100;
    enemy.hp = enemy.maxHp;
    if (g_NextRivalRole == 0) g_RivalWingmanOut = false; // a new duel
    g_NextRivalRole = 0;
}

// the start of every step
void CountRivals(const Enemy enemies[], int enemyCount)
{
    int rivals = 0;
    for (int i = 0; i < enemyCount; i++)
        if (enemies[i].active && enemies[i].type == EnemyType::Rival) ++rivals;
    if (rivals > 0 && g_RivalsAlive == 0 && !g_RivalLogged)
    {
        Mod::LogEvent("rival_start", "");
        g_RivalLogged = true;
    }
    if (rivals == 0 && g_RivalsAlive > 0)
    {
        Mod::LogEvent("rival_end", "");
        g_RivalLogged = false;
    }
    g_RivalsAlive = rivals;
}

void UpdateRival(Enemy& enemy, EnemyBullet enemyBullets[], int enemyBulletCount, const Player& player)
{
    enemy.moveTime += 1.0f / 60.0f;
    if (enemy.polaritySwitchTimer > 0)
    {
        enemy.polaritySwitchTimer--;
    }
    if (enemy.evadeCooldown > 0)
    {
        enemy.evadeCooldown--;
    }
    if (enemy.fxTimer > 0)
    {
        enemy.fxTimer--;
    }
    else
    {
        enemy.fxKind = 0;
    }
    PushRivalsApart(enemy);
    if (!GameSpecialShot::IsActive())
    {
        enemy.specialShotReactionUsed = false;
    }
    MeasurePlayer(player);
    // the twin comes in a moment after the first one has taken its place (the duel is always against the two of them)
    if (g_TwinEnabled && enemy.rivalRole == 0 && !g_RivalWingmanOut && g_RivalsAlive == 1 && enemy.age > 40) SpawnRivalWingman(enemy);
    const int tier = RivalTier(enemy);
    if (BeginRivalTier(enemy, tier)) return;
    const bool canReactToSpecialShot = enemy.state == EnemyState::Observe || enemy.state == EnemyState::Reposition || enemy.state == EnemyState::AttackWarning;
    if (canReactToSpecialShot && TryBeginRivalEvade(enemy)) return;
    switch (enemy.state)
    {
    case EnemyState::Enter:
        enemy.x = MoveTowards(enemy.x, 0.58f, 0.0090f);
        enemy.y = MoveTowards(enemy.y, enemy.y >= 0.0f ? 0.36f : -0.36f, 0.0090f); // (one above and one below: in the rift each has a half of its own)
        if (std::fabs(enemy.x - 0.58f) <= 0.005f)
        {
            enemy.x = 0.58f;
            enemy.state = EnemyState::Observe;
            enemy.decisionTimer = 16 + Rng::Next() % 10;
        }
        break;
    case EnemyState::Observe:
        enemy.decisionTimer--;
        if (enemy.decisionTimer > 0)
        {
            break;
        }
        SelectRivalRepositionTarget(enemy, player);
        enemy.state = EnemyState::Reposition;
        enemy.stateTimer = 75;
        break;
    case EnemyState::Reposition:
        RivalReposition(enemy, player, tier);
        break;
    case EnemyState::Evade:
        RivalEvade(enemy, player, tier);
        break;
    case EnemyState::Wait:
        RivalRecover(enemy, player);
        break;
    case EnemyState::AttackWarning:
        RivalWarning(enemy, enemyBullets, enemyBulletCount, player, tier);
        break;
    case EnemyState::Attack:
        RivalAttack(enemy, enemyBullets, enemyBulletCount, player, tier);
        break;
    case EnemyState::Exit:
        enemy.x += 0.0090f;
        break;
    default:
        break;
    }
}
} // namespace EnemyInternal

void GameEnemy::SetTwinEnabled(bool enabled)
{
    EnemyInternal::g_TwinEnabled = enabled;
}
