// The backdrop of every screen: two convex shapes, RED and BLUE, that meet at a cut. The shapes slide and turn from one screen to the next, and the cut follows the polarity
// of the ship.
#include "ui/MenuBackdrop.h"

#include "core/Renderer2D.h"
#include "ui/GameMenuUi.h"
#include "ui/UiKit.h"

#include <algorithm>
#include <cmath>
#include <vector>

using UiKit::Color;
using UiKit::Rgba;

namespace
{
constexpr float SCREEN_W = 1280.0f;
constexpr float SCREEN_H = 720.0f;

float g_Dt = 1.0f;     // length of the last rendered frame in 60 Hz frames
long long g_Frame = 0; // rendered frames

float Hash(int seed)
{
    unsigned int x = static_cast<unsigned int>(seed) * 374761393u + 668265263u;
    x = (x ^ (x >> 13)) * 1274126177u;
    x ^= x >> 16;
    return static_cast<float>(x & 0xffffu) / 65535.0f;
}

// ---- backdrop state --------------------------------------------------------------------------------------------------
float g_BackdropAmount = 0.0f; // 0 = blue wins, 1 = red wins
// ---- the cut of the title turns with the polarity of the ship (see WithTitleTilt, UpdateBackdrop) --------------------------------------------
float g_BackdropSpring = 0.0f; // 0 = blue ship, 1 = red ship, but driven by a spring: it overshoots and swings back
float g_BackdropVelocity = 0.0f;
float g_TitleTilt = 0.0f;                // how much of the turn is applied now (it fades away when the title is left)
constexpr float TITLE_PIVOT_X = 1000.0f; // the ship of the title (TitleScene.cpp: SHIP_X / SHIP_Y): the cut turns around this point
constexpr float TITLE_PIVOT_Y = 330.0f;
constexpr float TITLE_TILT = 0.06f; // radians each side of the neutral angle (3.5 degrees): a lean, not a swing
constexpr float SPRING_K = 0.10f;   // critically damped (C = 2 sqrt K): it arrives fast and does not overshoot - no toy bounce
constexpr float SPRING_C = 0.632f;
// How far a colour switch pushes the red / blue cut (px along its normal). The title pushes it much further: the shape of the ship's colour is what you see
constexpr float CUT_SHIFT_PX = 70.0f;
constexpr float TITLE_CUT_SHIFT_PX = 110.0f;
float g_CutShiftPx = CUT_SHIFT_PX;
bool g_BackdropRed = false;
int g_BackdropFlash = 100; // update steps since the last switch
int g_BackdropClock = 0;
GameMenuUi::Stage g_Stage = GameMenuUi::Stage::Title;

// ---- geometry --------------------------------------------------------------------------------------------------------
struct Pt
{
    float x, y;
};
using Poly = std::vector<Pt>;
struct Plane // keeps the points with a * x + b * y + c >= 0
{
    float a, b, c;
};

Poly ScreenPoly()
{
    return Poly{{0.0f, 0.0f}, {SCREEN_W, 0.0f}, {SCREEN_W, SCREEN_H}, {0.0f, SCREEN_H}};
}

Poly ClipPoly(const Poly& in, const Plane& plane)
{
    Poly out;
    const size_t n = in.size();
    for (size_t i = 0; i < n; ++i)
    {
        const Pt& p = in[i];
        const Pt& q = in[(i + 1) % n];
        const float dp = plane.a * p.x + plane.b * p.y + plane.c;
        const float dq = plane.a * q.x + plane.b * q.y + plane.c;
        if (dp >= 0.0f) out.push_back(p);
        if ((dp >= 0.0f) != (dq >= 0.0f))
        {
            const float t = dp / (dp - dq);
            out.push_back(Pt{p.x + (q.x - p.x) * t, p.y + (q.y - p.y) * t});
        }
    }
    return out;
}

// part of the line p0 + t * d that lies inside every plane; false when nothing is left
bool ClipLine(Pt p0, Pt d, const Plane* planes, int count, float& t0, float& t1)
{
    t0 = -4000.0f;
    t1 = 4000.0f;
    for (int i = 0; i < count; ++i)
    {
        const float denom = planes[i].a * d.x + planes[i].b * d.y;
        const float num = planes[i].a * p0.x + planes[i].b * p0.y + planes[i].c;
        if (std::fabs(denom) < 1.0e-6f)
        {
            if (num < 0.0f) return false;
            continue;
        }
        const float t = -num / denom;
        if (denom > 0.0f)
            t0 = (std::max)(t0, t);
        else
            t1 = (std::min)(t1, t);
    }
    return t0 < t1;
}

template <class F> void FillPoly(const Poly& poly, F colorAt)
{
    if (poly.size() < 3) return;
    std::vector<Renderer2DVertex> vertices;
    vertices.reserve(poly.size());
    for (const Pt& p : poly)
    {
        const Color c = colorAt(p.x, p.y);
        vertices.push_back(Renderer2DVertex{UiKit::NX(p.x), UiKit::NY(p.y), c.r, c.g, c.b, c.a});
    }
    const Renderer2DBlendMode previous = Renderer2D_GetBlendMode();
    Renderer2D_SetBlendMode(Renderer2DBlendMode::Alpha);
    Renderer2D_DrawPolygon(vertices.data(), static_cast<int>(vertices.size()));
    Renderer2D_SetBlendMode(previous);
}

// ---- layouts ------------------------------------------------------------------------------------------------------------
// The backdrop of every screen is two convex shapes, RED and BLUE. A shape is the intersection of three half-planes, and a half-plane is
// two numbers: the kept side is  n . (p - c) >= d  with n = (cos theta, sin theta) and c = the centre of the screen. A change of screen
// moves the numbers from one layout to the next: the edges slide and turn, the shapes grow and shrink, and because only angles and
// offsets are mixed, a shape is convex at every moment of the change (no flicker, no empty frame).
//   plane 0 = the steep edge of a panel (78 degrees), plane 1 = the cut (34 degrees), plane 2 = spare
//   d = -850 means "not used" (the edge is off the screen), the shape ignores that plane.
struct HalfPlane
{
    float theta;
    float d;
    float line;   // 0..1: an ivory line with coloured accents is drawn along this edge
    float follow; // +1 / -1: the edge moves with the polarity of the ship (the cut of the title and of the pages)
};

struct Layout
{
    HalfPlane shape[2][3]; // 0 = red, 1 = blue
    float field;           // alpha of the coloured fields
    float line;            // alpha of the lines
    float base;            // alpha of the dark plate under the fields (1 = the stars do not shine through)
    float hatch;           // alpha of the fine lines along the cut
    float bright;          // colour multiplier (the quiet field of the game is a faint tint of a bright colour)
    float ground;          // alpha of a black ground with a blueprint grid (hangar)
    float tint = 0.0f;     // 0 = red / blue fields, 1 = black fields (module pick)
    float flat = 0.0f;     // 0 = the dark fields with their gradient, 1 = flat saturated paint, no gradient (the key art of the title)
};

enum LayoutId
{
    L_TITLE,
    L_HOWTO,
    L_RECORDS,
    L_SETTINGS,
    L_GAMEOVER,
    L_GAMECLEAR,
    L_PLAY,
    L_HANGAR,
    L_NONE,  // nothing: an overlay (pause, pick) builds itself up from here
    L_PAUSE, // a red and a blue corner over the game
    L_PICK,  // two black corners over the dimmed game
    L_COUNT
};

// How to read a row: {theta, d, line, follow}. theta (radians) says which way the edge faces and which side is kept:
//    0.2108 = the steep panel edge, panel to its right   3.3524 = the same edge, panel to its left
//   -2.1708 = the cut, the red side is kept              0.9708 = the cut, the blue side is kept
// d is how far the edge is from the centre of the screen (px, along the way it faces), -850 = not used. To move the cut of a screen
// by 100 px towards the red corner, add 100 to d of both cut planes of that layout (red: d + 100, blue: d - 100).
// The idea of each layout:
//   Title      panel on the right, split by the cut
//   HowTo      the panel grows to the left and the cut climbs: blue takes over, red keeps a wedge at the top right
//   Records    the panel flips to the left side and grows: red takes over, blue keeps a wedge at the bottom left
//   Settings   no panel: a red and a blue corner, the middle belongs to the page
//   GameOver / GameClear  the whole screen, the cut sits low (red wins) / high (blue wins)
//   Play       the same split as a faint tint behind the game
//   Hangar     black ground with a grid and two corners
const Layout LAYOUTS[L_COUNT] = {
    // Title
    {{{{0.2108f, 78.2292f, 1.0000f, 0.0000f}, {-2.1708f, -248.0101f, 1.0000f, 1.0000f}, {-2.1708f, -850.0000f, 0.0000f, 0.0000f}},
      {{0.2108f, 78.2292f, 1.0000f, 0.0000f}, {0.9708f, 248.0101f, 0.0000f, -1.0000f}, {-2.1708f, -850.0000f, 0.0000f, 0.0000f}}},
     1.0000f,
     1.0000f,
     1.0000f,
     0.0500f,
     1.0000f,
     0.0000f,
     0.0000f,
     1.0000f},
    // HowTo
    {{{{0.2108f, -381.0000f, 1.0000f, 0.0000f}, {-2.1708f, 400.0000f, 1.0000f, 0.0000f}, {-2.1708f, -850.0000f, 0.0000f, 0.0000f}},
      {{0.2108f, -381.0000f, 1.0000f, 0.0000f}, {0.9708f, -400.0000f, 0.0000f, 0.0000f}, {-2.1708f, -850.0000f, 0.0000f, 0.0000f}}},
     0.9200f,
     1.0000f,
     1.0000f,
     0.0450f,
     1.0000f,
     0.0000f},
    // Records
    {{{{3.3524f, -340.0000f, 1.0000f, 0.0000f}, {-2.1708f, -330.0000f, 1.0000f, 0.0000f}, {-2.1708f, -850.0000f, 0.0000f, 0.0000f}},
      {{3.3524f, -340.0000f, 1.0000f, 0.0000f}, {0.9708f, 330.0000f, 0.0000f, 0.0000f}, {-2.1708f, -850.0000f, 0.0000f, 0.0000f}}},
     0.9200f,
     1.0000f,
     1.0000f,
     0.0450f,
     1.0000f,
     0.0000f},
    // Settings
    {{{{0.2108f, -850.0000f, 0.0000f, 0.0000f}, {-2.1708f, 420.0000f, 1.0000f, 0.0000f}, {-2.1708f, -850.0000f, 0.0000f, 0.0000f}},
      {{0.2108f, -850.0000f, 0.0000f, 0.0000f}, {0.9708f, 420.0000f, 1.0000f, 0.0000f}, {-2.1708f, -850.0000f, 0.0000f, 0.0000f}}},
     0.9500f,
     1.0000f,
     1.0000f,
     0.0400f,
     1.0000f,
     0.0000f},
    // GameOver
    {{{{0.2108f, -850.0000f, 0.0000f, 0.0000f}, {-2.1708f, -212.8339f, 1.0000f, 1.0000f}, {-2.1708f, -850.0000f, 0.0000f, 0.0000f}},
      {{0.2108f, -850.0000f, 0.0000f, 0.0000f}, {0.9708f, 212.8339f, 0.0000f, -1.0000f}, {-2.1708f, -850.0000f, 0.0000f, 0.0000f}}},
     0.3600f,
     0.5000f,
     0.0000f,
     0.0350f,
     1.1500f,
     0.0000f},
    // GameClear
    {{{{0.2108f, -850.0000f, 0.0000f, 0.0000f}, {-2.1708f, 173.7415f, 1.0000f, 1.0000f}, {-2.1708f, -850.0000f, 0.0000f, 0.0000f}},
      {{0.2108f, -850.0000f, 0.0000f, 0.0000f}, {0.9708f, -173.7415f, 0.0000f, -1.0000f}, {-2.1708f, -850.0000f, 0.0000f, 0.0000f}}},
     0.3600f,
     0.5000f,
     0.0000f,
     0.0350f,
     1.1500f,
     0.0000f},
    // Play
    {{{{0.2108f, -850.0000f, 0.0000f, 0.0000f}, {-2.1708f, -203.2713f, 1.0000f, 0.0000f}, {-2.1708f, -850.0000f, 0.0000f, 0.0000f}},
      {{0.2108f, -850.0000f, 0.0000f, 0.0000f}, {0.9708f, 203.2713f, 0.0000f, 0.0000f}, {-2.1708f, -850.0000f, 0.0000f, 0.0000f}}},
     0.0480f,
     0.0850f,
     0.0000f,
     0.0000f,
     2.6000f,
     0.0000f,
     0.0000f,
     1.0000f},
    // Hangar
    {{{{0.2108f, -850.0000f, 0.0000f, 0.0000f}, {-2.1708f, 560.0000f, 1.0000f, 0.0000f}, {-2.1708f, -850.0000f, 0.0000f, 0.0000f}},
      {{0.2108f, -850.0000f, 0.0000f, 0.0000f}, {0.9708f, 600.0000f, 1.0000f, 0.0000f}, {-2.1708f, -850.0000f, 0.0000f, 0.0000f}}},
     1.0000f,
     1.0000f,
     0.0000f,
     0.0000f,
     1.0000f,
     0.9700f},
    // None (the starting point of the overlays: both shapes are off the screen)
    {{{{0.2108f, -850.0000f, 0.0000f, 0.0000f}, {-2.1708f, 900.0000f, 0.0000f, 0.0000f}, {-2.1708f, -850.0000f, 0.0000f, 0.0000f}},
      {{0.2108f, -850.0000f, 0.0000f, 0.0000f}, {0.9708f, 900.0000f, 0.0000f, 0.0000f}, {-2.1708f, -850.0000f, 0.0000f, 0.0000f}}},
     0.4600f,
     0.5500f,
     0.0000f,
     0.0000f,
     1.0000f,
     0.0000f},
    // Pause
    {{{{0.2108f, -850.0000f, 0.0000f, 0.0000f}, {-2.1708f, 430.0000f, 1.0000f, 0.0000f}, {-2.1708f, -850.0000f, 0.0000f, 0.0000f}},
      {{0.2108f, -850.0000f, 0.0000f, 0.0000f}, {0.9708f, 480.0000f, 1.0000f, 0.0000f}, {-2.1708f, -850.0000f, 0.0000f, 0.0000f}}},
     0.4600f,
     0.5500f,
     0.0000f,
     0.0000f,
     1.0000f,
     0.0000f},
    // Pick
    {{{{0.2108f, -850.0000f, 0.0000f, 0.0000f}, {-2.1708f, 380.0000f, 1.0000f, 0.0000f}, {-2.1708f, -850.0000f, 0.0000f, 0.0000f}},
      {{0.2108f, -850.0000f, 0.0000f, 0.0000f}, {0.9708f, 420.0000f, 1.0000f, 0.0000f}, {-2.1708f, -850.0000f, 0.0000f, 0.0000f}}},
     0.9000f,
     0.8500f,
     0.0000f,
     0.0000f,
     1.0000f,
     0.0000f,
     1.0000f}};

// The field behind the game: flat colour, as quiet as the player wants it (settings: BACKGROUND). Everything else of a layout is a constant.
float g_PlayFieldAlpha = 0.048f; // (40 %, the default of the setting)
Layout TargetLayout(int id)
{
    Layout l = LAYOUTS[id];
    if (id == L_PLAY) l.field = g_PlayFieldAlpha;
    return l;
}

constexpr float MORPH_DURATION = 22.0f;                                       // frames one plane needs to reach its place
constexpr float MORPH_DELAY[2][3] = {{0.0f, 2.0f, 4.0f}, {1.0f, 3.0f, 5.0f}}; // the planes do not start together: the change is not rigid
constexpr float MORPH_DONE = MORPH_DURATION + 8.0f;
constexpr float FIELD_REACH = 380.0f; // the colour of a field fades over this distance from its cut
constexpr float CX = 640.0f;
constexpr float CY = 360.0f;

float Clamp01Local(float v)
{
    return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

float SmoothLocal(float t)
{
    t = Clamp01Local(t);
    return t * t * (3.0f - 2.0f * t);
}

Layout MixLayout(const Layout& a, const Layout& b, float time)
{
    Layout out = b;
    for (int sh = 0; sh < 2; ++sh)
    {
        for (int k = 0; k < 3; ++k)
        {
            const float x = (time - MORPH_DELAY[sh][k]) / MORPH_DURATION;
            const float p = 1.0f - (1.0f - Clamp01Local(x)) * (1.0f - Clamp01Local(x)) * (1.0f - Clamp01Local(x)); // (ease out: no overshoot)
            const float q = SmoothLocal(x);
            const HalfPlane& from = a.shape[sh][k];
            const HalfPlane& to = b.shape[sh][k];
            out.shape[sh][k].theta = from.theta + (to.theta - from.theta) * p;
            out.shape[sh][k].d = from.d + (to.d - from.d) * p;
            out.shape[sh][k].line = from.line + (to.line - from.line) * q;
            out.shape[sh][k].follow = from.follow + (to.follow - from.follow) * q;
        }
    }
    const float q = SmoothLocal(time / (MORPH_DURATION + 6.0f));
    out.field = a.field + (b.field - a.field) * q;
    out.line = a.line + (b.line - a.line) * q;
    out.base = a.base + (b.base - a.base) * q;
    out.hatch = a.hatch + (b.hatch - a.hatch) * q;
    out.bright = a.bright + (b.bright - a.bright) * q;
    out.ground = a.ground + (b.ground - a.ground) * q;
    out.tint = a.tint + (b.tint - a.tint) * q;
    out.flat = a.flat + (b.flat - a.flat) * q;
    return out;
}

// The state of one morphing backdrop. There are two: the screens (title, pages, results, hangar, the game) and the overlays that are drawn on
// top of a screen (pause, module pick), so an overlay can build itself up while the screen below it keeps its own layout.
struct Morph
{
    Layout cur;  // what is on the screen now
    Layout from; // where the running change started
    int toId = -1;
    float time = 1.0e5f;
    bool init = false;
    long long frame = -1;
    long long lastDraw = -1000;
};

Morph g_World;
Morph g_Overlay;

// Called when a screen draws its backdrop. A new layout starts a change from whatever is on the screen right now, so a change that is
// interrupted by the next one never jumps. An overlay that was not drawn in the last frames starts from `openFrom`.
void StepMorph(Morph& m, int id, int openFrom = -1)
{
    if (openFrom >= 0 && g_Frame - m.lastDraw > 2)
    {
        m.cur = m.from = TargetLayout(openFrom);
        m.toId = -1;
        m.init = true;
    }
    m.lastDraw = g_Frame;
    if (!m.init)
    {
        m.cur = m.from = TargetLayout(id);
        m.toId = id;
        m.time = 1.0e5f;
        m.init = true;
        m.frame = g_Frame;
        return;
    }
    if (id != m.toId)
    {
        m.from = m.cur;
        m.toId = id;
        m.time = 0.0f;
        m.frame = g_Frame;
        return; // the first frame of a change is still the old picture
    }
    if (m.frame == g_Frame) return; // once per rendered frame
    m.frame = g_Frame;
    if (m.time >= MORPH_DONE) return;
    m.time += g_Dt;
    m.cur = m.time >= MORPH_DONE ? TargetLayout(id) : MixLayout(m.from, TargetLayout(id), m.time);
}

void DrawClipped(Pt p0, Pt d, const Plane* planes, int count, float thickness, Color color)
{
    float t0, t1;
    if (color.a <= 0.002f || !ClipLine(p0, d, planes, count, t0, t1)) return;
    GameMenuUi::Segment(p0.x + d.x * t0, p0.y + d.y * t0, p0.x + d.x * t1, p0.y + d.y * t1, thickness, color);
}

struct BuiltShape
{
    Plane p[3];
    Poly poly;
};

// a layout as it is drawn in this frame: its two shapes on the screen, and how far the polarity of the ship has pushed the cut
struct Composition
{
    Layout L;
    BuiltShape built[2]; // 0 = red, 1 = blue
    float shift;
};

const Plane SCREEN_PLANES[4] = {{1.0f, 0.0f, 0.0f}, {-1.0f, 0.0f, SCREEN_W}, {0.0f, 1.0f, 0.0f}, {0.0f, -1.0f, SCREEN_H}};

// the planes of a shape and of the screen: what a line inside the shape is clipped to
struct ShapeClip
{
    Plane p[7];
    explicit ShapeClip(const BuiltShape& b) : p{b.p[0], b.p[1], b.p[2], SCREEN_PLANES[0], SCREEN_PLANES[1], SCREEN_PLANES[2], SCREEN_PLANES[3]} {}
};

Plane g_LastCut{0.0f, 0.0f, 0.0f}; // the red plane of the cut, as the last composition was drawn

void DrawGrid(float alpha)
{
    for (int i = 0; i <= 32; ++i)
    {
        const float x = static_cast<float>(i) * 40.0f;
        UiKit::Fill(x, 0.0f, 1.0f, 720.0f, GameMenuUi::Ivory((i % 4 == 0 ? 0.060f : 0.028f) * alpha));
    }
    for (int j = 0; j <= 18; ++j)
    {
        const float y = static_cast<float>(j) * 40.0f;
        UiKit::Fill(0.0f, y, 1280.0f, 1.0f, GameMenuUi::Ivory((j % 4 == 0 ? 0.060f : 0.028f) * alpha));
    }
}

Composition Build(const Layout& source)
{
    Composition c{source, {}, 0.0f};
    // The cut follows the polarity of the ship, and the colour of the ship WINS: a red ship pushes the cut towards the blue corner (the red shape grows), a
    // blue ship the other way.
    const float s = g_BackdropAmount * g_BackdropAmount * (3.0f - 2.0f * g_BackdropAmount);
    c.shift = -(s - 0.5f) * 2.0f * g_CutShiftPx;

    for (int sh = 0; sh < 2; ++sh)
    {
        BuiltShape& b = c.built[sh];
        b.poly = ScreenPoly();
        for (int k = 0; k < 3; ++k)
        {
            const HalfPlane& h = c.L.shape[sh][k];
            const float ca = std::cos(h.theta);
            const float sa = std::sin(h.theta);
            const float d = h.d + h.follow * c.shift;
            b.p[k] = Plane{ca, sa, -(ca * CX + sa * CY) - d};
            if (b.poly.size() >= 3) b.poly = ClipPoly(b.poly, b.p[k]);
        }
        if (b.poly.size() < 3) b.poly.clear();
    }

    g_LastCut = c.built[0].p[1]; // (for CutSide: the red plane of the cut as it is drawn now)
    return c;
}

// The plate and the fields: brighter towards the cut, a gradient that is exact, because the polygon is split where it ends.
void DrawFields(const Composition& c)
{
    const Layout& L = c.L;
    const auto& built = c.built;
    for (int sh = 0; sh < 2; ++sh)
    {
        const BuiltShape& b = built[sh];
        if (b.poly.empty()) continue;
        const bool blue = sh == 1;
        if (L.base > 0.01f)
        {
            const float a = L.base;
            FillPoly(b.poly, [a](float, float) { return Rgba(0.024f, 0.028f, 0.042f, a); });
        }
        const Plane ref = b.p[1];
        const float br = L.bright;
        const float fa = L.field;
        const float tintK = L.tint;
        const float flatK = L.flat;
        auto fieldColour = [=](float x, float y)
        {
            const float dist = ref.a * x + ref.b * y + ref.c;
            const float t = (std::max)(0.0f, 1.0f - dist / FIELD_REACH);
            Color colour = blue ? Rgba((std::min)(1.0f, (0.014f + 0.020f * t) * br), (std::min)(1.0f, (0.040f + 0.070f * t) * br), (std::min)(1.0f, (0.115f + 0.170f * t) * br), fa)
                                : Rgba((std::min)(1.0f, (0.10f + 0.20f * t) * br), (std::min)(1.0f, (0.018f + 0.030f * t) * br), (std::min)(1.0f, (0.030f + 0.040f * t) * br), fa);
            if (flatK > 0.001f) // the key art: one flat saturated colour per field (the covers of Persona 3 Reload: #E8141C and #10B0F0), no gradient
            {
                const float fr = blue ? 0.063f : 0.909f, fg = blue ? 0.690f : 0.078f, fb = blue ? 0.941f : 0.110f;
                colour.r += (fr - colour.r) * flatK;
                colour.g += (fg - colour.g) * flatK;
                colour.b += (fb - colour.b) * flatK;
            }
            if (tintK > 0.001f) // black fields: the colour of the shape fades to ink
            {
                colour.r += (0.004f - colour.r) * tintK;
                colour.g += (0.006f - colour.g) * tintK;
                colour.b += (0.012f - colour.b) * tintK;
            }
            return colour;
        };
        FillPoly(ClipPoly(b.poly, Plane{-ref.a, -ref.b, -ref.c + FIELD_REACH}), fieldColour);
        FillPoly(ClipPoly(b.poly, Plane{ref.a, ref.b, ref.c - FIELD_REACH}), fieldColour);
    }
}

// The surfaces of THE SEAM: the red shape is printed (P5 halftone dots, big at the cut, fading away from it), the blue one is glass (P3: a fine grid along and across the
// cut, and one glass slab parallel to it). Black fields (tint) have neither. The GPU draws them per pixel (shaders/shader_pattern_2d.hlsl): the outline of the shape is the
// only geometry.
void DrawSurfaces(const Composition& c)
{
    const Layout& L = c.L;
    const auto& built = c.built;
    if (L.tint >= 0.5f) return;
    const float surfaceA = (std::max)(L.hatch, 0.35f * L.line) * (1.0f - L.tint * 2.0f);
    for (int sh = 0; sh < 2; ++sh)
    {
        const BuiltShape& b = built[sh];
        if (b.poly.empty() || b.poly.size() > 32 || surfaceA <= 0.003f) continue;
        const Plane ref = b.p[1]; // the cut: positive inside the shape
        const Pt nrmIn{ref.a, ref.b};
        const Pt along{-ref.b, ref.a};
        const float onCut = ref.a * CX + ref.b * CY + ref.c;
        const Pt origin{CX - ref.a * onCut, CY - ref.b * onCut}; // (a point on the cut)
        Renderer2DVertex outline[32];
        const float patternA = (std::min)(1.0f, surfaceA * (sh == 1 ? 1.0f + 1.5f * L.flat : 1.0f)); // (the glass lines need more on the bright blue)
        for (size_t k = 0; k < b.poly.size(); ++k)
            outline[k] = Renderer2DVertex{UiKit::NX(b.poly[k].x), UiKit::NY(b.poly[k].y), 1.0f, 1.0f, 1.0f, patternA};
        Renderer2DPattern pattern;
        pattern.kind = sh == 0 ? Renderer2DPatternKind::Halftone : Renderer2DPatternKind::Glass;
        pattern.originX = origin.x;
        pattern.originY = origin.y;
        pattern.alongX = along.x;
        pattern.alongY = along.y;
        pattern.normalX = nrmIn.x;
        pattern.normalY = nrmIn.y;
        if (sh == 0)
        {
            // the print on the flat red: dark dots (the halftone of the covers); on the dark field the dots are light
            pattern.r = 1.0f + (0.30f - 1.0f) * L.flat, pattern.g = 0.30f + (0.0f - 0.30f) * L.flat, pattern.b = 0.24f + (0.03f - 0.24f) * L.flat;
            pattern.a = 0.45f * (1.0f - 0.15f * L.flat);
        }
        else
        {
            pattern.r = 0.55f + 0.40f * L.flat, pattern.g = 0.80f + 0.18f * L.flat, pattern.b = 1.0f, pattern.a = 1.0f;
            const Color ivory = GameMenuUi::Ivory(1.0f);
            pattern.r2 = ivory.r, pattern.g2 = ivory.g, pattern.b2 = ivory.b;
        }
        Renderer2D_DrawPolygonPattern(outline, static_cast<int>(b.poly.size()), pattern);
    }
}

// The edges: an ivory line and coloured accents. Plane 0 is a panel edge (red outside, a ghost line inside), plane 1 and 2 are cuts (the colour of the shape on its own
// side, the other colour on the far side).
void DrawEdges(const Composition& c)
{
    const Layout& L = c.L;
    const auto& built = c.built;
    for (int sh = 0; sh < 2; ++sh)
    {
        const BuiltShape& b = built[sh];
        if (b.poly.empty()) continue;
        for (int k = 0; k < 3; ++k)
        {
            const HalfPlane& h = L.shape[sh][k];
            const float w = h.line * L.line;
            if (w < 0.02f) continue;
            Plane set[6];
            int n = 0;
            for (int j = 0; j < 3; ++j)
                if (j != k) set[n++] = b.p[j];
            for (int j = 0; j < 4; ++j)
                set[n++] = SCREEN_PLANES[j];
            const float ca = b.p[k].a;
            const float sa = b.p[k].b;
            const float d = h.d + h.follow * c.shift;
            const Pt p0{CX + ca * d, CY + sa * d};
            const Pt dir{-sa, ca};
            auto at = [&](float o) { return Pt{p0.x + ca * o, p0.y + sa * o}; };
            if (k == 0)
            {
                DrawClipped(p0, dir, set, n, 3.0f, GameMenuUi::Ivory(w));
                DrawClipped(at(-7.0f), dir, set, n, 2.0f, GameMenuUi::Signal(w));
                DrawClipped(at(16.0f), dir, set, n, 1.0f, GameMenuUi::Ivory(0.22f * w));
            }
            else
            {
                const Color red = Rgba(1.0f, 0.28f, 0.22f, 0.90f * w);
                const Color blue = Rgba(0.25f, 0.62f, 1.0f, 0.90f * w);
                DrawClipped(p0, dir, set, n, 4.0f, GameMenuUi::Ivory(0.95f * w));
                DrawClipped(at(8.0f), dir, set, n, 2.0f, sh == 1 ? blue : red);
                DrawClipped(at(-8.0f), dir, set, n, 2.0f, sh == 1 ? red : blue);
            }
        }
    }
}

// the cut of the red shape: a point on it, the direction along it, and the normal towards the red side
struct CutLine
{
    Pt p, along, normal;
    explicit CutLine(const Composition& c)
    {
        const HalfPlane& h = c.L.shape[0][1];
        const float ca = std::cos(h.theta), sa = std::sin(h.theta), d = h.d + h.follow * c.shift;
        p = Pt{CX + ca * d, CY + sa * d};
        along = Pt{-sa, ca};
        normal = Pt{ca, sa};
    }
};

// Glass: a wide soft sheen sweeps along each coloured shape every few seconds (a gradient band, exact: split at its middle).
void DrawSheen(const Composition& c, const CutLine& cut)
{
    const Layout& L = c.L;
    const auto& built = c.built;
    const float pos = std::fmod(static_cast<float>(g_BackdropClock) * 3.2f, 3400.0f) - 1500.0f; // (most of the time it is off the screen: a pause between sweeps)
    const float base = -(cut.along.x * cut.p.x + cut.along.y * cut.p.y);
    constexpr float HALF = 150.0f;
    for (int sh = 0; sh < 2; ++sh)
    {
        const BuiltShape& b = built[sh];
        if (b.poly.empty()) continue;
        const float peak = 0.075f * L.line;
        const Plane lo{cut.along.x, cut.along.y, base - (pos - HALF)}; // along >= pos - HALF
        const Plane mid{-cut.along.x, -cut.along.y, -(base - pos)};    // along <= pos
        const Plane mid2{cut.along.x, cut.along.y, base - pos};        // along >= pos
        const Plane hi{-cut.along.x, -cut.along.y, -(base - (pos + HALF))};
        auto sheen = [&](float x, float y)
        {
            const float along = cut.along.x * x + cut.along.y * y + base;
            const float k = (std::max)(0.0f, 1.0f - std::fabs(along - pos) / HALF);
            return Rgba(1.0f, 1.0f, 1.0f, peak * k);
        };
        FillPoly(ClipPoly(ClipPoly(b.poly, lo), mid), sheen);
        FillPoly(ClipPoly(ClipPoly(b.poly, mid2), hi), sheen);
    }
}

// A switch: two waves leave the cut, one into each colour (lines parallel to it).
void DrawSwitchWaves(const Composition& c, const CutLine& cut)
{
    const Layout& L = c.L;
    const auto& built = c.built;
    if (g_BackdropFlash >= 30) return;
    const float age = static_cast<float>(g_BackdropFlash);
    const float life = 1.0f - age / 30.0f;
    for (int sh = 0; sh < 2; ++sh)
    {
        const BuiltShape& b = built[sh];
        if (b.poly.empty()) continue;
        const float side = sh == 0 ? 1.0f : -1.0f; // (the normal points into the red shape)
        const ShapeClip clip(b);
        for (int w = 0; w < 2; ++w)
        {
            const float d = side * (10.0f + age * (22.0f - 8.0f * static_cast<float>(w)));
            const Pt o{cut.p.x + cut.normal.x * d, cut.p.y + cut.normal.y * d};
            const Color colour = w == 0 ? (sh == 0 ? Rgba(1.0f, 0.36f, 0.30f, 0.65f * life * L.line) : Rgba(0.35f, 0.70f, 1.0f, 0.65f * life * L.line))
                                        : GameMenuUi::Ivory(0.35f * life * L.line);
            DrawClipped(o, cut.along, clip.p, 7, (w == 0 ? 2.0f : 1.0f), colour);
        }
    }
}

bool OnShape(const Composition& c, float x, float y)
{
    for (const BuiltShape& b : c.built)
    {
        if (b.poly.empty()) continue;
        bool inside = true;
        for (const Plane& p : b.p)
            if (p.a * x + p.b * y + p.c <= 4.0f) inside = false;
        if (inside) return true;
    }
    return false;
}

// A switch is a blade: a hard white slash runs the length of the cut in 7 frames, a thin trail stays a moment behind it.
void DrawSwitchBlade(const Composition& c, const CutLine& cut)
{
    const Layout& L = c.L;
    const auto& built = c.built;
    if (g_BackdropFlash >= 22) return;
    const BuiltShape& b = built[0];
    if (b.poly.empty()) return;
    const float age = static_cast<float>(g_BackdropFlash);
    const float head = -1100.0f + 2200.0f * Clamp01Local(age / 7.0f);
    const float tail = -1100.0f + 2200.0f * Clamp01Local((age - 3.0f) / 9.0f);
    const float life = 1.0f - Clamp01Local((age - 8.0f) / 14.0f);
    const Plane set[6] = {b.p[0], b.p[2], SCREEN_PLANES[0], SCREEN_PLANES[1], SCREEN_PLANES[2], SCREEN_PLANES[3]};
    const Pt p0{cut.p.x + cut.along.x * tail, cut.p.y + cut.along.y * tail};
    const Pt d{cut.along.x * (head - tail), cut.along.y * (head - tail)};
    float t0, t1;
    if (head > tail && ClipLine(p0, d, set, 6, t0, t1))
    {
        GameMenuUi::Segment(p0.x + d.x * t0, p0.y + d.y * t0, p0.x + d.x * t1, p0.y + d.y * t1, 3.0f, Rgba(1.0f, 1.0f, 1.0f, 0.95f * life * L.line));
        // the edge of the blade: the new colour on its own side, hard
        const Color edge = g_BackdropRed ? Rgba(1.0f, 0.30f, 0.24f, 0.9f * life * L.line) : Rgba(0.30f, 0.66f, 1.0f, 0.9f * life * L.line);
        const float side = g_BackdropRed ? 6.0f : -6.0f;
        GameMenuUi::Segment(p0.x + d.x * t0 + cut.normal.x * side, p0.y + d.y * t0 + cut.normal.y * side, p0.x + d.x * t1 + cut.normal.x * side,
                            p0.y + d.y * t1 + cut.normal.y * side, 2.0f, edge);
    }
    // a few thin splinters thrown off the cut at the head of the blade (hard, short-lived)
    if (age < 10.0f)
    {
        const float k = 1.0f - age / 10.0f;
        for (int i = 0; i < 5; ++i)
        {
            const float h1 = Hash(i * 5 + 201), h2 = Hash(i * 5 + 202);
            const float at = head - h1 * 160.0f;
            const float out = (i % 2 == 0 ? 1.0f : -1.0f) * (8.0f + age * (3.0f + 5.0f * h2));
            const float px = cut.p.x + cut.along.x * at + cut.normal.x * out, py = cut.p.y + cut.along.y * at + cut.normal.y * out;
            if (!OnShape(c, px, py)) continue;
            GameMenuUi::Segment(px - cut.along.x * 9.0f, py - cut.along.y * 9.0f, px + cut.along.x * 9.0f, py + cut.along.y * 9.0f, 1.5f, GameMenuUi::Ivory(0.8f * k * L.line));
        }
    }
}

void DrawComposition(const Layout& layout, bool effects)
{
    if (layout.ground > 0.003f)
    {
        UiKit::Fill(0.0f, 0.0f, SCREEN_W, SCREEN_H, Rgba(0.006f, 0.008f, 0.014f, layout.ground));
        DrawGrid(layout.ground / 0.97f);
    }
    const Composition c = Build(layout);
    DrawFields(c);
    DrawSurfaces(c);
    DrawEdges(c);
    if (!effects || layout.line < 0.2f) return;
    const CutLine cut(c);
    DrawSheen(c, cut);
    DrawSwitchWaves(c, cut);
    DrawSwitchBlade(c, cut);
}

// ---- the cut of the title turns around the ship ------------------------------------------------------------------------------------------
// When the ship of the title changes colour, the red / blue cut does not just slide: it TURNS around the ship, about 24 degrees each way, driven
// by the spring of UpdateBackdrop. Every other screen keeps its own fixed angle.
// the layout with its cut turned; `weight` fades the turn in and out when the title is entered or left
Layout WithTitleTilt(const Layout& source, float weight)
{
    Layout L = source;
    if (weight <= 0.001f) return L;
    const float delta = (g_BackdropSpring - 0.5f) * 2.0f * TITLE_TILT * weight;
    for (int sh = 0; sh < 2; ++sh)
    {
        for (int k = 0; k < 3; ++k)
        {
            HalfPlane& h = L.shape[sh][k];
            if (h.follow == 0.0f) continue; // only the cut follows the polarity
            // how far the ship is from the line (along its normal): the line keeps this distance while it turns around the ship
            const float dist = std::cos(h.theta) * (TITLE_PIVOT_X - CX) + std::sin(h.theta) * (TITLE_PIVOT_Y - CY) - h.d;
            h.theta += delta;
            h.d = std::cos(h.theta) * (TITLE_PIVOT_X - CX) + std::sin(h.theta) * (TITLE_PIVOT_Y - CY) - dist;
        }
    }
    return L;
}

int LayoutOf(GameMenuUi::Stage stage)
{
    switch (stage)
    {
    case GameMenuUi::Stage::Title:
        return L_TITLE;
    case GameMenuUi::Stage::HowTo:
        return L_HOWTO;
    case GameMenuUi::Stage::Records:
        return L_RECORDS;
    case GameMenuUi::Stage::Settings:
        return L_SETTINGS;
    case GameMenuUi::Stage::GameOver:
        return L_GAMEOVER;
    case GameMenuUi::Stage::GameClear:
        return L_GAMECLEAR;
    case GameMenuUi::Stage::Hangar:
        return L_HANGAR;
    default:
        return L_PLAY;
    }
}
}

float MenuBackdrop::RedShare()
{
    return g_BackdropAmount;
}

void MenuBackdrop::BeginFrame(float dt)
{
    g_Dt = dt;
    ++g_Frame;
}

float GameMenuUi::CutSide(float x, float y)
{
    return g_LastCut.a * x + g_LastCut.b * y + g_LastCut.c;
}

void GameMenuUi::SetPlayFieldBrightness(int percent)
{
    percent = percent < 0 ? 0 : (percent > 100 ? 100 : percent);
    // 2 % ... 9 % of the flat colour over the black plate: more than that, and the bullets are hard to read on the red field
    g_PlayFieldAlpha = 0.02f + 0.07f * static_cast<float>(percent) / 100.0f;
}

void GameMenuUi::SetBackdropPolarity(bool red, bool instant)
{
    if (red != g_BackdropRed)
    {
        g_BackdropRed = red;
        g_BackdropFlash = 0;
    }
    if (instant)
    {
        g_BackdropAmount = red ? 1.0f : 0.0f;
        g_BackdropSpring = g_BackdropAmount;
        g_BackdropVelocity = 0.0f;
        g_BackdropFlash = 100;
    }
}

void GameMenuUi::UpdateBackdrop()
{
    const float target = g_BackdropRed ? 1.0f : 0.0f;
    const float step = 1.0f / 12.0f;
    if (g_BackdropAmount < target)
        g_BackdropAmount = (std::min)(target, g_BackdropAmount + step);
    else if (g_BackdropAmount > target)
        g_BackdropAmount = (std::max)(target, g_BackdropAmount - step);
    // the spring that turns the cut of the title (see WithTitleTilt)
    g_BackdropVelocity += (target - g_BackdropSpring) * SPRING_K - g_BackdropVelocity * SPRING_C;
    g_BackdropSpring += g_BackdropVelocity;
    if (std::fabs(target - g_BackdropSpring) < 0.0005f && std::fabs(g_BackdropVelocity) < 0.0005f)
    {
        g_BackdropSpring = target;
        g_BackdropVelocity = 0.0f;
    }
    if (g_BackdropFlash < 100) ++g_BackdropFlash;
    ++g_BackdropClock;
}

void GameMenuUi::SetStage(Stage stage)
{
    g_Stage = stage;
}

void GameMenuUi::Impact()
{
    g_BackdropFlash = 0; // the flash on the cut and the blade along it
}

void GameMenuUi::DrawBackdrop(float strength)
{
    DrawStage(g_Stage, strength);
}

void GameMenuUi::DrawStage(Stage stage, float strength)
{
    if (strength <= 0.01f) return;
    switch (stage)
    {
    case Stage::Pause:
    case Stage::Pick:
        // an overlay: the two corners grow out of the screen edges when it opens (L_NONE -> L_PAUSE / L_PICK)
        StepMorph(g_Overlay, stage == Stage::Pause ? L_PAUSE : L_PICK, L_NONE);
        DrawComposition(g_Overlay.cur, false);
        break;
    default:
    {
        // every other screen has its own layout; the strength of the caller is not used (it is part of the layout, so it can change
        // smoothly from one screen to the next). The title also turns its cut with the polarity of the ship.
        StepMorph(g_World, LayoutOf(stage));
        const float tiltWanted = g_World.toId == L_TITLE ? 1.0f : 0.0f;
        g_TitleTilt += (tiltWanted - g_TitleTilt) * (1.0f - std::exp(-0.22f * g_Dt));
        g_CutShiftPx = CUT_SHIFT_PX + (TITLE_CUT_SHIFT_PX - CUT_SHIFT_PX) * g_TitleTilt;
        DrawComposition(WithTitleTilt(g_World.cur, g_TitleTilt), true);
        break;
    }
    }
}
