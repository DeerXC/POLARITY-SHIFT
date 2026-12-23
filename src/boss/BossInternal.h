#pragma once

// What the files of the boss share: the types and the numbers, the state of the fight, and the functions that more than one of them needs. It is not for the rest of the
// game: that is GameBoss.h.
//   GameBoss.cpp       the state, the damage, and what the game asks of the boss (GameBoss.h)
//   BossPhases.cpp     what it does in each phase, the transitions, its end
//   BossScheduler.cpp  which attack comes next, the overload and how it is broken
//   BossAttacks.cpp    the attacks, one function for each
//   BossDrones.cpp     the two drones of phase 2 and 3
//   BossBullets.cpp    its bullets, debris, shock rings
//   BossGeometry.cpp   the anchors on the hull, the beams, the silhouette of the armour
//   BossWreck.cpp      what the fight leaves on it: torn pieces, parts that fly away, the broken ring behind it
//   BossDraw.cpp       how all of it is drawn (BossWreckDraw.cpp: the damage, the stagger, its end)
//   BossSim.cpp        what the tests and the simulator read

#include "rogue/Balance.h"
#include "game/GameEffect.h"
#include "game/GameTypes.h"
#include "game/GameVfx.h"
#include "game/ScreenShake.h"

namespace BossInternal
{
inline constexpr float ASPECT = GameVfx::ASPECT;
inline constexpr float PI = 3.1415926535f;
inline constexpr float TWO_PI = 6.2831853f;
inline constexpr float P1_HP = 235.0f;              // (phase 1 and 2 resist a quarter of every shot: Balance::BOSS_RESIST; phase 3 resists nothing)
inline constexpr int DRONE_RESPAWN[2] = {900, 600}; // phase 2 / phase 3: a drone that was shot down is back after this long (15 s / 10 s)
inline constexpr int CORE_WINDOW = 420;             // phase 3: when the second drone goes down, both come back together after this long (6 s of open shell)
inline constexpr int WHITE_COUNT[2] = {2, 3};       // the needles of a volley
inline constexpr int LASER_WARN[2] = {51, 42};      // that is shown this long before it fires (0.85 s / 0.7 s)
inline constexpr int COLLAPSE_PULL = 34;            // the collapse: frames of the pull
inline constexpr int LASER_FIRE = 16;
inline constexpr int WHITE_WARN[2] = {36, 40};
inline constexpr float LASER_HALF = 0.030f; // half height of the laser (screen units, measured across it)
inline constexpr float TEX_ASPECT = 301.0f / 342.0f;
inline constexpr float VIS_H = 0.90f;
inline constexpr float VIS_W = VIS_H * TEX_ASPECT * ASPECT;
inline constexpr float PX_W = VIS_W / 602.0f; // world width of one texture pixel
inline constexpr float PX_H = VIS_H / 684.0f; // world height of one texture pixel
inline constexpr float NOZZLE_U = 590.0f / 602.0f;
inline constexpr float NOZZLE_V[2] = {237.0f / 684.0f, 447.0f / 684.0f};
inline constexpr float BODY_HALF_W = 0.099f;
inline constexpr float BODY_HALF_H = 0.135f;
inline constexpr float CORE_HALF_W = 0.0585f;
inline constexpr float CORE_HALF_H = 0.081f;
inline constexpr float POD_SCALE = 1.66f; // (the drone is drawn on the hull at this scale too)
inline constexpr float POD_KX = PX_W * POD_SCALE;
inline constexpr float POD_KY = PX_H * POD_SCALE;
inline constexpr float SHIP_HALF_W = 92.0f * POD_KX; // hit box of a gunboat: its body
inline constexpr float SHIP_HALF_H = 41.0f * POD_KY;
inline constexpr float POD_W = 260.0f * POD_KX;
inline constexpr float POD_H = 150.0f * POD_KY;
inline constexpr float POD_CX = 6.0f * POD_KX; // sprite centre minus the centre of the turret ring
inline constexpr float POD_NOZZLE_DX = 126.0f * POD_KX;
inline constexpr float POD_NOZZLE_DY = 21.0f * POD_KY;
inline constexpr int UNDOCK_AT = 24; // frame of the transition at which the turrets let go
inline constexpr int BOLT_MAX = 360;
inline constexpr int DEBRIS_MAX = 160;
inline constexpr int MOTE_MAX = 64;
inline constexpr int SHOCK_MAX = 14;
inline constexpr int RAM_WIND = 12;
inline constexpr int RAM_DASH = 22;
inline constexpr int RAM_LOCK = 24;     // (the lane is locked this long before the dash: the time to step out of it)
inline constexpr float SWEEP_X = 0.36f; // the hull glides at this distance from the middle
inline constexpr float FLIP_X = 0.10f;
inline constexpr float BEAM_HALF_H = 0.095f;
inline constexpr float RAIL_HALF_H = 0.065f; // the rail strike is thinner than the overload beam
// Its end, in steps from the last hit (the world stands still at 0, see BeginDefeat): silence, a chain of blasts that runs to the core, a breath in, the blast, the afterglow
inline constexpr int DEFEAT_CHAIN = 34;
inline constexpr int DEFEAT_INHALE = 120;
inline constexpr int DEFEAT_BLAST = 138;
inline constexpr int DEFEAT_FRAMES = 275;

inline constexpr float BATTLE_X = 0.64f;
inline constexpr float CORE_BASE_X = 0.64f;
inline constexpr float P2_BODY_HP = 280.0f; // (the drones do not shield the hull: a long bar)
inline constexpr float P3_HP = 224.0f;
// the rail gun (assets/textures/boss/rail.png, 236 x 64 hull px, its emitter at the left edge) lives in the central pod: it slides out of the
// slot in the pod's front (u 196/602) for the beam attacks and back in afterwards. Every beam of the boss comes out of its emitter.
inline constexpr float EMITTER_U = 26.0f / 602.0f;  // the emitter when the gun is out
inline constexpr float RAIL_IN_U = 236.0f / 602.0f; // ... and when it is in (hidden in the pod)
inline constexpr float POD_Y = 0.44f;               // the gunboats hover above and below the middle
inline constexpr float POD_X = 0.50f;
inline constexpr float HULL_P2_X = 0.80f;      // the empty hull drifts to the right edge
inline constexpr int PLATE_STEP = 5;           // the plates of the overload come one after the other ...
inline constexpr int PLATE_LOCK = 12;          // ... and are in their places after so long
inline constexpr int VENT_FRAMES = 110;        // length of the break window
inline constexpr int VENT_BACKFIRE = 7;        // ... the charge goes off inside the hull this long after the last plate
inline constexpr int VENT_RESTART = 24;        // ... and the engines come back this long before its end
inline constexpr float RAM_CHASE = 0.012f;     // the lane follows the ship at this speed (the ship is faster: 0.018)
inline constexpr float RAM_LANE_LIMIT = 0.45f; // the lane of the hull / core never goes further from the middle than this (the hull is 0.3 high on each side of it)
inline constexpr float BEAM_MIN_SEP = 0.30f;

// ------------------------------------------------------------------ types
enum class State
{
    Inactive,
    Warning,
    Entering,
    Battle,
    Transition,
    Defeated
};
enum class AtkState
{
    Idle,
    Telegraph,
    Fire,
    Vent
};
enum class AtkId
{
    None,
    TwinBurst,
    PolarityFan,
    ColorHelix, // phase 1: two arms that braid, and swap colours on a beat
    SplitBloom, // phase 1: half rings whose colour changes by sector, and again from ring to ring
    CombSweep,  // phase 1
    DoubleSpiral,
    PrismRing,
    RailShot,
    OverloadBeam,
    PolarityStorm,
    NovaRings, // phase 3
    Ram,       // the hull / the core charges across the screen (all three phases)
    Sweep,     // phase 2: the hull glides down (or up) the right side of the screen and fires aimed fans from its nose
    Collapse   // phase 3: the core pulls every bolt in, then throws two rings out; the gap of each ring is next to the ship
};

struct Bolt
{
    float x, y, halfWidth, halfHeight;
    float speed, heading, turnRate;
    int homingTimer;
    int age;
    Polarity polarity;
    bool homing, flips, flipped, active;
    float prevX, prevY; // position at the start of the last step (render interpolation)
    int atk;            // AtkId of the attack that fired it (the run log says what hurt the ship)
    int damage;         // HP the ship loses when it is hit by this bolt (0 = Balance::DMG_BOSS_BOLT, more in phase 3)
    bool white;         // a needle of drone 1: it cannot be absorbed
};

struct Ship
{
    float x, y;
    float hp, maxHp;
    bool alive;
    Polarity polarity;
    int flash;
    int fireFlash;
    float charge;       // 0..1 while this ship is telegraphing
    float prevX, prevY; // position at the start of the last step (render interpolation)
    int respawn;        // a drone that is down: frames until it is back
    int fireTimer;      // frames to its next volley
    int volley;         // volleys fired (drone 0: the colour of the next fan; drone 1: when the laser comes)
};

// the laser of drone 1: shown (it follows the ship, then it is locked), then on for LASER_FIRE frames
struct DroneLaser
{
    int state; // 0 off, 1 warning, 2 firing
    int t;
    float x0, y0, heading; // from the drone, in this direction (screen space, see AimAngle)
};

struct Debris
{
    float x, y, vx, vy, rotation, spin, size, life, maxLife;
    float r, g, b;
    int kind; // 0 steel shard, 1 spark, 2 soft glow
    bool active;
};

struct Mote
{
    float x, y, vx, vy, speed;
    int delay;
    Polarity polarity;
    bool active;
};

struct Shock
{
    float x, y, r, g, b, size;
    int timer, duration;
    bool active;
};

struct Beam
{
    bool active;
    float y;  // the lane: where the beam is at the column of the ship
    float xl; // which is this column (the ship at the moment the lane was set)
};

// the pieces that can be torn off the hull, in the order in which broken overloads take them
enum Piece
{
    PIECE_FIN_UP,
    PIECE_TIP_DOWN,
    PIECE_FIN_DOWN,
    PIECE_TIP_UP,
    PIECE_COUNT
};
inline constexpr int LOOSE_PLATE = PIECE_COUNT;     // half of a plate of the overload
inline constexpr int LOOSE_CHUNK = PIECE_COUNT + 1; // ... and from here on the chunks of the last blast
inline constexpr int CHUNK_COUNT = 8;
inline constexpr int LOOSE_MAX = 20;
inline constexpr int RING_SEGMENTS = 24;

// a part of the boss that flies away
struct LoosePart
{
    int kind;     // a Piece, LOOSE_PLATE, or LOOSE_CHUNK + n
    float px, py; // the point of the hull texture it turns round
    float x, y, vx, vy, rot, spin;
    float prevX, prevY, prevRot;
    int life, maxLife;
    int phase; // which hull it was cut from
};

extern State g_State;
extern int g_Phase;
extern float g_X;
extern float g_Y;
extern float g_PrevX;
extern float g_PrevY;
extern float g_P1Hp;
extern bool g_Berserk;
extern int g_Vent;
extern int g_BodyFlash;
extern int g_CoreFlash;
extern Ship g_Ship[2];
extern DroneLaser g_Laser;
extern int g_WhiteWarn;
extern float g_WhiteAim;
extern int g_WhiteHold;
extern int g_Frenzy;
extern bool g_Dying;
extern int g_ShellFlash;
extern int g_TransT;
extern int g_TransTo;
extern float g_CoreScale;
extern float g_FlashAlpha;
extern int g_DefeatTimer;
extern AtkState g_AState;
extern AtkId g_Id;
extern int g_ATimer;
extern int g_AT;
extern Polarity g_APol;
extern float g_AFa;
extern float g_AFb;
extern float g_RailXl, g_RailXl2;
extern Beam g_Beam[2];
extern float g_BeamHalf;
extern int g_BeamLen;
extern int g_BeamT;
extern float g_FlipAlpha;
extern Bolt g_Bolts[BOLT_MAX];
extern Debris g_Debris[DEBRIS_MAX];
extern Mote g_Motes[MOTE_MAX];
extern Shock g_Shocks[SHOCK_MAX];
extern float g_PX;
extern float g_PY;
extern int g_Tick;
extern float g_MoveT;
extern float g_P2Hp;
extern float g_P3Hp;
extern int g_WhiteDefer;
extern int g_BeamQuiet;
extern bool g_ShellWasOpen;
extern int g_BannerT;
extern int g_BannerPhase;
extern AtkId g_LastId;
extern int g_StatOverloads;
extern int g_StatBreaks;
extern float g_RamM;
extern float g_RamSlope;
extern float g_RamXL;
extern int g_AttackCount;
extern int g_BagPhase;
extern int g_LastCombo;
extern int g_HitStopRequest;
extern Shake g_ShakeRequest;
extern int g_EnergyReward;
extern int g_HitSoundCooldown;
extern int g_FlipSoundCooldown;
extern float g_RailExt;
extern float g_PlateHp[Balance::OVERLOAD_PLATES]; // the plates of the overload that charges (0: broken)
extern int g_PlateFlash[Balance::OVERLOAD_PLATES];

// ---- GameBoss.cpp
bool CoreExposed();

// ---- BossGeometry.cpp
float Clamp(float v, float lo, float hi);
float Clamp01(float v);
float Lerp(float a, float b, float t);
float EaseOut(float t);
float RndRange(float a, float b);
Polarity Opp(Polarity p);
bool IsRed(Polarity p);
float NormalizeAngle(float a);
void Colour(Polarity p, float& r, float& g, float& b);
void Velocity(float heading, float speed, float& vx, float& vy);
float AimAngle(float sx, float sy, float tx, float ty);
void PhaseAccent(int phase, float& r, float& g, float& b);
void PushShake(Shake shake);
void HullPoint(float u, float v, float& x, float& y);
void TurretPoint(int i, float& x, float& y);
void ReactorPoint(int i, float& x, float& y);
void BodyTip(float& x, float& y);
float WeakX();
float BodyX();
float P3Heat();
bool TwinBeams();
float BeamOriginX();
void UpdateRail();
float BeamLineY(float lane, float laneX, float x);
float BeamSlantScale(float lane, float laneX);
float CoreHalfH();
float CoreHalfW();
bool HullSolidAt(float x, float y);
bool HullInBand(float x0, float x1, float yc, float hh, float& hitX);
void MuzzlePoint(int i, float& x, float& y);

// ---- BossBullets.cpp
void ClearBolts();
void ClearEffects();
void ConvertBoltsToMotes();
Bolt* NewBolt(float x, float y, float heading, float speed, Polarity pol);
void Shoot(float x, float y, float heading, float speed, Polarity pol);
void FanShot(float x, float y, float centre, float spread, int count, float speed, Polarity pol);
void SpawnDebris(float x, float y, int kind, float vx, float vy, float size, float life, float r, float g, float b, float spin);
void BurstShards(float x, float y, int count, float speed, float size, GameEffect::CrystalTint tint = GameEffect::CrystalTint::Mixed);
void BurstSparks(float x, float y, int count, float speed, float r, float g, float b);
void MuzzleFlash(float x, float y, Polarity pol);
void SpawnShock(float x, float y, float r, float g, float b, float size, int duration);
void UpdateEffects();
void UpdateBolts();

// ---- BossWreck.cpp
extern bool g_PieceGone[PIECE_COUNT];
extern int g_PieceAge[PIECE_COUNT]; // steps since it was torn off (the edge cools down)
extern LoosePart g_Loose[LOOSE_MAX];
extern int g_RingAge[RING_SEGMENTS]; // steps since this segment of the ring broke, 0: whole
extern int g_RingBroken;
extern float g_RingLook; // 0..1: the ring has come out of the dark
extern float g_RingTurn;
float PieceCut(int piece, float x);        // the torn edge at this column (px of the texture, measured from the edge of the picture that the piece lies at)
int PieceCutColumns(int piece, float* xs); // the columns of its corners
bool PieceGoneAt(float px, float py);      // there is nothing left of the hull here
LoosePart* NewLoose(int kind, float px, float py, float vx, float vy, float spin, int life);
void TearPiece(int piece);
void TearNext();
int PiecesGone();
void BreakRing(int upTo); // so many segments are broken now
float DamageDone();       // 0..1 of its whole life
int DefeatTime();         // steps since the last hit, -1: it lives
float HullLean();         // radians
void ResetWreck();
void UpdateWreck();

// ---- BossWreckDraw.cpp
extern float g_DrawLean; // the lean of the hull while it is drawn (HullPoint turns with it); 0 in the game itself
void DrawHullBody(int texture, float x, float y, float r, float g, float b, float a);
float HullShade();   // 1 = lit, less while its lights are out
float EngineLight(); // the same for its engines, over 1 when they come back
void DrawDamage();
void DrawLooseParts();
void DrawBackfire();
void DrawDefeatDark();
void DrawDefeatLight();

// ---- BossDrones.cpp
void DroneHome(int i, float& x, float& y);
void SyncShipsToBody();
float ShipHitX(int i);
int ShipsAlive();
bool DroneLaserSoon();
float DroneHp();
void KillShip(int i);
void ReviveShip(int i);
float LaserDistance(float px, float py);
void UpdateDrones();

// ---- BossScheduler.cpp
int OverloadDamage(float rate);
int PlatesLeft();
float OverloadShare();
float OverloadHalfHeight();
void PlatePoint(int i, float& x, float& y, float& angle);
void HitPlates(float amount, float hy);
void ShatterPlate(int i);
int ScaledHit(int damage, float phase3Mul);
const char* AtkName(int id);
int TelegraphFrames(AtkId id);
bool BodyBeamBusy();
void ResetScheduler(int idleFrames);
void FinishAttack();
bool Interruptible();
void UpdateStagger();
void BreakOverload(float hx, float hy);
void TickScheduler();

// ---- BossAttacks.cpp
void TrackBeamLane(float speed, bool followColumn = false);
void FireTwinBurst();
void FirePolarityFan();
Polarity HelixPol(int arm, int step);
void FireColorHelix();
void FireSplitBloom();
void FireCombSweep();
void FireDoubleSpiral();
void FirePrismRing();
void FireRailShot();
void FireOverloadBeam();
void FirePolarityStorm();
void FireNovaRings();
void FireCollapse();
bool RamActive();
float RamLaneY(float x);
int RamHold();
float RamLaneHalf();
void TrackRamLane();
void UpdateRamMotion();
void FireRam();
bool SweepActive();
void UpdateSweepMotion();
void FireSweep();

// ---- BossPhases.cpp
void BeginTransition(int toPhase);
void UpdateTransition();
void BeginDefeat();
void UpdateDefeat();
void UpdateBattle();
} // namespace BossInternal
