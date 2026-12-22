#include "ui/GameMenuUi.h"
#include "core/GameAudio.h"
#include "core/GameInput.h"
#include "core/Renderer2D.h"
#include "core/TextRenderer.h"
#include "ui/MenuBackdrop.h"
#include "ui/UiKit.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <vector>

using UiAtlas::Id;
using UiKit::Color;
using UiKit::Rgba;

namespace
{
constexpr float PI = 3.1415926535f;

float ToX(float normalized)
{
    return (normalized + 1.0f) * UiKit::VIRTUAL_W * 0.5f;
}
float ToY(float normalized)
{
    return (1.0f - normalized) * UiKit::VIRTUAL_H * 0.5f;
}
float ToW(float normalized)
{
    return normalized * UiKit::VIRTUAL_W * 0.5f;
}
float ToH(float normalized)
{
    return normalized * UiKit::VIRTUAL_H * 0.5f;
}

Color WithAlpha(Color c, float a)
{
    c.a *= a;
    return c;
}

// ---- time ------------------------------------------------------------------------------------------------------------
using Clock = std::chrono::steady_clock;
Clock::time_point g_LastFrameTime{};
bool g_HasLastFrame = false;
float g_FixedStep = 0.0f;
float g_Dt = 1.0f;             // length of the last rendered frame in 60 Hz frames
long long g_Frame = 0;         // rendered frames
float g_EntranceTime = 1.0e5f; // frames since the current screen started to build up

// ---- row animation -------------------------------------------------------------------------------------------------
struct RowAnim
{
    long long key;
    float t;
    long long lastFrame;
};

std::vector<RowAnim> g_Rows;

long long RowKey(float left, float top)
{
    return static_cast<long long>(std::lround(top * 2000.0f)) * 100003LL + static_cast<long long>(std::lround(left * 2000.0f));
}

RowAnim* FindRow(long long key)
{
    for (RowAnim& row : g_Rows)
    {
        if (row.key == key) return &row;
    }
    return nullptr;
}

RowAnim& TouchRow(long long key)
{
    RowAnim* row = FindRow(key);
    if (row == nullptr)
    {
        if (g_Rows.size() > 96) g_Rows.erase(g_Rows.begin());
        g_Rows.push_back(RowAnim{key, 0.0f, g_Frame});
        row = &g_Rows.back();
    }
    if (g_Frame - row->lastFrame > 2) row->t = 0.0f;
    row->lastFrame = g_Frame;
    return *row;
}

bool g_ConfirmConsumed = false;
float g_RowExitDx = 0.0f; // rows that are leaving the screen (SetRowExit): moved to the left by this many px ...
float g_RowExitA = 1.0f;  // ... and faded by this factor

void HairRect(float x, float y, float w, float h, float t, Color c)
{
    UiKit::Fill(x, y, w, t, c);
    UiKit::Fill(x, y + h - t, w, t, c);
    UiKit::Fill(x, y + t, t, h - 2.0f * t, c);
    UiKit::Fill(x + w - t, y + t, t, h - 2.0f * t, c);
}

void Surface(float x, float y, float w, float h, float, Color fill, Color line)
{
    if (fill.a > 0.0f) UiKit::Fill(x, y, w, h, fill);
    if (line.a > 0.0f) HairRect(x, y, w, h, 1.5f, line);
}

}

// ---------------------------------------------------------------------------------------------------------------------
float GameMenuUi::EaseOut(float t)
{
    const float i = 1.0f - Clamp01(t);
    return 1.0f - i * i * i;
}

