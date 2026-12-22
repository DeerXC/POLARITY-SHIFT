// POLARITY SHIFT - balance simulator: it plays whole runs with the REAL game logic (RunStep and everything below it: ../../src) and a bot at the keys, without a window.
// The renderer, the audio and the keyboard are stand-ins (stubs.cpp). `balance.py` builds it, runs it in parallel and works out the numbers; by hand:
//   sim --runs 200 --first 0 --seed 1 --skill novice|average|expert --unlock all|start --talents none|all --draft random|none --mods 3,5 --boss 0|1 [--detail file.csv]
//   sim --selftest       the promises that the measurements stand on (part of `make test`)
// One line per run on stdout, with a header. --detail writes more lines: hurt,<run>,<wave>,<boss phase>,<source>,<hits>,<hp>  and  module,<run>,<id>,<damage>,<energy>,<hp>,<count>
//
// Run k of a seed is always the same run: it does not matter which runs were played before it or in which process. At the start of every wave, and when the wave is cleared
// (the cards), the random numbers start again from (seed, run, wave): two builds of the game that are compared meet the same waves and the same cards, even after the first
// difference between them.
#include "boss/GameBoss.h"
#include "core/Rng.h"
#include "game/ClearRank.h"
#include "game/GameEnemy.h"
#include "game/GameState.h"
#include "game/GameWave.h"
#include "game/RunStep.h"
#include "rogue/Balance.h"
#include "rogue/Modules.h"
#include "rogue/ModulesInternal.h"
#include "sim_bot.h"
#include "sim_input.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <string>
#include <tuple>
#include <vector>

