#include "game/GameEnemy.h"
#include "core/Rng.h"
#include "game/EnemyInternal.h"
#include "game/GameVfx.h"
#include "game/EnemyArt.h"
#include "game/GameEffect.h"

#include "core/GameAudio.h"
#include "rogue/Balance.h"
#include "rogue/Modules.h"

#include <cmath>

namespace EnemyInternal
{
int g_UpdateFrame = 0;

void VisualColor(Polarity p, float& r, float& g, float& b)
{
    GameVfx::GetPolarityColor(p == Polarity::Red, r, g, b);
}

void InitializeEnemyByType(Enemy& enemy, EnemyType type)
{
    enemy.type = type;
    enemy.state = EnemyState::Enter;

    enemy.x = 1.15f;
    enemy.y = 0.0f;

    enemy.vx = 0.0f;
    enemy.vy = 0.0f;

    enemy.baseY = 0.0f;
    enemy.moveTime = 0.0f;
    enemy.amplitude = 0.0f;
    enemy.frequency = 0.0f;

    enemy.targetX = 0.0f;
    enemy.targetY = 0.0f;

    enemy.hp = 1;
    enemy.maxHp = 1;

    enemy.stateTimer = 0;
    enemy.shotTimer = 120;
    enemy.hitFlashTimer = 0;

    enemy.attackPatternIndex = 0;
    enemy.warningTimer = 0;

    enemy.attackCount = 0;
    enemy.decisionTimer = 0;
    enemy.polaritySwitchTimer = 0;

    enemy.evadeCooldown = 0;
    enemy.specialShotReactionUsed = false;

    enemy.pendingAttackType = EnemyAttackType::Straight;

    enemy.scoreValue = 100;
    enemy.groupId = -1;
    enemy.fxX = 0.0f;
    enemy.fxY = 0.0f;
    enemy.fxKind = 0;
    enemy.fxTimer = 0;
    enemy.phaseTwoShown = false;
    enemy.phaseThreeShown = false;
    enemy.comboLeft = 0;
    enemy.aux = 0.0f;
    enemy.age = 0;
    enemy.kick = 0;
    enemy.elite = false;
    enemy.shield = false;
    enemy.cycle = 0;
    enemy.dashes = 0;
    enemy.rivalRole = 0;
    switch (type)
    {
    case EnemyType::Scout:
        enemy.halfWidth = 0.059f; // (x 1.18: it read too small)
        enemy.halfHeight = 0.094f;

        enemy.vx = 0.0048f;

        enemy.hp = 1;
        enemy.maxHp = 1;

        enemy.shotTimer = 32 + Rng::Next() % 28;

        enemy.scoreValue = 100;
        break;

    case EnemyType::Sine:
        enemy.halfWidth = 0.054f; // (x 1.18)
        enemy.halfHeight = 0.087f;

        enemy.vx = 0.0055f;

        enemy.amplitude = 0.13f;
        enemy.frequency = 0.90f;

        enemy.hp = 2;
        enemy.maxHp = 2;

        enemy.shotTimer = 28 + Rng::Next() % 25;

        enemy.scoreValue = 200;
        break;

    case EnemyType::Heavy:
        enemy.halfWidth = 0.095f;
        enemy.halfHeight = 0.145f;

        enemy.vx = 0.0030f;
        enemy.vy = 0.0f;

        enemy.hp = 16;
        enemy.maxHp = 16;

        enemy.stateTimer = 0;
        enemy.shotTimer = 20;

        enemy.scoreValue = 700;
        break;

    case EnemyType::Charger:
        enemy.halfWidth = 0.062f; // (x 1.12)
        enemy.halfHeight = 0.095f;

        enemy.vx = 0.0040f;
        enemy.vy = 0.0f;

        enemy.hp = 2;
        enemy.maxHp = 2;

        enemy.stateTimer = 0;
        enemy.shotTimer = 0;

        enemy.scoreValue = 300;
        break;

    case EnemyType::Turret:
        enemy.halfWidth = 0.085f;
        enemy.halfHeight = 0.120f;

        enemy.vx = 0.0035f;
        enemy.vy = 0.0f;

        enemy.hp = 22;
        enemy.maxHp = 22;

        enemy.stateTimer = 0;
        enemy.shotTimer = 0;
        enemy.warningTimer = 0;

        enemy.attackPatternIndex = 0;

        enemy.pendingAttackType = EnemyAttackType::Fan;

        enemy.scoreValue = 900;
        break;

    case EnemyType::Sniper:
        enemy.halfWidth = 0.060f;
        enemy.halfHeight = 0.090f;

        enemy.vx = 0.0065f;
        enemy.vy = 0.0f;

        enemy.hp = 14;
        enemy.maxHp = 14;

        enemy.stateTimer = 0;
        enemy.shotTimer = 0;
        enemy.warningTimer = 0;

        enemy.attackPatternIndex = 0;

        enemy.pendingAttackType = EnemyAttackType::Aimed;

        enemy.scoreValue = 650;
        break;

    case EnemyType::Rival:
        enemy.halfWidth = 0.060f;
        enemy.halfHeight = 0.090f;

        enemy.vx = 0.0080f;
        enemy.vy = 0.0100f;

        enemy.hp = 40;
        enemy.maxHp = 40;

        enemy.targetX = 0.52f;
        enemy.targetY = 0.0f;

        enemy.stateTimer = 0;
        enemy.shotTimer = 120;
        enemy.hitFlashTimer = 0;
        enemy.damageCooldown = 0;

        enemy.attackPatternIndex = 0;
        enemy.attackCount = 0;
        enemy.decisionTimer = 0;
        enemy.polaritySwitchTimer = 0;

        enemy.pendingAttackType = EnemyAttackType::Aimed;

        enemy.scoreValue = 1600;
        break;
    }

    // the hit points come from one table (Balance.h), in tenths of a shot
    enemy.maxHp = Balance::ENEMY_HP[static_cast<int>(type)] * Balance::HP_UNIT;
    enemy.hp = enemy.maxHp;
    enemy.shield = (type == EnemyType::Rival); // (the rival has the shield of an elite)
}

float ClampFloat(float value, float minimum, float maximum)
{
    if (value < minimum)
    {
        return minimum;
    }

    if (value > maximum)
    {
        return maximum;
    }

    return value;
}

float MoveTowards(float current, float target, float maxDelta)
{
    if (current < target)
    {
        current += maxDelta;

        if (current > target)
        {
            current = target;
        }
    }
    else if (current > target)
    {
        current -= maxDelta;

        if (current < target)
        {
            current = target;
        }
    }

    return current;
}

float NormalizeAngle(float angle)
{
    while (angle > PI)
    {
        angle -= PI * 2.0f;
    }

    while (angle < -PI)
    {
        angle += PI * 2.0f;
    }

    return angle;
}

// ---- elites do not pile up ---------------------------------------------------------------------------------------------------
// Heavy / turret / sniper / rival are big and all stop at x = 0.6 .. 0.7. Two of them that come in at the same height would
// sit on top of each other, so a new elite is moved to the nearest height where it has room, and a sniper that repositions picks a
// height that is free, too.
Enemy* g_EnemyList = nullptr; // the enemy array of the Spawn / Update call that is running
int g_EnemyListCount = 0;

// the big ships (they stop at x = 0.6 .. 0.75 and must not sit on top of each other)
bool IsEliteEnemy(EnemyType type)
{
    return type == EnemyType::Heavy || type == EnemyType::Turret || type == EnemyType::Sniper || type == EnemyType::Rival;
}

void MakeElite(Enemy& enemy)
{
    int hp = 0;
    switch (enemy.type)
    {
    case EnemyType::Turret:
        hp = Balance::ELITE_HP_TURRET;
        break;
    case EnemyType::Sniper:
        hp = Balance::ELITE_HP_SNIPER;
        break;
    case EnemyType::Heavy:
        hp = Balance::ELITE_HP_HEAVY;
        enemy.vx *= 0.85f;
        break;
    case EnemyType::Charger:
        hp = Balance::ELITE_HP_CHARGER;
        break;
    default:
        return;
    }
    enemy.elite = true;
    enemy.shield = true;
    enemy.maxHp = hp * Balance::HP_UNIT;
    enemy.hp = enemy.maxHp;
    enemy.halfWidth *= Balance::ELITE_SIZE;
    enemy.halfHeight *= Balance::ELITE_SIZE;
    enemy.scoreValue *= 3;
}

// distance to the nearest other elite minus the room the two bodies need: >= 0 means the height is free
float EliteClearance(float y, float halfHeight, const Enemy* self)
{
    float clearance = 10.0f;
    if (g_EnemyList == nullptr)
    {
        return clearance;
    }
    for (int i = 0; i < g_EnemyListCount; i++)
    {
        const Enemy& other = g_EnemyList[i];

        if (&other == self || !other.active || !IsEliteEnemy(other.type))
        {
            continue;
        }
        const float needed = (halfHeight + other.halfHeight) * 1.25f + 0.04f;
        const float room = std::fabs(y - other.y) - needed;
        if (room < clearance)
        {
            clearance = room;
        }
    }
    return clearance;
}

float PickEliteSpawnY(EnemyType type, float requestedY, float halfHeight)
{
    (void)type;
    const float limit = 0.64f;
    constexpr float STEP = 0.06f;
    float bestY = ClampFloat(requestedY, -limit, limit);
    float bestRoom = EliteClearance(bestY, halfHeight, nullptr);
    if (bestRoom >= 0.0f)
    {
        return bestY;
    }
    for (int k = 1; k <= 24; k++)
    {
        for (int side = 0; side < 2; side++)
        {
            const float y = ClampFloat(requestedY + (side == 0 ? 1.0f : -1.0f) * STEP * static_cast<float>(k), -limit, limit);
            const float room = EliteClearance(y, halfHeight, nullptr);
            if (room >= 0.0f)
            {
                return y;
            }
            if (room > bestRoom)
            {
                bestRoom = room;
                bestY = y;
            }
        }
    }
    return bestY; // nothing is free: the place with the most room
}

bool g_NextElite = false; // set by GameEnemy::SpawnElite for the Spawn that follows
}

