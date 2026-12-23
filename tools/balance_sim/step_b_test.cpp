// step_b_test: the five waves, the mines of the heavy, the elites and the twin rivals (the real GameWave / GameEnemy / GameSpecialShot).
//   1. five waves of three segments each (open, combine, test); wave 1 opens with scouts only and its test is an elite turret; 5 begins with the rival
//   2. a mine of the heavy: big, slow, a fuse; it bursts into a ring of its own colour when the fuse is out, and is gone when it is absorbed (deactivated) before
//   3. the elites: each of the four templates has more life, a shield (a plain shot does 75 %; the piercing beam breaks it), and its own move
//   5. the rival twin: in the second half a wingman of the other colour joins; they keep apart and never dash together
//   step_b_test returns 1 when a check fails
#include "boss/GameBoss.h"
#include "core/Rng.h"
#include "game/Combat.h"
#include "game/Cruiser.h"
#include "game/Dock.h"
#include "game/Rift.h"
#include "game/GameEnemy.h"
#include "game/GamePlayerBullet.h"
#include "game/GamePlayer.h"
#include "rogue/Modules.h"
#include "rogue/ModulesInternal.h"
#include "game/GameSpecialShot.h"
#include "game/GameState.h"
#include "game/GameWave.h"
#include "game/Tide.h"
#include "game/TideGate.h"
#include "game/Wrecks.h"
#include "game/TimeFlow.h"
#include "rogue/Balance.h"
#include "sim_input.h"
#include <Windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>

static int g_Failures = 0;
static void Check(bool ok, const char* what)
{
    std::printf("  %-4s %s\n", ok ? "ok" : "FAIL", what);
    if (!ok) ++g_Failures;
}

static Player MakePlayer(float y = 0.85f)
{
    Player p{};
    p.x = -0.85f;
    p.y = y;
    p.halfWidth = 0.06f;
    p.halfHeight = 0.08f;
    p.speed = 0.018f;
    p.polarity = Polarity::Blue;
    return p;
}

static void Reset()
{
    GameEnemy::Initialize(GameState::enemies, GameState::ENEMY_MAX, GameState::enemyBullets, GameState::ENEMY_BULLET_MAX);
}

static int ActiveBullets()
{
    int n = 0;
    for (int i = 0; i < GameState::ENEMY_BULLET_MAX; ++i)
        n += GameState::enemyBullets[i].active ? 1 : 0;
    return n;
}

static void Step(const Player& player)
{
    GameEnemy::BeginStep(GameState::enemies, GameState::ENEMY_MAX, GameState::enemyBullets, GameState::ENEMY_BULLET_MAX);
    GameEnemy::Update(GameState::enemies, GameState::ENEMY_MAX, GameState::enemyBullets, GameState::ENEMY_BULLET_MAX, player);
}

static Enemy* Find(EnemyType type)
{
    for (int i = 0; i < GameState::ENEMY_MAX; ++i)
        if (GameState::enemies[i].active && GameState::enemies[i].type == type) return &GameState::enemies[i];
    return nullptr;
}

static void TestWaves(int formation)
{
    std::printf("waves, formation %d\n", formation + 1);
    Reset();
    GameWave::ForceFormation(formation);
    GameWave::Initialize();
    Player player = MakePlayer();
    std::set<int> seen[GameWave::WAVE_COUNT + 2];
    std::set<int> openSeen[GameWave::WAVE_COUNT + 2];
    int elites[GameWave::WAVE_COUNT + 2] = {};
    bool segmentsInOrder = true;
    int lastSegment = 0, lastSegWave = 1;
    bool rivalFirstInLast = false, rivalEarly = false, firstOfLastSeen = false;
    int maxWave = 1;
    int age[GameState::ENEMY_MAX] = {};
    for (int frame = 0; frame < 60 * 60 * 6 && !GameWave::IsAllFinished(); ++frame)
    {
        GameWave::Update(GameState::enemies, GameState::ENEMY_MAX);
        Step(player);
        const int wave = GameWave::GetCurrentWave();
        if (wave > maxWave) maxWave = wave;
        const int seg = GameWave::GetCurrentSegment();
        if (wave == lastSegWave && seg < lastSegment) segmentsInOrder = false;
        if (wave != lastSegWave) lastSegment = 0;
        lastSegWave = wave;
        lastSegment = seg;
        for (int i = 0; i < GameState::ENEMY_MAX; ++i)
        {
            Enemy& e = GameState::enemies[i];
            if (!e.active)
            {
                age[i] = 0;
                continue;
            }
            if (age[i]++ == 0 && wave >= 1 && wave <= GameWave::WAVE_COUNT)
            {
                seen[wave].insert(static_cast<int>(e.type));
                if (seg == 0) openSeen[wave].insert(static_cast<int>(e.type));
                if (e.elite) ++elites[wave];
                if (wave == GameWave::WAVE_COUNT && !firstOfLastSeen)
                {
                    firstOfLastSeen = true;
                    rivalFirstInLast = (e.type == EnemyType::Rival);
                }
                if (wave < GameWave::WAVE_COUNT && e.type == EnemyType::Rival) rivalEarly = true;
            }
            if (age[i] > 25) // the player kills everything a moment after it appears
            {
                e.hp = 0;
                e.active = false;
            }
        }
        for (int i = 0; i < GameState::ENEMY_BULLET_MAX; ++i)
            GameState::enemyBullets[i].active = false;
    }
    Check(GameWave::IsAllFinished(), "the waves end");
    Check(maxWave == GameWave::WAVE_COUNT + 1, "there are exactly five waves (the counter is on 6 when the last one is done: the boss)");
    for (int w = 1; w <= GameWave::WAVE_COUNT; ++w)
        if (seen[w].empty()) Check(false, "a wave brought no enemy at all");
    auto only = [&](int wave, std::set<int> allowed)
    {
        for (int t : seen[wave])
            if (!allowed.count(t)) return false;
        return !seen[wave].empty();
    };
    (void)only;
    std::printf("  (elites per wave: %d %d %d %d %d)\n", elites[1], elites[2], elites[3], elites[4], elites[5]);
    Check(segmentsInOrder, "the segments of a wave come in order (open, combine, test)");
    Check(openSeen[1].size() == 1 && openSeen[1].count(static_cast<int>(EnemyType::Scout)), "wave 1 opens with scouts only");
    Check(elites[1] == 1 && seen[1].count(static_cast<int>(EnemyType::Turret)), "the test of wave 1 is one elite turret");
    Check(seen[2].count(static_cast<int>(EnemyType::Charger)), "wave 2 has chargers");
    for (int w = 2; w <= 4; ++w)
        Check(seen[w].count(static_cast<int>(EnemyType::Charger)) || w == 4, "waves 2 and 3 ask for a step aside in every formation");
    Check(elites[2] == 1, "wave 2: one elite");
    Check(seen[4].size() >= 5, "wave 4 brings all of it: five kinds of ships or more");
    Check(seen[3].count(static_cast<int>(EnemyType::Heavy)) && seen[3].count(static_cast<int>(EnemyType::Sniper)) && elites[3] == 2, "wave 3: heavies and snipers, two elites");
    Check(elites[4] == 2, "wave 4: two elites");
    Check(rivalFirstInLast, "wave 5: the rival is the first to come");
    Check(!rivalEarly, "no rival before wave 5");
    GameWave::ForceFormation(-1);
}

// the draw: every formation comes, about equally often, and a wave without formations keeps its one
static void TestFormationDraw()
{
    std::printf("the draw of the formations\n");
    int drawn[5][GameWave::FORMATION_COUNT] = {};
    std::set<int> runs;
    constexpr int RUNS = 300;
    for (int run = 0; run < RUNS; ++run)
    {
        Rng::Seed(static_cast<std::uint64_t>(run));
        Reset();
        GameWave::Initialize();
        int last = 0, code = 0;
        for (int frame = 0; frame < 60 * 60 * 6 && GameWave::GetCurrentWave() <= 4; ++frame)
        {
            const int wave = GameWave::GetCurrentWave();
            if (wave != last)
            {
                last = wave;
                ++drawn[wave][GameWave::GetFormation()];
                code = code * GameWave::FORMATION_COUNT + GameWave::GetFormation();
            }
            GameWave::Update(GameState::enemies, GameState::ENEMY_MAX);
            for (Enemy& e : GameState::enemies)
                e.active = false;
            for (EnemyBullet& bullet : GameState::enemyBullets) // (the walls of the tide: no new ship comes while they fill the screen)
                bullet.active = false;
        }
        runs.insert(code);
    }
    Check(drawn[1][0] == RUNS, "wave 1 is always the same");
    bool even = true;
    for (int w = 2; w <= 4; ++w)
        for (int f = 0; f < GameWave::FORMATION_COUNT; ++f)
            even = even && drawn[w][f] > RUNS / 3 - 41 && drawn[w][f] < RUNS / 3 + 41; // (5 sigma)
    Check(even, "each of the three formations comes in about a third of the runs");
    Check(runs.size() == 27, "all 27 combinations come up");
}

