/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (BRUTKASTEN) */
#include "BrkParts.h"
#include "ui/Look.h"
#include <cmath>
#include "ui/P6Parts.h"

namespace pony
{
using namespace juce;
namespace
{
float rnd(int seed, int k)
{
    uint32_t x = (uint32_t)seed * 2654435761u + (uint32_t)k * 40503u + 0x9E37u;
    x ^= x >> 15;
    x *= 0x2C1B3C6Du;
    x ^= x >> 12;
    return (float)(x & 0xFFFFu) / 65535.0f;   /* 0..1 */
}
/* the lamp: up and to the left */
const float LX = -0.45f, LY = -0.75f;
} // namespace

void knobTop(Graphics &g, Rectangle<float> t, int seed)
{
    auto c = t.getCentre();
    float R = t.getWidth() * 0.5f;
    /* the bevel: a dark ring, then the spun face */
    g.setColour(Colour(0xff3c3e42));
    g.fillEllipse(t);
    auto f = t.reduced(R * 0.07f);
    float r = f.getWidth() * 0.5f;
    ColourGradient cg(Colour(0xffe4e6e8), c.x + LX * r * 0.8f, c.y + LY * r * 0.8f, Colour(0xff8d9196), c.x - LX * r, c.y - LY * r, true);
    cg.addColour(0.55, Colour(0xffb9bcc0));
    g.setGradientFill(cg);
    g.fillEllipse(f);
    /* the spun rings: fine concentric lines, a little uneven */
    for (int i = 1; i < 14; i++) {
        float rr = r * (float)i / 14.0f;
        float a = 0.05f + 0.06f * rnd(seed, i);
        g.setColour((i & 1 ? Colours::white : Colours::black).withAlpha(a));
        g.drawEllipse(Rectangle<float>(rr * 2.0f, rr * 2.0f).withCentre(c), 0.5f);
    }
    /* the lamp's streak across the rings: two bright wedges, as on a spun disc */
    {
        Path p;
        float a0 = std::atan2(LX, -LY);
        for (float sgn : {1.0f, -1.0f}) {
            float a = a0 + (sgn > 0 ? 0.0f : MathConstants<float>::pi);
            p.startNewSubPath(c);
            p.addCentredArc(c.x, c.y, r * 0.98f, r * 0.98f, 0.0f, a - 0.16f, a + 0.16f, false);
            p.closeSubPath();
        }
        g.setColour(Colours::white.withAlpha(0.28f));
        g.fillPath(p);
    }
    /* the edge: dull, a thin highlight towards the lamp, the hub dimple */
    g.setColour(Colours::black.withAlpha(0.35f));
    g.drawEllipse(f, 0.9f);
    g.setColour(Colours::white.withAlpha(0.35f));
    Path hl;
    hl.addCentredArc(c.x, c.y, r - 0.6f, r - 0.6f, 0.0f, -2.2f, -0.6f, true);
    g.strokePath(hl, PathStrokeType(0.8f));
    g.setColour(Colours::black.withAlpha(0.10f));
    g.fillEllipse(Rectangle<float>(r * 0.16f, r * 0.16f).withCentre(c));
    /* a thumb's smudge, now and then */
    if (rnd(seed, 99) < 0.5f) {
        float sx = c.x + (rnd(seed, 3) - 0.5f) * r, sy = c.y + (rnd(seed, 4) - 0.5f) * r;
        g.setGradientFill(ColourGradient(Colour(0x16000000), sx, sy, Colour(0x00000000), sx + r * 0.5f, sy, true));
        g.fillEllipse(f);
    }
}

void knobLine(Graphics &g, Rectangle<float> cap, float ang)
{
    auto c = cap.getCentre();
    float R = cap.getWidth() * 0.5f;
    float s = std::sin(ang), co = -std::cos(ang);
    Point<float> a(c.x + s * R * 0.60f, c.y + co * R * 0.60f), b(c.x + s * R * 0.96f, c.y + co * R * 0.96f);
    g.setColour(Colour(0xfff2f2ee));
    g.drawLine(Line<float>(a, b), juce::jmax(1.3f, R * 0.07f));
}

bool drawPart(Graphics &g, const juce::String &name, Rectangle<float> cap, Colour tint = Colour());
void rocker(Graphics &g, Rectangle<float> r, Colour c, int n, int pos, bool vertical, int seed, bool over)
{
    {
        juce::String col = c.getRed() > 200 && c.getGreen() < 150 ? "orange" : c.getGreen() > 180 && c.getBlue() > 180 && c.getRed() < 160 ? "turq"
                         : c.getGreen() > 150 && c.getBlue() < 100 ? "green" : c.getRed() > 200 ? "white" : "black";
        juce::String shape = n == 3 ? (vertical ? "v3" : "h3") : (vertical ? "v2" : "h2");
        if (drawPart(g, "rk_" + shape + "_" + col + "_" + juce::String(pos), r)) {
            if (over) { g.setColour(Colours::white.withAlpha(0.05f)); g.fillRoundedRectangle(r, 2.0f); }
            juce::ignoreUnused(seed);
            return;
        }
    }
    /* the recess */
    g.setColour(Colour(0xff0b0b0c));
    g.fillRoundedRectangle(r.expanded(2.0f), 3.0f);
    g.setColour(Colours::white.withAlpha(0.07f));
    g.drawRoundedRectangle(r.expanded(2.5f), 3.5f, 0.8f);
    /* the cap: n faces, the one at pos pressed down (darker, it tips away from the light), the others raised */
    float L = vertical ? r.getHeight() : r.getWidth();
    float seg = L / (float)n;
    for (int i = 0; i < n; i++) {
        auto f = vertical ? Rectangle<float>(r.getX(), r.getY() + seg * (float)i, r.getWidth(), seg)
                          : Rectangle<float>(r.getX() + seg * (float)i, r.getY(), seg, r.getHeight());
        bool down = i == pos;
        Colour top = down ? c.darker(0.55f) : c.brighter(0.12f);
        Colour bot = down ? c.darker(0.25f) : c.darker(0.18f);
        if (vertical)
            g.setGradientFill(ColourGradient(top, f.getX(), f.getY(), bot, f.getX(), f.getBottom(), false));
        else
            g.setGradientFill(ColourGradient(top, f.getX(), f.getY(), bot, f.getRight(), f.getY(), false));
        g.fillRect(f);
    }
    /* the raised end: a soft light on its top edge, the moulding's line between the faces */
    g.setColour(Colours::white.withAlpha(0.22f));
    g.fillRect(vertical ? r.withHeight(1.2f) : r.withHeight(1.2f));
    g.setColour(Colours::black.withAlpha(0.35f));
    for (int i = 1; i < n; i++) {
        if (vertical)
            g.fillRect(Rectangle<float>(r.getX(), r.getY() + seg * (float)i - 0.5f, r.getWidth(), 1.0f));
        else
            g.fillRect(Rectangle<float>(r.getX() + seg * (float)i - 0.5f, r.getY(), 1.0f, r.getHeight()));
    }
    /* the gloss, a scuff of use */
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.18f), r.getX(), r.getY(), Colours::transparentWhite, r.getX(), r.getCentreY(), false));
    g.fillRoundedRectangle(r.reduced(1.0f), 2.0f);
    if (rnd(seed, 7) < 0.4f) {
        g.setColour(Colours::black.withAlpha(0.10f));
        float x = r.getX() + rnd(seed, 8) * r.getWidth() * 0.8f;
        g.fillEllipse(x, r.getY() + r.getHeight() * 0.4f, r.getWidth() * 0.18f, r.getHeight() * 0.25f);
    }
    if (over) {
        g.setColour(Colours::white.withAlpha(0.06f));
        g.fillRoundedRectangle(r, 2.0f);
    }
    g.setColour(Colours::black.withAlpha(0.6f));
    g.drawRoundedRectangle(r, 2.0f, 0.8f);
}

