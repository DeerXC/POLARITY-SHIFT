// rank_test: the rank of a cleared run (src/game/ClearRank.h): what each part pays, the limits of the letters, and that playing better never costs points.
#include "game/ClearRank.h"
#include <cstdio>

namespace
{
int g_Failures = 0;
void Check(bool ok, const char* what)
{
    if (!ok)
    {
        ++g_Failures;
        std::printf("FAIL %s\n", what);
    }
}
}

int main()
{
    using namespace ClearRank;
    Check(Letter(Balance::RANK_S) == 'S' && Letter(Balance::RANK_S - 1) == 'A', "the limit of S");
    Check(Letter(Balance::RANK_A) == 'A' && Letter(Balance::RANK_A - 1) == 'B', "the limit of A");
    Check(Letter(Balance::RANK_B) == 'B' && Letter(Balance::RANK_B - 1) == 'C', "the limit of B");
    Check(Letter(Rate(0, 0, 60 * 9, false).Total()) == 'S', "a run without a hit is an S, however long the boss takes");
    Check(Letter(Rate(40, 50, 1, false).Total()) != 'S', "perfect switches and speed alone do not make an S");
    Check(Letter(Rate(60, 0, 300, false).Total()) == 'C', "a clear full of hits is a C");

    bool monotone = true, inside = true, missing = true;
    for (int practice = 0; practice < 2; ++practice)
        for (int hits = 0; hits < 60; ++hits)
            for (int perfect = 0; perfect < 20; ++perfect)
                for (int seconds = 20; seconds < 300; seconds += 7)
                {
                    const bool p = practice != 0;
                    const Points r = Rate(hits, perfect, seconds, p);
                    const int total = r.Total();
                    if (Rate(hits + 1, perfect, seconds, p).Total() > total || Rate(hits, perfect + 1, seconds, p).Total() < total
                        || Rate(hits, perfect, seconds + 7, p).Total() > total)
                        monotone = false;
                    if (r.hits < 0 || r.perfect < 0 || r.time < 0 || total > Balance::RANK_HITS_MAX + Balance::RANK_PERFECT_MAX + Balance::RANK_TIME_MAX) inside = false;
                    // the points that the screen says are missing really give the next letter
                    const char rank = Letter(total);
                    if (rank == 'S' ? Missing(total) != 0 : (Letter(total + Missing(total)) != NextLetter(rank) || Letter(total + Missing(total) - 1) != rank)) missing = false;
                }
    Check(monotone, "fewer hits, more perfect switches and a shorter fight never cost points");
    Check(inside, "every part stays inside its limits");
    Check(missing, "the missing points lead to the next letter");
    if (g_Failures == 0) std::printf("rank_test: all checks passed\n");
    return g_Failures == 0 ? 0 : 1;
}