// a gate comes as a whole: four ships at once, two of each colour
static void TestGate()
{
    std::printf("gates\n");
    Reset();
    GameWave::ForceFormation(1);
    GameWave::Initialize();
    int columns = 0, broken = 0;
    for (int frame = 0; frame < 60 * 60 && GameWave::GetCurrentWave() <= 2; ++frame)
    {
        GameWave::Update(GameState::enemies, GameState::ENEMY_MAX);
        int ships = 0, red = 0;
        for (Enemy& e : GameState::enemies)
            if (e.active) ++ships, red += e.polarity == Polarity::Red ? 1 : 0;
        if (GameWave::GetCurrentWave() == 2 && GameWave::GetCurrentSegment() == 0)
        {
            static int since = 0;
            since = ships > 0 ? since + 1 : 0;
            if (since == 5) // (the four ships of a column come in four steps)
            {
                ++columns;
                if (ships != 4 || red != 2) ++broken;
                for (Enemy& e : GameState::enemies)
                    e.active = false;
                since = 0;
            }
        }
        else
            for (Enemy& e : GameState::enemies)
                e.active = false;
    }
    Check(columns == 2 && broken == 0, "a gate is four ships at once, two of each colour");
    GameWave::ForceFormation(-1);
}

// the tide of wave 2: walls without a hole, every one of them can be absorbed with one switch
static void TestTide()
{
    std::printf("the tide\n");
    for (int wave = 1; wave <= 5; ++wave)
        Check(Tide::InWave(wave) == (wave == 2), "the tide comes in wave 2 only");
    {
        for (int right = 0; right < 2; ++right)
        {
            int energy = 0, hits = 0, runs = 0, counted = 0, bursts = 0;
            for (float y = -0.90f; y <= 0.91f; y += 0.06f, ++runs)
            {
                Reset();
                GameState::ResetRun();
                Mod::Reset();
                GameState::player = MakePlayer(y);
                Player& p = GameState::player;
                const int hp = GameState::playerHp;
                TimeFlow::Reset();
                float gained = 0.0f;
                Tide::Begin();
                while (Tide::Active())
                {
                    Tide::Update(false);
                    Step(p);
                    // the wall that is next: the ship has its colour (right), or the other one
                    const EnemyBullet* next = nullptr;
                    for (const EnemyBullet& b : GameState::enemyBullets)
                        if (b.active && b.x > p.x - 0.15f && std::fabs(b.y - p.y) < 0.06f && (!next || b.x < next->x)) next = &b;
                    if (next) p.polarity = (next->polarity == Polarity::Red) == (right == 1) ? Polarity::Red : Polarity::Blue;
                    GameState::playerInvincibleTimer = 0;
                    const float before = static_cast<float>(GameState::energy);
                    Combat::CheckPlayerEnemyBulletCollision();
                    gained += static_cast<float>(GameState::energy) - before;
                    if (right == 0 && GameState::playerHp < hp)
                    {
                        ++hits;
                        break;
                    }
                }
                if (right == 1 && std::fabs(y) > 0.15f && GameState::playerHp < hp) ++hits;
                if (right == 1 && std::fabs(y) > 0.15f) ++counted, bursts += GameState::score >= Balance::TIDE_SCORE ? 1 : 0;
                energy += static_cast<int>(gained);
                Tide::Reset();
            }
            if (right == 1)
            {
                std::printf("  (%d energy for a ship that takes both walls)\n", energy / runs);
                Check(hits == 0, "a ship with the colour of the wall is not hurt");
                Check(energy / runs >= 9 * Tide::LEARN_WALLS, "... and every wall gives energy");
                Check(bursts == 0 && counted > 0, "... and the emitters stay");
            }
            else
                Check(hits == runs, "a ship with the other colour does not fit through, at any height");
        }
    }
}

// the gate of wave 2: it stays after its first walls, its emitters can be broken one by one, and the wave does not end before it is gone
static void TestTideGate()
{
    std::printf("the tide gate\n");
    auto learn = []
    {
        Reset();
        GameState::ResetRun();
        Mod::Reset();
        TimeFlow::Reset();
        GameState::player = MakePlayer(0.5f);
        Tide::Begin();
        Bullet shot{};
        shot.x = Tide::WALL_X, shot.y = Tide::EMITTER_Y, shot.halfWidth = shot.halfHeight = 0.02f;
        Check(!Tide::HitByShot(shot), "a shot goes past an emitter while the gate shows its first walls");
        for (int i = 0; i < 1000 && Tide::Active(); ++i)
            Tide::Update(false), Step(GameState::player);
        return shot;
    };
    auto walls = [](int steps, int& top, int& bottom)
    {
        top = bottom = 0;
        for (EnemyBullet& b : GameState::enemyBullets)
            b.active = false;
        for (int i = 0; i < steps; ++i)
        {
            Tide::Update(false);
            for (EnemyBullet& b : GameState::enemyBullets)
                if (b.active) ++(b.y > 0.0f ? top : bottom), b.active = false;
        }
    };
    Bullet shot = learn();
    Check(Tide::Standing() && !Tide::Active(), "after two walls the gate stands and the ships may come");
    int top = 0, bottom = 0;
    walls(Tide::BETWEEN_FIRST + 1, top, bottom);
    Check(top >= 11 && bottom >= 11, "a wall comes between the ships");

    int shots = 0;
    while (shots < 100 && Tide::HitByShot(shot))
        ++shots;
    Check(shots == Balance::TIDE_EMITTER_HP, "plain shots break an emitter");
    Check(Tide::Standing() && GameState::score > 0, "... it pays, and the other one still stands");
    walls(Tide::BETWEEN_GAP + 1, top, bottom);
    Check(top == 0 && bottom >= 11, "... and only the other half of a wall comes");

    Tide::Surge();
    Check(Tide::Active(), "the surge has the field to itself");
    int ticks = 0;
    for (; ticks < 20 && Tide::Active(); ++ticks)
        Tide::HitByBeam(-0.5f, 1.2f, -0.70f, -0.75f);
    Check(ticks == 3 && !Tide::Present(), "the beam breaks an emitter in three ticks, and the gate is gone");

    learn();
    Tide::Surge();
    int steps = 0;
    for (; steps < 2000 && Tide::Present(); ++steps)
    {
        Tide::Update(false);
        if (steps == 5) Tide::OnHurt(0.0f);
    }
    Check(steps < 60 * 10 && GameState::score == 0, "an unbroken gate is gone after the surge too, without a reward for a ship that was hurt");
    Tide::Reset();
    TideGate::Reset();
}

