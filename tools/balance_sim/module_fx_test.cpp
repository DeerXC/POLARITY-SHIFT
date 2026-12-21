// module_fx_test: the state behind three module effects and the sounds around them (the real Mod code; the pictures are ModulesDraw, tools/balance_sim/preview_fx.cpp).
//   1. MEND: a hit leaves a share of it that absorbing wins back for MEND_RALLY_FRAMES (the ring opens with the window, every repair flashes the ship); then it is lost
//   2. PULSE has no sound of its own (the shockwave is seen; its energy is heard when the bar is full)
//   3. the BACKUP CORE: the blast runs for REVIVE_FRAMES on the clock of the screen (UpdateUi), once per run
//   module_fx_test returns 1 when a check fails
#include "game/GameState.h"
#include "rogue/Balance.h"
#include "rogue/Modules.h"
#include "rogue/ModulesInternal.h"
#include "sim_input.h"
#include <cstdio>

static int g_Failures = 0;
static void Check(bool ok, const char* what)
{
    std::printf("  %-4s %s\n", ok ? "ok" : "FAIL", what);
    if (!ok) ++g_Failures;
}

static void NewRun()
{
    GameState::ResetRun();
    Mod::Reset();
    Mod::g_PracticePhase = 0;
    GameState::player.x = -0.6f;
    GameState::player.y = 0.0f;
    GameState::player.halfWidth = 0.06f;
    GameState::player.halfHeight = 0.08f;
}

int main()
{
    std::printf("1. MEND: a hit can be won back by absorbing\n");
    NewRun();
    Mod::Grant(Mod::Id::Mend);
    const int full = Mod::MaxHp();
    GameState::playerHp = full - 20;
    Mod::NoteHit(20);
    const int rally = static_cast<int>(Mod::g_MendRally + 0.5f);
    Check(rally == static_cast<int>(20 * Balance::MEND_RALLY_SHARE + 0.5f), "the hit leaves its share on the bar (MEND_RALLY_SHARE)");
    Check(Mod::MendActive() && Mod::g_MendRallyTimer == Balance::MEND_RALLY_FRAMES, "... and the window is open");
    Mod::Tick();
    Check(Mod::g_MendStartTimer > 0, "the ring opens when the window does");
    int flashes = 0;
    for (int i = 0; i < 20 && Mod::MendActive(); ++i)
    {
        Mod::OnAbsorb(1.0f);
        if (Mod::g_MendTickFlash > 0) ++flashes;
        Mod::g_MendTickFlash = 0;
    }
    Check(GameState::playerHp == full - 20 + rally, "absorbing wins back exactly the share, not more");
    Check(flashes == (rally + Balance::MEND_RALLY_PER_ABSORB - 1) / Balance::MEND_RALLY_PER_ABSORB, "... MEND_RALLY_PER_ABSORB at a time, every repair flashes the ship");
    Check(!Mod::MendActive(), "the window closes when all of it is won back");

    std::printf("   the window runs out\n");
    GameState::playerHp = full - 30;
    Mod::NoteHit(10);
    for (int i = 0; i < Balance::MEND_RALLY_FRAMES; ++i)
        Mod::Tick();
    const int hp = GameState::playerHp;
    Mod::OnAbsorb(1.0f);
    Check(!Mod::MendActive() && GameState::playerHp == hp, "after MEND_RALLY_FRAMES what was not won back is lost; an absorb repairs nothing");
    Check(Mod::MendProgress() >= 0.0f && Mod::MendProgress() <= 1.0f, "the window left is a share (0 .. 1)");

    std::printf("   without MEND\n");
    NewRun();
    GameState::playerHp = full - 20;
    Mod::NoteHit(20);
    Check(!Mod::MendActive() && Mod::g_MendRally == 0.0f, "a hit leaves nothing to win back");

    std::printf("2. PULSE has no sound of its own\n");
    NewRun();
    Mod::Grant(Mod::Id::Pulse);
    SimAudio::Reset();
    Mod::FirePulse();
    Check(Mod::g_PulseTimer > 0, "the shockwave is on (it is drawn)");
    Check(SimAudio::total == 0, "... and nothing was played for it");

    std::printf("3. the BACKUP CORE\n");
    NewRun();
    Mod::Grant(Mod::Id::BackupCore);
    GameState::playerHp = 0;
    SimAudio::Reset();
    const bool revived = Mod::TryBackupCore();
    Check(revived && GameState::playerHp > 0, "the ship is back");
    Check(Mod::g_ReviveTimer == Mod::REVIVE_FRAMES, "the blast starts");
    Check(SimAudio::Count(GameSound::BackupRevive) == 1, "its sound plays once");
    int steps = 0;
    while (Mod::g_ReviveTimer > 0 && steps < 1000)
    {
        Mod::UpdateUi();
        ++steps;
    }
    Check(steps == Mod::REVIVE_FRAMES, "it lasts REVIVE_FRAMES steps of the screen clock");
    GameState::playerHp = 0;
    Check(!Mod::TryBackupCore() && Mod::g_ReviveTimer == 0, "one revive per run: a second death does not blast again");

    std::printf(g_Failures == 0 ? "all checks passed\n" : "%d CHECKS FAILED\n", g_Failures);
    return g_Failures == 0 ? 0 : 1;
}