void slide(Graphics &g, Rectangle<float> r, int n, int pos, bool vertical)
{
    if (n == 2 && drawPart(g, vertical ? juce::String("rk_pw_black_0") : "rk_s2_black_" + juce::String(pos), r))
        return;
    g.setColour(Colour(0xff060606));
    g.fillRoundedRectangle(r, 2.0f);
    g.setColour(Colours::white.withAlpha(0.08f));
    g.drawRoundedRectangle(r.expanded(0.6f), 2.0f, 0.7f);
    float L = vertical ? r.getHeight() : r.getWidth();
    float kn = L / (float)n;
    float o = kn * (float)pos;
    auto k = vertical ? Rectangle<float>(r.getX() + 1.5f, r.getY() + o + 1.5f, r.getWidth() - 3.0f, kn - 3.0f)
                      : Rectangle<float>(r.getX() + o + 1.5f, r.getY() + 1.5f, kn - 3.0f, r.getHeight() - 3.0f);
    g.setGradientFill(ColourGradient(Colour(0xff3a3b3e), k.getX(), k.getY(), Colour(0xff111112), k.getX(), k.getBottom(), false));
    g.fillRoundedRectangle(k, 1.5f);
    g.setColour(Colours::white.withAlpha(0.25f));
    g.fillRect(k.withHeight(1.0f).reduced(1.5f, 0.0f));
    /* the knob's ridges */
    g.setColour(Colours::black.withAlpha(0.6f));
    for (int i = -1; i <= 1; i++)
        if (vertical)
            g.fillRect(Rectangle<float>(k.getX() + 2.0f, k.getCentreY() + (float)i * 2.5f, k.getWidth() - 4.0f, 0.8f));
        else
            g.fillRect(Rectangle<float>(k.getCentreX() + (float)i * 2.5f, k.getY() + 2.0f, 0.8f, k.getHeight() - 4.0f));
}

void yellowKey(Graphics &g, Rectangle<float> r, bool down, int seed)
{
    if (drawPart(g, down ? "key_y_1" : "key_y_0", r))
        return;
    if (down)
        r = r.translated(0.0f, 0.8f);
    g.setColour(Colours::black.withAlpha(0.55f));
    g.fillRoundedRectangle(r.translated(0.0f, 2.0f).expanded(1.0f), 3.0f);
    Colour y(0xffe2b01e);
    g.setGradientFill(ColourGradient(y.brighter(0.25f), r.getX(), r.getY(), y.darker(0.25f), r.getRight(), r.getBottom(), false));
    g.fillRoundedRectangle(r, 2.5f);
    auto in = r.reduced(r.getWidth() * 0.08f);
    g.setGradientFill(ColourGradient(y.brighter(0.15f), in.getX(), in.getY(), y.darker(0.08f), in.getX(), in.getBottom(), false));
    g.fillRoundedRectangle(in, 2.0f);
    g.setColour(Colours::white.withAlpha(0.35f));
    g.fillRect(r.reduced(3.0f, 0.0f).withHeight(1.0f).translated(0.0f, 0.8f));
    /* thumb-polished middle, dirt in the corners */
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.10f), in.getCentreX(), in.getCentreY(), Colours::transparentWhite, in.getRight(), in.getBottom(), true));
    g.fillRoundedRectangle(in, 2.0f);
    g.setColour(Colour(0x22301a00));
    g.drawRoundedRectangle(in.reduced(0.5f), 2.0f, 0.8f + rnd(seed, 1));
}

void led(Graphics &g, Rectangle<float> r, Colour c, float level, bool ring)
{
    /* a small panel LED as it really looks: a hole in the panel (its rim a hair dark, the lower right lip catching the
       lamp), a smoky lens in it; lit, a hot point in the lens, the colour round it and a soft glow on the panel. The
       sequencer's step lamps sit in a light grey ring, as on the hardware. */
    auto ctr = r.getCentre();
    const float d = juce::jmin(r.getWidth(), r.getHeight());
    const float L = d * (ring ? 0.36f : 0.30f);       /* the lens */
    auto lens = Rectangle<float>(L, L).withCentre(ctr);
    level = juce::jlimit(0.0f, 1.0f, level);
    if (level > 0.01f) {                              /* the glow on the panel (inside the part's own bounds) */
        ColourGradient gl(c.withAlpha(0.42f * level), ctr.x, ctr.y, c.withAlpha(0.0f), ctr.x + d * 0.5f, ctr.y, true);
        gl.addColour(0.35, c.withAlpha(0.18f * level));
        g.setGradientFill(gl);
        g.fillEllipse(Rectangle<float>(d, d).withCentre(ctr));
    }
    /* the hole */
    g.setColour(Colour(0xff0b0c0d));
    g.fillEllipse(lens.expanded(L * 0.12f).translated(L * 0.03f, L * 0.05f));
    g.setColour(Colours::white.withAlpha(0.07f));
    g.drawEllipse(lens.expanded(L * 0.14f).translated(L * 0.05f, L * 0.07f), juce::jmax(0.5f, L * 0.05f));
    if (ring) {
        g.setColour(Colour(0xffaeb0b2).withAlpha(0.8f));
        g.drawEllipse(lens.expanded(L * 0.05f), juce::jmax(0.8f, L * 0.11f));
    }
    /* the lens: smoky glass, tinted by its colour; lit, its colour from inside with a hot middle */
    const Colour dark = Colour(0xff15191a).interpolatedWith(c, 0.05f), darkMid = Colour(0xff242b2d).interpolatedWith(c, 0.08f);
    const Colour hot = c.interpolatedWith(Colours::white, 0.65f), mid = c, edge = c.darker(0.9f);
    ColourGradient lg(darkMid.interpolatedWith(hot, level), ctr.x - L * 0.05f, ctr.y - L * 0.05f,
                      dark.interpolatedWith(edge, level), ctr.x + L * 0.5f, ctr.y, true);
    lg.addColour(0.45, dark.interpolatedWith(mid, level));
    g.setGradientFill(lg);
    g.fillEllipse(lens);
    /* the lamp's reflection: soft, small, up left (two layers, no hard edge) */
    g.setColour(Colours::white.withAlpha(0.10f));
    g.fillEllipse(Rectangle<float>(L * 0.42f, L * 0.30f).withCentre({ctr.x - L * 0.17f, ctr.y - L * 0.19f}));
    g.setColour(Colours::white.withAlpha(0.22f));
    g.fillEllipse(Rectangle<float>(L * 0.20f, L * 0.13f).withCentre({ctr.x - L * 0.19f, ctr.y - L * 0.21f}));
}