// the wreck belt of wave 3: what is solid, what a fuel cell does, and the wall at the end
static void TestWrecks()
{
    std::printf("the wreck belt\n");
    using Wrecks::Kind;
    auto fresh = []
    {
        Reset();
        GameState::ResetRun();
        GameState::playerHp = Mod::MaxHp();
        Mod::Reset();
        TimeFlow::Reset();
        GamePlayerBullet::Initialize();
        GameState::player = MakePlayer(0.0f);
        Wrecks::Begin();
    };
    auto shotAt = [](float x, float y)
    {
        Bullet shot{};
        shot.active = true, shot.x = x, shot.y = y, shot.halfWidth = shot.halfHeight = 0.01f;
        return Wrecks::HitByShot(shot);
    };
    auto run = [](int steps)
    {
        for (int i = 0; i < steps; ++i)
            Wrecks::Update();
    };
    fresh();
    Wrecks::Spawn(Kind::Scrap, 0.0f, 0.0f, 0.05f);
    GameState::enemyBullets[0] = {};
    GameState::enemyBullets[0].active = true, GameState::enemyBullets[0].x = 0.01f;
    GameState::enemyBullets[1] = GameState::enemyBullets[0];
    GameState::enemyBullets[1].x = 0.3f;
    Wrecks::Collide();
    Check(!GameState::enemyBullets[0].active && GameState::enemyBullets[1].active, "scrap stops a bullet of an enemy, one beside it flies on");
    const float angle = 3.14159265f;
    Check(Wrecks::RailReach(0.6f, 0.0f, angle) < 0.6f && Wrecks::RailReach(0.6f, 0.4f, angle) > 2.0f, "... and the rail of a sniper");
    Wrecks::BreakOnRail(0.6f, 0.0f, angle);
    Check(Wrecks::Count(Kind::Scrap) == 0, "... which breaks it");
    Wrecks::Spawn(Kind::Scrap, 0.0f, 0.0f, 0.05f);
    int shots = 0;
    while (shots < 50 && shotAt(0.0f, 0.0f))
        ++shots;
    Check(shots == 4, "four shots break a small piece");
    Wrecks::Spawn(Kind::Scrap, GameState::player.x, 0.0f, 0.05f);
    const int hp = GameState::playerHp;
    Combat::CheckPlayerEnemyCollision();
    Check(GameState::playerHp == hp - Balance::DMG_WRECK && Wrecks::Count(Kind::Scrap) == 0, "a ship that flies into it is hurt, and it breaks");
    GameEnemy::Spawn(GameState::enemies, GameState::ENEMY_MAX, EnemyType::Charger, Polarity::Red, 0.0f, 1);
    Enemy* charger = Find(EnemyType::Charger);
    charger->x = 0.0f, charger->state = EnemyState::Charging;
    Wrecks::Spawn(Kind::Scrap, 0.0f, 0.0f, 0.05f);
    Wrecks::Collide();
    Check(Find(EnemyType::Charger) == nullptr, "a charger that dashes into it does not survive");

    // a chain: a cell, a mine out of its reach of the next cell, a cell
    fresh();
    Wrecks::Spawn(Kind::Cell, 0.0f, 0.0f, Wrecks::CELL_RADIUS);
    Wrecks::Spawn(Kind::Cell, 0.45f, 0.0f, Wrecks::CELL_RADIUS);
    Wrecks::Spawn(Kind::Scrap, 0.1f, 0.2f, 0.05f);
    Wrecks::Spawn(Kind::Scrap, -0.6f, 0.0f, 0.05f);
    EnemyBullet& mine = GameState::enemyBullets[0];
    mine = {};
    mine.active = true, mine.x = 0.22f, mine.fuse = 60;
    const int before = GameState::playerHp;
    shotAt(0.0f, 0.0f);
    run(2);
    Check(!mine.active && Wrecks::Count(Kind::Cell) == 1 && Wrecks::Count(Kind::Scrap) == 1, "a cell bursts: it takes the scrap round it and sets off a mine");
    run(2 * Wrecks::CHAIN_DELAY + 1);
    Check(Wrecks::Count(Kind::Cell) == 0 && Wrecks::Count(Kind::Scrap) == 1 && ActiveBullets() == 0, "... the mine sets off the next cell and throws no ring");
    Check(GameState::playerHp == before && GameState::energy > 0, "... the ship is not hurt and gets energy");

    // the wall
    for (int target = 0; target < Wrecks::BARRIER_CELLS; ++target)
    {
        fresh();
        Wrecks::Barrier();
        bool closed = true;
        run(30);
        shotAt(1.17f - Wrecks::BARRIER_SPEED * 30.0f, -0.66f);
        run(60);
        closed &= Wrecks::Active() && Wrecks::Count(Kind::Cell) == Wrecks::BARRIER_CELLS; // (at the edge of the screen the cells are not armed yet)
        for (float y = -0.85f; y <= 0.86f; y += 0.01f)
        {
            Wrecks::Obstacle all[40];
            const int n = Wrecks::GetObstacles(all, 40);
            closed &= std::any_of(all, all + n, [y](const Wrecks::Obstacle& o) { return std::fabs(o.y - y) < o.halfHeight + 0.045f; });
        }
        const float x = 1.17f - Wrecks::BARRIER_SPEED * 90.0f, y = -0.66f + 0.44f * static_cast<float>(target);
        shotAt(x, y);
        run(Wrecks::BARRIER_CELLS * Wrecks::CHAIN_DELAY + 2);
        const bool open = Wrecks::Active(); // (the moment to see it)
        run(50);
        Check(closed && open && !Wrecks::Active() && Wrecks::Count(Kind::Scrap) == 0, "the wall has no gap, and one cell opens all of it");
    }
    fresh();
    Wrecks::Barrier();
    int steps = 0;
    for (; steps < 2000 && Wrecks::Active(); ++steps)
        Wrecks::Update();
    Check(steps < 60 * 8, "a wall that nobody opens is over too");
    Wrecks::Reset();
}

// the dock of wave 1: the fields teach without hurting, nothing can get stuck, and the door opens
static void TestDock()
{
    std::printf("the dock\n");
    auto fresh = []
    {
        Reset();
        GameState::ResetRun();
        GameState::playerHp = Mod::MaxHp();
        Mod::Reset();
        TimeFlow::Reset();
        GameState::player = MakePlayer(0.0f);
        GameState::player.x = -0.75f;
        GameState::player.halfWidth = 0.067f;
        Dock::Begin();
    };
    auto step = []
    {
        GamePlayer::ClampToScreen(GameState::player);
        Dock::Update();
    };
    auto other = [](Polarity p) { return p == Polarity::Red ? Polarity::Blue : Polarity::Red; };

    // a player who answers after a third of a second
    fresh();
    int steps = 0, holds = 0, held = 0;
    for (; steps < 3000 && Dock::Active(); ++steps)
    {
        step();
        held = Dock::HeldSteps();
        if (held == 1) ++holds;
        if (held == 20) GameState::player.polarity = other(GameState::player.polarity);
    }
    Check(holds == Dock::LESSON_FIELDS - 1, "the first field has the colour of the ship, each of the others asks for a switch");
    Check(steps < 60 * 7, "the lesson is short");
    Check(GameState::energy >= static_cast<int>(Balance::FIELD_ENERGY) * Dock::LESSON_FIELDS && GameState::playerHp == Mod::MaxHp(),
          "every field gives energy, and none of them hurts");
    Check(Dock::Standing(), "... then the ships may come");

    // a field in the way
    fresh();
    for (steps = 0; steps < 3000 && Dock::HeldSteps() < 30; ++steps)
        step();
    GameState::player.x += 0.5f;
    step();
    Check(GameState::player.x < -0.70f, "the ship cannot fly through a field of the other colour");
    // ... and nobody who does nothing is stuck
    for (steps = 0; steps < 60 * 30 && Dock::Active(); ++steps)
        step();
    Check(Dock::Standing(), "a field that holds the ship for too long goes out");

    Dock::Door();
    float x = 0.0f, y = 0.0f;
    for (steps = 0; steps < 600 && !Dock::NextTarget(x, y); ++steps)
        step();
    Check(Dock::AtDoor() && steps < 240, "the door comes to a stop, and its lock can be shot");
    int shots = 0;
    Bullet shot{};
    shot.active = true, shot.x = x, shot.y = 0.5f, shot.halfWidth = shot.halfHeight = 0.01f;
    Check(Dock::HitByShot(shot) && Dock::AtDoor(), "a shot ends on the door");
    shot.y = y;
    while (shots < 200 && Dock::AtDoor())
        Dock::HitByShot(shot), ++shots;
    Check(shots == Balance::DOCK_LOCK_HP, "plain shots break the lock");
    for (steps = 0; steps < 1000 && Dock::Active(); ++steps)
        step();
    Check(steps < 180 && !Dock::Standing() && Dock::Wall() > 1.0f, "... the door opens and the way is free");

    fresh();
    while (Dock::Active())
        step();
    Dock::Door();
    for (steps = 0; steps < 60 * 60 && Dock::Active(); ++steps)
        step();
    Check(steps < Dock::DOOR_TIME + 200, "a door that nobody shoots opens by itself");
    Dock::Reset();
}

// the rift of wave 5: the halves, the turns, and the end
static void TestRift()
{
    std::printf("the rift\n");
    auto fresh = []
    {
        Reset();
        GameState::ResetRun();
        GameState::playerHp = Mod::MaxHp();
        TimeFlow::Reset();
        GameState::player = MakePlayer(0.0f);
        GameState::player.x = -0.70f;
        Rift::Begin();
        for (int i = 0; i < 200 && !Rift::Active(); ++i)
            Rift::Update();
    };
    auto rival = [](int i, float y)
    {
        Enemy& e = GameState::enemies[i];
        e = Enemy{};
        e.active = true, e.type = EnemyType::Rival, e.x = 0.55f, e.y = y, e.hp = e.maxHp = 100;
    };
    auto step = []
    {
        Rift::Update();
        Rift::Paint();
    };

    fresh();
    Check(Rift::Active(), "the sky cracks");
    Check(Rift::ColourAt(0.0f, 0.8f) == Polarity::Red && Rift::ColourAt(0.0f, -0.8f) == Polarity::Blue, "... into a red half above and a blue half below");
    Check(Rift::ColourAt(-0.70f, 0.0f) != Rift::ColourAt(0.55f, 0.0f), "the ship and a rival at the same height can be in different halves");
    rival(0, 0.45f);
    rival(1, -0.45f);
    EnemyBullet* b = GameState::enemyBullets;
    b[0].active = b[1].active = true;
    b[0].y = -0.5f, b[0].polarity = Polarity::Red;
    b[1].y = -0.5f, b[1].polarity = Polarity::Red, b[1].neutral = true;
    step();
    Check(b[0].polarity == Polarity::Blue, "a bullet takes the colour of the half it is in");
    Check(b[1].polarity == Polarity::Red && b[1].neutral, "a white bullet stays white");
    Check(GameState::enemies[0].polarity == Polarity::Red && GameState::enemies[1].polarity == Polarity::Blue, "each rival has the colour of its half");

    // one turn after the other: what the ring announces is what comes
    int flips = 0, wrong = 0, late = 0, firstFlip = 0;
    Polarity last = Rift::ColourAt(-0.70f, 0.0f), announced = last;
    int told = 0;
    for (int i = 0; i < 60 * 40; ++i)
    {
        int in = 0;
        Polarity colour = Polarity::Red;
        told = Rift::Crossing(in, colour) ? told + 1 : 0;
        if (told > 0) announced = colour;
        const int before = told;
        step();
        const Polarity now = Rift::ColourAt(-0.70f, 0.0f);
        if (now == last) continue;
        ++flips;
        if (firstFlip == 0) firstFlip = i;
        if (announced != now) ++wrong;
        if (before < 30) ++late;
        last = now;
    }
    Check(firstFlip > 60 * 7 && flips >= 2 && flips <= 5, "the crack rests first, then it turns over from time to time");
    Check(wrong == 0 && late == 0, "the ring round the ship tells the colour that comes, half a second before");

    GameState::enemies[0].active = false;
    flips = 0;
    for (int i = 0; i < 60 * 20; ++i)
    {
        step();
        const Polarity now = Rift::ColourAt(-0.70f, 0.0f);
        flips += now != last ? 1 : 0;
        last = now;
    }
    Check(flips >= 3 && flips <= 4, "against the last rival it never rests");
    GameState::enemies[1].active = false;
    step();
    Check(!Rift::Active() && !b[0].active && !b[1].active, "with the last rival it closes, and the bullets that are left break");
    for (int i = 0; i < 120; ++i)
        step();
    Check(Rift::Look() == 0.0f, "... and the sky is whole again");
    Rift::Reset();
}

