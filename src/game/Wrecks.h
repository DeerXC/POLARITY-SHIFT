#pragma once

#include "game/GameTypes.h"

// Wrecks: what drifts through wave 3, the wreck belt (its picture: game/WreckBelt.h). Everything here is solid for both sides: it stops the shots of the ship, the bullets, the rail of
// a sniper and a charger, and it breaks.
//   scrap   a piece of hull. Shots wear it down; the ship can wait behind it; flying into it hurts and breaks it
//   cell    a fuel cell (four gold corners: shoot this). It bursts: the blast breaks scrap, sweeps bullets away, hurts enemies, and sets off the cells and the mines that it reaches, one
//           after the other. It never hurts the ship
// The belt follows the wave:
//   drift    a few pieces of scrap while the first ships fly, later a cell now and then
//   lesson   no ships: a cell in a nest of scrap, then a row of cells that go off one after the other
//   barrier  the ships are gone: a wall of hull closes the whole screen, with a chain of cells in front of it. One cell opens it,
//            as soon as the wall is well on the screen
namespace Wrecks
{
enum class Kind
{
    Scrap,
    Cell
};

struct Obstacle // for the simulated players
{
    float x, y, vx, vy, halfWidth, halfHeight;
};

constexpr int CHAIN_DELAY = 8;           // steps from one blast to the next one of a chain
constexpr float BLAST_RADIUS = 0.26f;    // of a cell, in x units
constexpr float CELL_RADIUS = 0.036f;    // of its hull
constexpr int BARRIER_CELLS = 4;         // of the wall of hull
constexpr float BARRIER_SPEED = 0.0056f; // x units a step

bool InWave(int wave);
void Reset();   // an empty field
void Begin();   // the wave starts: the drift
void Lesson();  // the first ships are gone
void Barrier(); // the last ships are gone
void Pass();    // the wave is over: everything that is left falls behind
void Update();  // once per step of the world

bool Active();   // the belt wants the whole field: no ship comes meanwhile
bool Standing(); // the ships may come, and the barrier has not come yet

bool HitByShot(const Bullet& bullet);                                           // the shot has hit something solid
void HitByBeam(float left, float right, float top, float bottom);               // one damage tick of the piercing beam
void Collide();                                                                 // enemy bullets and chargers against the wrecks, once per step
bool HitsShip(const Player& player, float hurtHalfWidth, float hurtHalfHeight); // the ship has flown into something; it breaks

float RailReach(float x0, float y0, float angle);  // how far a rail gets (equal-scale units, angle in screen space) ...
void BreakOnRail(float x0, float y0, float angle); // ... and what stopped it breaks when the rail ends

bool Spawn(Kind kind, float x, float y, float radius); // (tests)
int GetObstacles(Obstacle* out, int capacity);
bool NextCell(float& x, float& y); // the nearest cell that can be shot, for the simulated players
int Count(Kind kind);

void Draw();
}
