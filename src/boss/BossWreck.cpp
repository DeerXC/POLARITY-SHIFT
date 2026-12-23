// What the fight leaves on the boss, for good: the pieces that are torn off its hull, the parts that fly away, the ring behind it that breaks. Nothing here heals before the
// next fight. Of all of it only one thing matters to the fight: where a piece is gone there is nothing left to hit (PieceGoneAt).
#include "boss/BossInternal.h"
#include "game/GameEffect.h"
#include <algorithm>
#include <cmath>

namespace BossInternal
{
bool g_PieceGone[PIECE_COUNT] = {};
int g_PieceAge[PIECE_COUNT] = {};
LoosePart g_Loose[LOOSE_MAX]{};
int g_RingAge[RING_SEGMENTS] = {};
int g_RingBroken = 0;
float g_RingLook = 0.0f;
float g_RingTurn = 0.0f;

namespace
{
// The torn edges, in px of the hull texture (602 x 684), for the upper half; the lower half is its mirror image. What lies above the line belongs to the piece.
struct Cut
{
    float x, y;
};
constexpr int TIP_POINTS = 9, FIN_POINTS = 6;
constexpr Cut TIP_CUT[TIP_POINTS] = {{0, 150}, {110, 150}, {116, 118}, {128, 96}, {139, 101}, {150, 70}, {162, 76}, {172, 40}, {182, 0}};
constexpr Cut FIN_CUT[FIN_POINTS] = {{500, 186}, {528, 192}, {540, 178}, {552, 190}, {566, 180}, {602, 186}};

float CutAt(const Cut* cut, int count, float x)
{
    if (x < cut[0].x || x > cut[count - 1].x) return 0.0f;
    for (int i = 0; i + 1 < count; ++i)
    {
        if (x > cut[i + 1].x) continue;
        return Lerp(cut[i].y, cut[i + 1].y, (x - cut[i].x) / (cut[i + 1].x - cut[i].x));
    }
    return 0.0f;
}

// the order in which the segments of the ring break: never two neighbours one after the other
int RingSegment(int n)
{
    return (n * 7 + 3) % RING_SEGMENTS;
}

constexpr float PIECE_CENTRE[PIECE_COUNT][2] = {{552, 160}, {105, 620}, {552, 524}, {105, 64}};
}

float PieceCut(int piece, float x)
{
    return piece == PIECE_TIP_UP || piece == PIECE_TIP_DOWN ? CutAt(TIP_CUT, TIP_POINTS, x) : CutAt(FIN_CUT, FIN_POINTS, x);
}

int PieceCutColumns(int piece, float* xs)
{
    const bool tip = piece == PIECE_TIP_UP || piece == PIECE_TIP_DOWN;
    const int count = tip ? TIP_POINTS : FIN_POINTS;
    for (int i = 0; i < count; ++i)
        xs[i] = tip ? TIP_CUT[i].x : FIN_CUT[i].x;
    return count;
}

bool PieceGoneAt(float px, float py)
{
    if (g_PieceGone[PIECE_TIP_UP] && py < PieceCut(PIECE_TIP_UP, px)) return true;
    if (g_PieceGone[PIECE_FIN_UP] && py < PieceCut(PIECE_FIN_UP, px)) return true;
    if (g_PieceGone[PIECE_TIP_DOWN] && 684.0f - py < PieceCut(PIECE_TIP_DOWN, px)) return true;
    return g_PieceGone[PIECE_FIN_DOWN] && 684.0f - py < PieceCut(PIECE_FIN_DOWN, px);
}

LoosePart* NewLoose(int kind, float px, float py, float vx, float vy, float spin, int life)
{
    for (LoosePart& part : g_Loose)
    {
        if (part.life > 0) continue;
        part = LoosePart{};
        part.kind = kind;
        part.px = px;
        part.py = py;
        HullPoint(px / 602.0f, py / 684.0f, part.x, part.y);
        part.prevX = part.x;
        part.prevY = part.y;
        part.vx = vx;
        part.vy = vy;
        part.spin = spin;
        part.life = part.maxLife = life;
        part.phase = g_Phase;
        return &part;
    }
    return nullptr;
}

void TearPiece(int piece)
{
    if (g_PieceGone[piece]) return;
    g_PieceGone[piece] = true;
    g_PieceAge[piece] = 0;
    const float px = PIECE_CENTRE[piece][0], py = PIECE_CENTRE[piece][1];
    const float up = py < 342.0f ? 1.0f : -1.0f;
    NewLoose(piece, px, py, px < 300.0f ? 0.0012f : 0.0035f, up * 0.0042f, up * (px < 300.0f ? 0.020f : -0.028f), 110);
    // the tear itself: the middle of the cut
    float x, y;
    const float cutX = px < 300.0f ? 145.0f : 548.0f, cutY = px < 300.0f ? 88.0f : 184.0f;
    HullPoint(cutX / 602.0f, (up > 0.0f ? cutY : 684.0f - cutY) / 684.0f, x, y);
    GameEffect::SpawnExplosion(x, y, 0.09f);
    BurstShards(x, y, 9, 0.022f, 0.07f);
    BurstSparks(x, y, 8, 0.020f, 1.0f, 0.78f, 0.45f);
}

void TearNext()
{
    for (int i = 0; i < PIECE_COUNT; ++i)
    {
        if (g_PieceGone[i]) continue;
        TearPiece(i);
        return;
    }
}

int PiecesGone()
{
    return static_cast<int>(std::count(g_PieceGone, g_PieceGone + PIECE_COUNT, true));
}

void BreakRing(int upTo)
{
    for (; g_RingBroken < std::min(upTo, RING_SEGMENTS); ++g_RingBroken)
        g_RingAge[RingSegment(g_RingBroken)] = 1;
}

float DamageDone()
{
    const float done = g_Phase == 1 ? P1_HP - g_P1Hp : (g_Phase == 2 ? P1_HP + P2_BODY_HP - g_P2Hp : P1_HP + P2_BODY_HP + P3_HP - g_P3Hp);
    return Clamp01(done / (P1_HP + P2_BODY_HP + P3_HP));
}

int DefeatTime()
{
    return g_State == State::Defeated ? DEFEAT_FRAMES - g_DefeatTimer : -1;
}

// How far the hull leans over: a broken overload throws its nose up, it hangs there, and with the engines it comes back; the last blow leaves it leaning for good.
float HullLean()
{
    if (g_State == State::Defeated) return -0.05f - 0.13f * Clamp01(static_cast<float>(DefeatTime()) / static_cast<float>(DEFEAT_BLAST));
    if (g_Vent <= 0 || g_State != State::Battle) return 0.0f;
    const float age = static_cast<float>(VENT_FRAMES - g_Vent);
    const float thrown = EaseOut(age / 14.0f) * (1.0f + 0.35f * std::sin(age * 0.17f) * std::exp(-age * 0.035f));
    const float left = Clamp01(static_cast<float>(g_Vent) / static_cast<float>(VENT_RESTART));
    return -0.115f * thrown * left * left * (3.0f - 2.0f * left);
}

void ResetWreck()
{
    std::fill(g_PieceGone, g_PieceGone + PIECE_COUNT, false);
    std::fill(g_PieceAge, g_PieceAge + PIECE_COUNT, 0);
    std::fill(g_RingAge, g_RingAge + RING_SEGMENTS, 0);
    for (LoosePart& part : g_Loose)
        part.life = 0;
    g_RingBroken = 0;
    g_RingLook = 0.0f;
}

void UpdateWreck()
{
    if (g_State != State::Inactive) g_RingLook = std::min(1.0f, g_RingLook + 1.0f / 100.0f);
    g_RingTurn += 0.0007f;
    for (int& age : g_RingAge)
        if (age > 0) ++age;
    for (int i = 0; i < PIECE_COUNT; ++i)
        if (g_PieceGone[i]) ++g_PieceAge[i];
    for (LoosePart& part : g_Loose)
    {
        if (part.life <= 0) continue;
        --part.life;
        part.prevX = part.x;
        part.prevY = part.y;
        part.prevRot = part.rot;
        part.x += part.vx;
        part.y += part.vy;
        part.rot += part.spin;
        part.vx = part.vx * 0.992f + 0.00004f; // (the ships fly to the left: what they lose falls behind)
        part.vy *= 0.988f;
        if (part.kind != LOOSE_PLATE && part.life % 7 == 0) SpawnDebris(part.x, part.y, 2, 0.001f, 0.0f, 0.05f, 22.0f, 1.0f, 0.62f, 0.28f, 0.0f);
    }
}
} // namespace BossInternal