// the cruiser of wave 4: its turrets, the deck, and the order in which the bridge falls
static void TestCruiser()
{
    std::printf("the cruiser\n");
    auto fresh = []
    {
        Reset();
        GameState::ResetRun();
        GameState::playerHp = Mod::MaxHp();
        Mod::Reset();
        TimeFlow::Reset();
        GameState::player = MakePlayer(0.5f);
        Cruiser::Reset();
        Cruiser::Begin();
        for (int i = 0; i < 300; ++i)
            Cruiser::Update();
    };
    auto shotAt = [](float x, float y, Polarity polarity)
    {
        Bullet shot{};
        shot.active = true, shot.x = x, shot.y = y, shot.halfWidth = shot.halfHeight = 0.01f, shot.polarity = polarity;
        return Cruiser::HitByShot(shot);
    };
    auto clearBullets = []
    {
        for (EnemyBullet& b : GameState::enemyBullets)
            b.active = false;
    };
    fresh();
    Check(Cruiser::Turrets() == 0 && ActiveBullets() == 0, "the hull rises without a turret");
    Player low = MakePlayer(-0.9f);
    GamePlayer::ClampToScreen(low);
    Check(std::fabs(low.y - Cruiser::Floor()) < 0.001f && low.y > -0.70f, "the ship cannot go through the deck");
    GameState::enemyBullets[0] = {};
    GameState::enemyBullets[0].active = true, GameState::enemyBullets[0].y = -0.80f;
    GameState::enemyBullets[1] = GameState::enemyBullets[0];
    GameState::enemyBullets[1].y = -0.60f;
    Cruiser::StopBullets();
    Check(!GameState::enemyBullets[0].active && GameState::enemyBullets[1].active, "a bullet ends on the deck, not above it");
    clearBullets();

    Cruiser::Lesson();
    int fired = 0, steps = 0;
    bool red = false, blue = false;
    for (; steps < 3000 && Cruiser::Active(); ++steps)
    {
        Cruiser::Update();
        for (EnemyBullet& b : GameState::enemyBullets)
            if (b.active) ++fired, (b.polarity == Polarity::Red ? red : blue) = true, b.active = false;
    }
    Check(steps < 60 * 10 && fired >= 12 && red && blue && Cruiser::Standing(), "the lesson: turrets of both colours fire, then the ships may come");

    for (const bool counter : {false, true})
    {
        fresh();
        Cruiser::Bridge();
        for (int i = 0; i < 400; ++i)
            Cruiser::Update();
        clearBullets();
        float x = 0.0f, y = 0.0f;
        int shots = 0;
        const bool shielded = Cruiser::Turrets() == Cruiser::BRIDGE_TURRETS && shotAt(0.77f, -0.11f, Polarity::Red) && Cruiser::Active();
        while (Cruiser::Turrets() > 0 && shots < 500 && Cruiser::NextTarget(x, y))
        {
            // (both colours in turn: one of them is the other colour of the turret)
            if (counter || shots % 2 == 0) shotAt(x, y, Polarity::Red);
            if (counter || shots % 2 != 0) shotAt(x, y, Polarity::Blue);
            ++shots;
        }
        Check(shielded && Cruiser::Turrets() == 0, "the shield of the reactor holds until the last of the four turrets is down");
        int core = 0;
        while (core < 200 && Cruiser::NextTarget(x, y) && shotAt(x, y, Polarity::Red))
            ++core;
        Check(core == Balance::CRUISER_CORE_HP && Cruiser::Active(), "... then plain shots destroy the reactor");
        int sinking = 0;
        for (; sinking < 1000 && Cruiser::Active(); ++sinking)
            Cruiser::Update();
        Check(sinking > 60 && sinking < 180, "... and the hull sinks before the wave is won");
        for (int i = 0; i < 300; ++i)
            Cruiser::Update();
        Check(Cruiser::Floor() < -1.0f, "... and is gone");
    }
    fresh();
    Cruiser::Bridge();
    for (steps = 0; steps < 5000 && Cruiser::Active(); ++steps)
        Cruiser::Update();
    Check(steps <= Cruiser::BRIDGE_TIME + 1, "a bridge that nobody attacks dives away");
    Cruiser::Reset();
}

static void TestMine()
{
    std::printf("mines\n");
    Reset();
    Player player = MakePlayer(0.0f);
    GameEnemy::Spawn(GameState::enemies, GameState::ENEMY_MAX, EnemyType::Heavy, Polarity::Red, 0.0f, 1);
    int mineSlot = -1;
    for (int i = 0; i < 1200 && mineSlot < 0; ++i)
    {
        Step(player);
        for (int k = 0; k < GameState::ENEMY_BULLET_MAX; ++k)
            if (GameState::enemyBullets[k].active && GameState::enemyBullets[k].fuse > 0) mineSlot = k;
    }
    Check(mineSlot >= 0, "the heavy lays a mine");
    if (mineSlot < 0) return;
    EnemyBullet mine = GameState::enemyBullets[mineSlot];
    Check(mine.size > 1.5f && mine.halfWidth > 0.030f, "the mine is big (drawn and hit as such)");
    Check(mine.polarity == Polarity::Red, "the ship is blue: the mine is red (the colour the ship does not have)");
    int mines = 0;
    for (int k = 0; k < GameState::ENEMY_BULLET_MAX; ++k)
        mines += (GameState::enemyBullets[k].active && GameState::enemyBullets[k].fuse > 0) ? 1 : 0;
    Check(mines == 2, "two mines bracket the ship");
    // park the heavy out of the way: it must not fire more while the fuse burns
    for (auto& e : GameState::enemies)
        e.active = false;
    for (int k = 0; k < GameState::ENEMY_BULLET_MAX; ++k)
        if (k != mineSlot && GameState::enemyBullets[k].active) GameState::enemyBullets[k].active = false;
    const float speed0 = GameState::enemyBullets[mineSlot].speed;
    int fuse = GameState::enemyBullets[mineSlot].fuse;
    for (int i = 0; i < 20; ++i)
        Step(player);
    Check(GameState::enemyBullets[mineSlot].speed < speed0, "it slows down");
    Check(GameState::enemyBullets[mineSlot].fuse < fuse, "the fuse burns");
    Check(ActiveBullets() <= 2, "it has not burst yet");
    for (int i = 0; i < 400 && GameState::enemyBullets[mineSlot].fuse > 0; ++i)
        Step(player);
    int ring = 0, same = 0;
    for (int k = 0; k < GameState::ENEMY_BULLET_MAX; ++k)
    {
        const EnemyBullet& b = GameState::enemyBullets[k];
        if (b.active && b.fuse == 0 && b.size == 1.0f)
        {
            ++ring;
            if (b.polarity == Polarity::Red) ++same;
        }
    }
    Check(ring >= 7, "when the fuse is out the mine bursts into a ring (at least seven bullets from the first mine)");
    Check(same > 0 && same < ring, "the ring has both colours");
}

// the elites: the four templates, the shield, and the moves of their own
static Enemy* SpawnEliteAt(EnemyType type, Player& player, int frames)
{
    Reset();
    GameEnemy::SpawnElite(GameState::enemies, GameState::ENEMY_MAX, type, Polarity::Red, 0.0f, 1);
    for (int i = 0; i < frames; ++i)
        Step(player);
    return Find(type);
}