float GameMenuUi::Clamp01(float v)
{
    return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

Color GameMenuUi::Ivory(float alpha)
{
    return Rgba(0.93f, 0.92f, 0.88f, alpha);
}

Color GameMenuUi::Signal(float alpha)
{
    return Rgba(0.88f, 0.17f, 0.15f, alpha);
}

Color GameMenuUi::Ink(float alpha)
{
    return Rgba(0.05f, 0.06f, 0.09f, alpha);
}

// ---- THE SEAM: the language of this game -----------------------------------------------------------------------------------------------
// P5R gives the red half (hard plates that slam in, heavy type, hard offset shadows), P3R the blue half (thin glass lines, smooth glides).
// Every piece of UI carries both, joined at the seam: the polarity of the moment is the plate / the offset, the other colour is the glass
// line. When the polarity changes (the backdrop turns), they trade places smoothly (MenuBackdrop::RedShare), like the red / blue cut behind.
namespace
{
const Color SEAM_RED{1.00f, 0.20f, 0.17f, 1.0f};
const Color SEAM_BLUE{0.16f, 0.62f, 1.00f, 1.0f};
Color Lerp(Color a, Color b, float t)
{
    return Color{a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t};
}
float Smooth01(float t)
{
    t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
    return t * t * (3.0f - 2.0f * t);
}
}

Color GameMenuUi::Accent(float alpha)
{
    return WithAlpha(Lerp(SEAM_BLUE, SEAM_RED, Smooth01(MenuBackdrop::RedShare())), alpha);
}

Color GameMenuUi::Counter(float alpha)
{
    return WithAlpha(Lerp(SEAM_RED, SEAM_BLUE, Smooth01(MenuBackdrop::RedShare())), alpha);
}

// the seam diamond: the left half red, the right half blue, a white core (the cursor, the node of a rule)
void GameMenuUi::SeamDiamond(float cx, float cy, float r, float alpha)
{
    if (alpha <= 0.0f) return;
    const Color red = WithAlpha(SEAM_RED, alpha), blue = WithAlpha(SEAM_BLUE, alpha);
    const Renderer2DVertex left[3] = {{UiKit::NX(cx), UiKit::NY(cy - r), red.r, red.g, red.b, red.a},
                                      {UiKit::NX(cx - r), UiKit::NY(cy), red.r, red.g, red.b, red.a},
                                      {UiKit::NX(cx), UiKit::NY(cy + r), red.r, red.g, red.b, red.a}};
    const Renderer2DVertex right[3] = {{UiKit::NX(cx), UiKit::NY(cy - r), blue.r, blue.g, blue.b, blue.a},
                                       {UiKit::NX(cx), UiKit::NY(cy + r), blue.r, blue.g, blue.b, blue.a},
                                       {UiKit::NX(cx + r), UiKit::NY(cy), blue.r, blue.g, blue.b, blue.a}};
    Renderer2D_DrawPolygon(left, 3);
    Renderer2D_DrawPolygon(right, 3);
    DiamondFill(cx, cy, r * 0.38f, Ivory(alpha));
}

// the seam rule (the rule under the logo): red | diamond | blue; the side of the polarity is the bright one, it is drawn from the left
void GameMenuUi::RowMark(float cx, float cy, float lit, float alpha, bool danger)
{
    if (alpha <= 0.002f) return;
    const float k = EaseOut(Clamp01(lit));
    const float r = 3.2f + 3.8f * k;             // 3.2 at rest, 7 when the row is selected
    const float a = alpha * (0.42f + 0.58f * k); // dim at rest
    if (!danger)
    {
        SeamDiamond(cx, cy, r, a);
        return;
    }
    // danger: both halves red (the left one a little darker), the white core stays
    const Color hi = WithAlpha(Rgba(1.0f, 0.36f, 0.30f, 1.0f), a), lo = WithAlpha(Rgba(0.78f, 0.16f, 0.14f, 1.0f), a);
    const Renderer2DVertex left[3] = {{UiKit::NX(cx), UiKit::NY(cy - r), lo.r, lo.g, lo.b, lo.a},
                                      {UiKit::NX(cx - r), UiKit::NY(cy), lo.r, lo.g, lo.b, lo.a},
                                      {UiKit::NX(cx), UiKit::NY(cy + r), lo.r, lo.g, lo.b, lo.a}};
    const Renderer2DVertex right[3] = {{UiKit::NX(cx), UiKit::NY(cy - r), hi.r, hi.g, hi.b, hi.a},
                                       {UiKit::NX(cx), UiKit::NY(cy + r), hi.r, hi.g, hi.b, hi.a},
                                       {UiKit::NX(cx + r), UiKit::NY(cy), hi.r, hi.g, hi.b, hi.a}};
    Renderer2D_DrawPolygon(left, 3);
    Renderer2D_DrawPolygon(right, 3);
    DiamondFill(cx, cy, r * 0.38f, Ivory(a));
}

void GameMenuUi::SeamRule(float x, float y, float w, float progress, float alpha)
{
    if (alpha <= 0.0f || progress <= 0.0f) return;
    const float a = Smooth01(MenuBackdrop::RedShare());
    const float split = x + w * 0.5f;
    const float drawn = w * Clamp01(progress);
    UiKit::Fill(x, y, (std::min)(drawn, w * 0.5f), 2.0f, WithAlpha(SEAM_RED, (0.35f + 0.60f * a) * alpha));
    if (drawn > w * 0.5f) UiKit::Fill(split, y, drawn - w * 0.5f, 2.0f, WithAlpha(SEAM_BLUE, (0.95f - 0.60f * a) * alpha));
    if (drawn > w * 0.5f) SeamDiamond(split, y + 1.0f, 5.0f, alpha);
}

void GameMenuUi::BeginFrame()
{
    const Clock::time_point now = Clock::now();
    float dt = 1.0f;
    if (g_FixedStep > 0.0f)
    {
        dt = g_FixedStep;
    }
    else if (g_HasLastFrame)
    {
        dt = std::chrono::duration<float>(now - g_LastFrameTime).count() * 60.0f;
        dt = (std::max)(0.0f, (std::min)(dt, 4.0f));
    }
    g_LastFrameTime = now;
    g_HasLastFrame = true;
    g_Dt = dt;
    ++g_Frame;
    MenuBackdrop::BeginFrame(dt);
    if (g_EntranceTime < 1.0e5f) g_EntranceTime += dt;
}

void GameMenuUi::StartEntrance()
{
    g_EntranceTime = 0.0f;
}

float GameMenuUi::Entrance(float delayFrames, float durationFrames)
{
    return EaseOut((g_EntranceTime - delayFrames) / durationFrames);
}

// the delay of a row grows with its height on the screen: 2 frames at the top, 16 frames at the bottom (12 frames to slide in)
static float RowEntrance(float topNormalized)
{
    return GameMenuUi::Entrance(2.0f + ToY(topNormalized) * 0.020f, 12.0f);
}

void GameMenuUi::SetRowExit(float leftPx, float alpha)
{
    g_RowExitDx = leftPx;
    g_RowExitA = alpha < 0.0f ? 0.0f : (alpha > 1.0f ? 1.0f : alpha);
}

float GameMenuUi::RowShift(float topNormalized)
{
    return -(1.0f - RowEntrance(topNormalized)) * 90.0f / (UiKit::VIRTUAL_W * 0.5f);
}

float GameMenuUi::RowAlpha(float topNormalized)
{
    return RowEntrance(topNormalized);
}

// ---- selection -------------------------------------------------------------------------------------------------------
int GameMenuUi::UpdateMenu(int& selected, int count, int hovered, bool horizontal, GameSound moveSound, bool holdSelection)
{
    g_ConfirmConsumed = false;
    if (count <= 0)
    {
        selected = -1;
        return -1;
    }
    if (selected >= count) selected = count - 1;
    const int before = selected;
    const bool previousKey = horizontal ? (GameInput::IsTriggered(VK_LEFT) || GameInput::IsTriggered('A')) : (GameInput::IsTriggered(VK_UP) || GameInput::IsTriggered('W'));
    const bool nextKey = horizontal ? (GameInput::IsTriggered(VK_RIGHT) || GameInput::IsTriggered('D')) : (GameInput::IsTriggered(VK_DOWN) || GameInput::IsTriggered('S'));
    if (nextKey)
    {
        selected = selected < 0 ? 0 : (selected + 1) % count;
    }
    else if (previousKey)
    {
        selected = selected < 0 ? count - 1 : (selected + count - 1) % count;
    }
    else if (GameInput::MouseMoved())
    {
        if (hovered >= 0)
            selected = hovered;
        else if (!holdSelection)
            selected = -1; // the mouse left the rows: nothing is highlighted
    }
    if (selected != before && selected >= 0)
    {
        GameAudio::Play(moveSound);
    }
    int activated = -1;
    if (GameInput::IsTriggered(VK_RETURN) || GameInput::IsTriggered(VK_SPACE))
    {
        if (selected >= 0)
        {
            activated = selected;
        }
        else
        {
            selected = 0;
            g_ConfirmConsumed = true;
            GameAudio::Play(moveSound);
        }
    }
    else if (GameInput::IsTriggered(VK_LBUTTON) && hovered >= 0)
    {
        selected = hovered;
        activated = hovered;
    }
    return activated;
}

// ---- primitives ------------------------------------------------------------------------------------------------------
void GameMenuUi::Slab(float cx, float cy, float w, float h, float rotation, Color c)
{
    UiKit::ImageRotated(Id::Stripe, cx, cy, w, h, rotation, c);
}

void GameMenuUi::Segment(float x0, float y0, float x1, float y1, float thickness, Color c)
{
    const float dx = x1 - x0;
    const float dy = y1 - y0;
    const float length = std::sqrt(dx * dx + dy * dy);
    if (length < 0.5f) return;
    Slab((x0 + x1) * 0.5f, (y0 + y1) * 0.5f, length, thickness, std::atan2(-dy, dx), c);
}

// ---- vector plates ------------------------------------------------------------------------------------------------------------------------
// The slanted plates of the menus are polygons now, not the 64 x 32 px cell of the atlas: that texture was magnified 2 to 2.5 times at 1440p
// and 4K, which made the selection plate and its edges soft. The edges of a polygon are exact at any resolution; a feather of 0.65 px (a ring
// of triangles whose outer vertices are transparent) anti-aliases them.
namespace
{
struct PlateV2
{
    float x, y;
};

struct PlateBlendScope
{
    Renderer2DBlendMode previous;
    PlateBlendScope() : previous(Renderer2D_GetBlendMode())
    {
        Renderer2D_SetBlendMode(Renderer2DBlendMode::Alpha);
    }
    ~PlateBlendScope()
    {
        Renderer2D_SetBlendMode(previous);
    }
};

constexpr float PLATE_FEATHER = 0.65f;

// the four corners, clockwise on the screen: top left, top right, bottom right, bottom left. The edges lean to the right like a slash.
void PlateCorners(float x, float y, float w, float h, PlateV2 out[4])
{
    float slant = h * 0.22f;
    if (slant < 3.0f) slant = 3.0f;
    if (slant > 14.0f) slant = 14.0f;
    if (slant > w * 0.25f) slant = w * 0.25f;
    out[0] = {x + slant, y};
    out[1] = {x + w, y};
    out[2] = {x + w - slant, y + h};
    out[3] = {x, y + h};
}

// the polygon moved outwards by `offset` (negative = inwards); the corners are mitred
void PlateOffset(const PlateV2 in[4], float offset, PlateV2 out[4])
{
    PlateV2 normal[4]; // outward normal of the edge i -> i + 1
    for (int i = 0; i < 4; ++i)
    {
        const PlateV2& a = in[i];
        const PlateV2& b = in[(i + 1) % 4];
        float dx = b.x - a.x;
        float dy = b.y - a.y;
        const float length = std::sqrt(dx * dx + dy * dy);
        if (length > 0.0001f)
        {
            dx /= length;
            dy /= length;
        }
        normal[i] = {dy, -dx};
    }
    for (int i = 0; i < 4; ++i)
    {
        const PlateV2& n1 = normal[(i + 3) % 4];
        const PlateV2& n2 = normal[i];
        const float k = offset / (1.0f + n1.x * n2.x + n1.y * n2.y);
        out[i] = {in[i].x + (n1.x + n2.x) * k, in[i].y + (n1.y + n2.y) * k};
    }
}

void PlateQuad(const PlateV2& a, float alphaA, const PlateV2& b, float alphaB, const PlateV2& c, float alphaC, const PlateV2& d, float alphaD, Color col)
{
    const Renderer2DVertex v[4] = {{UiKit::NX(a.x), UiKit::NY(a.y), col.r, col.g, col.b, col.a * alphaA},
                                   {UiKit::NX(b.x), UiKit::NY(b.y), col.r, col.g, col.b, col.a * alphaB},
                                   {UiKit::NX(c.x), UiKit::NY(c.y), col.r, col.g, col.b, col.a * alphaC},
                                   {UiKit::NX(d.x), UiKit::NY(d.y), col.r, col.g, col.b, col.a * alphaD}};
    Renderer2D_DrawPolygon(v, 4);
}

// a ring between two offsets of the polygon, alpha from `alphaInner` (at the inner offset) to `alphaOuter`
void PlateRing(const PlateV2 base[4], float innerOffset, float alphaInner, float outerOffset, float alphaOuter, Color col)
{
    PlateV2 inner[4], outer[4];
    PlateOffset(base, innerOffset, inner);
    PlateOffset(base, outerOffset, outer);
    for (int i = 0; i < 4; ++i)
    {
        const int j = (i + 1) % 4;
        PlateQuad(inner[i], alphaInner, inner[j], alphaInner, outer[j], alphaOuter, outer[i], alphaOuter, col);
    }
}
}

void GameMenuUi::Plate(float x, float y, float w, float h, Color c)
{
    if (c.a <= 0.001f || w < 2.0f || h < 2.0f) return;
    PlateBlendScope blend;
    PlateV2 p[4];
    PlateCorners(x, y, w, h, p);
    // the solid part is the plate inset by half the feather; the feather ring (alpha 1 -> 0) reaches half a feather beyond the real edge, so the
    // visible edge is where the geometry says it is
    PlateV2 core[4];
    PlateOffset(p, -PLATE_FEATHER * 0.5f, core);
    const Renderer2DVertex v[4] = {{UiKit::NX(core[0].x), UiKit::NY(core[0].y), c.r, c.g, c.b, c.a},
                                   {UiKit::NX(core[1].x), UiKit::NY(core[1].y), c.r, c.g, c.b, c.a},
                                   {UiKit::NX(core[2].x), UiKit::NY(core[2].y), c.r, c.g, c.b, c.a},
                                   {UiKit::NX(core[3].x), UiKit::NY(core[3].y), c.r, c.g, c.b, c.a}};
    Renderer2D_DrawPolygon(v, 4);
    PlateRing(p, -PLATE_FEATHER * 0.5f, 1.0f, PLATE_FEATHER * 0.5f, 0.0f, c);
}

void GameMenuUi::PlateLine(float x, float y, float w, float h, Color c)
{
    if (c.a <= 0.001f || w < 4.0f || h < 4.0f) return;
    PlateBlendScope blend;
    PlateV2 p[4];
    PlateCorners(x, y, w, h, p);
    constexpr float THICKNESS = 1.25f; // the line is centred on the edge of the plate
    const float core = THICKNESS * 0.5f - PLATE_FEATHER * 0.5f;
    PlateRing(p, -core, 1.0f, core, 1.0f, c);
    PlateRing(p, core, 1.0f, core + PLATE_FEATHER, 0.0f, c);
    PlateRing(p, -core, 1.0f, -core - PLATE_FEATHER, 0.0f, c);
}

void GameMenuUi::Panel(float x, float y, float w, float h, float corner, Color fill, Color line)
{
    Surface(x, y, w, h, corner, fill, line);
}

void GameMenuUi::Hairline(float x, float y, float w, float h, float thickness, Color c)
{
    HairRect(x, y, w, h, thickness, c);
}

void GameMenuUi::DiamondFill(float cx, float cy, float radius, Color c)
{
    const float side = radius * 1.41421356f;
    Slab(cx, cy, side, side, PI * 0.25f, c);
}

void GameMenuUi::DiamondOutline(float cx, float cy, float radius, float thickness, Color c)
{
    const float length = radius * 1.41421356f + thickness;
    const float half = radius * 0.5f;
    Slab(cx + half, cy - half, length, thickness, -PI * 0.25f, c);
    Slab(cx + half, cy + half, length, thickness, PI * 0.25f, c);
    Slab(cx - half, cy + half, length, thickness, -PI * 0.25f, c);
    Slab(cx - half, cy - half, length, thickness, PI * 0.25f, c);
}

void GameMenuUi::DrawHeader(const std::string& title, const std::string& sub, float progress)
{
    // THE SEAM header: a black slab slams in (P5), the title on it in heavy letters with a hard offset in the colour of the polarity,
    // a glass line of the other colour glides along its top (P3), and the seam rule runs under it
    const float p = EaseOut(progress);
    if (p <= 0.0f) return;
    const float dx = -(1.0f - p) * 800.0f;
    const float glide = EaseOut(Clamp01(progress * 1.4f - 0.4f)); // the glass line comes a beat later and smoother
    Plate(-40.0f + dx + 10.0f, 66.0f, 800.0f, 60.0f, Accent(0.92f * p));
    Plate(-40.0f + dx, 60.0f, 800.0f, 60.0f, Rgba(0.0f, 0.0f, 0.0f, 0.90f * p));
    UiKit::Fill(-40.0f + 760.0f * (1.0f - glide), 56.0f, 800.0f * glide, 1.5f, Counter(0.85f * glide));
    const float px = UiKit::FitFontPx(title, 42.0f, 560.0f, 16.0f);
    DrawHeavyText(title, 84.0f + dx + 3.0f, 92.0f + 2.5f, px, Accent(p), TextAlignment::Left, 640.0f);
    DrawHeavyText(title, 84.0f + dx, 92.0f, px, Rgba(0.98f, 0.97f, 0.94f, p), TextAlignment::Left, 640.0f);
    SeamRule(84.0f, 138.0f, 300.0f, glide, p);
    if (sub.empty()) return;
    UiKit::Text(sub, 84.0f + dx, 164.0f, UiKit::FitFontPx(sub, 20.0f, 600.0f, 12.0f), Rgba(0.97f, 0.98f, 1.0f, p), TextAlignment::Left, 660.0f, false);
}

// ---- rows ------------------------------------------------------------------------------------------------------------
float GameMenuUi::SelectionAmount(float left, float top)
{
    const RowAnim* row = FindRow(RowKey(left, top));
    return row != nullptr ? EaseOut(row->t) : 0.0f;
}

void GameMenuUi::DrawRow(float left, float top, float right, float bottom, RowStyle style, bool flat)
{
    const float y = ToY(top);
    const float w = ToW(right - left);
    const float h = ToH(top - bottom);
    const float p = RowAlpha(top) * g_RowExitA; // entrance: the rows come in one after the other, from the left
    const float x = ToX(left) + RowShift(top) * (UiKit::VIRTUAL_W * 0.5f) - g_RowExitDx;
    const bool selectedStyle = style == RowStyle::Selected || style == RowStyle::DangerSelected;
    const bool danger = style == RowStyle::Danger || style == RowStyle::DangerSelected;
    RowAnim& anim = TouchRow(RowKey(left, top));
    const float target = selectedStyle ? 1.0f : 0.0f;
    if (target > anim.t)
        anim.t = (std::min)(target, anim.t + g_Dt / 6.0f);
    else
        anim.t = (std::max)(target, anim.t - g_Dt / 8.0f);
    if (p <= 0.001f) return;
    const float t = anim.t;
    const float e = EaseOut(t);
    // resting look: a hairline plate and a small dash in front (NieR)
    const float restA = (1.0f - e) * p;
    if (restA > 0.01f)
    {
        if (flat)
        {
            // Persona style: no frame behind the text, only a hairline under the row (the text sits on the background);
            // the highlight is the plate that slides in below
            const Color line = danger ? Rgba(1.0f, 0.36f, 0.30f, 0.45f) : (style == RowStyle::Important ? Rgba(1.0f, 0.80f, 0.30f, 0.55f) : Rgba(1.0f, 1.0f, 1.0f, 0.24f));
            UiKit::Fill(x + h * 0.5f, y + h - 1.0f, w - h * 0.5f, 1.0f, WithAlpha(line, restA));
        }
        else
            switch (style)
            {
            case RowStyle::Quiet:
                UiKit::Fill(x + h * 0.5f, y + h - 1.0f, w - h, 1.0f, Rgba(1.0f, 1.0f, 1.0f, 0.10f * restA));
                break;
            case RowStyle::Normal:
            case RowStyle::Selected:
                PlateLine(x, y, w, h, Rgba(1.0f, 1.0f, 1.0f, 0.22f * restA));
                break;
            case RowStyle::Danger:
            case RowStyle::DangerSelected:
                PlateLine(x, y, w, h, Rgba(1.0f, 0.36f, 0.30f, 0.55f * restA));
                break;
            case RowStyle::Important:
                PlateLine(x, y, w, h, Rgba(1.0f, 0.80f, 0.30f, 0.55f * restA));
                break;
            }
    }
    // THE MARK: the seam diamond is the CURSOR - it exists only in front of the row that is selected, and slides out to the plate as it arrives. A row at
    // rest has no mark at all (a column of small diamonds in front of every row was noise: it said "here" six times and meant nothing).
    if (e <= 0.01f) return;
    if (style != RowStyle::Quiet) RowMark(x - 16.0f * (0.35f + 0.65f * e), y + h * 0.5f, 1.0f, p * e, danger);
    // highlighted look: the ivory plate slides in from the left, the red plate follows one beat later
    const float minW = (std::min)(w, h * 1.3f);
    const float plateW = minW + (w - minW) * e;
    const float eRed = EaseOut(Clamp01((t - 0.25f) / 0.75f));
    const float redW = minW + (w - minW) * eRed;
    // P5: the ivory plate slams in on a hard offset plate in the colour of the polarity (danger: red plate on ivory)
    const Color top1 = danger ? Rgba(1.0f, 0.30f, 0.25f, 0.98f) : Ivory(0.98f);
    const Color back = danger ? Ivory(1.0f) : Accent(1.0f);
    Plate(x + 8.0f * e, y + 5.0f * e, plateW, h, Rgba(0.0f, 0.0f, 0.0f, 0.55f * e * p));
    Plate(x + 5.0f * eRed, y + 4.0f * eRed, redW, h, WithAlpha(back, eRed * p));
    Plate(x, y, plateW, h, WithAlpha(top1, e * p));
    // P3: a glass line of the other colour glides along over the top edge, a beat later and smoother
    const float glide = EaseOut(Clamp01((t - 0.35f) / 0.65f));
    if (!danger && glide > 0.0f)
    {
        const float k = h * 0.30f; // the plates lean: follow the top edge
        UiKit::Fill(x + k + 6.0f, y - 5.0f, (plateW - 12.0f) * glide, 1.5f, Counter(0.90f * glide * p));
    }
}

void GameMenuUi::DrawCard(float left, float top, float right, float bottom, float red, float green, float blue)
{
    const float p = RowAlpha(top);
    if (p <= 0.001f) return;
    const float x = ToX(left) + RowShift(top) * (UiKit::VIRTUAL_W * 0.5f);
    const float y = ToY(top);
    const float w = ToW(right - left);
    const float h = ToH(top - bottom);
    // no frame behind the text: the coloured tick at the left and a hairline under the card (the text sits on the background)
    UiKit::Fill(x + 22.0f, y + h - 1.0f, w - 22.0f, 1.0f, Rgba(1.0f, 1.0f, 1.0f, 0.22f * p));
    UiKit::Fill(x + 22.0f, y + h - 3.0f, (w - 22.0f) * 0.35f, 1.0f, Counter(0.35f * p)); // (the glass line of the seam)
    UiKit::Image(Id::Tick, x + 10.0f, y + 15.0f, 4.0f, h - 30.0f, Rgba(red, green, blue, 0.90f * p));
}

void GameMenuUi::DrawArrow(float centerX, float centerY, bool left, float alpha)
{
    // THE SEAM: the left arrow is the red half of the seam diamond, the right arrow the blue half (hard triangles)
    const float x = ToX(centerX), y = ToY(centerY), r = 9.0f;
    const float a = (std::min)(1.0f, alpha);
    const Color c = WithAlpha(left ? SEAM_RED : SEAM_BLUE, a);
    const float tip = left ? x - r : x + r, back = left ? x + r * 0.5f : x - r * 0.5f;
    const Renderer2DVertex v[3] = {
        {UiKit::NX(tip), UiKit::NY(y), c.r, c.g, c.b, c.a}, {UiKit::NX(back), UiKit::NY(y - r), c.r, c.g, c.b, c.a}, {UiKit::NX(back), UiKit::NY(y + r), c.r, c.g, c.b, c.a}};
    Renderer2D_DrawPolygon(v, 3);
}

void GameMenuUi::Band(float x0, float x1, float cx, float cy, float h, float slope, Color c)
{
    if (c.a <= 0.0f || h <= 0.0f) return;
    const float y0 = cy + slope * (x0 - cx), y1 = cy + slope * (x1 - cx);
    const Renderer2DVertex v[4] = {{UiKit::NX(x0), UiKit::NY(y0 - h * 0.5f), c.r, c.g, c.b, c.a},
                                   {UiKit::NX(x1), UiKit::NY(y1 - h * 0.5f), c.r, c.g, c.b, c.a},
                                   {UiKit::NX(x1), UiKit::NY(y1 + h * 0.5f), c.r, c.g, c.b, c.a},
                                   {UiKit::NX(x0), UiKit::NY(y0 + h * 0.5f), c.r, c.g, c.b, c.a}};
    Renderer2D_DrawPolygon(v, 4);
}

void GameMenuUi::Halftone(float x0, float x1, float cy, float slope, float step, float maxR, Color c)
{
    if (c.a <= 0.0f) return;
    const int n = static_cast<int>((x1 - x0) / step);
    for (int i = 0; i <= n; ++i)
    {
        const float x = x1 - step * static_cast<float>(i);
        const float k = 1.0f - static_cast<float>(i) / static_cast<float>((std::max)(1, n));
        for (int j = -2; j <= 2; ++j)
        {
            const float y = cy + slope * (x - x1) + static_cast<float>(j) * step + ((i & 1) ? step * 0.5f : 0.0f);
            const float r = maxR * k * (1.0f - std::fabs(static_cast<float>(j)) / 3.0f);
            if (r < 0.8f) continue;
            DiamondFill(x, y, r, c);
        }
    }
}

void GameMenuUi::Notice(const std::string& text, float cx, float cy, int timer, int total, bool refusal)
{
    if (timer <= 0 || total <= 0 || text.empty()) return;
    const float t = static_cast<float>(total - timer);
    const float in = EaseOut(Clamp01(t / 8.0f));
    const float out = Clamp01(static_cast<float>(timer) / 10.0f); // the last 10 frames: it folds (the height goes)
    const float px = 15.0f;
    const float w = UiKit::TextWidth(text, px) * 1.06f + 58.0f;
    const float h = 30.0f * (0.25f + 0.75f * out);
    const float x = cx - w * 0.5f + (1.0f - in) * 60.0f;
    const float y = cy - h * 0.5f;
    const float a = in;
    Plate(x + 6.0f, y + 4.0f, w, h, refusal ? Rgba(1.0f, 0.22f, 0.18f, a) : Accent(a));
    Plate(x, y, w, h, Ivory(0.98f * a));
    if (!refusal) UiKit::Fill(x + 10.0f, y - 5.0f, (w - 14.0f) * in, 1.5f, Counter(0.85f * a));
    SeamDiamond(x + 20.0f, cy, 6.5f * out + 1.0f, a);
    if (out > 0.4f) DrawHeavyText(text, x + 38.0f, cy, px, Ink(a * (out - 0.4f) / 0.6f), TextAlignment::Left, w);
}

void GameMenuUi::SelectTab(float x, float y, float w, float h, float alpha, float offset)
{
    if (alpha <= 0.0f) return;
    Plate(x + offset, y + offset * 0.8f, w, h, Accent(alpha));
    Plate(x, y, w, h, Ivory(0.98f * alpha));
    UiKit::Fill(x + offset + 3.0f, y - offset, w - offset - 6.0f, 1.5f, Counter(0.9f * alpha));
}

void GameMenuUi::SelectTile(float x, float y, float w, float h, float alpha, bool mark)
{
    if (alpha <= 0.0f) return;
    const Color none = Rgba(0.0f, 0.0f, 0.0f, 0.0f);
    Panel(x + 8.0f, y + 6.0f, w, h, 0.0f, Rgba(0.0f, 0.0f, 0.0f, 0.60f * alpha), none);
    Panel(x + 5.0f, y + 4.0f, w, h, 0.0f, Accent(alpha), none);
    Panel(x, y, w, h, 0.0f, Ivory(0.98f * alpha), none);
    UiKit::Fill(x + 4.0f, y - 4.0f, w - 8.0f, 1.5f, Counter(0.9f * alpha));
    if (mark) SeamDiamond(x + 8.0f, y + 8.0f, 4.5f, alpha); // (inside the corner: the diamond used to sit between two tiles and cover the one next to it)
}

void GameMenuUi::SectionTitle(const std::string& text, float x, float y, float width, float alpha)
{
    if (alpha <= 0.0f) return;
    SeamDiamond(x + 6.0f, y, 5.5f, alpha);
    DrawHeavyText(text, x + 20.0f, y, 14.0f, Ivory(0.95f * alpha), TextAlignment::Left, width);
    const float tx = x + 20.0f + UiKit::TextWidth(text, 14.0f) * 1.06f + 14.0f;
    if (tx < x + width) UiKit::Fill(tx, y, x + width - tx, 1.0f, Counter(0.55f * alpha));
}

void GameMenuUi::SeamGauge(float x, float cy, float width, float rate, float alpha, bool lit)
{
    if (alpha <= 0.0f) return;
    constexpr int CELLS = 20;
    const float h = lit ? 12.0f : 10.0f, gap = 3.0f;
    const float cw = (width - gap * static_cast<float>(CELLS - 1)) / static_cast<float>(CELLS);
    const float y = cy - h * 0.5f;
    rate = Clamp01(rate);
    for (int i = 0; i < CELLS; ++i)
    {
        const float f0 = static_cast<float>(i) / CELLS;
        const float cx = x + (cw + gap) * static_cast<float>(i);
        const bool on = rate > f0 + 0.5f / CELLS;
        Plate(cx, y, cw, h, on ? (lit ? Ink(0.92f * alpha) : Accent(0.95f * alpha)) : Rgba(1.0f, 1.0f, 1.0f, (lit ? 0.22f : 0.12f) * alpha));
    }
    const float kx = x + width * rate;
    SeamDiamond(kx, cy, lit ? 9.0f : 7.0f, alpha);
}

void GameMenuUi::ValueTag(const std::string& text, float cx, float cy, float fontPx, float alpha, bool lit)
{
    if (alpha <= 0.0f || text.empty()) return;
    DrawHeavyText(text, cx, cy, fontPx, lit ? Ink(alpha) : Ivory(0.95f * alpha), TextAlignment::Center, 300.0f);
    if (!lit)
    {
        const float w = UiKit::TextWidth(text, fontPx) * 1.06f;
        UiKit::Fill(cx - w * 0.5f, cy + fontPx * 0.75f, w, 1.5f, Accent(0.80f * alpha));
    }
}

// Title of a page: the red band at the top left, the same as the hangar and the module pick (no panel behind the options)
void GameMenuUi::DrawPageHeader(const std::string& title)
{
    DrawHeader(title, std::string(), Clamp01(g_EntranceTime / 12.0f));
}

void GameMenuUi::DrawHeavyText(const std::string& text, float x, float y, float fontPx, Color c, TextAlignment align, float boxWidth)
{
    if (text.empty() || c.a <= 0.0f) return;
    TextStyle style{};
    style.size = fontPx / 2160.0f;
    style.red = c.r;
    style.green = c.g;
    style.blue = c.b;
    style.alpha = c.a;
    style.bold = true;
    style.layer = 1; // heavy text IS display text, whatever its size: one typeface for the headings, the rows and the numbers of every page
    style.shadow = false;
    style.alignment = align;
    style.layoutWidth = boxWidth / (UiKit::VIRTUAL_W * 0.5f);
    float left = x;
    if (align == TextAlignment::Center)
        left -= boxWidth * 0.5f;
    else if (align == TextAlignment::Right)
        left -= boxWidth;
    const float top = y - fontPx * 0.62f;
    const float ny = 1.0f - 2.0f * (top + 0.18f * fontPx + UiKit::g_OriginY) / UiKit::VIRTUAL_H;
    TextRenderer::QueueText(text, UiKit::NX(left), ny, style);
}

void GameMenuUi::DrawCutText(const std::string& text, float x, float y, float fontPx, Color offsetColor, float offsetPx, float alpha, TextAlignment align, float boxWidth)
{
    DrawHeavyText(text, x + offsetPx, y + offsetPx * 0.8f, fontPx, WithAlpha(offsetColor, alpha), align, boxWidth);
    DrawHeavyText(text, x, y, fontPx, Ivory(alpha), align, boxWidth);
}

// ---- result screens --------------------------------------------------------------------------------------------------
void GameMenuUi::DrawResultMenuItem(const std::string& text, float centerY, bool isSelected, bool danger)
{
    const float top = centerY + RESULT_MENU_HEIGHT * 0.5f;
    const float bottom = centerY - RESULT_MENU_HEIGHT * 0.5f;
    RowStyle rowStyle = RowStyle::Normal;
    if (isSelected)
        rowStyle = danger ? RowStyle::DangerSelected : RowStyle::Selected;
    else if (danger)
        rowStyle = RowStyle::Danger;
    DrawRow(RESULT_MENU_LEFT, top, RESULT_MENU_RIGHT, bottom, rowStyle);
    const bool lit = SelectionAmount(RESULT_MENU_LEFT, top) > 0.5f;
    TextStyle textStyle = TextTheme::GetStyle(lit ? TextRole::ButtonSelected : TextRole::Button);
    textStyle.size = 0.0120f;
    textStyle.alignment = TextAlignment::Center;
    textStyle.layoutWidth = RESULT_MENU_RIGHT - RESULT_MENU_LEFT;
    textStyle.shadow = false;
    if (danger && !lit)
    {
        textStyle.red = 1.00f;
        textStyle.green = 0.55f;
        textStyle.blue = 0.50f;
    }
    if (lit)
    {
        textStyle.red = 0.05f;
        textStyle.green = 0.06f;
        textStyle.blue = 0.09f;
    }
    textStyle.alpha *= RowAlpha(top);
    TextRenderer::QueueText(text, RESULT_MENU_LEFT + RowShift(top), centerY + 0.018f, textStyle);
}

bool GameMenuUi::IsMouseInsideRect(float left, float top, float right, float bottom)
{
    if (!GameInput::IsMouseInsideWindow()) return false;
    const float mouseX = GameInput::GetMouseX();
    const float mouseY = GameInput::GetMouseY();
    return mouseX >= left && mouseX <= right && mouseY <= top && mouseY >= bottom;
}