using namespace EnemyInternal;

void GameEnemy::Initialize(Enemy enemies[], int enemyCount, EnemyBullet enemyBullets[], int enemyBulletCount)
{
    EnemyArt::Reset();
    ResetRivals();
    g_UpdateFrame = 0;
    g_ShooterType = 0;
    g_LastBulletIndex = -1;
    for (Rail& rail : g_Rails)
        rail = {};
    for (auto& v : g_MuzzleVisuals)
        v = {};

    for (int i = 0; i < enemyCount; i++)
    {
        enemies[i] = {};
        enemies[i].active = false;
    }

    for (int i = 0; i < enemyBulletCount; i++)
    {
        enemyBullets[i] = {};
        enemyBullets[i].active = false;
    }
}

bool GameEnemy::Spawn(Enemy enemies[], int enemyCount, EnemyType type, Polarity polarity, float spawnY, int groupId)
{
    for (int i = 0; i < enemyCount; i++)
    {
        if (enemies[i].active)
        {
            continue;
        }

        InitializeEnemyByType(enemies[i], type);
        if (g_NextElite) MakeElite(enemies[i]);
        g_NextElite = false;

        enemies[i].polarity = polarity;
        if (type == EnemyType::Rival) SetUpRival(enemies[i]);

        float y = spawnY;
        if (IsEliteEnemy(type))
        {
            g_EnemyList = enemies; // (enemies[i] is still inactive: it does not count itself)
            g_EnemyListCount = enemyCount;
            y = PickEliteSpawnY(type, spawnY, enemies[i].halfHeight);
        }

        enemies[i].y = y;
        enemies[i].baseY = y;
        enemies[i].groupId = groupId;
        enemies[i].prevX = enemies[i].x; // (render interpolation: a new enemy does not slide in from the origin)
        enemies[i].prevY = enemies[i].y;

        const int shotDelayOffset = (i % 4) * 12;

        enemies[i].shotTimer += shotDelayOffset;

        enemies[i].active = true;

        return true;
    }

    return false;
}

