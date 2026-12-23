#pragma once
// The simulated player of the balance simulator: three levels of skill. It sees what a person sees (bullets, enemies, the lanes of the beams), late and a little wrong, and
// presses keys (sim_input.h). It is a yardstick, not a person: README.md, "What the bots are".
#include "boss/GameBoss.h"
#include "game/Cruiser.h"
#include "game/Dock.h"
#include "game/GameEnemy.h"
#include "game/GameSpecialShot.h"
#include "game/GameState.h"
#include "game/Rift.h"
#include "game/Tide.h"
#include "game/Wrecks.h"
#include "rogue/Modules.h"
#include "rogue/ModulesInternal.h"
#include "sim_input.h"
#include <Windows.h>
#include <algorithm>
#include <cmath>
#include <random>
#include <utility>
#include <vector>

namespace SimBot
{
struct Skill
{
    const char* name;
    int period;       // frames between two decisions
    int latency;      // frames between a decision and the keys
    float noise;      // how far the bot misjudges where things are (normalized units)
    float errorRate;  // chance that a decision is a wrong one
    int horizon;      // how many frames ahead it looks
    int switchDelay;  // frames between seeing that the colour is wrong and pressing the key
    float absorbSeek; // how much it likes to stand where a bullet of its colour comes
    int specialDelay; // frames between a full bar and the key
    bool counter;     // it knows that the other colour hurts a big ship more, and takes it when neither colour is in danger
    float breakRate;  // chance that a run is played for the overload: the bar is kept for the moment the boss charges its finisher, then fired at the weak point
};
inline const Skill SKILLS[3] = {{"novice", 7, 9, 0.025f, 0.08f, 12, 20, 0.06f, 90, false, 0.0f},
                                {"average", 4, 6, 0.012f, 0.03f, 16, 12, 0.10f, 40, true, 0.55f},
                                {"expert", 2, 3, 0.004f, 0.01f, 22, 7, 0.13f, 6, true, 0.95f}};

struct Obj
{
    float x, y, vx, vy, hw, hh;
    int colour; // 0 red, 1 blue, 2 hurts every colour (white bullets, bodies)
};
struct Move
{
    int dx, dy;
};

inline std::mt19937 g_Rng(1); // the bot has random numbers of its own: a change of the game does not change its luck
inline float Gauss(float sigma)
{
    std::normal_distribution<float> d(0.0f, sigma);
    return d(g_Rng);
}
inline float Uni()
{
    return std::uniform_real_distribution<float>(0.0f, 1.0f)(g_Rng);
}

constexpr float SPEED_X = 0.018f * (720.0f / 1280.0f) * 1.08f;
constexpr float SPEED_Y = 0.018f;
constexpr float HURT_HW = 0.030f; // the core of the ship that can be hurt (GamePlayer.cpp HURT_HALF_*)
constexpr float HURT_HH = 0.040f;

struct Bot
{
    Skill sk;
    int frame = 0;
    Move current{0, 0};
    std::vector<std::pair<int, Move>> queue; // (frame at which it takes effect, the move): a decision reaches the keys after the latency
    int switchAt = -1;
    int lastSwitch = -1000;
    int fullSince = -1;
    int pickWait = 0;
    bool holdMode = false; // this run plays for the overload (see Skill::breakRate)
    int windowMax = 0;     // frames the overload charge that is on has lasted in total (0 = none is charging)
    std::vector<Obj> objs, close;
    std::vector<GameBoss::SimLane> lanes;
    float nx = 0.0f, ny = 0.0f;