void redKey(Graphics &g, Rectangle<float> r, bool lit, bool down, bool pad, int seed, Colour glow)
{
    const Colour spill = glow.isTransparent() ? Colour(0xff30d8ff) : glow;
    if (lit) {   /* its light spills onto the panel round it (inside the key's own bounds) */
        auto c = r.getCentre();
        float rad = juce::jmax(r.getWidth(), r.getHeight()) * 0.85f;
        ColourGradient gl(spill.withAlpha(0.33f), c.x, c.y, spill.withAlpha(0.0f), c.x + rad, c.y, true);
        g.setGradientFill(gl);
        g.fillEllipse(Rectangle<float>(rad * 2.0f, rad * 2.0f).withCentre(c));
    }
    if (!pad) {   /* (the flat keys: their slot drawn a touch wider and darker, as the square keys' edge reads) */
        g.setColour(Colour(0xe0050506));
        g.fillRoundedRectangle(r.expanded(1.6f, 1.6f), 2.2f);
    }
    if (drawPart(g, juce::String(pad ? "pad_" : "rkey_") + (lit ? "1_" : "0_") + juce::String((seed * 7 + 3) % 6), down ? r.translated(0.0f, 0.7f) : r, lit ? glow : Colour())) {
        juce::ignoreUnused(seed);
        return;
    }
    if (down)
        r = r.translated(0.0f, 0.8f);
    Colour base = Colour(0xff5a0a06), hot = Colour(0xffff3a1e);
    g.setColour(Colours::black.withAlpha(0.6f));
    g.fillRoundedRectangle(r.expanded(1.5f).translated(0.0f, 1.5f), 2.5f);
    /* the translucent cap: deep red, the light from inside its middle when lit */
    g.setGradientFill(ColourGradient(base.brighter(0.15f), r.getX(), r.getY(), base.darker(0.3f), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle(r, 2.0f);
    if (lit) {
        auto c = r.getCentre();
        ColourGradient in(hot.interpolatedWith(Colours::white, 0.25f), c.x, c.y, hot.withAlpha(0.0f), c.x + r.getWidth() * 0.62f, c.y, true);
        in.addColour(0.45, hot.withAlpha(0.85f));
        g.setGradientFill(in);
        g.fillRoundedRectangle(r, 2.0f);
    }
    /* the moulding: a frosted pattern on the pads (as the Poly D's), a bevel */
    if (pad) {
        g.setColour(Colours::white.withAlpha(lit ? 0.10f : 0.05f));
        for (int i = 0; i < 5; i++) {
            float y = r.getY() + r.getHeight() * (0.2f + 0.15f * (float)i) + (rnd(seed, i) - 0.5f) * 2.0f;
            g.drawLine(r.getX() + 3.0f, y, r.getRight() - 3.0f, y + (rnd(seed, i + 9) - 0.5f) * 3.0f, 0.7f);
        }
    }
    g.setColour(Colours::white.withAlpha(0.28f));
    g.fillRect(r.reduced(2.0f, 0.0f).withHeight(1.0f).translated(0.0f, 0.6f));
    g.setColour(Colours::black.withAlpha(0.5f));
    g.drawRoundedRectangle(r, 2.0f, 0.8f);
}

void wheel(Graphics &g, Rectangle<float> r, float pos)
{
    /* the slot, lit red from below */
    g.setColour(Colour(0xff050505));
    g.fillRoundedRectangle(r, 3.0f);
    auto c = r.getCentre();
    g.setGradientFill(ColourGradient(Colour(0xffff2a2a).withAlpha(0.55f), c.x, c.y, Colour(0x00ff2a2a), c.x, r.getY(), true));
    g.fillRoundedRectangle(r.reduced(1.0f), 3.0f);
    /* the wheel: pink frosted plastic, its ribs moving with it */
    auto w = r.reduced(r.getWidth() * 0.14f, r.getHeight() * 0.04f);
    g.setGradientFill(ColourGradient(Colour(0xfff5a9b3), w.getX(), w.getY(), Colour(0xffe36a7e), w.getRight(), w.getY(), false));
    g.fillRoundedRectangle(w, 4.0f);
    g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.35f), w.getX(), w.getY(), Colours::transparentBlack, w.getX(), w.getY() + w.getHeight() * 0.3f, false));
    g.fillRoundedRectangle(w, 4.0f);
    g.setGradientFill(ColourGradient(Colours::transparentBlack, w.getX(), w.getBottom() - w.getHeight() * 0.3f, Colours::black.withAlpha(0.35f), w.getX(), w.getBottom(), false));
    g.fillRoundedRectangle(w, 4.0f);
    float ph = (1.0f - pos) * 7.0f;
    for (int i = -12; i <= 12; i++) {
        float t = ((float)i + std::fmod(ph, 1.0f)) / 12.0f;   /* -1..1 around the wheel's face */
        if (t < -1.0f || t > 1.0f)
            continue;
        float y = c.y + std::sin(t * 1.4f) / std::sin(1.4f) * w.getHeight() * 0.5f;
        float a = (1.0f - std::fabs(t)) * 0.4f;
        g.setColour(Colour(0xff8a2236).withAlpha(a));
        g.fillRect(Rectangle<float>(w.getX() + 1.0f, y - 0.6f, w.getWidth() - 2.0f, 1.2f));
        g.setColour(Colours::white.withAlpha(a * 0.6f));
        g.fillRect(Rectangle<float>(w.getX() + 1.0f, y + 0.6f, w.getWidth() - 2.0f, 0.7f));
    }
    /* its centre mark (the pitch wheel's detent) */
    float my = c.y + std::sin((pos - 0.5f) * 2.0f * 1.4f) / std::sin(1.4f) * w.getHeight() * 0.5f * -1.0f;
    g.setColour(Colour(0xffffd0d6).withAlpha(0.8f));
    g.fillRect(Rectangle<float>(w.getX() + 2.0f, my - 1.0f, w.getWidth() - 4.0f, 2.0f));
    g.setColour(Colours::black.withAlpha(0.6f));
    g.drawRoundedRectangle(r, 3.0f, 1.0f);
}

void beechCheek(Graphics &g, Rectangle<float> r, bool right, int seed)
{
    g.setGradientFill(ColourGradient(Colour(0xffb5652b), r.getX(), r.getY(), Colour(0xff8a4a1e), r.getRight(), r.getBottom(), false));
    g.fillRect(r);
    /* the grain: long fine lines along the board, the pores as short dark dashes */
    Random rr(seed * 31 + 7);
    for (int i = 0; i < 90; i++) {
        float x = r.getX() + rr.nextFloat() * r.getWidth();
        float a = 0.05f + rr.nextFloat() * 0.10f;
        g.setColour((rr.nextBool() ? Colour(0xff5c2e10) : Colour(0xffd99a5c)).withAlpha(a));
        Path p;
        p.startNewSubPath(x, r.getY());
        float wob = (rr.nextFloat() - 0.5f) * 3.0f;
        p.cubicTo(x + wob, r.getY() + r.getHeight() * 0.33f, x - wob, r.getY() + r.getHeight() * 0.66f, x + wob * 0.5f, r.getBottom());
        g.strokePath(p, PathStrokeType(0.6f + rr.nextFloat() * 0.8f));
    }
    for (int i = 0; i < 260; i++) {
        float x = r.getX() + rr.nextFloat() * r.getWidth(), y = r.getY() + rr.nextFloat() * r.getHeight();
        g.setColour(Colour(0xff4a230b).withAlpha(0.25f));
        g.fillRect(Rectangle<float>(x, y, 0.8f, 2.0f + rr.nextFloat() * 4.0f));
    }
    /* the varnish: the lamp's sheen down the board, the rounded edge */
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(right ? 0.04f : 0.14f), r.getX(), r.getY(), Colours::transparentWhite, r.getX(), r.getY() + r.getHeight() * 0.6f, false));
    g.fillRect(r);
    float e = right ? r.getX() : r.getRight() - 4.0f;
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.20f), e, 0.0f, Colours::transparentWhite, e + 4.0f, 0.0f, false));
    g.fillRect(Rectangle<float>(e, r.getY(), 4.0f, r.getHeight()));
    g.setColour(Colours::black.withAlpha(0.35f));
    g.fillRect(Rectangle<float>(right ? r.getRight() - 2.0f : r.getX(), r.getY(), 2.0f, r.getHeight()));
}

