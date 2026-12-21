// boon_test: the boons that a shot-down elite pays (the real Mod:: code).
//   1. every boon does what its card says: HULL the maximum HP (and repairs as much), CELLS the absorb energy, LANCE the beam damage, REPAIR a share of the HP, SPARE PARTS rerolls
//   2. they add up: two of a boon do twice as much
//   3. a boon pick deals three different boons, and taking one books it
//   boon_test returns 1 when a check fails
#include "game/GamePlayer.h"
#include "game/GameState.h"
#include "rogue/Balance.h"
#include "rogue/Modules.h"
#include "rogue/ModulesInternal.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

static int g_Failures = 0;
static void Check(bool ok, const char* what)
{
    std::printf("  %-4s %s\n", ok ? "ok" : "FAIL", what);
    if (!ok) ++g_Failures;
}

static void Fresh()
{
    GamePlayer::Initialize(GameState::player);
    GameState::ResetRun();
    Mod::Reset();
    GameState::playerHp = Mod::MaxHp();
}

int main()
{
    std::printf("1. every boon does what its card says\n");
    {
        Fresh();
        const int maxHp = Mod::MaxHp();
        GameState::playerHp = maxHp - 30;
        Mod::ApplyBoon(Mod::Boon::Hull);
        Check(Mod::MaxHp() == maxHp + Balance::BOON_HULL_HP && GameState::playerHp == maxHp - 30 + Balance::BOON_HULL_HP, "HULL: the maximum HP, and the ship is repaired as much");

        Fresh();
        const float plain = Mod::ScaleAbsorbEnergy(10.0f);
        Mod::Reset();
        Mod::ApplyBoon(Mod::Boon::Cells);
        Check(std::fabs(Mod::ScaleAbsorbEnergy(10.0f) - plain * (1.0f + Balance::BOON_CELLS_ENERGY)) < 0.001f, "CELLS: an absorbed bullet gives more energy");

        Fresh();
        int energy = Mod::EnergyMax();
        Mod::BeginBeam(energy);
        const float beam = Mod::SpecialDamageMul();
        Fresh();
        Mod::ApplyBoon(Mod::Boon::Lance);
        energy = Mod::EnergyMax();
        Mod::BeginBeam(energy);
        Check(std::fabs(Mod::SpecialDamageMul() - beam * (1.0f + Balance::BOON_LANCE_DAMAGE)) < 0.001f, "LANCE: the piercing beam hits harder");

        Fresh();
        GameState::playerHp = 10;
        Mod::ApplyBoon(Mod::Boon::Repair);
        Check(GameState::playerHp == 10 + Mod::MaxHp() * Balance::BOON_REPAIR_PERCENT / 100, "REPAIR: a share of the maximum HP, once");

        Fresh();
        const int rerolls = Mod::RerollsLeft();
        Mod::ApplyBoon(Mod::Boon::Spare);
        Check(Mod::RerollsLeft() == rerolls + Balance::BOON_SPARE_REROLLS, "SPARE PARTS: rerolls");
    }

    std::printf("2. they add up\n");
    {
        Fresh();
        const int maxHp = Mod::MaxHp();
        Mod::ApplyBoon(Mod::Boon::Hull);
        Mod::ApplyBoon(Mod::Boon::Hull);
        Check(Mod::MaxHp() == maxHp + 2 * Balance::BOON_HULL_HP && Mod::g_Boons[static_cast<int>(Mod::Boon::Hull)] == 2, "two HULLs: twice the HP");
    }

    std::printf("3. the boon pick\n");
    {
        Fresh();
        bool distinct = true, onlyBoons = true;
        for (int n = 0; n < 200; ++n)
        {
            Mod::g_BoonNext = true;
            Mod::RollChoices();
            onlyBoons &= Mod::g_ChoiceCount == 3 && Mod::g_ChoiceBoon[0] && Mod::g_ChoiceBoon[1] && Mod::g_ChoiceBoon[2];
            distinct &= Mod::g_Choice[0] != Mod::g_Choice[1] && Mod::g_Choice[1] != Mod::g_Choice[2] && Mod::g_Choice[0] != Mod::g_Choice[2];
        }
        Check(onlyBoons && distinct, "three different boons, and nothing else");
        Mod::g_BoonNext = false;
        Mod::RollChoices();
        Check(!Mod::g_ChoiceBoon[0] && !Mod::g_ChoiceBoon[1] && !Mod::g_ChoiceBoon[2], "an ordinary pick offers modules only (no upgrade card any more)");
        Mod::g_BoonNext = true;
        Mod::RollChoices();
        Mod::g_ChoiceOpen = true;
        const int boon = Mod::g_Choice[0];
        Mod::ConfirmChoice(0);
        Check(Mod::g_Boons[boon] == 1, "taking a card books its boon");
    }

    std::printf(g_Failures == 0 ? "all checks passed\n" : "%d CHECKS FAILED\n", g_Failures);
    return g_Failures == 0 ? 0 : 1;
}
