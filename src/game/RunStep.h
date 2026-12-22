#pragma once

#include "game/GameTypes.h"

// One run of the game without its screens: how it starts and one update step of the world (60 a second). The game (scene/PlayScene, GameFlow) and the balance simulator
// (tools/balance_sim) both call this code, so what is measured is what is played. The scene adds the HUD, the cards and the change of the screen.
namespace RunStep
{
enum class Outcome
{
    Running, // the world took the step
    Held,    // hit stop, slow motion or an open choice: the world did not move
    Dead,    // the explosion of the ship is over
    Cleared  // the explosion of the boss is over
};

void Reset(Polarity startPolarity); // everything that belongs to a run is back at its start
Outcome Advance();                  // (Mod::UpdateUi comes before it: it runs in a held step too)
}
