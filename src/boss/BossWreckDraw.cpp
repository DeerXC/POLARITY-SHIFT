// How the damage of the boss is drawn: the hull with its torn pieces, cracks, burns and smoke, the parts that fly away, the ring behind it, the stagger of a broken overload
// and its end. It only reads the state of the fight (BossInternal.h).
#include "boss/GameBoss.h"
#include "boss/BossInternal.h"
#include "core/AssetManager.h"
#include "core/GameTimer.h"
#include "core/Renderer2D.h"
#include "game/GameVfx.h"
#include <algorithm>
#include <cmath>

using GameVfx::Sprite;

namespace BossInternal
{
float g_DrawLean = 0.0f;

namespace
{
constexpr float TEX_W = 602.0f, TEX_H = 684.0f;
constexpr float CORE_PX = 357.0f, CORE_PY = 342.0f;

float Time()
{
    return GameTimer::WorldTime();
}

float Flicker(float speed, float phase)
{
    return 0.5f + 0.5f * std::sin(Time() * speed + phase) * std::sin(Time() * speed * 0.37f + phase * 2.3f);
}

void Px(float px, float py, float& x, float& y)
{
    HullPoint(px / TEX_W, py / TEX_H, x, y);
}

// ---- the hull as a mesh: a rectangle of the texture without the pieces that are gone (or one piece alone), turned round a point of it
struct Pose
{
    float px, py, x, y, rot;
};

Renderer2DVertex At(const Pose& pose, float px, float py, float r, float g, float b, float a)
{
    const float dx = (px - pose.px) * PX_W, dy = (pose.py - py) * PX_H * ASPECT;
    const float c = std::cos(pose.rot), s = std::sin(pose.rot);
    return Renderer2DVertex{pose.x + dx * c - dy * s, pose.y + (dx * s + dy * c) / ASPECT, r, g, b, a, px / TEX_W, py / TEX_H};
}

struct Region
{
    float x0, y0, x1, y1;
};

float TopEdge(float x)
{
    float y = 0.0f;
    if (g_PieceGone[PIECE_TIP_UP]) y = std::max(y, PieceCut(PIECE_TIP_UP, x));
    if (g_PieceGone[PIECE_FIN_UP]) y = std::max(y, PieceCut(PIECE_FIN_UP, x));
    return y;
}

float BottomEdge(float x)
{
    float y = 0.0f;
    if (g_PieceGone[PIECE_TIP_DOWN]) y = std::max(y, PieceCut(PIECE_TIP_DOWN, x));
    if (g_PieceGone[PIECE_FIN_DOWN]) y = std::max(y, PieceCut(PIECE_FIN_DOWN, x));
    return TEX_H - y;
}

void DrawRegion(int texture, const Region& region, const Pose& pose, float r, float g, float b, float a)
{
    float xs[40];
    int n = 0;
    xs[n++] = region.x0;
    xs[n++] = region.x1;
    if (PiecesGone() > 0)
    {
        n += PieceCutColumns(PIECE_TIP_UP, xs + n);
        n += PieceCutColumns(PIECE_FIN_UP, xs + n);
    }
    std::sort(xs, xs + n);
    for (int i = 0; i + 1 < n; ++i)
    {
        const float x0 = std::max(xs[i], region.x0), x1 = std::min(xs[i + 1], region.x1);
        if (x1 - x0 < 0.5f) continue;
        constexpr float IN = 0.01f; // (just inside the column: the edge jumps where a cut begins)
        const float t0 = std::max(region.y0, TopEdge(x0 + IN)), t1 = std::max(region.y0, TopEdge(x1 - IN));
        const float b0 = std::min(region.y1, BottomEdge(x0 + IN)), b1 = std::min(region.y1, BottomEdge(x1 - IN));
        if (b0 <= t0 || b1 <= t1) continue;
        const Renderer2DVertex v[4] = {At(pose, x0, t0, r, g, b, a), At(pose, x1, t1, r, g, b, a), At(pose, x1, b1, r, g, b, a), At(pose, x0, b0, r, g, b, a)};
        Renderer2D_DrawPolygonTextured(texture, v, 4);
    }
}

// a piece that was torn off: what lies on the other side of the cut
void DrawPiece(int texture, int piece, const Pose& pose, float r, float g, float b, float a)
{
    float xs[16];
    const int n = PieceCutColumns(piece, xs);
    const bool down = piece == PIECE_TIP_DOWN || piece == PIECE_FIN_DOWN;
    for (int i = 0; i + 1 < n; ++i)
    {
        const float y0 = PieceCut(piece, xs[i]), y1 = PieceCut(piece, xs[i + 1]);
        const float e = down ? TEX_H : 0.0f;
        const Renderer2DVertex v[4] = {At(pose, xs[i], e, r, g, b, a), At(pose, xs[i + 1], e, r, g, b, a), At(pose, xs[i + 1], down ? TEX_H - y1 : y1, r, g, b, a),
                                       At(pose, xs[i], down ? TEX_H - y0 : y0, r, g, b, a)};
        Renderer2D_DrawPolygonTextured(texture, v, 4);
    }
}

// the chunks of the last blast (the core itself is gone); in the order of BlowApart
constexpr Region CHUNKS[CHUNK_COUNT] = {{100, 0, 290, 258}, {290, 0, 465, 258},   {100, 426, 290, 684}, {290, 426, 465, 684},
                                        {0, 258, 300, 426}, {425, 258, 602, 426}, {465, 0, 602, 258},   {465, 426, 602, 684}};

int TextureOf(int phase)
{
    return AssetManager::Get(phase >= 3 ? AssetManager::Tex::BossHullBerserk : (phase == 2 ? AssetManager::Tex::BossHullBare : AssetManager::Tex::BossHull));
}

// ---- marks on the hull (px of the texture)
constexpr int CRACK_POINTS = 4;
struct Crack
{
    float at; // it opens when so much of the whole life of the boss is gone
    float p[CRACK_POINTS][2];
    bool core; // it runs over the citadel: the open reactor of phase 3 takes its place
};
constexpr Crack CRACKS[] = {
    {0.03f, {{289, 335}, {307, 308}, {301, 287}, {325, 262}}, true},  {0.07f, {{373, 335}, {361, 301}, {385, 280}, {373, 262}}, true},
    {0.11f, {{433, 335}, {421, 308}, {439, 287}, {427, 267}}, true},  {0.15f, {{289, 349}, {307, 376}, {301, 397}, {325, 420}}, true},
    {0.20f, {{373, 349}, {361, 383}, {385, 404}, {373, 420}}, true},  {0.25f, {{433, 349}, {421, 376}, {439, 397}, {427, 415}}, true},
    {0.34f, {{330, 250}, {318, 222}, {338, 200}, {322, 172}}, false}, {0.40f, {{214, 290}, {238, 306}, {248, 284}, {280, 300}}, false},
    {0.46f, {{360, 438}, {348, 466}, {370, 484}, {352, 506}}, false}, {0.52f, {{478, 300}, {498, 326}, {486, 352}, {512, 378}}, false},
    {0.58f, {{270, 236}, {252, 206}, {268, 182}, {246, 152}}, false}, {0.64f, {{206, 396}, {236, 382}, {250, 402}, {288, 386}}, false},
    {0.74f, {{402, 246}, {392, 226}, {412, 214}, {396, 200}}, false}, {0.80f, {{262, 450}, {244, 474}, {262, 500}, {238, 528}}, false},
    {0.86f, {{520, 320}, {544, 336}, {532, 360}, {556, 372}}, false}, {0.92f, {{186, 318}, {212, 332}, {230, 320}, {262, 336}}, false},
};

void DrawCracks()
{
    const float done = DamageDone();
    for (const Crack& crack : CRACKS)
    {
        const float open = Clamp01((done - crack.at) / 0.035f);
        if (open <= 0.0f || (crack.core && g_Phase == 3)) continue;
        const float a = 0.80f + 0.20f * std::sin(Time() * 0.12f + crack.at * 40.0f);
        const float length = open * static_cast<float>(CRACK_POINTS - 1);
        for (int k = 0; k + 1 < CRACK_POINTS && static_cast<float>(k) < length; ++k)
        {
            const float part = Clamp01(length - static_cast<float>(k));
            float x0, y0, x1, y1;
            Px(crack.p[k][0], crack.p[k][1], x0, y0);
            Px(Lerp(crack.p[k][0], crack.p[k + 1][0], part), Lerp(crack.p[k][1], crack.p[k + 1][1], part), x1, y1);
            GameVfx::DrawBar(x0, y0, x1, y1, 0.0056f, 1.0f, 0.55f, 0.20f, 0.22f * a);
            GameVfx::DrawBar(x0, y0, x1, y1, 0.0022f, 1.0f, 0.74f, 0.42f, a);
        }
    }
}

struct Burn
{
    float at, px, py, size;
    bool smoke;
};
constexpr Burn BURNS[] = {{0.14f, 330, 207, 21, false}, {0.27f, 318, 478, 23, true}, {0.42f, 486, 392, 20, true},  {0.50f, 232, 300, 15, false}, {0.60f, 398, 222, 19, true},
                          {0.70f, 240, 140, 0, true},   {0.72f, 240, 544, 0, true},  {0.82f, 360, 486, 20, false}, {0.88f, 262, 392, 17, true}};

// a burn: a hole with a rim that still glows, the smoke that it trails (the ship flies to the left, so it falls behind), and a small flame at its foot
void DrawBurns()
{
    const float done = DamageDone();
    int index = 0;
    for (const Burn& burn : BURNS)
    {
        const float seed = static_cast<float>(++index) * 1.7f;
        const float open = Clamp01((done - burn.at) / 0.03f);
        if (open <= 0.0f || (burn.size <= 0.0f && g_Phase < 3)) continue;
        float cx, cy;
        Px(burn.px, burn.py, cx, cy);
        if (burn.size > 0.0f)
        {
            constexpr int SIDES = 7;
            float x[SIDES], y[SIDES];
            for (int k = 0; k < SIDES; ++k)
            {
                const float angle = TWO_PI * static_cast<float>(k) / SIDES + seed;
                const float radius = burn.size * open * (0.90f + 0.60f * GameVfx::Hash(index * 31 + k));
                Px(burn.px + std::cos(angle) * radius, burn.py + std::sin(angle) * radius, x[k], y[k]);
            }
            for (int k = 0; k < SIDES; ++k)
                GameVfx::DrawTri(cx, cy, x[k], y[k], x[(k + 1) % SIDES], y[(k + 1) % SIDES], 0.012f, 0.010f, 0.013f, 0.94f, false);
            for (int k = 0; k < SIDES; ++k)
                if (k % 3 != 2) GameVfx::DrawBar(x[k], y[k], x[(k + 1) % SIDES], y[(k + 1) % SIDES], 0.0030f, 1.0f, 0.55f, 0.22f, (0.30f + 0.35f * Flicker(0.09f, seed)) * open);
        }
        if (!burn.smoke) continue;
        constexpr int PUFFS = 7;
        for (int k = 0; k < PUFFS; ++k)
        {
            const float age = std::fmod(Time() * 0.011f + static_cast<float>(k) / PUFFS + seed, 1.0f);
            const float x = cx + age * 0.26f, y = cy + 0.05f * age * std::sin(seed * 5.0f) + 0.014f * std::sin(age * 9.0f + seed + static_cast<float>(k));
            const float size = 0.030f + 0.085f * age;
            GameVfx::DrawAlpha(Sprite::Glow, x, y, size, size / ASPECT, 0.0f, 0.30f, 0.31f, 0.35f, 0.50f * open * (1.0f - age) * std::min(1.0f, age * 7.0f));
        }
        const float flame = 0.6f + 0.4f * Flicker(0.5f, seed);
        GameVfx::Draw(Sprite::Flame, cx + 0.024f * flame, cy, 0.060f * flame, 0.030f, PI, 1.0f, 0.50f, 0.16f, 0.70f * open);
        GameVfx::DrawRound(Sprite::Glow, cx, cy, 0.045f, 1.0f, 0.55f, 0.20f, 0.35f * open * flame);
    }
}

// the edges where a piece was torn off: white hot at first, then a dull orange that does not go out
void DrawTornEdges()
{
    for (int piece = 0; piece < PIECE_COUNT; ++piece)
    {
        if (!g_PieceGone[piece]) continue;
        float xs[16];
        const int n = PieceCutColumns(piece, xs);
        const bool tip = piece == PIECE_TIP_UP || piece == PIECE_TIP_DOWN;
        const bool down = piece == PIECE_TIP_DOWN || piece == PIECE_FIN_DOWN;
        const float heat = std::exp(-static_cast<float>(g_PieceAge[piece]) / 45.0f);
        const float a = 0.45f + 0.15f * Flicker(0.07f, static_cast<float>(piece)) + 0.40f * heat;
        for (int i = tip ? 3 : 1; i + 1 < (tip ? n - 1 : n - 1); ++i)
        {
            float x0, y0, x1, y1;
            const float v0 = PieceCut(piece, xs[i]), v1 = PieceCut(piece, xs[i + 1]);
            Px(xs[i], down ? TEX_H - v0 : v0, x0, y0);
            Px(xs[i + 1], down ? TEX_H - v1 : v1, x1, y1);
            GameVfx::DrawBar(x0, y0, x1, y1, 0.0090f, 1.0f, 0.45f, 0.14f, 0.35f * a);
            GameVfx::DrawBar(x0, y0, x1, y1, 0.0035f, 1.0f, 0.60f + 0.40f * heat, 0.28f + 0.72f * heat, a);
        }
    }
}

// a line of light with soft ends through the core, from one side of the screen to the other
void LightLine(float x, float y, float half, float thick, float a)
{
    if (a <= 0.004f) return;
    for (int side = -1; side <= 1; side += 2)
    {
        const float end = x + static_cast<float>(side) * half;
        for (int k = 0; k < 2; ++k)
        {
            const float up = (k == 0 ? thick : -thick) / ASPECT;
            const Renderer2DVertex v[3] = {{x, y, 1.0f, 0.96f, 0.90f, a}, {x, y + up, 1.0f, 0.80f, 0.55f, 0.0f}, {end, y, 1.0f, 0.88f, 0.70f, 0.0f}};
            Renderer2D_DrawPolygon(v, 3);
        }
    }
}

// where the light breaks out of the dying hull: from the core to the ends of the ship
void DrawFractures(float grown, float a)
{
    constexpr float ENDS[8][2] = {{170, 120}, {165, 570}, {70, 312}, {80, 374}, {560, 336}, {520, 232}, {524, 456}, {330, 178}};
    for (int i = 0; i < 8; ++i)
    {
        constexpr int STEPS = 5;
        const float dx = ENDS[i][0] - CORE_PX, dy = ENDS[i][1] - CORE_PY;
        float x0, y0;
        Px(CORE_PX, CORE_PY, x0, y0);
        for (int k = 1; k <= STEPS; ++k)
        {
            const float t = std::min(grown, static_cast<float>(k) / STEPS);
            if (t <= static_cast<float>(k - 1) / STEPS) break;
            const float bend = k == STEPS ? 0.0f : (GameVfx::Hash(840 + i * 9 + k) - 0.5f) * 0.16f;
            float x1, y1;
            Px(CORE_PX + dx * t - dy * bend, CORE_PY + dy * t + dx * bend, x1, y1);
            const float thin = 1.0f - 0.6f * t;
            GameVfx::DrawBar(x0, y0, x1, y1, 0.0090f * thin, 1.0f, 0.62f, 0.26f, 0.35f * a);
            GameVfx::DrawBar(x0, y0, x1, y1, 0.0032f * thin, 1.0f, 0.97f, 0.90f, a);
            x0 = x1;
            y0 = y1;
        }
    }
}

void DrawShafts(float x, float y, float length, float a)
{
    if (a <= 0.004f) return;
    for (int i = 0; i < 7; ++i)
    {
        const float angle = TWO_PI * (static_cast<float>(i) + 0.6f * GameVfx::Hash(900 + i)) / 7.0f + Time() * (i % 2 == 0 ? 0.0022f : -0.0016f);
        const float wide = 0.035f + 0.05f * GameVfx::Hash(910 + i), far = length * (0.65f + 0.35f * GameVfx::Hash(920 + i));
        const Renderer2DVertex v[3] = {{x, y, 1.0f, 0.90f, 0.72f, a},
                                       {x + std::cos(angle - wide) * far, y + std::sin(angle - wide) * far / ASPECT, 1.0f, 0.70f, 0.36f, 0.0f},
                                       {x + std::cos(angle + wide) * far, y + std::sin(angle + wide) * far / ASPECT, 1.0f, 0.70f, 0.36f, 0.0f}};
        Renderer2D_DrawPolygon(v, 3);
    }
}
}

void DrawHullBody(int texture, float x, float y, float r, float g, float b, float a)
{
    if (texture < 0) return;
    DrawRegion(texture, Region{0.0f, 0.0f, TEX_W, TEX_H}, Pose{TEX_W * 0.5f, TEX_H * 0.5f, x, y, g_DrawLean}, r, g, b, a);
}

float HullShade()
{
    if (g_State == State::Defeated) return DefeatTime() < DEFEAT_CHAIN ? 0.42f : 0.46f + 0.14f * Flicker(0.6f, 0.0f);
    if (g_Vent <= 0 || g_State != State::Battle) return 1.0f;
    const int age = VENT_FRAMES - g_Vent;
    if (age < VENT_BACKFIRE) return 0.85f;
    if (g_Vent > VENT_RESTART) return age < 26 && (age / 3) % 2 == 0 ? 0.80f : 0.50f; // (the lights fail, then they are out)
    return (g_Vent / 3) % 3 == 1 ? 0.60f : 0.50f + 0.50f * (1.0f - static_cast<float>(g_Vent) / static_cast<float>(VENT_RESTART));
}

float EngineLight()
{
    if (g_State == State::Defeated) return 0.0f;
    if (g_Vent <= 0 || g_State != State::Battle) return 1.0f;
    const int age = VENT_FRAMES - g_Vent;
    if (g_Vent <= VENT_RESTART) return 0.4f + 1.4f * static_cast<float>(g_Vent) / static_cast<float>(VENT_RESTART) + (g_Vent < 8 ? 0.5f : 0.0f);
    return age < 20 && (age / 3) % 2 == 0 ? 0.7f : 0.0f;
}

void DrawDamage()
{
    DrawCracks();
    DrawTornEdges();
    DrawBurns();
}

void DrawLooseParts()
{
    const Renderer2DBlendMode previous = Renderer2D_GetBlendMode();
    for (const LoosePart& part : g_Loose)
    {
        if (part.life <= 0) continue;
        const float age = static_cast<float>(part.maxLife - part.life), left = static_cast<float>(part.life) / static_cast<float>(part.maxLife);
        const float x = GameTimer::Blend(part.prevX, part.x), y = GameTimer::Blend(part.prevY, part.y), rot = GameTimer::Blend(part.prevRot, part.rot);
        if (part.kind == LOOSE_PLATE)
        {
            const float c = std::cos(rot) * 0.026f, s = std::sin(rot) * 0.026f / ASPECT;
            const float hot = Clamp01(1.0f - age / 8.0f);
            GameVfx::DrawBar(x - c, y - s, x + c, y + s, 0.022f, 1.0f, 0.72f + 0.28f * hot, 0.28f + 0.72f * hot, left, false);
            continue;
        }
        const Pose pose{part.px, part.py, x, y, rot};
        const int texture = TextureOf(part.phase);
        if (texture < 0) continue;
        const float shade = 0.40f + 0.60f * std::exp(-age / 30.0f), alpha = Clamp01(left * 3.0f), heat = std::exp(-age / 26.0f);
        for (int layer = 0; layer < 2; ++layer)
        {
            Renderer2D_SetBlendMode(layer == 0 ? Renderer2DBlendMode::Alpha : Renderer2DBlendMode::Additive);
            const float r = layer == 0 ? shade : 1.0f, g = layer == 0 ? shade : 0.60f, b = layer == 0 ? shade : 0.26f, a = layer == 0 ? alpha : 0.85f * heat * alpha;
            if (a <= 0.004f) continue;
            if (part.kind < PIECE_COUNT)
                DrawPiece(texture, part.kind, pose, r, g, b, a);
            else
                DrawRegion(texture, CHUNKS[part.kind - LOOSE_CHUNK], pose, r, g, b, a);
        }
    }
    Renderer2D_SetBlendMode(previous);
}

// A broken overload: the beam that was about to come runs back into the gun (until the backfire), then the dead hull crackles.
void DrawBackfire()
{
    if (g_State != State::Battle || g_AState != AtkState::Vent) return;
    const int age = VENT_FRAMES - g_ATimer;
    const float x0 = BeamOriginX();
    if (age <= VENT_BACKFIRE)
    {
        const float k = 1.0f - static_cast<float>(age) / static_cast<float>(VENT_BACKFIRE + 1);
        for (int lane = 0; lane < (TwinBeams() ? 2 : 1); ++lane)
        {
            const float x1 = x0 - (x0 + 1.05f) * k * k;
            const float y1 = BeamLineY(g_Beam[lane].y, g_Beam[lane].xl, x1);
            GameVfx::DrawLine(x1, y1, x0, g_Y, 0.10f * k, 1.0f, 0.95f, 0.85f, 0.35f);
            GameVfx::DrawBar(x1, y1, x0, g_Y, 0.004f + 0.012f * k, 1.0f, 1.0f, 1.0f, 0.95f);
        }
        GameVfx::DrawRound(Sprite::Glow, x0, g_Y, 0.10f + 0.16f * (1.0f - k), 1.0f, 0.95f, 0.85f, 0.95f);
        return;
    }
    if (g_ATimer <= VENT_RESTART) return;
    const int beat = age / 4;
    for (int i = 0; i < 2; ++i)
    {
        if (GameVfx::Hash(beat * 5 + i * 977) > 0.42f) continue;
        float px = 220.0f + 260.0f * GameVfx::Hash(beat * 11 + i * 61), py = 286.0f + 112.0f * GameVfx::Hash(beat * 13 + i * 67);
        const float angle = TWO_PI * GameVfx::Hash(beat * 17 + i * 71);
        for (int k = 0; k < 4; ++k) // an arc that jumps over the plates of the hull
        {
            const float turn = angle + (GameVfx::Hash(beat * 19 + i * 73 + k) - 0.5f) * 2.2f;
            const float nx = px + std::cos(turn) * 26.0f, ny = py + std::sin(turn) * 26.0f;
            float ax, ay, bx, by;
            Px(px, py, ax, ay);
            Px(nx, ny, bx, by);
            GameVfx::DrawBar(ax, ay, bx, by, 0.0030f, 1.0f, 0.98f, 0.92f, 0.90f);
            px = nx;
            py = ny;
        }
    }
}

// the light of the whole field goes down with the last hit and comes back with the blast
void DrawDefeatDark()
{
    const int t = DefeatTime();
    if (t < 0 || t >= DEFEAT_BLAST) return;
    const Renderer2DBlendMode previous = Renderer2D_GetBlendMode();
    Renderer2D_SetBlendMode(Renderer2DBlendMode::Alpha);
    Renderer2D_DrawQuad(-1.1f, 1.1f, 1.1f, -1.1f, 0.0f, 0.0f, 0.0f, 0.66f);
    Renderer2D_SetBlendMode(previous);
}

void DrawDefeatLight()
{
    const int t = DefeatTime();
    if (t < 0) return;
    const float x = WeakX(), y = g_Y;
    const Renderer2DBlendMode previous = Renderer2D_GetBlendMode();
    Renderer2D_SetBlendMode(Renderer2DBlendMode::Additive);
    if (t < DEFEAT_BLAST)
    {
        const float grown = Clamp01(static_cast<float>(t) / static_cast<float>(DEFEAT_INHALE));
        const float breath = Clamp01(static_cast<float>(t - DEFEAT_INHALE) / static_cast<float>(DEFEAT_BLAST - DEFEAT_INHALE)); // the light goes back into the core
        const float out = 1.0f - breath * breath;
        DrawFractures(0.42f + 0.58f * grown, (0.70f + 0.30f * grown) * out);
        DrawShafts(x, y, 0.35f + 0.75f * grown, 0.42f * Clamp01(static_cast<float>(t - DEFEAT_CHAIN) / 60.0f) * out);
        LightLine(x, y, 1.5f, 0.007f, std::exp(-static_cast<float>(t) / 14.0f));
        GameVfx::DrawRound(Sprite::Glow, x, y, (0.22f + 0.24f * grown) * out + 0.05f, 1.0f, 0.74f, 0.38f, 0.75f);
        GameVfx::DrawRound(Sprite::Glow, x, y, (0.08f + 0.08f * grown) * out + 0.03f, 1.0f, 1.0f, 1.0f, 1.0f);
        if (breath > 0.0f) GameVfx::DrawRound(Sprite::Ring, x, y, 1.10f * (1.0f - breath) + 0.03f, 1.0f, 0.95f, 0.88f, 0.30f + 0.60f * breath); // a ring closes: it comes
    }
    else
    {
        const float k = static_cast<float>(t - DEFEAT_BLAST);
        const float bright = std::exp(-k / 16.0f), warm = std::exp(-k / 55.0f);
        const float end = Clamp01(static_cast<float>(g_DefeatTimer) / 30.0f);
        GameVfx::DrawRound(Sprite::Glow, x, y, 1.2f + 1.6f * (1.0f - bright), 1.0f, 0.70f, 0.40f, 0.50f * warm * end);
        GameVfx::DrawRound(Sprite::Glow, x, y, 0.35f + 0.60f * bright, 1.0f, 0.95f, 0.88f, bright);
        DrawShafts(x, y, 1.5f, 0.55f * bright);
        LightLine(x, y, 1.9f, 0.010f + 0.030f * bright, std::exp(-k / 34.0f));
        GameVfx::DrawRound(Sprite::Glow, x, y, 0.10f * (0.4f + 0.6f * warm), 1.0f, 0.92f, 0.80f, 0.80f * warm * end); // the last of the core
    }
    Renderer2D_SetBlendMode(previous);
}
} // namespace BossInternal