void nameMark(Graphics &g, Rectangle<float> r, Colour c)
{
    /* PONY and then H, O, F, each boxed, drawn in thick rounded strokes */
    auto f = f5ui::font(f5ui::Face::title, r.getHeight() * 0.78f).withExtraKerningFactor(0.02f);
    float tw = f5ui::textWidth(f, "PONY");
    float box = r.getHeight(), gap = box * 0.14f;
    float total = tw + box * 0.28f + 3.0f * box * 0.92f + 2.0f * gap;
    if (total > r.getWidth()) {     /* (too wide: smaller, all of it) */
        float k = r.getWidth() / total;
        r = r.withSizeKeepingCentre(r.getWidth(), r.getHeight() * k);
        f = f5ui::font(f5ui::Face::title, r.getHeight() * 0.78f).withExtraKerningFactor(0.02f);
        tw = f5ui::textWidth(f, "PONY"); box = r.getHeight(); gap = box * 0.14f;
        total = tw + box * 0.28f + 3.0f * box * 0.92f + 2.0f * gap;
    }
    float x = r.getCentreX() - total * 0.5f;
    g.setColour(c);
    g.setFont(f);
    g.drawText("PONY", Rectangle<float>(x, r.getY(), tw + 2.0f, r.getHeight()), Justification::centredLeft, false);
    x += tw + box * 0.28f;
    const float lw = box * 0.085f, sw = box * 0.13f;
    for (int k = 0; k < 3; k++) {
        auto b = Rectangle<float>(x, r.getY(), box * 0.92f, box);
        g.drawRoundedRectangle(b.reduced(lw * 0.5f), box * 0.12f, lw);
        auto h = b.reduced(box * 0.22f, box * 0.22f);
        if (k == 0) {          /* H */
            g.fillRoundedRectangle(Rectangle<float>(h.getX(), h.getY(), sw, h.getHeight()), sw * 0.3f);
            g.fillRoundedRectangle(Rectangle<float>(h.getRight() - sw, h.getY(), sw, h.getHeight()), sw * 0.3f);
            g.fillRect(Rectangle<float>(h.getX(), h.getCentreY() - sw * 0.5f, h.getWidth(), sw));
        } else if (k == 1) {   /* O */
            g.drawRoundedRectangle(h.reduced(sw * 0.5f), h.getWidth() * 0.32f, sw);
        } else {               /* F */
            g.fillRoundedRectangle(Rectangle<float>(h.getX(), h.getY(), sw, h.getHeight()), sw * 0.3f);
            g.fillRect(Rectangle<float>(h.getX(), h.getY(), h.getWidth(), sw));
            g.fillRect(Rectangle<float>(h.getX(), h.getCentreY() - sw * 0.5f, h.getWidth() * 0.78f, sw));
        }
        x += box * 0.92f + gap;
    }
}

void namePlate(Graphics &g, Rectangle<float> r, bool name)
{
    g.setColour(Colours::black.withAlpha(0.5f));
    g.fillRoundedRectangle(r.translated(0.0f, 1.5f), r.getHeight() * 0.3f);
    g.setGradientFill(ColourGradient(Colour(0xffdfe1e3), r.getX(), r.getY(), Colour(0xff9ea2a6), r.getRight(), r.getBottom(), false));
    g.fillRoundedRectangle(r, r.getHeight() * 0.3f);
    Random rr(77);
    for (int i = 0; i < 70; i++) {                   /* brushed */
        float y = r.getY() + rr.nextFloat() * r.getHeight();
        g.setColour((rr.nextBool() ? Colours::white : Colours::black).withAlpha(0.05f));
        g.fillRect(Rectangle<float>(r.getX() + 4.0f, y, r.getWidth() - 8.0f, 0.6f));
    }
    g.setColour(Colours::white.withAlpha(0.5f));
    g.drawRoundedRectangle(r.reduced(0.6f), r.getHeight() * 0.3f, 0.7f);
    if (name)
        nameMark(g, r.reduced(r.getHeight() * 0.5f, r.getHeight() * 0.2f), Colour(0xff17181a));
}