static void TestElites()
{
    std::printf("elites\n");
    Player player = MakePlayer(0.0f);
    // life and shield
    Reset();
    GameEnemy::Spawn(GameState::enemies, GameState::ENEMY_MAX, EnemyType::Turret, Polarity::Red, 0.0f, 1);
    const Enemy plain = *Find(EnemyType::Turret);
    Reset();
    GameEnemy::SpawnElite(GameState::enemies, GameState::ENEMY_MAX, EnemyType::Turret, Polarity::Red, 0.0f, 1);
    const Enemy elite = *Find(EnemyType::Turret);
    Check(!plain.elite && !plain.shield, "a plain turret has no shield");
    Check(elite.elite && elite.shield && elite.maxHp == Balance::ELITE_HP_TURRET * Balance::HP_UNIT && elite.halfWidth > plain.halfWidth,
          "an elite turret: its life, a shield, a bigger body");
    // a plain shot on the shield does 75 %; the beam breaks it
    Mod::Reset();
    GameState::ResetRun();
    Enemy* e = SpawnEliteAt(EnemyType::Heavy, player, 200);
    if (e)
    {
        const int hp0 = e->hp;
        Bullet* all = GamePlayerBullet::GetBullets();
        for (int k = 0; k < GamePlayerBullet::GetBulletCount(); ++k)
            all[k].active = false;
        Bullet& b = all[0];
        b = {};
        b.active = true;
        b.x = e->x - e->halfWidth - 0.01f;
        b.y = e->y;
        b.halfWidth = 0.02f;
        b.halfHeight = 0.01f;
        b.speed = 0.03f;
        b.polarity = e->polarity; // (its own colour: no COUNTER_MUL)
        e->damageCooldown = 0;
        Combat::CheckBulletEnemyCollision();
        const int dealt = hp0 - e->hp;
        std::printf("  (a plain shot on the shield took %d of %d)\n", dealt, Balance::HP_UNIT);
        Check(dealt == static_cast<int>(std::lround(Balance::HP_UNIT * 0.75f)), "a plain shot on the shield of an elite does 75 %");
        GameState::player.x = e->x - 0.5f;
        GameState::player.y = e->y;
        GameState::energy = Mod::EnergyMax();
        SimInput::Clear();
        SimInput::down['V'] = true;
        GameSpecialShot::TryActivate(GameState::player, GameState::energy, Mod::EnergyMax());
        SimInput::EndFrame();
        SimInput::Clear(); // (the key is let go again)
        SimInput::EndFrame();
        GameSpecialShot::Update(GameState::player);
        Combat::ApplySpecialShotDamage();
        Check(!e->shield, "the piercing beam breaks the shield");
        GameSpecialShot::Initialize();
    }
    // the moves of their own
    auto sawMove = [&](EnemyType type, EnemyAttackType move, int frames)
    {
        Enemy* x = SpawnEliteAt(type, player, 1);
        for (int i = 0; i < frames && x; ++i)
        {
            for (int k = 0; k < GameState::ENEMY_BULLET_MAX; ++k)
                if (GameState::enemyBullets[k].fuse == 0) GameState::enemyBullets[k].active = false;
            Step(player);
            x = Find(type);
            if (x && x->pendingAttackType == move && (x->state == EnemyState::AttackWarning || x->state == EnemyState::Attack)) return true;
        }
        return false;
    };
    Check(sawMove(EnemyType::Turret, EnemyAttackType::CrossNet, 60 * 25), "the elite turret fires its CROSS NET");
    Check(sawMove(EnemyType::Sniper, EnemyAttackType::Rail, 60 * 25), "the elite sniper fires its RAIL");
    Check(sawMove(EnemyType::Heavy, EnemyAttackType::Minefield, 60 * 25), "the elite heavy lays its MINEFIELD");
    // the rail hurts the ship on its line, not beside it
    {
        Enemy* sn = SpawnEliteAt(EnemyType::Sniper, player, 1);
        bool hitOn = false, hitOff = false;
        for (int i = 0; i < 60 * 25 && sn; ++i)
        {
            Step(player);
            sn = Find(EnemyType::Sniper);
            float x0[4], y0[4], ang[4];
            int fu[4];
            const int n = GameEnemy::GetRailsForSim(x0, y0, ang, fu, 4);
            if (n > 0 && fu[0] == 0)
            {
                Player on = player;
                on.x = -0.6f;
                on.y = y0[0] + (on.x - x0[0]) * std::tan(ang[0]) / (720.0f / 1280.0f);
                hitOn = GameEnemy::RailHits(on, GamePlayer::GetHurtHalfHeight(on));
                Player off = on;
                off.y += 0.4f;
                hitOff = GameEnemy::RailHits(off, GamePlayer::GetHurtHalfHeight(off));
                break;
            }
        }
        Check(hitOn && !hitOff, "the rail hurts on its line and not beside it");
    }
    // the elite charger dashes several times and stays on the screen
    {
        Enemy* ch = SpawnEliteAt(EnemyType::Charger, player, 1);
        int dashes = 0;
        EnemyState prev = EnemyState::Enter;
        for (int i = 0; i < 60 * 20 && ch; ++i)
        {
            Step(player);
            ch = Find(EnemyType::Charger);
            if (ch && ch->state == EnemyState::Charging && prev != EnemyState::Charging) ++dashes;
            if (ch) prev = ch->state;
        }
        std::printf("  (the elite charger dashed %d times in 20 s)\n", dashes);
        Check(ch != nullptr, "the elite charger stays on the screen");
        Check(dashes >= 5, "... and dashes again and again (the zigzag: three in a row)");
    }
    for (int k = 0; k < GameState::ENEMY_BULLET_MAX; ++k)
        GameState::enemyBullets[k].active = false;
}

static int RivalCount()
{
    int n = 0;
    for (auto& e : GameState::enemies)
        n += (e.active && e.type == EnemyType::Rival) ? 1 : 0;
    return n;
}

// the two rivals fight for 150 s (nothing damages them, the bullets are cleared): what they did
struct DuelStats
{
    int overlap = 0, bothDash = 0, frames = 0;
    std::set<int> moves;
    int mines[2] = {0, 0}, dashes[2] = {0, 0}; // [rivalRole]: 0 the first one, 1 the twin
};

static void RunDuel(Player& player, DuelStats& d)
{
    int lastMove[2] = {-1, -1};
    for (int i = 0; i < 60 * 150; ++i)
    {
        player.y = 0.85f;
        for (int k = 0; k < GameState::ENEMY_BULLET_MAX; ++k)
            GameState::enemyBullets[k].active = false;
        Step(player);
        Enemy* a = nullptr;
        Enemy* b = nullptr;
        for (auto& e : GameState::enemies)
            if (e.active && e.type == EnemyType::Rival) (a ? b : a) = &e;
        if (!a || !b) break;
        a->hp = a->maxHp; // (nothing damages them here)
        b->hp = b->maxHp;
        ++d.frames;
        if (std::fabs(a->x - b->x) < a->halfWidth + b->halfWidth && std::fabs(a->y - b->y) < a->halfHeight + b->halfHeight) ++d.overlap;
        const bool da = (a->state == EnemyState::AttackWarning || a->state == EnemyState::Attack) && a->pendingAttackType == EnemyAttackType::Dash;
        const bool db = (b->state == EnemyState::AttackWarning || b->state == EnemyState::Attack) && b->pendingAttackType == EnemyAttackType::Dash;
        if (da && db) ++d.bothDash;
        for (Enemy* e : {a, b})
        {
            if (e->state != EnemyState::AttackWarning) continue;
            const int type = static_cast<int>(e->pendingAttackType);
            d.moves.insert(type);
            const int role = e->rivalRole;
            if (lastMove[role] != type + 1000 * (e->warningTimer > 0 ? 0 : 1))
            {
                if (e->warningTimer >= 20 && lastMove[role] != type)
                {
                    if (e->pendingAttackType == EnemyAttackType::Mine) ++d.mines[role];
                    if (e->pendingAttackType == EnemyAttackType::Dash) ++d.dashes[role];
                }
                lastMove[role] = type;
            }
        }
    }
}

static void TestRivalTwin()
{
    std::printf("rival twin\n");
    Reset();
    GameEnemy::SetTwinEnabled(true);
    Player player = MakePlayer(0.0f);
    GameEnemy::Spawn(GameState::enemies, GameState::ENEMY_MAX, EnemyType::Rival, Polarity::Red, 0.0f, 1);
    SimAudio::Reset();
    bool otherColourAtArrival = false;
    for (int i = 0; i < 120; ++i)
    {
        Step(player);
        if (RivalCount() == 2 && !otherColourAtArrival) // (the colour is compared when the twin arrives: the glow of a rival flips now and then, as a tell)
        {
            Enemy* a = nullptr;
            Enemy* b = nullptr;
            for (auto& e : GameState::enemies)
                if (e.active && e.type == EnemyType::Rival) (a ? b : a) = &e;
            otherColourAtArrival = a && b && a->polarity != b->polarity;
            if (!otherColourAtArrival) break;
        }
    }
    Check(RivalCount() == 2, "the duel is against two rivals (the twin comes in a moment after the first one)");
    Check(SimAudio::Count(GameSound::RivalTwin) == 1, "the twin has an entrance sound of its own, once");
    Check(SimAudio::Count(GameSound::BossCannonCharge) == 0, "... and it is not the whine of the boss cannon (3 kHz and rising)");
    Enemy* first = nullptr;
    Enemy* wing = nullptr;
    for (auto& e : GameState::enemies)
    {
        if (!e.active || e.type != EnemyType::Rival) continue;
        if (e.rivalRole == 1)
            wing = &e;
        else
            first = &e;
    }
    Check(first != nullptr && wing != nullptr, "one of them is the first, the other one the twin");
    if (!first || !wing) return;
    Check(otherColourAtArrival, "the twin arrives in the other colour");
    const int loneLife = Balance::ENEMY_HP[static_cast<int>(EnemyType::Rival)] * Balance::HP_UNIT;
    Check(wing->maxHp == first->maxHp && first->maxHp >= loneLife * 128 / 100 && first->maxHp <= loneLife * 132 / 100, "both have 130 % of the life of a lone rival");
    DuelStats d;
    RunDuel(player, d);
    const int overlap = d.overlap, bothDash = d.bothDash, frames = d.frames;
    const std::set<int>& moves = d.moves;
    const int* mines = d.mines;
    const int* dashes = d.dashes;
    std::printf("  (%d steps with both rivals; overlap in %d; mines first/twin %d/%d, dashes first/twin %d/%d; %d kinds of move seen)\n", frames, overlap, mines[0], mines[1],
                dashes[0], dashes[1], static_cast<int>(moves.size()));
    Check(frames > 6000, "the two rivals keep fighting");
    Check(overlap * 50 < frames, "the two rivals keep apart (overlap in under 2 % of the steps)");
    Check(bothDash == 0, "never two dashes (two lanes) at the same time");
    Check(moves.count(static_cast<int>(EnemyAttackType::Mine)) && moves.count(static_cast<int>(EnemyAttackType::Homing)),
          "they use the mines of the heavy and the shots of the turret that follow the ship");
    Check(moves.count(static_cast<int>(EnemyAttackType::Dash)) && moves.count(static_cast<int>(EnemyAttackType::Needles))
              && moves.count(static_cast<int>(EnemyAttackType::HalfRing)) && moves.count(static_cast<int>(EnemyAttackType::Ring))
              && moves.count(static_cast<int>(EnemyAttackType::Fan)),
          "... and the charger, the sniper, the half rings, the heavy ring and the fan: all the moves of the elites");
    Enemy* w = nullptr;
    for (auto& e : GameState::enemies)
        if (e.active && e.type == EnemyType::Rival && e.rivalRole == 1) w = &e;
    if (w)
    {
        w->hp = 0;
        w->active = false;
    }
    for (int i = 0; i < 120; ++i)
        Step(player);
    Check(RivalCount() == 1, "when one rival falls the other one is alone");
}

