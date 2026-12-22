#pragma once

#include "game/GameTypes.h"

namespace GameWave
{
constexpr int WAVE_COUNT = 5; // the same number as Balance::WAVE_COUNT (rogue/Balance.h); the boss comes after the last wave
void Initialize();

void Update(Enemy enemies[], int enemyCount);

int GetCurrentWave();

constexpr int FORMATION_COUNT = 3;  // waves 2, 3 and 4 come in one of so many formations, drawn when the wave begins
int FormationCount(int wave);       // ... the other waves have one
int GetFormation();                 // of this wave, 0 ..
void ForceFormation(int formation); // tests: every wave takes this one (-1: they are drawn again)

int GetCurrentSegment(); // 0 open, 1 combine, 2 test, 3 done (the run log and the tests read it)

bool IsWaveStarting();
bool IsWaveCleared();
bool IsAllFinished();

int GetTransitionTimer();

void PrepareBossRetry();

void DebugFinishAllWaves();
}
