#pragma once

#include "rogue/Balance.h"

// The rank of a cleared run: a sum of points for how the run was PLAYED. The score is not in it: it grows with the length of a run and with the modules, so nearly every clear
// passed the old limits. Plain functions without a state: the clear screen shows every part of the sum, tools/balance_sim/rank_test.cpp checks them, the simulator prints them.
namespace ClearRank
{
struct Points
{
    int hits = 0;    // a clean run
    int perfect = 0; // perfect switches
    int time = 0;    // a short boss fight
    int Total() const
    {
        return hits + perfect + time;
    }
};

constexpr int Clamp(int value, int low, int high)
{
    return value < low ? low : (value > high ? high : value);
}

// practice is the boss alone: there is less time to be hit, so a hit costs more
constexpr Points Rate(int hits, int perfectSwitches, int bossSeconds, bool practice)
{
    Points p;
    const int cost = practice ? Balance::RANK_HIT_COST_PRACTICE : Balance::RANK_HIT_COST;
    p.hits = Clamp(Balance::RANK_HITS_MAX - cost * hits, 0, Balance::RANK_HITS_MAX);
    p.perfect = Clamp(Balance::RANK_PERFECT_EACH * perfectSwitches, 0, Balance::RANK_PERFECT_MAX);
    p.time = Clamp((Balance::RANK_TIME_ZERO_SECONDS - bossSeconds) / Balance::RANK_TIME_SECONDS_PER_POINT, 0, Balance::RANK_TIME_MAX);
    return p;
}

constexpr char Letter(int total)
{
    return total >= Balance::RANK_S ? 'S' : (total >= Balance::RANK_A ? 'A' : (total >= Balance::RANK_B ? 'B' : 'C'));
}

// the rank above, and how many points are missing (S: nothing is above it, 0)
constexpr char NextLetter(char rank)
{
    return rank == 'C' ? 'B' : (rank == 'B' ? 'A' : 'S');
}
constexpr int Missing(int total)
{
    const int limit = total >= Balance::RANK_A ? Balance::RANK_S : (total >= Balance::RANK_B ? Balance::RANK_A : Balance::RANK_B);
    return total >= Balance::RANK_S ? 0 : limit - total;
}
}