// The roles of the two rivals are weights of a random choice, not rules: in one duel of 150 s the first one can dash as often as the twin (about one seed in ten), and the
// sequence of std::rand() is not the same with every C library (glibc, the Windows CRT of the game). So the roles are judged on the sum of 16 duels with fixed seeds.
static void TestRivalRoles()
{
    std::printf("rival roles (16 duels)\n");
    DuelStats sum;
    for (unsigned seed = 1; seed <= 16; ++seed)
    {
        Reset();
        Rng::Seed(seed);
        GameEnemy::SetTwinEnabled(true);
        Player player = MakePlayer(0.0f);
        GameEnemy::Spawn(GameState::enemies, GameState::ENEMY_MAX, EnemyType::Rival, Polarity::Red, 0.0f, 1);
        for (int i = 0; i < 600 && RivalCount() < 2; ++i)
            Step(player);
        if (RivalCount() < 2) continue;
        RunDuel(player, sum);
    }
    std::printf("  (%d steps; mines first/twin %d/%d, dashes first/twin %d/%d)\n", sum.frames, sum.mines[0], sum.mines[1], sum.dashes[0], sum.dashes[1]);
    Check(sum.frames > 16 * 6000, "every duel is fought");
    Check(sum.mines[0] > sum.mines[1] * 3 / 2, "the first one keeps its distance: it lays clearly more mines than the twin");
    Check(sum.dashes[1] > sum.dashes[0] * 11 / 10, "the twin closes in: it dashes clearly more often than the first one");
    GameEnemy::SetTwinEnabled(false);
}

// the rings are arcs that are centred on the ship: most of the bullets of a ring fly towards it (a full ring wasted half of them)
static void TestAimedRings()
{
    std::printf("aimed rings\n");
    Reset();
    GameEnemy::SetTwinEnabled(false);
    Player player = MakePlayer(0.0f);
    player.x = -0.80f;
    GameEnemy::Spawn(GameState::enemies, GameState::ENEMY_MAX, EnemyType::Heavy, Polarity::Red, 0.0f, 1);
    int ringsSeen = 0, towards = 0, total = 0;
    for (int i = 0; i < 60 * 40 && ringsSeen < 3; ++i)
    {
        Enemy* h = Find(EnemyType::Heavy);
        if (!h) break;
        const bool ring = h->pendingAttackType == EnemyAttackType::Ring && h->state == EnemyState::Attack;
        const int before = ActiveBullets();
        Step(player);
        h = Find(EnemyType::Heavy);
        if (ring && h && ActiveBullets() - before >= 14)
        {
            ++ringsSeen;
            for (int k = 0; k < GameState::ENEMY_BULLET_MAX; ++k)
            {
                const EnemyBullet& b = GameState::enemyBullets[k];
                if (!b.active || b.fuse > 0) continue;
                ++total;
                if (b.velocityX < 0.0f) ++towards;
            }
        }
        for (int k = 0; k < GameState::ENEMY_BULLET_MAX; ++k)
            GameState::enemyBullets[k].active = false;
    }
    std::printf("  (%d rings of the heavy; %d of %d bullets fly towards the ship)\n", ringsSeen, towards, total);
    Check(ringsSeen >= 2, "the heavy fires rings");
    Check(total > 0 && towards * 100 >= total * 95, "all the bullets of a ring fly towards the ship (a full ring: half of them)");
}

// what absorbing a bullet gives: a mine three times, a bullet that follows the ship twice, the rest the plain value
static void TestAbsorbEnergy()
{
    std::printf("absorb energy\n");
    Mod::Reset();
    GameState::ResetRun();
    GamePlayer::Initialize(GameState::player);
    GameState::player.polarity = Polarity::Red;
    auto gainOf = [&](float mul, bool homing, int fuse)
    {
        Mod::Reset();
        GameState::energy = 0;
        EnemyBullet& b = GameState::enemyBullets[0];
        b = {};
        b.active = true;
        b.x = GameState::player.x;
        b.y = GameState::player.y;
        b.halfWidth = b.halfHeight = 0.02f;
        b.polarity = Polarity::Red;
        b.isHoming = homing;
        b.fuse = fuse;
        b.energyMul = mul;
        Combat::CheckPlayerEnemyBulletCollision();
        return GameState::energy;
    };
    const int plain = gainOf(1.0f, false, 0);
    const int homing = gainOf(Balance::ABSORB_MUL_HOMING, true, 0);
    const int mine = gainOf(Balance::ABSORB_MUL_MINE, false, 60);
    std::printf("  (a plain bullet %d, a bullet that follows the ship %d, a mine %d)\n", plain, homing, mine);
    Check(plain >= 5 && plain <= 7, "a plain bullet gives about 6");
    Check(homing >= 2 * plain - 1 && homing <= 2 * plain + 1, "a bullet that follows the ship gives twice that");
    Check(mine >= 3 * plain - 1 && mine <= 3 * plain + 1, "a mine gives three times that");
    for (int k = 0; k < GameState::ENEMY_BULLET_MAX; ++k)
        GameState::enemyBullets[k].active = false;
}

// the modules that answer the bodies and the white bullets
static void TestSurviveModules()
{
    std::printf("pulse, aegis and deflect\n");
    Mod::Reset();
    GameState::ResetRun();
    GamePlayer::Initialize(GameState::player);
    Mod::Grant(Mod::Id::Pulse);
    GameState::playerHp = Mod::MaxHp();
    Check(Mod::ScaleDamageTaken(16, "ram") == 12 && Mod::ScaleDamageTaken(16, "boss_body_ram") == 12, "PULSE: a body hits 25 % softer (16 -> 12)");
    Check(Mod::ScaleDamageTaken(16, "sniper") == 16, "... a bullet does not");
    Mod::Reset();
    GameState::ResetRun();
    GamePlayer::Initialize(GameState::player);
    Mod::Grant(Mod::Id::Aegis);
    GameState::playerHp = Mod::MaxHp();
    Check(Mod::ScaleDamageTaken(13, "sniper") == 0, "AEGIS: the shield takes a hit of ANY kind (a coloured bullet) - it took white bullets only, and DEFLECT answers those");
    Check(Mod::ScaleDamageTaken(13, "white_sniper") == 13, "... once: the shield has to recharge (the next hit, a white bullet, goes through)");
    Check(Mod::ScaleDamageTaken(18, "boss_beam_rail_shot") == 18, "... and so does a beam of the boss while it is down");
    for (int i = 0; i < Balance::AEGIS_ABSORBS; ++i)
        Mod::OnAbsorb(6.0f);
    Check(Mod::ScaleDamageTaken(18, "boss_beam_rail_shot") == 0, "... after the absorbed bullets it stops a beam of the boss");
    Check(Mod::ScaleDamageTaken(16, "ram") == 16, "... and then a body hit is not stopped (it is recharging again)");
    for (int i = 0; i < Balance::AEGIS_ABSORBS; ++i)
        Mod::OnAbsorb(6.0f);
    Check(Mod::ScaleDamageTaken(16, "ram") == 0, "... but a body is, once it is back");
    // deflect
    Mod::Reset();
    GameState::ResetRun();
    GamePlayer::Initialize(GameState::player);
    Mod::Grant(Mod::Id::Deflect);
    int absorbed = 0, energyOfAbsorbed = 0;
    const int trials = 400;
    for (int n = 0; n < trials; ++n)
    {
        GameState::playerHp = 100;
        GameState::playerInvincibleTimer = 0;
        GameState::energy = 0;
        EnemyBullet& b = GameState::enemyBullets[0];
        b = {};
        b.active = true;
        b.neutral = true;
        b.x = GameState::player.x;
        b.y = GameState::player.y;
        b.halfWidth = b.halfHeight = 0.02f;
        b.damage = 13;
        b.energyMul = 1.0f;
        Combat::CheckPlayerEnemyBulletCollision();
        if (GameState::playerHp == 100 && GameState::energy > 0)
        {
            ++absorbed;
            if (energyOfAbsorbed == 0) energyOfAbsorbed = GameState::energy; // (the first one: the chain has not heated up yet)
        }
    }
    std::printf("  (%d of %d white bullets that grazed the ship were absorbed)\n", absorbed, trials);
    Check(absorbed > trials * 78 / 100 && absorbed < trials * 92 / 100, "DEFLECT: about 85 % of the white bullets that graze the ship are absorbed");
    Check(energyOfAbsorbed >= 16 && energyOfAbsorbed <= 20, "... and each of them gives three times the energy of a plain bullet");
    for (int k = 0; k < GameState::ENEMY_BULLET_MAX; ++k)
        GameState::enemyBullets[k].active = false;
}

