#pragma once

// What Cruiser.cpp (the behaviour) and CruiserDraw.cpp (the picture) share.
#include "game/GameTypes.h"

namespace CruiserInternal
{
inline constexpr float DECK_Y = -0.720f;                     // the deck, when the hull has risen
inline constexpr float TURRET_W = 0.044f, TURRET_H = 0.078f; // half size, for the shots
inline constexpr float CORE_Y = -0.110f, CORE_DX = 0.110f;   // the reactor: its height, and how far behind the front of the bridge
inline constexpr float CORE_RADIUS = 0.052f;
inline constexpr float BRIDGE_X = 0.660f; // the front of the bridge, when it has stopped
inline constexpr int CHARGE = 34;         // steps in which the light of a turret grows before it fires
inline constexpr int SINK_BLASTS = 8, BLAST_GAP = 7;

enum class Stage
{
    None,
    Rise, // ... and the deck with its turrets
    Lesson,
    Bridge,
    Sinking, // the reactor has gone up
    Leaving  // the wave is over, or the cruiser dives away
};

struct Turret
{
    bool active = false;
    bool dead = false; // a stump
    bool bridge = false;
    float x = 0.0f, y = 0.0f, prevX = 0.0f;
    Polarity polarity = Polarity::Red;
    int hp = 0, maxHp = 1;
    int flash = 0, kick = 0;
    int toFire = 0;        // steps until the next shot
    int shots = 0;         // left of the burst
    float angle = 3.1416f; // of the barrel, in screen space
};
inline constexpr int TURRET_MAX = 14;

extern Stage g_Stage;
extern Turret g_Turrets[TURRET_MAX];
extern int g_Time;                     // steps of the stage
extern float g_Scroll, g_PrevScroll;   // how far the hull has moved to the left
extern float g_Rise;                   // 0 below the screen .. 1
extern float g_Sink, g_PrevSink;       // how far it has gone down again
extern float g_BridgeX, g_PrevBridgeX; // the front of the bridge
extern bool g_Shield;                  // of the reactor
extern int g_CoreHp, g_CoreMax, g_CoreFlash, g_ShieldFlash;

float DeckY();       // now
float BlastX(int n); // of the blasts that run along the hull when it goes down
}