namespace
{
using SimBot::Bot;
using SimBot::Skill;
using SimBot::SKILLS;

constexpr int MAX_FRAMES = 60 * 60 * 9;

struct Options
{
    int runs = 100, first = 0;
    unsigned seed = 1;
    int skill = 1;
    bool unlockAll = true, talents = false, draft = true, boss = true, selftest = false;
    std::vector<int> mods;
    std::string detail;
};

struct Result
{
    int result = 2; // 0 died, 1 cleared, 2 out of time
    int wave = 1;   // the last one (BOSS_WAVE = the boss)
    int phase = 0;  // of the boss, 0 = it was not reached
    int frames = 0, hp = 0, hits = 0, absorbs = 0, perfect = 0, score = 0, maxCombo = 0;
    unsigned modules = 0;
    int rivalFrames = 0, rivalDamage = 0; // the mini boss on the field, and the HP that the ship lost meanwhile
    int bossFrames = 0, phase2Frame = 0, phase3Frame = 0, coreOpenFrames = 0;
    int overloads = 0, breaks = 0, hpAtBoss = -1, hitsAtBoss = -1;
    int waveStart[Balance::BOSS_WAVE + 1] = {};
    int formation[Balance::BOSS_WAVE + 1] = {}; // the formation of each wave, 1 .. (0 = the wave was not reached)
    int rankPoints = 0;
    bool operator==(const Result&) const = default;
};

// ---- the events of the game (Mod::LogEvent): the simulator only wants to know who hurt the ship
struct Hurt
{
    int hits = 0, hp = 0;
};
std::map<std::tuple<int, int, std::string>, Hurt> g_Hurt; // (wave, boss phase, source)
int g_LastHp = 0;
void OnEvent(const char* event, const char* note)
{
    if (std::strcmp(event, "hurt") != 0) return;
    const bool boss = GameBoss::IsActive();
    Hurt& h = g_Hurt[{boss ? Balance::BOSS_WAVE : GameWave::GetCurrentWave(), boss ? GameBoss::GetPhase() : 0, note}];
    ++h.hits;
    h.hp += (std::max)(0, g_LastHp - (std::max)(0, GameState::playerHp));
    g_LastHp = GameState::playerHp;
}

void SeedStage(const Options& o, int run, int stage)
{
    const std::uint64_t key = (static_cast<std::uint64_t>(o.seed) << 40) ^ (static_cast<std::uint64_t>(run) << 8) ^ static_cast<std::uint64_t>(stage);
    Rng::Seed(key);
    SimBot::g_Rng.seed(static_cast<unsigned>(Rng::Mix(key ^ 0xB07B07ull)));
}

bool RivalOnField()
{
    for (int i = 0; i < GameState::ENEMY_MAX; ++i)
        if (GameState::enemies[i].active && GameState::enemies[i].type == EnemyType::Rival) return true;
    return false;
}

Result RunOne(const Options& o, int run)
{
    SeedStage(o, run, 0);
    SimInput::ResetAll();
    RunStep::Reset(Polarity::Blue);
    for (const int id : o.mods)
        Mod::Grant(static_cast<Mod::Id>(id));
    g_Hurt.clear();
    g_LastHp = GameState::playerHp;

    Bot bot;
    bot.sk = SKILLS[o.skill];
    bot.holdMode = SimBot::Uni() < bot.sk.breakRate;
    Result r;
    int stage = 0;
    RunStep::Outcome outcome = RunStep::Outcome::Running;
    while (r.frames < MAX_FRAMES && outcome != RunStep::Outcome::Dead && outcome != RunStep::Outcome::Cleared)
    {
        const int wave = GameBoss::IsActive() ? Balance::BOSS_WAVE : GameWave::GetCurrentWave();
        const int now = wave * 2 + (!GameBoss::IsActive() && GameWave::IsWaveCleared() ? 1 : 0);
        if (now != stage) SeedStage(o, run, stage = now);

        g_LastHp = GameState::playerHp; // (a repair since the last hit)
        const int hpBefore = GameState::playerHp;
        const bool rival = RivalOnField();
        bot.Update(o.draft);
        Mod::UpdateUi();
        outcome = RunStep::Advance();
        SimInput::EndFrame();

        ++r.frames;
        if (rival)
        {
            ++r.rivalFrames;
            r.rivalDamage += (std::max)(0, hpBefore - (std::max)(0, GameState::playerHp));
        }
        if (wave >= 1 && wave <= Balance::BOSS_WAVE && r.waveStart[wave] == 0) r.waveStart[wave] = r.frames, r.formation[wave] = GameWave::GetFormation() + 1;
        if (GameBoss::IsActive())
        {
            ++r.bossFrames;
            if (r.hpAtBoss < 0) r.hpAtBoss = (std::max)(0, GameState::playerHp), r.hitsAtBoss = Mod::RunHits();
            if (GameBoss::GetPhase() >= 2 && r.phase2Frame == 0) r.phase2Frame = r.bossFrames;
            if (GameBoss::GetPhase() >= 3 && r.phase3Frame == 0) r.phase3Frame = r.bossFrames;
            if (GameBoss::GetPhase() >= 3 && GameBoss::IsBattleStarted() && GameBoss::IsCoreExposedForSim()) ++r.coreOpenFrames;
            if (!o.boss) outcome = RunStep::Outcome::Cleared; // waves only: the run is won when the boss appears
        }
    }
    r.result = outcome == RunStep::Outcome::Dead ? 0 : (outcome == RunStep::Outcome::Cleared ? 1 : 2);
    r.wave = GameBoss::IsActive() ? Balance::BOSS_WAVE : GameWave::GetCurrentWave();
    r.phase = GameBoss::IsActive() && o.boss ? GameBoss::GetPhase() : 0;
    r.hp = (std::max)(0, GameState::playerHp);
    r.hits = Mod::RunHits();
    r.absorbs = Mod::g_RunAbsorbs;
    r.perfect = Mod::PerfectSwitches();
    r.score = GameState::score;
    r.maxCombo = GameState::maxCombo;
    for (int i = 0; i < Mod::COUNT; ++i)
        if (Mod::g_Owned[i]) r.modules |= 1u << i;
    GameBoss::GetBreakStatsForSim(r.overloads, r.breaks);
    r.rankPoints = ClearRank::Rate(r.hits, r.perfect, Mod::BossSeconds(), false).Total();
    return r;
}

void PrintHeader()
{
    std::printf("run,result,wave,phase,frames,hp,hits,absorbs,perfect,score,max_combo,modules,rival_frames,rival_damage,boss_frames,phase2_frame,phase3_frame,core_open_frames,"
                "overloads,breaks,hp_at_boss,hits_at_boss,rank_points");
    for (int w = 2; w <= Balance::BOSS_WAVE; ++w)
        std::printf(",start_%d", w);
    for (int w = 2; w <= 4; ++w)
        std::printf(",formation_%d", w);
    std::printf("\n");
}

void Print(int run, const Result& r)
{
    std::printf("%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%u,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d", run, r.result, r.wave, r.phase, r.frames, r.hp, r.hits, r.absorbs, r.perfect, r.score,
                r.maxCombo, r.modules, r.rivalFrames, r.rivalDamage, r.bossFrames, r.phase2Frame, r.phase3Frame, r.coreOpenFrames, r.overloads, r.breaks, r.hpAtBoss, r.hitsAtBoss,
                r.rankPoints);
    for (int w = 2; w <= Balance::BOSS_WAVE; ++w)
        std::printf(",%d", r.waveStart[w]);
    for (int w = 2; w <= 4; ++w)
        std::printf(",%d", r.formation[w]);
    std::printf("\n");
}

void WriteDetail(std::ofstream& file, int run)
{
    for (const auto& [key, h] : g_Hurt)
        file << "hurt," << run << ',' << std::get<0>(key) << ',' << std::get<1>(key) << ',' << std::get<2>(key) << ',' << h.hits << ',' << h.hp << '\n';
    for (int i = 0; i < Mod::ModuleReportCount(); ++i)
    {
        const Mod::ModuleReportRow row = Mod::ModuleReportAt(i);
        file << "module," << run << ',' << row.module << ',' << row.damage << ',' << row.energy << ',' << row.hp << ',' << row.count << '\n';
    }
}

// ---- the promises of the header of this file
int SelfTest(Options o)
{
    int failures = 0;
    auto check = [&](bool ok, const char* what)
    {
        if (!ok) ++failures, std::printf("FAIL %s\n", what);
    };
    constexpr int N = 6;
    Result first[N];
    for (int i = 0; i < N; ++i)
        first[i] = RunOne(o, i);
    bool same = true, different = false, books = true;
    for (int i = N - 1; i >= 0; --i) // (backwards: another run came before each of them)
    {
        const Result again = RunOne(o, i);
        same = same && again == first[i];
        different = different || !(first[i] == first[(i + 1) % N]);
        int hits = 0;
        for (const auto& entry : g_Hurt)
            hits += entry.second.hits;
        books = books && hits == again.hits;
    }
    check(same, "a run is the same whatever was played before it");
    check(different, "runs with another number are other runs");
    check(books, "every hit of a run has a source");

    // neighbouring seeds open differently: the first draws of 4096 seeds fill 16 boxes evenly (256 each, 5 sigma = 78)
    int box[16] = {};
    for (int i = 0; i < 4096; ++i)
    {
        Rng::Seed(static_cast<std::uint64_t>(i));
        ++box[Rng::Next() % 16];
    }
    check(*std::min_element(box, box + 16) > 178 && *std::max_element(box, box + 16) < 334, "the first random number of neighbouring seeds is spread evenly");
    int repeats = 0;
    for (int i = 0; i < 4096; ++i)
    {
        Rng::Seed(static_cast<std::uint64_t>(i));
        const int a = Rng::Next() % 16;
        Rng::Seed(static_cast<std::uint64_t>(i) + 1);
        if (Rng::Next() % 16 == a) ++repeats;
    }
    check(repeats > 178 && repeats < 334, "... and the next seed does not repeat it");
    if (failures == 0) std::printf("sim: all checks passed\n");
    return failures == 0 ? 0 : 1;
}

bool Parse(int argc, char** argv, Options& o)
{
    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        if (a == "--selftest")
        {
            o.selftest = true;
            continue;
        }
        if (i + 1 >= argc) return false;
        const std::string v = argv[++i];
        if (a == "--runs")
            o.runs = std::atoi(v.c_str());
        else if (a == "--first")
            o.first = std::atoi(v.c_str());
        else if (a == "--seed")
            o.seed = static_cast<unsigned>(std::atoi(v.c_str()));
        else if (a == "--skill")
        {
            o.skill = -1;
            for (int k = 0; k < 3; ++k)
                if (v == SKILLS[k].name) o.skill = k;
            if (o.skill < 0) return false;
        }
        else if (a == "--unlock")
            o.unlockAll = v == "all";
        else if (a == "--talents")
            o.talents = v == "all";
        else if (a == "--draft")
            o.draft = v != "none";
        else if (a == "--boss")
            o.boss = v != "0";
        else if (a == "--detail")
            o.detail = v;
        else if (a == "--mods")
        {
            for (size_t pos = 0; pos < v.size();)
            {
                const size_t end = (std::min)(v.find(',', pos), v.size());
                const int id = std::atoi(v.substr(pos, end - pos).c_str());
                if (id < 0 || id >= Mod::COUNT) return false;
                o.mods.push_back(id);
                pos = end + 1;
            }
        }
        else
            return false; // (an option that is spelled wrong must not measure something else)
    }
    return true;
}
}

int main(int argc, char** argv)
{
    Options o;
    if (!Parse(argc, argv, o))
    {
        std::fprintf(stderr, "sim: unknown option or value (the options are at the top of sim_main.cpp)\n");
        return 2;
    }
    {
        std::ofstream cfg("config.ini");
        cfg << "[game]\nunlock_all=" << (o.unlockAll ? 1 : 0) << "\nno_talents=" << (o.talents ? 0 : 1) << "\n";
    }
    Mod::SetLogSink(OnEvent);
    if (o.selftest) return SelfTest(o);
    std::ofstream detail;
    if (!o.detail.empty()) detail.open(o.detail);
    PrintHeader();
    for (int run = o.first; run < o.first + o.runs; ++run)
    {
        Print(run, RunOne(o, run));
        if (detail.is_open()) WriteDetail(detail, run);
    }
    return 0;
}