// the modules (the real Mod:: code)
static void TestModules()
{
    std::printf("modules\n");
    auto fresh = [&]()
    {
        Reset();
        Mod::Reset();
        GameState::ResetRun();
        GamePlayer::Initialize(GameState::player);
        GameState::player.x = -0.5f;
        GameState::player.y = 0.0f;
        GameState::playerHp = Mod::MaxHp();
    };
    // ECHO: the arc jumps to two more enemies
    fresh();
    Mod::Grant(Mod::Id::Echo);
    for (int k = 0; k < 4; ++k)
        GameEnemy::Spawn(GameState::enemies, GameState::ENEMY_MAX, EnemyType::Heavy, Polarity::Red, -0.6f + 0.4f * static_cast<float>(k), 1);
    for (auto& e : GameState::enemies)
        if (e.active) e.x = 0.2f;
    int before = 0;
    for (auto& e : GameState::enemies)
        before += e.active ? e.hp : 0;
    int hit = 0;
    Mod::FireEchoArc(GameState::player.x, GameState::player.y);
    int after = 0;
    for (auto& e : GameState::enemies)
    {
        if (!e.active) continue;
        after += e.hp;
        if (e.hp < e.maxHp) ++hit;
    }
    Check(hit == 3, "ECHO: one arc hits three enemies (the nearest and two jumps)");
    Check(after < before, "ECHO: the arc takes hit points off the enemies it hits");
    // ECHO: the arc has the colour of the ship - all of its damage on an enemy of the other colour, half on one of the ship's colour
    auto arcDamage = [&](Polarity enemyColour)
    {
        fresh();
        Mod::Grant(Mod::Id::Echo);
        GameState::player.polarity = Polarity::Red;
        GameEnemy::Spawn(GameState::enemies, GameState::ENEMY_MAX, EnemyType::Heavy, enemyColour, 0.0f, 1);
        Enemy* e = nullptr;
        for (auto& x : GameState::enemies)
            if (x.active) e = &x;
        if (!e) return -1;
        e->polarity = enemyColour;
        e->x = 0.6f; // (on the screen)
        const int hp = e->hp;
        Mod::FireEchoArc(GameState::player.x, GameState::player.y);
        return hp - e->hp;
    };
    const int otherColour = arcDamage(Polarity::Blue), sameColour = arcDamage(Polarity::Red);
    Check(otherColour > 0 && std::abs(sameColour * 2 - otherColour) <= 1, "ECHO: an enemy of the other colour takes the whole arc, one of the ship's colour half of it");
    // OVERFLOW: a full bar stores the absorbed bullets, the next full beam is longer and harder
    fresh();
    Mod::Grant(Mod::Id::Overflow);
    GameState::energy = Mod::EnergyMax();
    for (int i = 0; i < 20; ++i)
        Mod::OnAbsorb(6.0f);
    int energy = GameState::energy;
    Check(Mod::BeginBeam(energy) && energy == 0, "a full bar fires a full beam");
    const float overflowMul = 1.0f + Balance::OVERFLOW_BOOST_PER_BULLET * static_cast<float>(Balance::OVERFLOW_STORE_MAX); // 20 absorbs: the store is full
    Check(std::fabs(Mod::SpecialDamageMul() - overflowMul) < 0.01f && std::fabs(Mod::BeamDurationScale() - overflowMul) < 0.01f,
          "OVERFLOW: a full store makes it longer and harder by the stored bullets");
    fresh();
    Mod::Grant(Mod::Id::Overflow);
    GameState::energy = Mod::EnergyMax();
    for (int i = 0; i < 5; ++i)
        Mod::OnAbsorb(6.0f);
    const int storedBefore = Mod::OverflowStored();
    GameState::playerHp -= 10;
    Mod::NoteHit(10);
    Check(storedBefore == 5 && Mod::OverflowStored() == 0 && Mod::g_OverflowScattered == 5 && Mod::g_OverflowScatter > 0,
          "OVERFLOW: a hit scatters the whole store (and shows it)");
    energy = GameState::energy;
    Check(Mod::BeginBeam(energy) && std::fabs(Mod::SpecialDamageMul() - 1.0f) < 0.01f, "... the next beam is a plain one");
    // TWIN: the bar is a red and a blue half
    fresh();
    energy = Mod::EnergyMax() / 2;
    Check(!Mod::BeginBeam(energy), "without TWIN half a bar fires nothing");
    Mod::Grant(Mod::Id::Twin);
    GameState::energy = 0;
    Mod::GainEnergy(Mod::EnergyMax(), -1, static_cast<int>(Polarity::Red));
    Check(Mod::g_TwinRed == Mod::TwinCap(true) && Mod::g_TwinBlue == static_cast<int>(static_cast<float>(Mod::TwinCap(true)) * Balance::TWIN_SPILL)
              && GameState::energy == Mod::g_TwinRed + Mod::g_TwinBlue,
          "TWIN: red energy fills the red half; what it cannot take spills into the blue half at TWIN_SPILL");
    const int blueBefore = Mod::g_TwinBlue;
    energy = GameState::energy;
    Check(Mod::BeginBeam(energy) && Mod::g_BeamIsHalf && Mod::g_BeamHalfRed && Mod::g_TwinRed == 0 && Mod::g_TwinBlue == blueBefore && energy == blueBefore
              && std::fabs(Mod::BeamDurationScale() - 0.5f) < 0.01f && !Mod::TwinBothColours(),
          "... a full half fires a half beam and spends only its own half");
    Mod::GainEnergy(Mod::EnergyMax(), -1, static_cast<int>(Polarity::Blue));
    Mod::GainEnergy(Mod::EnergyMax(), -1, static_cast<int>(Polarity::Red));
    energy = GameState::energy;
    Check(energy == Mod::EnergyMax() && Mod::BeginBeam(energy) && !Mod::g_BeamIsHalf && std::fabs(Mod::SpecialDamageMul() - (1.0f + Balance::TWIN_FULL_BONUS)) < 0.01f
              && Mod::TwinBothColours() && energy == 0 && Mod::g_TwinRed == 0 && Mod::g_TwinBlue == 0,
          "... both halves full: the two-colour beam, harder, and the ship absorbs both colours");
    for (int i = 0; i < Balance::TWIN_BOTH_FRAMES; ++i)
        Mod::AfterPlayerUpdate();
    Check(!Mod::TwinBothColours(), "... for TWIN_BOTH_FRAMES steps");
    GameState::energy = 30; // (the bar changed without a colour: the halves follow)
    Mod::TwinSync();
    Check(Mod::g_TwinRed + Mod::g_TwinBlue == 30, "... a change of the bar without a colour is split into the halves");
    // SIPHON: the net grows while the ship keeps its colour, a switch drops it
    fresh();
    Mod::Grant(Mod::Id::Siphon);
    Check(std::fabs(Mod::SiphonScale() - 1.0f) < 0.001f, "SIPHON: right after a switch the net is the normal box");
    for (int i = 0; i < Balance::SIPHON_GROW_FRAMES + 5; ++i)
        Mod::AfterPlayerUpdate();
    Check(std::fabs(Mod::SiphonScale() - Balance::SIPHON_RANGE) < 0.001f
              && std::fabs(Mod::ScaleAbsorbEnergy(10.0f) / Balance::ChainScale(Mod::g_ChainHeat) - 10.0f * (1.0f + Balance::SIPHON_ENERGY_BONUS)) < 0.01f,
          "... after SIPHON_GROW_FRAMES in one colour: the widest net, and more energy per absorb");
    GameState::player.polarity = GameState::player.polarity == Polarity::Red ? Polarity::Blue : Polarity::Red;
    Mod::AfterPlayerUpdate();
    Check(std::fabs(Mod::SiphonScale() - 1.0f) < 0.001f, "... a colour switch drops it");
    // AFTERGLOW: after the beam the shots hit harder for a while
    fresh();
    Mod::Grant(Mod::Id::Afterglow);
    Check(std::fabs(Mod::DamageMul() - 1.0f) < 0.001f, "AFTERGLOW: plain shots before the beam");
    Mod::g_AfterglowTimer = 10;
    Check(std::fabs(Mod::DamageMul() - 1.4f) < 0.001f, "... 40 % harder after it");
    // FOCUS: hits on one target in a row
    fresh();
    Mod::Grant(Mod::Id::Focus);
    float m = 1.0f;
    for (int i = 0; i < 12; ++i)
        m = Mod::OnShotHit(3);
    Check(std::fabs(m - (1.0f + Balance::FOCUS_STEP * static_cast<float>(Balance::FOCUS_MAX_STACKS))) < 0.001f, "FOCUS: ten hits on one target: the most stacks");
    Check(std::fabs(Mod::OnShotHit(4) - 1.0f) < 0.001f, "... another target starts again");
    // BACKWATER: under half of the HP the energy bar pays for half of a hit (BACKWATER_ENERGY_PER_HP a point), HP for the rest
    {
        fresh();
        Mod::Grant(Mod::Id::Backwater);
        GameState::playerHp = Mod::MaxHp() / 3;
        GameState::energy = 0;
        const int plain = Mod::ScaleDamageTaken(10, "bullet"); // (no energy: the whole hit, after the mercy)
        GameState::energy = 100;
        const int withBar = Mod::ScaleDamageTaken(10, "bullet");
        const int spent = 100 - GameState::energy, paid = plain - withBar;
        Check(plain > 0 && paid == static_cast<int>(std::lround(static_cast<float>(plain) * Balance::BACKWATER_PAID_SHARE))
                  && spent == static_cast<int>(std::ceil(static_cast<float>(paid) * Balance::BACKWATER_ENERGY_PER_HP)),
              "BACKWATER: under half of the HP a full bar pays for BACKWATER_PAID_SHARE of the hit, BACKWATER_ENERGY_PER_HP a point");
        GameState::energy = static_cast<int>(2.0f * Balance::BACKWATER_ENERGY_PER_HP);
        Check(Mod::ScaleDamageTaken(10, "bullet") == plain - 2 && GameState::energy == 0, "... a bar that runs dry pays for what it can, HP for the rest");
        GameState::playerHp = Mod::MaxHp();
        GameState::energy = 100;
        Check(Mod::ScaleDamageTaken(10, "bullet") == 10 && GameState::energy == 100, "... above half of the HP it does nothing");
    }
    // resonance: two break modules: the beam needs 10 less
    fresh();
    Mod::Grant(Mod::Id::Ember);
    Mod::Grant(Mod::Id::Breach);
    Check(Mod::EnergyMax() == GameState::MAX_ENERGY - Balance::RES_BREAK_ENERGY_CUT, "two break modules: the beam needs 10 less");
    Mod::Reset();
}