bool GameEnemy::SpawnElite(Enemy enemies[], int enemyCount, EnemyType type, Polarity polarity, float spawnY, int groupId)
{
    g_NextElite = true;
    const bool ok = Spawn(enemies, enemyCount, type, polarity, spawnY, groupId);
    g_NextElite = false;
    return ok;
}

bool GameEnemy::RailHits(const Player& player, float hurtHalfHeight)
{
    for (const Rail& r : g_Rails)
        if (r.active && r.state == 2 && RailDistance(r, player.x, player.y) < RAIL_HALF + hurtHalfHeight * ASPECT) return true;
    return false;
}

Polarity GameEnemy::ShownPolarity(const Enemy& enemy)
{
    if (enemy.type == EnemyType::Turret && enemy.state == EnemyState::Attack && enemy.attackPatternIndex == 2)
        return enemy.polarity == Polarity::Red ? Polarity::Blue : Polarity::Red;
    return enemy.polarity;
}

bool GameEnemy::IsBigShip(const Enemy& enemy)
{
    return enemy.elite || enemy.type == EnemyType::Heavy || enemy.type == EnemyType::Turret || enemy.type == EnemyType::Sniper || enemy.type == EnemyType::Rival;
}

int GameEnemy::GetRailsForSim(float* x0, float* y0, float* angle, int* framesUntil, int capacity)
{
    int n = 0;
    for (const Rail& r : g_Rails)
    {
        if (!r.active || n >= capacity) continue;
        x0[n] = r.x0;
        y0[n] = r.y0;
        angle[n] = r.angle;
        framesUntil[n] = r.state == 1 ? RAIL_WARN - r.t : 0;
        ++n;
    }
    return n;
}