    void Gather()
    {
        objs.clear();
        for (int i = 0; i < GameState::ENEMY_BULLET_MAX; ++i)
        {
            const EnemyBullet& b = GameState::enemyBullets[i];
            if (!b.active) continue;
            objs.push_back(Obj{b.x, b.y, b.velocityX, b.velocityY, b.halfWidth, b.halfHeight, b.neutral ? 2 : (b.polarity == Polarity::Red ? 0 : 1)});
        }
        GameBoss::SimBolt bolts[400];
        const int n = GameBoss::GetBoltsForSim(bolts, 400);
        for (int i = 0; i < n; ++i)
            objs.push_back(Obj{bolts[i].x, bolts[i].y, bolts[i].vx, bolts[i].vy, bolts[i].halfWidth, bolts[i].halfHeight, bolts[i].white ? 2 : (bolts[i].red ? 0 : 1)});
        for (int i = 0; i < GameState::ENEMY_MAX; ++i)
        {
            const Enemy& e = GameState::enemies[i];
            if (!e.active) continue;
            float vx = 0.0f, vy = 0.0f;
            if ((e.type == EnemyType::Charger && e.state == EnemyState::Charging)
                || (e.type == EnemyType::Rival && e.state == EnemyState::Attack && e.pendingAttackType == EnemyAttackType::Dash))
            {
                vx = e.vx;
                vy = e.vy;
            }
            else if (e.type == EnemyType::Rival && (e.state == EnemyState::Reposition || e.state == EnemyState::Evade)) // a person sees where it is going
            {
                vx = (std::max)(-0.022f, (std::min)(0.022f, e.targetX - e.x));
                vy = (std::max)(-0.024f, (std::min)(0.024f, e.targetY - e.y));
            }
            else if (e.state == EnemyState::Enter) // scouts and sines never stop: they fly across the whole screen
            {
                vx = e.type == EnemyType::Rival ? -0.009f : -std::fabs(e.vx);
            }
            objs.push_back(Obj{e.x, e.y, vx, vy, e.halfWidth, e.halfHeight, 2});
        }
        Wrecks::Obstacle wrecks[40];
        const int wn = Wrecks::GetObstacles(wrecks, 40);
        for (int i = 0; i < wn; ++i)
            objs.push_back(Obj{wrecks[i].x, wrecks[i].y, wrecks[i].vx, wrecks[i].vy, wrecks[i].halfWidth, wrecks[i].halfHeight, 2});
        lanes.resize(8);
        const int ln = GameBoss::GetLanesForSim(lanes.data(), 8);
        lanes.resize(static_cast<size_t>(ln));
        {
            // the rails of the elite snipers: where they cross the column of the ship
            float rx[4], ry[4], ra[4];
            int rf[4];
            const int rn = GameEnemy::GetRailsForSim(rx, ry, ra, rf, 4);
            for (int k = 0; k < rn; ++k)
            {
                const float c = std::cos(ra[k]);
                if (c > -0.05f) continue;
                const float aspect = 720.0f / 1280.0f;
                const float y = ry[k] + (GameState::player.x - rx[k]) * std::tan(ra[k]) / aspect;
                GameBoss::SimLane lane{};
                lane.y = y;
                lane.halfHeight = 0.024f / aspect / std::fabs(c);
                lane.framesUntil = rf[k];
                lanes.push_back(lane);
            }
        }
        for (int i = 0; i < GameState::ENEMY_MAX; ++i)
        {
            const Enemy& e = GameState::enemies[i];
            // the lane of a dash of the rival is drawn on the screen: it follows the ship until 14 frames before the dash and is locked after that
            if (e.active && e.type == EnemyType::Rival && e.state == EnemyState::AttackWarning && e.pendingAttackType == EnemyAttackType::Dash)
                lanes.push_back(GameBoss::SimLane{e.targetY, e.halfHeight * 1.2f, (std::max)(0, e.warningTimer - 14), 1.0f, false, 0.0f, 45});
            // ... and while it dashes the lane is the line it flies along: where that line is when it reaches the ship's column
            if (e.active && e.type == EnemyType::Rival && e.state == EnemyState::Attack && e.pendingAttackType == EnemyAttackType::Dash && e.vx < -0.001f)
            {
                const float px = GameState::player.x;
                const float frames = (e.x - px) / -e.vx;
                lanes.push_back(GameBoss::SimLane{e.y + e.vy / e.vx * (px - e.x), e.halfHeight * 1.2f, (std::max)(0, static_cast<int>(frames) - 8), 0.0f, false, 0.0f, 0});
            }
        }
    }

    bool Hostile(const Obj& o, int colour) const
    {
        return o.colour == 2 || o.colour != colour;
    }