// THE RING: the bench of the ARBITER, a dial of 24 dark segments far behind the fight. It is whole when the boss arrives. Every phase and every broken overload breaks segments
// out of it: they drift apart and never come back, their broken ends glow in phase 3, and the last blast throws all of it away.
void GameBoss::DrawRing()
{
    using namespace BossInternal;
    if (g_State == State::Inactive || g_RingLook <= 0.0f) return;
    constexpr float CX = 0.50f, INNER = 0.485f, OUTER = 0.545f;
    const float k = DefeatTime() < DEFEAT_BLAST ? 0.0f : static_cast<float>(DefeatTime() - DEFEAT_BLAST);
    const float thrown = 0.9f * (1.0f - std::exp(-k / 60.0f));
    const float look = g_RingLook * g_RingLook * (3.0f - 2.0f * g_RingLook) * (1.0f - Clamp01(k / 110.0f));
    if (look <= 0.004f) return;
    const Renderer2DBlendMode previous = Renderer2D_GetBlendMode();
    for (int i = 0; i < RING_SEGMENTS; ++i)
    {
        const float age = static_cast<float>(g_RingAge[i]);
        const float h1 = GameVfx::Hash(3300 + i * 3), h2 = GameVfx::Hash(3301 + i * 3), h3 = GameVfx::Hash(3302 + i * 3);
        const float away = age > 0.0f ? 0.020f + (0.03f + 0.09f * h1) * (1.0f - std::exp(-age / 90.0f)) + std::min(0.10f, age * 0.00003f) : 0.0f;
        const float tumble = age > 0.0f ? (h2 - 0.5f) * (0.9f * (1.0f - std::exp(-age / 120.0f)) + 0.0012f * age + 0.03f * k) : 0.0f;
        const float middle = TWO_PI * (static_cast<float>(i) + 0.5f) / RING_SEGMENTS + g_RingTurn;
        const float mx = CX + std::cos(middle) * ((INNER + OUTER) * 0.5f + away + thrown * (0.5f + h3)),
                    my = std::sin(middle) * ((INNER + OUTER) * 0.5f + away + thrown * (0.5f + h3)) / ASPECT;
        const float c = std::cos(tumble), s = std::sin(tumble);
        const auto corner = [&](float radius, float angle, float& x, float& y)
        {
            const float dx = std::cos(angle) * radius - std::cos(middle) * (INNER + OUTER) * 0.5f, dy = std::sin(angle) * radius - std::sin(middle) * (INNER + OUTER) * 0.5f;
            x = mx + dx * c - dy * s;
            y = my + (dx * s + dy * c) / ASPECT;
        };
        const float half = PI / RING_SEGMENTS * 0.95f;
        const float tear = age > 0.0f ? 0.35f : 0.0f; // (a broken segment ends in a slant)
        float x[4], y[4];
        corner(OUTER, middle - half, x[0], y[0]);
        corner(OUTER, middle + half * (1.0f - tear), x[1], y[1]);
        corner(INNER, middle + half, x[2], y[2]);
        corner(INNER, middle - half * (1.0f - tear), x[3], y[3]);
        Renderer2D_SetBlendMode(Renderer2DBlendMode::Alpha);
        const Renderer2DVertex v[4] = {{x[0], y[0], 0.050f, 0.056f, 0.074f, 0.92f * look},
                                       {x[1], y[1], 0.050f, 0.056f, 0.074f, 0.92f * look},
                                       {x[2], y[2], 0.026f, 0.030f, 0.041f, 0.92f * look},
                                       {x[3], y[3], 0.026f, 0.030f, 0.041f, 0.92f * look}};
        Renderer2D_DrawPolygon(v, 4);
        GameVfx::DrawBar(x[0], y[0], x[1], y[1], 0.0020f, 0.55f, 0.62f, 0.78f, 0.30f * look);
        GameVfx::DrawBar(x[2], y[2], x[3], y[3], 0.0016f, 0.55f, 0.62f, 0.78f, 0.16f * look);
        if (i % 2 == 0) // the marks of the dial
        {
            float ax, ay, bx, by;
            corner(INNER + 0.012f, middle, ax, ay);
            corner(OUTER - 0.016f, middle, bx, by);
            GameVfx::DrawBar(ax, ay, bx, by, 0.0020f, 0.70f, 0.75f, 0.86f, 0.24f * look);
        }
        if (age > 0.0f)
        {
            const float heat = std::exp(-age / 60.0f) * 0.75f + (g_Phase >= 3 ? 0.30f + 0.10f * std::sin(GameTimer::WorldTime() * 0.05f + h1 * 9.0f) : 0.0f);
            GameVfx::DrawBar(x[1], y[1], x[2], y[2], 0.0030f, 1.0f, 0.50f, 0.20f, heat * look);
            GameVfx::DrawBar(x[3], y[3], x[0], y[0], 0.0030f, 1.0f, 0.50f, 0.20f, heat * look);
        }
    }
    Renderer2D_SetBlendMode(previous);
}
