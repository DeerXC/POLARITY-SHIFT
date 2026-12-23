#include "game/GameEnemy.h"
#include "game/Wrecks.h"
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

// What an enemy of a type starts with. Its hit points are in Balance::ENEMY_HP.
struct EnemySpec
{
    float halfWidth, halfHeight;
    float vx, vy;
    float amplitude, frequency;     // the wave it flies (Sine)
    float targetX;                  // where it stops (Rival)
    int shotTimer, shotTimerRandom; // steps to its first shot: at least, and up to this many more
    EnemyAttackType attack;
    int score;
};

// in the order of EnemyType
constexpr EnemySpec ENEMY_SPECS[] = {
    {0.059f, 0.094f, 0.0048f, 0.0f, 0.0f, 0.0f, 0.0f, 32, 28, EnemyAttackType::Straight, 100},   // Scout
    {0.054f, 0.087f, 0.0055f, 0.0f, 0.13f, 0.90f, 0.0f, 28, 25, EnemyAttackType::Straight, 200}, // Sine
    {0.095f, 0.145f, 0.0030f, 0.0f, 0.0f, 0.0f, 0.0f, 20, 0, EnemyAttackType::Straight, 700},    // Heavy
    {0.062f, 0.095f, 0.0040f, 0.0f, 0.0f, 0.0f, 0.0f, 0, 0, EnemyAttackType::Straight, 300},     // Charger
    {0.085f, 0.120f, 0.0035f, 0.0f, 0.0f, 0.0f, 0.0f, 0, 0, EnemyAttackType::Fan, 900},          // Turret
    {0.060f, 0.090f, 0.0065f, 0.0f, 0.0f, 0.0f, 0.0f, 0, 0, EnemyAttackType::Aimed, 650},        // Sniper
    {0.060f, 0.090f, 0.0080f, 0.0100f, 0.0f, 0.0f, 0.52f, 120, 0, EnemyAttackType::Aimed, 1600}, // Rival
};

void InitializeEnemyByType(Enemy& enemy, EnemyType type)
{
    const EnemySpec& spec = ENEMY_SPECS[static_cast<int>(type)];
    enemy = {};
    enemy.type = type;
    enemy.state = EnemyState::Enter;
    enemy.x = 1.15f; // (outside of the screen, on the right)
    enemy.halfWidth = spec.halfWidth;
    enemy.halfHeight = spec.halfHeight;
    enemy.vx = spec.vx;
    enemy.vy = spec.vy;
    enemy.amplitude = spec.amplitude;
    enemy.frequency = spec.frequency;
    enemy.targetX = spec.targetX;
    enemy.shotTimer = spec.shotTimer + (spec.shotTimerRandom > 0 ? Rng::Next() % spec.shotTimerRandom : 0);
    enemy.pendingAttackType = spec.attack;
    enemy.scoreValue = spec.score;
    enemy.groupId = -1;
    enemy.maxHp = Balance::ENEMY_HP[static_cast<int>(type)] * Balance::HP_UNIT; // (in tenths of a shot)
    enemy.hp = enemy.maxHp;
    enemy.shield = type == EnemyType::Rival; // (the rival has the shield of an elite)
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
    {
        if (!r.active || r.state != 2 || RailDistance(r, player.x, player.y) >= RAIL_HALF + hurtHalfHeight * ASPECT) continue;
        const float along = (player.x - r.x0) * std::cos(r.angle) + (player.y - r.y0) * ASPECT * std::sin(r.angle);
        if (along < Wrecks::RailReach(r.x0, r.y0, r.angle)) return true; // (the ship is not behind a wreck)
    }
    return false;
}

Polarity GameEnemy::ShownPolarity(const Enemy& enemy)
{
    if (enemy.type == EnemyType::Turret && enemy.state == EnemyState::Attack && enemy.attackPatternIndex == 2)
        return enemy.polarity == Polarity::Red ? Polarity::Blue : Polarity::Red;
    return enemy.polarity;
}

bool GameEnemy::CanBeHit(const Enemy& enemy)
{
    return enemy.active && std::fabs(enemy.x) <= 1.0f;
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
    static const char* const NAMES[9] = {"scout", "sine", "heavy", "charger", "turret", "sniper", "rival", "tide", "cruiser"};
    return (owner >= 0 && owner < 9) ? NAMES[owner] : "enemy";
}

bool GameEnemy::SpawnFieldBullet(EnemyBullet enemyBullets[], int enemyBulletCount, float x, float y, float angle, float speed, Polarity polarity, int owner, int damage)
{
    g_ShooterType = static_cast<int>(EnemyType::Scout);
    if (!SpawnEnemyBullet(enemyBullets, enemyBulletCount, x, y, angle, speed, polarity)) return false;
    EnemyBullet& bullet = enemyBullets[g_LastBulletIndex];
    bullet.owner = owner;
    bullet.damage = damage;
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