    // the objects that can come near the ship within the horizon, whatever it does: found once per decision, every plan looks at them only
    void FindNear()
    {
        const Player& p = GameState::player;
        const float h = static_cast<float>(sk.horizon);
        const float reachX = SPEED_X * h + 0.15f, reachY = SPEED_Y * h + 0.20f;
        close.clear();
        for (const Obj& o : objs)
        {
            const float ox0 = o.x + nx, oy0 = o.y + ny;
            const float ox1 = ox0 + o.vx * h, oy1 = oy0 + o.vy * h;
            if ((std::max)(ox0, ox1) < p.x - reachX || (std::min)(ox0, ox1) > p.x + reachX) continue;
            if ((std::max)(oy0, oy1) < p.y - reachY || (std::min)(oy0, oy1) > p.y + reachY) continue;
            close.push_back(o);
        }
    }

    // how bad a plan is: the sum, over the frames of the horizon, of the hits that it would take (a near hit weighs more)
    float Risk(const Move& m, int colour, float& absorbed) const
    {
        const Player& p = GameState::player;
        const int H = sk.horizon;
        float px = p.x, py = p.y;
        const float spx = SPEED_X;
        const float spy = SPEED_Y;
        const float floorY = (std::max)(-0.85f, Cruiser::Floor());
        float len = std::sqrt(static_cast<float>(m.dx * m.dx + m.dy * m.dy));
        const float ux = len > 0.0f ? static_cast<float>(m.dx) / len : 0.0f;
        const float uy = len > 0.0f ? static_cast<float>(m.dy) / len : 0.0f;
        const float hw = HURT_HW;
        const float hh = HURT_HH;
        float risk = 0.0f;
        absorbed = 0.0f;
        const bool rift = Rift::Active(); // (a bullet will have the colour of the half where it meets the ship)
        const float scale = Mod::SiphonScale();
        // where the ship is in every frame of the plan
        constexpr int MAX_HORIZON = 32;
        float pathX[MAX_HORIZON + 1], pathY[MAX_HORIZON + 1];
        for (int k = 1; k <= H; ++k)
        {
            pathX[k] = px = (std::max)(-0.94f, (std::min)(-0.20f, px + ux * spx));
            pathY[k] = py = (std::max)(floorY, (std::min)(0.85f, py + uy * spy));
        }
        for (const Obj& o : close)
        {
            const float ox0 = o.x + nx, oy0 = o.y + ny;
            bool hostile = Hostile(o, colour);
            bool counted = false;
            for (int k = 1; k <= H; ++k)
            {
                px = pathX[k];
                py = pathY[k];
                const float bx = ox0 + o.vx * static_cast<float>(k), by = oy0 + o.vy * static_cast<float>(k);
                if (rift && o.colour != 2 && std::fabs(px - bx) < 0.20f && std::fabs(py - by) < 0.25f) hostile = (Rift::ColourAt(bx, by, k) == Polarity::Red ? 0 : 1) != colour;
                if (hostile)
                {
                    if (std::fabs(px - bx) <= hw + o.hw && std::fabs(py - by) <= hh + o.hh)
                    {
                        risk += static_cast<float>(H - k + 2) / static_cast<float>(H);
                        break;
                    }
                }
                else if (!counted && std::fabs(px - bx) <= p.halfWidth * scale + o.hw && std::fabs(py - by) <= p.halfHeight * scale + o.hh)
                {
                    absorbed += 1.0f;
                    counted = true;
                }
            }
        }
        {
            // (the piercing beam does not protect the ship: the lanes count while it fires, too)
            // the white beams: a lane that is still charging follows the ship (and keeps its distance from the middle), so the lane is simulated along the plan
            for (const GameBoss::SimLane& lane : lanes)
            {
                const int span = (std::min)(lane.framesUntil + lane.delay + 50, 140);
                float ly = lane.y;
                px = p.x;
                py = p.y;
                bool hit = false;
                for (int k = 1; k <= span && !hit; ++k)
                {
                    py = (std::max)(floorY, (std::min)(0.85f, py + uy * spy));
                    if (lane.chase > 0.0f && k <= lane.framesUntil)
                    {
                        const float target = lane.mirror ? -py : py;
                        ly += (std::max)(-lane.chase, (std::min)(lane.chase, target - ly));
                        ly = (std::max)(-0.62f, (std::min)(0.62f, ly));
                        if (lane.minAbs > 0.0f && std::fabs(ly) < lane.minAbs) ly = ly < 0.0f ? -lane.minAbs : lane.minAbs;
                    }
                    if (k >= lane.framesUntil + lane.delay && std::fabs(py - ly) <= lane.halfHeight + hh + 0.015f)
                    {
                        risk += 3.0f;
                        hit = true;
                    }
                }
            }
        }
        return risk;
    }