void jack(Graphics &g, Point<float> c, float r)
{
    if (drawPart(g, "jack", Rectangle<float>(r * 2.0f, r * 2.0f).withCentre(c)))
        return;
    g.setGradientFill(ColourGradient(Colour(0xffe9e9e6), c.x - r, c.y - r, Colour(0xff6c6d70), c.x + r, c.y + r, false));
    g.fillEllipse(Rectangle<float>(r * 2.0f, r * 2.0f).withCentre(c));
    g.setColour(Colour(0xff9b9c9e));
    g.drawEllipse(Rectangle<float>(r * 1.5f, r * 1.5f).withCentre(c), 1.0f);
    g.setColour(Colour(0xff050505));
    g.fillEllipse(Rectangle<float>(r * 0.95f, r * 0.95f).withCentre(c));
    g.setColour(Colours::white.withAlpha(0.2f));
    g.drawEllipse(Rectangle<float>(r * 0.95f, r * 0.95f).withCentre(c), 0.6f);
}
} // namespace pony
namespace pony
{
static void extrude(Graphics &g, const Path &top, float h, float x0, float x1);

void wingKnob(Graphics &g, Rectangle<float> cap, float ang, int seed)
{
    /* the Moog chicken head with its skirt (the photo): a wide smooth glossy cone at the foot, the body standing on it,
       the pointer running forward nearly to the skirt's edge with the cream line down its front, two ears behind with a
       notch between them, the spun top on the body */
    auto c = cap.getCentre();
    float R = cap.getWidth() * 0.5f;
    for (int i = 3; i >= 1; i--) {
        float e = R * (0.04f * (float)i);
        g.setColour(Colours::black.withAlpha(0.14f));
        g.fillEllipse(Rectangle<float>((R + e) * 2.0f, (R + e) * 2.0f).withCentre(c.translated(R * 0.10f, R * 0.14f)));
    }
    /* the skirt: a smooth cone, its gloss a broad soft band towards the lamp, its rim lit */
    {
        auto sk = Rectangle<float>(R * 2.0f, R * 2.0f).withCentre(c.translated(0.0f, R * 0.34f));
        {
            Path skp;
            skp.addEllipse(sk);
            extrude(g, skp, R * 0.07f, sk.getX(), sk.getRight());
        }
        g.setGradientFill(ColourGradient(Colour(0xff141516), c.x, c.y, Colour(0xff060606), c.x + R, c.y, true));
        g.fillEllipse(sk);
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.20f), c.x + LX * R * 0.75f, c.y + R * 0.34f + LY * R * 0.75f, Colours::transparentWhite, c.x + LX * R * 0.15f, c.y + R * 0.34f + LY * R * 0.15f, true));
        g.fillEllipse(sk);
        g.setColour(Colours::white.withAlpha(0.20f));
        Path rim;
        rim.addCentredArc(c.x, c.y + R * 0.34f, R - 0.7f, R - 0.7f, 0.0f, -2.5f, -0.4f, true);
        g.strokePath(rim, PathStrokeType(1.0f));
        g.setColour(Colours::black.withAlpha(0.6f));
        g.drawEllipse(sk.reduced(0.4f), 0.8f);
    }
    /* the body with its pointer and its ears, as one moulding, turned */
    const float rb = R * 0.46f;
    /* one outline round body, pointer and ears (so its edge is lit once, without lines inside) */
    const float d2r = MathConstants<float>::pi / 180.0f;
    auto on = [&](float deg) { return Point<float>(c.x + std::sin(deg * d2r) * rb, c.y - std::cos(deg * d2r) * rb); };
    Path m;
    auto pr = on(34.0f), er = on(128.0f), el = on(232.0f), pl = on(326.0f);
    m.startNewSubPath(pl);
    m.lineTo(c.x - R * 0.17f, c.y - R * 0.86f);           /* (the blade: straight sides, a flat front) */
    m.quadraticTo(c.x, c.y - R * 0.95f, c.x + R * 0.17f, c.y - R * 0.86f);
    m.lineTo(pr.x, pr.y);
    m.addCentredArc(c.x, c.y, rb, rb, 0.0f, 34.0f * d2r, 128.0f * d2r, false);
    m.quadraticTo(c.x + R * 0.78f, c.y + R * 0.40f, c.x + R * 0.62f, c.y + R * 0.66f);   /* (the ears: wide, nearly to the skirt) */
    m.quadraticTo(c.x + R * 0.30f, c.y + R * 0.70f, c.x, c.y + R * 0.52f);
    m.quadraticTo(c.x - R * 0.30f, c.y + R * 0.70f, c.x - R * 0.62f, c.y + R * 0.66f);
    m.quadraticTo(c.x - R * 0.78f, c.y + R * 0.40f, el.x, el.y);
    m.addCentredArc(c.x, c.y, rb, rb, 0.0f, 232.0f * d2r, 326.0f * d2r, false);
    m.closeSubPath();
    juce::ignoreUnused(er);
    auto rot = AffineTransform::rotation(ang, c.x, c.y);
    const float h = R * 0.34f;
    {   /* its side: tall, the blade and the ears swept down to the skirt, glossy */
        Path side = m;
        side.applyTransform(rot);
        auto bb = side.getBounds();
        extrude(g, side, h, bb.getX(), bb.getRight());
        /* the cream line down the pointer's front edge */
        float s = std::sin(ang), co = -std::cos(ang);
        Point<float> tip(c.x + s * R * 0.93f, c.y + co * R * 0.93f);
        g.setColour(Colour(0xffeee8cc));
        g.drawLine(tip.x, tip.y, tip.x, tip.y + h, std::max(1.3f, R * 0.07f));
    }
    g.setGradientFill(ColourGradient(Colour(0xff3c3d42), c.x + LX * R * 0.6f, c.y + LY * R * 0.6f, Colour(0xff0a0a0b), c.x - LX * R * 0.3f, c.y - LY * R * 0.3f, true));
    g.fillPath(m, rot);
    {   /* the pointer's ridge: its top face catches the light along its length */
        float s2 = std::sin(ang), co = -std::cos(ang), px = co, py = -s2;   /* (across the pointer: x/y swapped) */
        juce::ignoreUnused(px, py);
        Path ridge;
        ridge.startNewSubPath(c.x - rb * 0.30f, c.y - rb * 0.70f);
        ridge.lineTo(c.x - R * 0.06f, c.y - R * 0.90f);
        ridge.lineTo(c.x + R * 0.06f, c.y - R * 0.90f);
        ridge.lineTo(c.x + rb * 0.30f, c.y - rb * 0.70f);
        ridge.closeSubPath();
        g.setColour(Colours::white.withAlpha(0.07f));
        g.fillPath(ridge, rot);
    }
    {
        Graphics::ScopedSaveState ss(g);
        Path mr = m;
        mr.applyTransform(rot);
        g.reduceClipRegion(mr);
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.18f), c.x + LX * R * 0.7f, c.y + LY * R * 0.7f, Colours::transparentWhite, c.x, c.y, true));
        g.fillPath(mr);
        g.setColour(Colours::white.withAlpha(0.42f));
        g.strokePath(mr, PathStrokeType(1.0f));
    }
    /* the cream line down the pointer */
    {
        float s = std::sin(ang), co = -std::cos(ang);
        Point<float> a(c.x + s * R * 0.38f, c.y + co * R * 0.38f), b(c.x + s * R * 0.90f, c.y + co * R * 0.90f);
        g.setColour(Colour(0xffeee8cc));
        g.drawLine(Line<float>(a, b), std::max(1.3f, R * 0.075f));
    }
    spunTop(g, c, R * 0.36f, seed);
}
} // namespace pony
namespace pony
{
void spunTop(Graphics &g, Point<float> c, float r, int seed)
{
    /* the brushed cone: thin wedges, bright where the brushing faces the lamp (two opposite quarters), dark between */
    const float la = std::atan2(LY, LX);
    const int N = 72;
    for (int i = 0; i < N; i++) {
        float a0 = MathConstants<float>::twoPi * (float)i / (float)N, a1 = MathConstants<float>::twoPi * (float)(i + 1) / (float)N;
        float am = 0.5f * (a0 + a1);
        float b = 0.56f + 0.30f * std::cos(2.0f * (am - la - 0.5f)) + 0.03f * (rnd(seed, i) - 0.5f);
        Path w;
        w.startNewSubPath(c);
        w.lineTo(c.x + std::cos(a0) * r, c.y + std::sin(a0) * r);
        w.lineTo(c.x + std::cos(a1) * r, c.y + std::sin(a1) * r);
        w.closeSubPath();
        g.setColour(Colour::fromFloatRGBA(b * 0.97f, b * 0.98f, b, 1.0f));
        g.fillPath(w);
    }
    /* the turning's fine rings, a slight sheen in the middle */
    for (int i = 2; i < 16; i++) {
        float rr = r * (float)i / 16.0f;
        g.setColour((i & 1 ? Colours::white : Colours::black).withAlpha(0.025f + 0.02f * rnd(seed, 40 + i)));
        g.drawEllipse(Rectangle<float>(rr * 2.0f, rr * 2.0f).withCentre(c), 0.5f);
    }
    /* its chamfer: a thin bright line towards the lamp, dark away */
    Path hl;
    hl.addCentredArc(c.x, c.y, r - 0.5f, r - 0.5f, 0.0f, -2.5f, -0.3f, true);
    g.setColour(Colours::white.withAlpha(0.45f));
    g.strokePath(hl, PathStrokeType(0.9f));
    Path dk;
    dk.addCentredArc(c.x, c.y, r - 0.5f, r - 0.5f, 0.0f, 0.7f, 2.9f, true);
    g.setColour(Colours::black.withAlpha(0.35f));
    g.strokePath(dk, PathStrokeType(0.9f));
    if (rnd(seed, 99) < 0.45f) {                 /* a thumb's smudge */
        float sx = c.x + (rnd(seed, 3) - 0.5f) * r, sy = c.y + (rnd(seed, 4) - 0.5f) * r;
        g.setGradientFill(ColourGradient(Colour(0x14000000), sx, sy, Colour(0x00000000), sx + r * 0.55f, sy, true));
        g.fillEllipse(Rectangle<float>(r * 2.0f, r * 2.0f).withCentre(c));
    }
}

static Path scallop(Point<float> c, float r, float depth, int n, float rot)
{
    Path p;
    const int S = 120;
    for (int i = 0; i <= S; i++) {
        float a = MathConstants<float>::twoPi * (float)i / (float)S;
        float k = 0.5f + 0.5f * std::cos((float)n * (a - rot));
        float rr = r * (1.0f - depth * (1.0f - std::pow(k, 0.6f)));
        float x = c.x + std::sin(a) * rr, y = c.y - std::cos(a) * rr;
        if (i == 0)
            p.startNewSubPath(x, y);
        else
            p.lineTo(x, y);
    }
    p.closeSubPath();
    return p;
}

/* a moulding's height, seen a little from in front: the outline swept down by h, dark, with the glossy plastic's
   vertical reflections (one broad towards the lamp, a thin one on the far side) */
static void extrude(Graphics &g, const Path &top, float h, float x0, float x1)
{
    if (h < 0.5f)
        return;
    int n = std::max(2, (int)std::ceil(h));
    for (int i = n; i >= 1; i--) {
        float t = h * (float)i / (float)n;
        g.setColour(Colour(0xff050505));
        g.fillPath(top, AffineTransform::translation(0.0f, t));
    }
    Graphics::ScopedSaveState ss(g);
    Path base = top;
    base.applyTransform(AffineTransform::translation(0.0f, h));
    g.reduceClipRegion(base);
    float w = x1 - x0;
    ColourGradient gl(Colours::transparentWhite, x0, 0.0f, Colours::transparentWhite, x1, 0.0f, false);
    gl.addColour(0.16, Colours::white.withAlpha(0.10f));
    gl.addColour(0.24, Colours::white.withAlpha(0.42f));
    gl.addColour(0.30, Colours::white.withAlpha(0.08f));
    gl.addColour(0.50, Colour(0x00ffffff));
    gl.addColour(0.80, Colours::white.withAlpha(0.06f));
    gl.addColour(0.86, Colours::white.withAlpha(0.22f));
    gl.addColour(0.90, Colour(0x00ffffff));
    g.setGradientFill(gl);
    g.fillRect(Rectangle<float>(x0, -1.0e4f, w, 2.0e4f));
}

void moogKnob(Graphics &g, Rectangle<float> cap, float ang, int seed, bool big)
{
    auto c = cap.getCentre();
    float R = cap.getWidth() * 0.5f;
    float rb = big ? R * 0.70f : R * 0.94f;      /* the body's radius */
    const float h = big ? R * 0.22f : h; /* its height (the skirt sits that much lower) */
    /* the shadow on the panel: soft, away from the lamp */
    for (int i = 3; i >= 1; i--) {
        float e = R * (0.04f * (float)i);
        g.setColour(Colours::black.withAlpha(0.14f));
        g.fillEllipse(Rectangle<float>((R + e) * 2.0f, (R + e) * 2.0f).withCentre(c.translated(R * 0.10f, R * 0.14f)));
    }
    if (big) {   /* the flared skirt: glossy, fluted, its rim catching the lamp */
        Path sk = scallop(c.translated(0.0f, h), R, 0.025f, 20, ang);
        extrude(g, sk, R * 0.06f, c.x - R, c.x + R);
        g.setGradientFill(ColourGradient(Colour(0xff2a2b2e), c.x + LX * R, c.y + LY * R, Colour(0xff050505), c.x - LX * R * 0.5f, c.y - LY * R * 0.5f, true));
        g.fillPath(sk);
        for (int i = 0; i < 20; i++) {           /* the flutes: fine radial lines, turning with it */
            float a = ang + MathConstants<float>::twoPi * (float)i / 20.0f;
            float bright = 0.05f + 0.10f * std::max(0.0f, std::cos(a - std::atan2(LX, -LY)));
            g.setColour(Colours::white.withAlpha(bright));
            g.drawLine(c.x + std::sin(a) * rb * 1.02f, c.y + h - std::cos(a) * rb * 1.02f, c.x + std::sin(a) * R * 0.97f, c.y + h - std::cos(a) * R * 0.97f, 0.8f);
        }
        g.setColour(Colours::white.withAlpha(0.18f));
        Path rim;
        rim.addCentredArc(c.x, c.y + h, R - 0.7f, R - 0.7f, 0.0f, -2.5f, -0.4f, true);
        g.strokePath(rim, PathStrokeType(1.0f));
    }
    /* the body: tall, its scalloped side towards the viewer, then its top face raised by its height */
    {
        Path side = scallop(c, rb, 0.07f, 10, ang);
        extrude(g, side, h, c.x - rb, c.x + rb);
        if (big) {                               /* (the large knob: a second dot on its skirt, as on the Poly D) */
            float ds = std::max(2.2f, R * 0.09f);
            Point<float> d(c.x + std::sin(ang) * R * 0.90f, c.y - std::cos(ang) * R * 0.90f + h * 0.9f);
            g.setColour(Colour(0xfff4f2ea));
            g.fillEllipse(Rectangle<float>(ds, ds).withCentre(d));
        }
    }
    c.y -= h * 0.0f;
    Path body = scallop(c, rb, 0.07f, 10, ang);
    g.setGradientFill(ColourGradient(Colour(0xff2e2f33), c.x + LX * rb, c.y + LY * rb, Colour(0xff060607), c.x - LX * rb * 0.4f, c.y - LY * rb * 0.4f, true));
    g.fillPath(body);
    /* the gloss: a soft bright band on the body's lamp side, its edge lit there */
    {
        Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(body);
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.20f), c.x + LX * rb * 0.9f, c.y + LY * rb * 0.9f, Colours::transparentWhite, c.x + LX * rb * 0.2f, c.y + LY * rb * 0.2f, true));
        g.fillPath(body);
    }
    g.setColour(Colours::white.withAlpha(0.22f));
    g.strokePath(body, PathStrokeType(0.7f));
    /* the spun top */
    float rt = rb * 0.70f;
    spunTop(g, c, rt, seed);
    /* the white dot at the rim (the pointer) */
    float rd = (rb + rt) * 0.5f, ds = std::max(2.4f, R * 0.11f);
    Point<float> d(c.x + std::sin(ang) * rd, c.y - std::cos(ang) * rd);
    g.setColour(Colour(0xfff4f2ea));
    g.fillEllipse(Rectangle<float>(ds, ds).withCentre(d));
    g.setColour(Colours::black.withAlpha(0.3f));
    g.drawEllipse(Rectangle<float>(ds, ds).withCentre(d), 0.5f);
}
} // namespace pony