const char* GameEnemy::OwnerName(int owner)
{
    static const char* const NAMES[8] = {"scout", "sine", "heavy", "charger", "turret", "sniper", "rival", "tide"};
    return (owner >= 0 && owner < 8) ? NAMES[owner] : "enemy";
}

bool GameEnemy::SpawnTideBullet(EnemyBullet enemyBullets[], int enemyBulletCount, float x, float y, float speed, Polarity polarity)
{
    g_ShooterType = static_cast<int>(EnemyType::Scout);
    if (!SpawnEnemyBullet(enemyBullets, enemyBulletCount, x, y, PI, speed, polarity)) return false;
    EnemyBullet& bullet = enemyBullets[g_LastBulletIndex];
    bullet.owner = OWNER_TIDE;
    bullet.damage = Balance::DMG_TIDE;
    return true;
}

// First thing of every world step: remember where everything is, so that the drawing can blend from there to the new position.
void GameEnemy::BeginStep(Enemy enemies[], int enemyCount, EnemyBullet enemyBullets[], int enemyBulletCount)
{
    for (int i = 0; i < enemyCount; i++)
    {
        enemies[i].prevX = enemies[i].x;
        enemies[i].prevY = enemies[i].y;
    }
    for (int i = 0; i < enemyBulletCount; i++)
    {
        enemyBullets[i].prevX = enemyBullets[i].x;
        enemyBullets[i].prevY = enemyBullets[i].y;
    }
}