    // the nearest big ship at the height of the ship shows this colour
    bool BigShipOfColour(int colour) const
    {
        const Enemy* near = nullptr;
        for (int i = 0; i < GameState::ENEMY_MAX; ++i)
        {
            const Enemy& e = GameState::enemies[i];
            if (!e.active || e.x > 1.0f || !GameEnemy::IsBigShip(e) || std::fabs(e.y - GameState::player.y) > e.halfHeight + 0.10f) continue;
            if (near == nullptr || e.x < near->x) near = &e;
        }
        return near != nullptr && (GameEnemy::ShownPolarity(*near) == Polarity::Red ? 0 : 1) == colour;
    }

    bool Target(float& tx, float& ty) const
    {
        if (GameBoss::GetTargetPosition(tx, ty)) return true;
        float best = 1.0e9f;
        bool found = false;
        for (int i = 0; i < GameState::ENEMY_MAX; ++i)
        {
            const Enemy& e = GameState::enemies[i];
            if (!e.active || e.x > 1.0f) continue;
            if (e.x < best)
            {
                best = e.x;
                tx = e.x;
                ty = e.y;
                found = true;
            }
        }
        // (a person shoots at the gold corners when nothing else is there)
        if (!found) found = Tide::NextEmitter(tx, ty) || Wrecks::NextCell(tx, ty) || Cruiser::NextTarget(tx, ty) || Dock::NextTarget(tx, ty);
        return found;
    }

    void Decide()
    {
        Gather();
        nx = Gauss(sk.noise);
        ny = Gauss(sk.noise);
        FindNear();
        const int colour = GameState::player.polarity == Polarity::Red ? 0 : 1;
        // the colour: which of the two is hit less right now (the plan "stand still")
        {
            float a, b;
            const float riskNow = Risk(Move{0, 0}, colour, a);
            const float riskOther = Risk(Move{0, 0}, 1 - colour, b);
            Polarity asked = GameState::player.polarity; // (by a field of the dock)
            const bool wantSwitch = (riskNow > 0.6f && riskOther + 0.8f < riskNow) || (Dock::Answer(asked) && asked != GameState::player.polarity);
            if (wantSwitch && switchAt < 0 && frame - lastSwitch > 20) switchAt = frame + sk.switchDelay + static_cast<int>(Uni() * 6.0f);
            if (!wantSwitch && switchAt >= 0 && riskNow < 0.3f) switchAt = -1; // it was not needed after all
            if (sk.counter && switchAt < 0 && frame - lastSwitch > 60 && riskNow < 0.2f && riskOther < 0.2f && BigShipOfColour(colour))
                switchAt = frame + sk.switchDelay + static_cast<int>(Uni() * 20.0f);
        }
        float tx = 0.0f, ty = 0.0f;
        const bool haveTarget = Target(tx, ty);
        Move best{0, 0};
        float bestCost = 1.0e9f;
        std::vector<std::pair<Move, float>> all;
        for (int dx = -1; dx <= 1; ++dx)
        {
            for (int dy = -1; dy <= 1; ++dy)
            {
                {
                    const Move m{dx, dy};
                    float absorbed = 0.0f;
                    const float risk = Risk(m, colour, absorbed);
                    const float sx = SPEED_X, sy = SPEED_Y;
                    const float endY = GameState::player.y + static_cast<float>(dy) * sy * 6.0f;
                    const float endX = GameState::player.x + static_cast<float>(dx) * sx * 6.0f;
                    float cost = risk * 10.0f - absorbed * sk.absorbSeek * 4.0f;
                    if (haveTarget) cost += 0.9f * std::fabs(endY - ty);
                    cost += 4.0f * (std::max)(0.0f, endX + 0.30f); // it does not leave the left side
                    cost += 3.0f * (std::max)(0.0f, -0.80f - endX);
                    cost += (dx == 0 && dy == 0) ? 0.0f : 0.05f;
                    all.push_back({m, cost});
                    if (cost < bestCost)
                    {
                        bestCost = cost;
                        best = m;
                    }
                }
            }
        }
        if (Uni() < sk.errorRate) best = all[static_cast<size_t>(Uni() * static_cast<float>(all.size()))].first; // a wrong decision
        queue.push_back({frame + sk.latency, best});
    }