// the piercing beam does not make the ship invulnerable
static void TestBeamNoShield()
{
    std::printf("the beam does not protect the ship\n");
    Reset();
    Mod::Reset();
    GameState::ResetRun();
    GamePlayer::Initialize(GameState::player);
    GameState::player.x = -0.5f;
    GameState::player.y = 0.0f;
    GameState::player.polarity = Polarity::Blue;
    GameState::playerHp = Mod::MaxHp();
    GameState::playerInvincibleTimer = 0;
    GameState::energy = Mod::EnergyMax();
    SimInput::Clear();
    SimInput::down['V'] = true;
    const bool fired = GameSpecialShot::TryActivate(GameState::player, GameState::energy, Mod::EnergyMax());
    SimInput::EndFrame();
    Check(fired && GameSpecialShot::IsActive(), "the beam is on");
    EnemyBullet& b = GameState::enemyBullets[0];
    b = {};
    b.active = true;
    b.x = GameState::player.x;
    b.y = GameState::player.y;
    b.halfWidth = b.halfHeight = 0.02f;
    b.polarity = Polarity::Red; // the other colour than the ship
    b.damage = 8;
    b.energyMul = 1.0f;
    Combat::CheckPlayerEnemyBulletCollision();
    Check(GameState::playerHp < Mod::MaxHp(), "a bullet of the other colour hurts the ship while the beam is on");
    GameState::playerHp = Mod::MaxHp();
    GameState::playerInvincibleTimer = 0;
    GameEnemy::Spawn(GameState::enemies, GameState::ENEMY_MAX, EnemyType::Scout, Polarity::Red, 0.0f, 1);
    Enemy* scout = Find(EnemyType::Scout);
    scout->x = GameState::player.x;
    scout->y = GameState::player.y;
    Combat::CheckPlayerEnemyCollision();
    Check(GameState::playerHp < Mod::MaxHp(), "an enemy that flies into the ship hurts it while the beam is on");
    for (int k = 0; k < GameState::ENEMY_BULLET_MAX; ++k)
        GameState::enemyBullets[k].active = false;
    Mod::Reset();
}

// the colour in attack: the other colour does more to a big ship, and a big ship that falls takes the bullets of its colour with it
// nothing of the ship reaches an enemy that is still outside of the screen
static void TestOffScreen()
{
    std::printf("an enemy that cannot be seen cannot be hit\n");
    const auto hurt = [](float x, bool beam)
    {
        Reset();
        Mod::Reset();
        GameState::ResetRun();
        GamePlayerBullet::Initialize();
        GameEnemy::Spawn(GameState::enemies, GameState::ENEMY_MAX, EnemyType::Heavy, Polarity::Red, 0.0f, 1);
        Enemy* enemy = Find(EnemyType::Heavy);
        if (x > 0.0f) enemy->x = x;
        enemy->y = GameSpecialShot::GetCenterY();
        const int before = enemy->hp;
        GamePlayerBullet::Spawn(enemy->x, enemy->y, Polarity::Red);
        if (beam)
            Combat::ApplySpecialShotDamage();
        else
            Combat::CheckBulletEnemyCollision();
        return before - enemy->hp;
    };
    Check(hurt(0.0f, false) == 0 && hurt(0.0f, true) == 0, "a new enemy, right of the screen: neither by a shot nor by the beam");
    Check(hurt(0.98f, false) > 0 && hurt(0.98f, true) > 0, "... and by both as soon as it is there");
}

static void TestCounter()
{
    std::printf("the other colour hurts a big ship more\n");
    const auto hit = [](EnemyType type, Polarity shot)
    {
        Reset();
        Mod::Reset();
        GameState::ResetRun();
        GameState::playerHp = Mod::MaxHp();
        GamePlayerBullet::Initialize();
        GameEnemy::Spawn(GameState::enemies, GameState::ENEMY_MAX, type, Polarity::Red, 0.0f, 1);
        Enemy* enemy = Find(type);
        enemy->x = 0.4f;
        enemy->y = 0.0f;
        const int before = enemy->hp;
        GamePlayerBullet::Spawn(0.4f, 0.0f, shot);
        Combat::CheckBulletEnemyCollision();
        return before - enemy->hp;
    };
    Check(hit(EnemyType::Heavy, Polarity::Red) == Balance::HP_UNIT, "its own colour: a plain hit");
    Check(hit(EnemyType::Heavy, Polarity::Blue) == static_cast<int>(static_cast<float>(Balance::HP_UNIT) * Balance::COUNTER_MUL), "the other colour: more");
    Check(hit(EnemyType::Sine, Polarity::Blue) == Balance::HP_UNIT, "a light fighter does not care");

    Check(hit(EnemyType::Heavy, Polarity::Blue) > 0, "(a heavy is on the field)");
    const auto bullet = [](int slot, Polarity polarity, bool white)
    {
        EnemyBullet& b = GameState::enemyBullets[slot];
        b = {};
        b.active = true;
        b.x = 0.0f;
        b.y = 0.5f;
        b.polarity = polarity;
        b.neutral = white;
    };
    bullet(0, Polarity::Red, false);
    bullet(1, Polarity::Blue, false);
    bullet(2, Polarity::Red, true);
    Enemy* heavy = Find(EnemyType::Heavy);
    heavy->hp = 1;
    heavy->damageCooldown = 0;
    GamePlayerBullet::Initialize();
    GamePlayerBullet::Spawn(0.4f, 0.0f, Polarity::Red);
    Combat::CheckBulletEnemyCollision();
    Check(!heavy->active, "the red heavy is down");
    Check(!GameState::enemyBullets[0].active, "... and the red bullet with it");
    Check(GameState::enemyBullets[1].active && GameState::enemyBullets[2].active, "... but not the blue one and not the white one");
    Reset();
    Mod::Reset();
}

int main()
{
    for (int f = 0; f < GameWave::FORMATION_COUNT; ++f)
        TestWaves(f);
    TestFormationDraw();
    TestGate();
    TestTide();
    TestTideGate();
    TestDock();
    TestRift();
    TestWrecks();
    TestCruiser();
    TestMine();
    TestElites();
    TestRivalTwin();
    TestRivalRoles();
    TestAimedRings();
    TestAbsorbEnergy();
    TestSurviveModules();
    TestBeamNoShield();
    TestOffScreen();
    TestCounter();
    TestModules();
    std::printf(g_Failures == 0 ? "all checks passed\n" : "%d check(s) FAILED\n", g_Failures);
    return g_Failures == 0 ? 0 : 1;
}