/* ---- the rendered switches and keys (tools/partsprites.c): each sprite is its cap plus 4 units all round */
#include "BinaryData.h"
#include <map>
#include "../common/SwtdPicture.h"
namespace pony
{
namespace
{
std::map<juce::String, juce::Image> *partSrc = nullptr;
std::map<juce::String, juce::Image> *partScaled = nullptr;
}
void releaseParts()
{
    delete partSrc; partSrc = nullptr;
    delete partScaled; partScaled = nullptr;
}
/* a lit key in another colour: the sprite's colour (its chroma) swapped for the tint, its grey and its brightness kept */
static Image tinted(const Image &src, Colour tint)
{
    Image im = src.convertedToFormat(Image::ARGB).createCopy();
    im = Image(Image::ARGB, src.getWidth(), src.getHeight(), true, juce::SoftwareImageType());
    {
        Graphics gg(im);
        gg.drawImageAt(src, 0, 0);
    }
    const float tr = tint.getFloatRed(), tg = tint.getFloatGreen(), tb = tint.getFloatBlue();
    const float tm = juce::jmax(tr, tg, tb, 0.001f);
    Image::BitmapData bd(im, Image::BitmapData::readWrite);
    for (int y = 0; y < im.getHeight(); y++)
        for (int x = 0; x < im.getWidth(); x++) {
            Colour c = bd.getPixelColour(x, y);
            float r = c.getFloatRed(), gr = c.getFloatGreen(), b = c.getFloatBlue();
            float mn = juce::jmin(r, gr, b), ch = juce::jmax(r, gr, b) - mn;
            ch *= 1.35f;   /* (a touch more saturated: the cyan reads brighter than orange or red would) */
            mn *= 0.80f;
            bd.setPixelColour(x, y, Colour::fromFloatRGBA(juce::jmin(1.0f, mn + ch * tr / tm), juce::jmin(1.0f, mn + ch * tg / tm), juce::jmin(1.0f, mn + ch * tb / tm), c.getFloatAlpha()));
        }
    return im;
}

bool drawPart(Graphics &g, const juce::String &name, Rectangle<float> cap, Colour tint)
{
    if (partSrc == nullptr) { partSrc = new std::map<juce::String, juce::Image>(); partScaled = new std::map<juce::String, juce::Image>(); }
    const juce::String full = tint.isTransparent() ? name : name + "#" + tint.toDisplayString(false);
    auto it = partSrc->find(full);
    if (it == partSrc->end()) {
        int sz = 0;
        const char *d = BinaryData::getNamedResource((name + "_png").toRawUTF8(), sz);
        Image im = d ? swtd::soft(juce::ImageFileFormat::loadFrom(d, (size_t)sz)) : Image();
        if (im.isValid() && !tint.isTransparent())
            im = tinted(im, tint);
        it = partSrc->emplace(full, im).first;
    }
    if (it->second.isNull())
        return false;
    const auto r = cap.expanded(4.0f);
    const float sc = (float)g.getInternalContext().getPhysicalPixelScaleFactor();
    const int pw = juce::jmax(6, (int)std::lround(r.getWidth() * sc / 4.0f) * 4), ph = juce::jmax(6, (int)std::lround(r.getHeight() * sc / 4.0f) * 4);
    if (partScaled->size() > 160)                /* (capped, as the knobs') */
        partScaled->clear();
    const juce::String key = full + "@" + juce::String(pw) + "x" + juce::String(ph);
    auto s = partScaled->find(key);
    if (s == partScaled->end()) {
        Image step = it->second;
        while (step.getWidth() > pw * 2 && step.getHeight() > ph * 2)
            step = step.rescaled(step.getWidth() / 2, step.getHeight() / 2, Graphics::highResamplingQuality);
        s = partScaled->emplace(key, step.rescaled(pw, ph, Graphics::highResamplingQuality)).first;
    }
    /* its shadow on the panel: soft, down and right */
    {   /* its shadow, as the knobs': long and soft away from the lamp, dark at its foot */
        Path p; p.addRoundedRectangle(cap, 2.0f);
        const float m = juce::jmin(cap.getWidth(), cap.getHeight());
        if (name.startsWith("pad_") || name.startsWith("rkey_"))   /* (keys sunk in the panel: only a faint soft shade) */
            juce::DropShadow(Colour(0x38000000), (int)juce::jmax(2.0f, m * 0.16f), { 0, (int)juce::jmax(1.0f, m * 0.05f) }).drawForPath(g, p);
        else {
            juce::DropShadow(Colour(0x2c000000), (int)juce::jmax(4.0f, m * 0.45f), { (int)(m * 0.18f), (int)(m * 0.28f) }).drawForPath(g, p);
            juce::DropShadow(Colour(0x60000000), (int)juce::jmax(2.0f, m * 0.14f), { (int)juce::jmax(1.0f, m * 0.06f), (int)juce::jmax(1.0f, m * 0.10f) }).drawForPath(g, p);
        }
    }
    g.setOpacity(1.0f);
    g.drawImage(s->second, r, RectanglePlacement::stretchToFit);
    return true;
}
} // namespace pony