    void Pick()
    {
        // the pick screens: a random card (the luck of the draft); a locked route is not chosen
        if (Mod::g_BranchOpen)
        {
            if (Mod::g_BranchTimer <= Mod::CHOICE_INPUT_LOCK + 2) return;
            int options[3], n = 0;
            for (int i = 0; i < Mod::g_RouteCount; ++i)
                if (!Mod::RouteLocked(Mod::g_RouteKind[i])) options[n++] = i;
            if (n == 0) n = 1, options[0] = 0;
            const int slot = options[static_cast<int>(Uni() * static_cast<float>(n)) % n];
            SimInput::down['1' + slot] = true;
            return;
        }
        if (Mod::g_ChoiceTimer <= Mod::CHOICE_INPUT_LOCK + 2) return;
        const int slot = static_cast<int>(Uni() * static_cast<float>(Mod::g_ChoiceCount)) % (std::max)(1, Mod::g_ChoiceCount);
        SimInput::down['1' + slot] = true;
    }

    void Update(bool draft)
    {
        ++frame;
        SimInput::Clear();
        if (Mod::ChoiceOpen())
        {
            if (draft)
                Pick();
            else
            {
                Mod::g_ChoiceOpen = false; // no picks: the build of the run is fixed by --mods
                Mod::g_BranchOpen = false;
                Mod::g_ChoiceDone = true;
                Mod::g_PicksLeft = 0;
                if (Mod::g_RouteStage == 1) Mod::g_BranchDone = true, Mod::g_Branch = Uni() < 0.5f ? 1 : 2; // the route is chosen by chance, like the drafts do
                if (Mod::g_RouteStage == 2) Mod::g_Branch2Done = true;
            }
            return;
        }
        if (GameState::playerHp <= 0) return;
        if (frame % sk.period == 0) Decide();
        while (!queue.empty() && queue.front().first <= frame)
        {
            current = queue.front().second;
            queue.erase(queue.begin());
        }
        SimInput::down[VK_SPACE] = true; // it shoots all the time
        if (current.dx < 0) SimInput::down['A'] = true;
        if (current.dx > 0) SimInput::down['D'] = true;
        if (current.dy < 0) SimInput::down['S'] = true;
        if (current.dy > 0) SimInput::down['W'] = true;

        if (switchAt >= 0 && frame >= switchAt)
        {
            SimInput::down['C'] = true;
            lastSwitch = frame;
            switchAt = -1;
        }
        // (with TWIN a full half of the bar - red or blue - fires a half beam: the bot fires it when the other half is still far from full, and waits for the two-colour beam
        // when it is close; never when it keeps the bar for an overload)
        float twinRed = 0.0f, twinBlue = 0.0f;
        const bool twin = Mod::TwinHalves(twinRed, twinBlue);
        const bool halfShot = twin && ((twinRed >= 1.0f && twinBlue < 0.5f) || (twinBlue >= 1.0f && twinRed < 0.5f));
        const bool full = GameState::energy >= Mod::EnergyMax() || (!holdMode && halfShot);
        if (!full)
            fullSince = -1;
        else if (fullSince < 0)
            fullSince = frame;
        int windowLeft = 0;
        bool charging = GameBoss::GetInterruptWindowForSim(windowLeft);
        if (!charging)
            windowMax = 0;
        else if (windowMax == 0)
            windowMax = windowLeft;
        bool rivalOnField = false;
        for (int i = 0; i < GameState::ENEMY_MAX && !rivalOnField; ++i)
            rivalOnField = GameState::enemies[i].active && GameState::enemies[i].type == EnemyType::Rival;
        if (full && !GameSpecialShot::IsActive())
        {
            const bool fight = GameBoss::IsBattleStarted() || rivalOnField;
            if (!fight || !holdMode)
            {
                if (frame - fullSince >= sk.specialDelay) SimInput::down['V'] = true;
            }
            else if (charging)
            {
                // the beam goes when the charge has been seen for a moment (the reaction time of the skill)
                if (windowMax - windowLeft >= sk.specialDelay) SimInput::down['V'] = true;
            }
            else if (frame - fullSince > 900)
            {
                SimInput::down['V'] = true; // the bar has been full for a long time and no overload came: it is not wasted
            }
        }
    }
};
}
