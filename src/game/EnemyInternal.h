#pragma once

// What the files of the enemies share: the numbers and types, the state, and the functions that more than one of them needs. It is not for the rest of the game: that is
// GameEnemy.h.
//   GameEnemy.cpp     the types of enemies and their elite versions, the spawn, the step of all of them
//   EnemyMoves.cpp    what the ordinary enemies do
//   EnemyRival.cpp    the mini boss (two rivals)
//   EnemyBullets.cpp  the bullets, the mines, the rail
//   EnemyDraw.cpp     how they are drawn (EnemyArt.cpp: their hulls)

#include "game/GameTypes.h"
#include "game/GameVfx.h"

namespace EnemyInternal
{
inline constexpr float ASPECT = GameVfx::ASPECT;
inline constexpr float PI = 3.1415926535f;
inline constexpr int MUZZLE_VISUAL_MAX = 64;
inline constexpr int RAIL_WARN = 48;
inline constexpr int RAIL_FIRE = 16;
inline constexpr float RAIL_HALF = 0.024f;
inline constexpr int MINE_FUSE = 130;
inline constexpr int NEEDLE_LOCK_FRAMES = 12;
inline constexpr float RIVAL_ORBIT_X = 0.10f; // the orbit of the half ring move: radii in normalized units
inline constexpr float RIVAL_ORBIT_Y = 0.24f;
// An "aimed ring": the bullets of a ring that fly away from the ship are wasted (the ship is on the left, most of the screen is behind the enemy), so every ring of the
// enemies is a wide arc that is centred on the ship. The number of bullets stays the same: they are closer together, and all of them are bullets that can hit the ship
// (or that it can absorb).
inline constexpr float AIMED_RING_ARC = PI * 0.85f; // 153 degrees: only the bullets within about 35 degrees of the line to the ship can reach it from the other side of the screen
inline constexpr float MINE_SIZE = 1.9f;

struct MuzzleVisual
{
    float x = 0.0f;
    float y = 0.0f;
    float angle = 0.0f;
    Polarity polarity = Polarity::Blue;
    int timer = 0;
};

// the rail of the elite sniper: shown (it does not move), then on for RAIL_FIRE steps. Kept here, not as a bullet: Combat asks GameEnemy::RailHits.
struct Rail
{
    bool active;
    int state; // 1 warning, 2 firing
    int t;
    float x0, y0, angle;
};

extern MuzzleVisual g_MuzzleVisuals[MUZZLE_VISUAL_MAX];
extern Rail g_Rails[4];
extern int g_UpdateFrame;
extern Enemy* g_EnemyList;
extern int g_EnemyListCount;
extern int g_ShooterType;
extern int g_LastBulletIndex;
extern int g_BulletsSpawned;

// ---- GameEnemy.cpp
void VisualColor(Polarity p, float& r, float& g, float& b);
float ClampFloat(float value, float minimum, float maximum);
float MoveTowards(float current, float target, float maxDelta);
float NormalizeAngle(float angle);
float EliteClearance(float y, float halfHeight, const Enemy* self);

// ---- EnemyBullets.cpp
void StartRail(float x0, float y0, float tx, float ty);
void UpdateRails();
float RailDistance(const Rail& r, float px, float py);
bool SpawnEnemyBullet(EnemyBullet enemyBullets[], int enemyBulletCount, float x, float y, float angle, float speed, Polarity polarity, bool isHoming = false, float turnRate = 0.0f,
                      int homingTimer = 0, bool white = false);
void SpawnAimedRing(EnemyBullet enemyBullets[], int enemyBulletCount, float x, float y, int shotCount, float aimAngle, float speed, Polarity polarity, float arc = AIMED_RING_ARC);
void SpawnMine(EnemyBullet enemyBullets[], int enemyBulletCount, float x, float y, float angle, Polarity polarity);
void SpawnStraightShot(EnemyBullet enemyBullets[], int enemyBulletCount, float x, float y, float speed, Polarity polarity);
void SpawnFanShot(EnemyBullet enemyBullets[], int enemyBulletCount, float x, float y, float baseAngle, float spreadAngle, int shotCount, float speed, Polarity polarity);
void SpawnHalfRingShot(EnemyBullet enemyBullets[], int enemyBulletCount, float x, float y, int shotCount, float centerAngle, float spreadAngle, float speed, Polarity polarity);
void SpawnHomingShot(EnemyBullet enemyBullets[], int enemyBulletCount, float x, float y, const Player& player, float speed, Polarity polarity);
void UpdateEnemyBulletArray(EnemyBullet enemyBullets[], int enemyBulletCount, const Player& player);

// ---- EnemyMoves.cpp
void SwitchEnemyPolarity(Enemy& enemy);
void UpdateScout(Enemy& enemy, EnemyBullet enemyBullets[], int enemyBulletCount);
void UpdateSine(Enemy& enemy, EnemyBullet enemyBullets[], int enemyBulletCount, const Player& player);
void UpdateHeavy(Enemy& enemy, EnemyBullet enemyBullets[], int enemyBulletCount, const Player& player);
void UpdateTurret(Enemy& enemy, EnemyBullet enemyBullets[], int enemyBulletCount, const Player& player);
void UpdateSniper(Enemy& enemy, EnemyBullet enemyBullets[], int enemyBulletCount, const Player& player);
void UpdateCharger(Enemy& enemy, EnemyBullet enemyBullets[], int enemyBulletCount, const Player& player);

// ---- EnemyRival.cpp
bool IsRivalPhaseTwo(const Enemy& enemy);
int RivalTier(const Enemy& enemy);
Polarity OppositeOf(Polarity polarity);
int RivalWarningFrames(EnemyAttackType type, int tier);
void ResetRivals();
void SetUpRival(Enemy& enemy);
void CountRivals(const Enemy enemies[], int enemyCount);
void UpdateRival(Enemy& enemy, EnemyBullet enemyBullets[], int enemyBulletCount, const Player& player);
} // namespace EnemyInternal