/* ============================================================== BRUTKASTEN's parts (pbk) === */
namespace pbk
{
using namespace juce;
Ink ink(int skin)
{
    if (skin == 1)   /* the original's champagne, its dark grey print */
        return {Colour(0xffe9dfcd), Colour(0xffddd1bc), Colour(0xff3b3734), Colour(0xff6d6660), Colour(0xff5a544e)};
    return {Colour(0xff151516), Colour(0xff0e0e0f), Colour(0xffd6d3cd), Colour(0xff8c8984), Colour(0xff6a6864)};   /* NOIR */
}
static float hashf(int s, int k)
{
    uint32_t x = (uint32_t)s * 2654435761u + (uint32_t)k * 40503u + 0x9E3779B9u;
    x ^= x >> 15; x *= 0x2c1b3c6du; x ^= x >> 12; x *= 0x297a2d39u; x ^= x >> 15;
    return (float)(x & 0xffffff) / 16777215.0f;
}
void knobBody(Graphics &g, Rectangle<float> cap, int seed, bool petrol, bool big, int skin, bool ticks)
{
    const auto c = cap.getCentre();
    const float R = cap.getWidth() * 0.5f;
    const float Rt = R * 0.80f, Rb = R * 0.92f, h = R * (big ? 0.30f : 0.26f);
    const Point<float> cb(c.x, c.y + h);
    const Ink in = ink(skin);
    /* the printed sunburst round its foot: fine ticks, a longer one at each end and in the middle */
    if (ticks) {
        const int n = 21;
        for (int i = 0; i < n; i++) {
            float a = -2.36f + 4.72f * (float)i / (float)(n - 1);
            bool major = i == 0 || i == n - 1 || i == n / 2;
            float r0 = Rb * 1.10f, r1 = Rb * (major ? 1.36f : 1.26f);
            g.setColour(in.print.withAlpha(major ? 0.85f : 0.55f));
            g.drawLine(cb.x + std::sin(a) * r0, cb.y - std::cos(a) * r0, cb.x + std::sin(a) * r1, cb.y - std::cos(a) * r1, major ? 1.1f : 0.8f);
        }
    }
    /* its shadow on the panel: soft, away from the lamp (up left) */
    for (int i = 4; i >= 1; i--) {
        float e = R * 0.05f * (float)i;
        g.setColour(Colours::black.withAlpha(skin == 1 ? 0.09f : 0.16f));
        g.fillEllipse(Rectangle<float>((Rb + e) * 2.0f, (Rb + e) * 1.7f).withCentre(cb.translated(R * 0.14f, R * 0.10f)));
    }
    /* the side: from the top's rim down to the foot, the lamp on its left */
    const Colour sL = petrol ? Colour(0xff1d4a50) : Colour(0xff2b2b2d), sR = petrol ? Colour(0xff061619) : Colour(0xff050505);
    Path side;
    side.startNewSubPath(c.x - Rt, c.y);
    side.lineTo(cb.x - Rb, cb.y);
    side.addCentredArc(cb.x, cb.y, Rb, Rb, 0.0f, 1.5f * MathConstants<float>::pi, 0.5f * MathConstants<float>::pi);
    side.lineTo(c.x + Rt, c.y);
    side.addCentredArc(c.x, c.y, Rt, Rt, 0.0f, 0.5f * MathConstants<float>::pi, -0.5f * MathConstants<float>::pi);
    side.closeSubPath();
    g.setGradientFill(ColourGradient(sL, c.x - Rb, c.y, sR, c.x + Rb * 0.9f, c.y, false));
    g.fillPath(side);
    {   /* its fine moulded ribs, catching the lamp a little on the left */
        Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(side);
        for (int i = 0; i < 48; i++) {
            float a = MathConstants<float>::twoPi * (float)i / 48.0f;
            if (-std::cos(a) < -0.05f)
                continue;
            float lit = 0.04f + 0.10f * std::max(0.0f, -std::sin(a));
            g.setColour(Colours::white.withAlpha(lit));
            g.drawLine(c.x + std::sin(a) * Rt, c.y - std::cos(a) * Rt, cb.x + std::sin(a) * Rb, cb.y - std::cos(a) * Rb, 0.7f);
        }
        /* the foot's edge in the lamp's light */
        g.setColour(Colours::white.withAlpha(0.10f));
        Path foot;
        foot.addCentredArc(cb.x, cb.y, Rb - 0.6f, Rb - 0.6f, 0.0f, 3.6f, 4.6f, true);
        g.strokePath(foot, PathStrokeType(1.0f));
    }
    /* the top: matt, a soft pool of the lamp up left, the rim catching it */
    const Colour tHi = petrol ? Colour(0xff2f6f78) : Colour(0xff313134), tMid = petrol ? Colour(0xff14393f) : Colour(0xff141415),
                 tLo = petrol ? Colour(0xff0a2226) : Colour(0xff09090a);
    {
        ColourGradient tg(tHi, c.x - Rt * 0.45f, c.y - Rt * 0.55f, tLo, c.x + Rt * 0.8f, c.y + Rt * 0.9f, true);
        tg.addColour(0.45, tMid);
        g.setGradientFill(tg);
        g.fillEllipse(Rectangle<float>(Rt * 2.0f, Rt * 2.0f).withCentre(c));
        Path rim;
        rim.addCentredArc(c.x, c.y, Rt - 0.5f, Rt - 0.5f, 0.0f, -2.6f, -0.2f, true);
        g.setColour(Colours::white.withAlpha(0.22f));
        g.strokePath(rim, PathStrokeType(0.9f));
        Path rimD;
        rimD.addCentredArc(c.x, c.y, Rt - 0.5f, Rt - 0.5f, 0.0f, 0.6f, 2.6f, true);
        g.setColour(Colours::black.withAlpha(0.55f));
        g.strokePath(rimD, PathStrokeType(1.0f));
    }
    /* its own wear: a thumb's shine somewhere on the top, a few specks of dust */
    {
        float ta = hashf(seed, 1) * 6.28f, tr = Rt * (0.25f + 0.35f * hashf(seed, 2));
        Point<float> tp(c.x + std::sin(ta) * tr, c.y - std::cos(ta) * tr);
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.06f + 0.05f * hashf(seed, 3)), tp.x, tp.y, Colours::transparentWhite, tp.x + Rt * 0.4f, tp.y, true));
        g.fillEllipse(Rectangle<float>(Rt * 0.8f, Rt * 0.6f).withCentre(tp));
        int nd = 2 + (int)(hashf(seed, 4) * 5.0f);
        for (int i = 0; i < nd; i++) {
            float a = hashf(seed, 10 + i) * 6.28f, r = Rt * 0.92f * std::sqrt(hashf(seed, 30 + i)), s = 0.5f + 0.9f * hashf(seed, 50 + i);
            g.setColour(Colour(0xffd9d3c8).withAlpha(0.25f + 0.35f * hashf(seed, 70 + i)));
            g.fillEllipse(Rectangle<float>(s, s).withCentre({c.x + std::sin(a) * r, c.y - std::cos(a) * r}));
        }
    }
}
void knobPointer(Graphics &g, Rectangle<float> cap, float ang, bool big)
{
    const auto c = cap.getCentre();
    const float R = cap.getWidth() * 0.5f, Rt = R * 0.80f, Rb = R * 0.92f, h = R * (big ? 0.30f : 0.26f);
    const Point<float> cb(c.x, c.y + h);
    const float w = std::max(1.5f, R * (big ? 0.075f : 0.09f));
    const Point<float> d(std::sin(ang), -std::cos(ang));
    /* down the side, where the side faces the viewer */
    float face = -d.y;
    if (face > -0.1f) {
        g.setColour(Colour(0xffeeece6).withAlpha(juce::jlimit(0.0f, 1.0f, 0.35f + face)));
        g.drawLine(c.x + d.x * Rt, c.y + d.y * Rt, cb.x + d.x * Rb, cb.y + d.y * Rb, w * 0.9f);
    }
    Path p;
    p.startNewSubPath(c.x + d.x * Rt * 0.30f, c.y + d.y * Rt * 0.30f);
    p.lineTo(c.x + d.x * (Rt - 0.6f), c.y + d.y * (Rt - 0.6f));
    g.setColour(Colour(0xfff4f2ec));
    g.strokePath(p, PathStrokeType(w, PathStrokeType::curved, PathStrokeType::rounded));
}
void faderSlot(Graphics &g, Rectangle<float> r, int skin)
{
    auto s = r.withSizeKeepingCentre(5.0f, r.getHeight());
    g.setColour(Colours::black.withAlpha(0.85f));
    g.fillRoundedRectangle(s, 2.0f);
    g.setColour(skin == 1 ? Colours::white.withAlpha(0.45f) : Colours::white.withAlpha(0.07f));
    g.drawLine(s.getRight() + 0.5f, s.getY() + 2.0f, s.getRight() + 0.5f, s.getBottom() - 2.0f, 0.8f);
    const Ink in = ink(skin);
    for (int i = 0; i <= 10; i++) {   /* the scale beside it */
        float y = r.getY() + r.getHeight() * (float)i / 10.0f;
        g.setColour(in.print.withAlpha(i % 5 == 0 ? 0.8f : 0.45f));
        g.drawLine(s.getX() - (i % 5 == 0 ? 9.0f : 6.0f), y, s.getX() - 3.0f, y, 0.8f);
    }
}
void faderCap(Graphics &g, Rectangle<float> r, float pos, int seed)
{
    const float ch = 15.0f, cw = 20.0f;
    float y = r.getBottom() - pos * r.getHeight();
    auto cap = Rectangle<float>(cw, ch).withCentre({r.getCentreX() + (hashf(seed, 1) - 0.5f) * 0.6f, y});
    g.setColour(Colours::black.withAlpha(0.35f));
    g.fillRoundedRectangle(cap.translated(1.5f, 3.0f).expanded(1.0f), 2.5f);
    ColourGradient cg(Colour(0xff2e2e30), cap.getX(), cap.getY(), Colour(0xff0a0a0b), cap.getX(), cap.getBottom(), false);
    cg.addColour(0.48, Colour(0xff1b1b1c));
    cg.addColour(0.52, Colour(0xff0f0f10));
    g.setGradientFill(cg);
    g.fillRoundedRectangle(cap, 2.5f);
    g.setColour(Colours::white.withAlpha(0.16f));
    g.drawLine(cap.getX() + 2.0f, cap.getY() + 0.8f, cap.getRight() - 2.0f, cap.getY() + 0.8f, 0.8f);
    g.setColour(Colour(0xfff2f0ea));
    g.fillRect(Rectangle<float>(cw - 5.0f, 1.6f).withCentre(cap.getCentre()));
    g.setColour(Colours::white.withAlpha(0.04f + 0.05f * hashf(seed, 2)));   /* (a thumb's shine) */
    g.fillEllipse(cap.reduced(4.0f, 3.0f).translated(-2.0f, -1.0f));
}
void coat(Graphics &g, Rectangle<float> r, int skin)
{
    const Ink in = ink(skin);
    g.setGradientFill(ColourGradient(in.panel, r.getX(), r.getY(), in.panel2, r.getX(), r.getBottom(), false));
    g.fillRect(r);
    /* the lamp up left: a broad soft brightening that runs out over the panel (part of the paint, no beam) */
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(skin == 1 ? 0.10f : 0.07f), r.getX() + r.getWidth() * 0.16f, r.getY() - 60.0f,
                                     Colours::white.withAlpha(0.0f), r.getX() + r.getWidth() * 0.62f, r.getBottom(), true));
    g.fillRect(r);
    /* the fine texture of the powder coat */
    juce::Random rng(skin * 77 + 5);
    const int n = (int)(r.getWidth() * r.getHeight() / 9.0f);
    for (int i = 0; i < n; i++) {
        float x = r.getX() + rng.nextFloat() * r.getWidth(), y = r.getY() + rng.nextFloat() * r.getHeight();
        bool lt = rng.nextBool();
        g.setColour(lt ? Colours::white.withAlpha(skin == 1 ? 0.035f : 0.028f) : Colours::black.withAlpha(skin == 1 ? 0.035f : 0.06f));
        g.fillRect(x, y, 1.0f, 1.0f);
    }
}
void cheek(Graphics &g, Rectangle<float> r, bool right, int skin)
{
    p6p::drawWoodCheek(g, r, right, right ? 2 : 1);
    if (skin == 1) {   /* walnut: warm, dark brown */
        g.setColour(Colour(0xff5a3520).withAlpha(0.42f));
        g.fillRect(r);
    } else {           /* NOIR: black stained, the grain faintly there */
        g.setColour(Colour(0xff080808).withAlpha(0.82f));
        g.fillRect(r);
    }
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(right ? 0.02f : 0.07f), r.getX(), r.getY(), Colours::transparentWhite, r.getX(), r.getCentreY(), false));
    g.fillRect(r);
}
} // namespace pbk