void GameEnemy::Update(Enemy enemies[], int enemyCount, EnemyBullet enemyBullets[], int enemyBulletCount, const Player& player)
{
    for (auto& v : g_MuzzleVisuals)
        if (v.timer > 0) --v.timer;

    ++g_UpdateFrame;

    g_EnemyList = enemies;
    g_EnemyListCount = enemyCount;
    CountRivals(enemies, enemyCount);

    for (int i = 0; i < enemyCount; i++)
    {
        if (!enemies[i].active)
        {
            continue;
        }

        if (enemies[i].hitFlashTimer >= 4)
        {
            const bool heavyHit = enemies[i].type != EnemyType::Scout && enemies[i].type != EnemyType::Sine && enemies[i].type != EnemyType::Charger;

            const float random = GameVfx::Hash(g_UpdateFrame * 7 + i * 13 + enemies[i].hp);

            GameEffect::SpawnHit(enemies[i].x - enemies[i].halfWidth * 0.55f, enemies[i].y + (random - 0.5f) * enemies[i].halfHeight * 0.9f, heavyHit);
        }

        if (enemies[i].hitFlashTimer > 0)
        {
            enemies[i].hitFlashTimer--;
        }

        if (enemies[i].damageCooldown > 0)
        {
            enemies[i].damageCooldown--;
        }

        g_ShooterType = static_cast<int>(enemies[i].type);
        ++enemies[i].age;
        if (enemies[i].kick > 0)
        {
            --enemies[i].kick;
        }
        const int bulletsBefore = g_BulletsSpawned;
        const EnemyState stateBefore = enemies[i].state;

        switch (enemies[i].type)
        {
        case EnemyType::Scout:
            UpdateScout(enemies[i], enemyBullets, enemyBulletCount);
            break;

        case EnemyType::Sine:
            UpdateSine(enemies[i], enemyBullets, enemyBulletCount, player);
            break;

        case EnemyType::Heavy:
            UpdateHeavy(enemies[i], enemyBullets, enemyBulletCount, player);
            break;

        case EnemyType::Charger:
            UpdateCharger(enemies[i], enemyBullets, enemyBulletCount, player);
            break;

        case EnemyType::Turret:
            UpdateTurret(enemies[i], enemyBullets, enemyBulletCount, player);
            break;

        case EnemyType::Sniper:
            UpdateSniper(enemies[i], enemyBullets, enemyBulletCount, player);
            break;

        case EnemyType::Rival:
            UpdateRival(enemies[i], enemyBullets, enemyBulletCount, player);
            break;
        }

        // it fired in this step: the art kicks the hull back (not the charger: its bullets leave to the sides)
        if (g_BulletsSpawned != bulletsBefore && enemies[i].type != EnemyType::Charger) enemies[i].kick = 8;
        // the two threats that have a telegraph on the screen and had none for the ears: a charger that locks its lane, a sniper that takes aim (cues: they lower the world for a moment)
        if (enemies[i].state != stateBefore)
        {
            if (enemies[i].type == EnemyType::Charger && enemies[i].state == EnemyState::ChargeWarning) GameAudio::PlayAt(GameSound::ChargerWarning, enemies[i].x);
            if (enemies[i].type == EnemyType::Sniper && enemies[i].state == EnemyState::AttackWarning) GameAudio::PlayAt(GameSound::SniperLock, enemies[i].x);
        }

        if (enemies[i].x < -1.3f || enemies[i].x > 1.4f || enemies[i].y < -1.3f || enemies[i].y > 1.3f)
        {
            enemies[i].active = false;
        }
    }

    UpdateRails();
    UpdateEnemyBulletArray(enemyBullets, enemyBulletCount, player);
    EnemyArt::Update(enemies, enemyCount);
}

bool GameEnemy::HasActiveEnemy(const Enemy enemies[], int enemyCount)
{
    for (int i = 0; i < enemyCount; i++)
    {
        if (enemies[i].active)
        {
            return true;
        }
    }

    return false;
}
