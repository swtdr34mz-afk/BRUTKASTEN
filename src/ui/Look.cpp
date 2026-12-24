/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (BRUTKASTEN; the look from F1VE) */
#include <thread>
#include "Look.h"
#include "BinaryData.h"
#include "Render.h"
#include "../BrkParts.h"
#include <map>
#include "../../common/SwtdPicture.h"

namespace f5ui
{
/* the fonts and the tag: plain pointers, made when first drawn and freed when the last editor closes. Never function
 * statics: those are freed while the host unloads the DLL, under Windows' loader lock (PROPHET 67's lesson) */
struct Store
{
    juce::Typeface::Ptr t[4], name;     /* (name: the logo's, Krona One) */
    juce::Typeface::Ptr logo[2];        /* (BRUTKASTEN's name: Saira Condensed, BRUT extra bold, KASTEN light) */
    juce::Image tag;
    std::map<int, juce::Image> coat[2];
    std::map<int, juce::Image> hcoat;    /* HOLYMOLY's coat, per density */
    std::map<juce::int64, juce::Image> glint;   /* the lamp mirrored in it */  /* the powder coat's tile, per pixel density: the panel's, the plates' */
};
static Store *store = nullptr;
static Store &get()
{
    if (store == nullptr)
    {
        store = new Store();
        store->t[0] = juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansSemiBold_ttf, BinaryData::FiraSansSemiBold_ttfSize);
        store->t[1] = juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansBold_ttf, BinaryData::FiraSansBold_ttfSize);
        store->t[2] = juce::Typeface::createSystemTypefaceFor(BinaryData::FiraSansExtraBold_ttf, BinaryData::FiraSansExtraBold_ttfSize);
        store->t[3] = juce::Typeface::createSystemTypefaceFor(BinaryData::AnonymousProBold_ttf, BinaryData::AnonymousProBold_ttfSize);
        store->name = juce::Typeface::createSystemTypefaceFor(BinaryData::KronaOneRegular_ttf, BinaryData::KronaOneRegular_ttfSize);
        store->logo[0] = juce::Typeface::createSystemTypefaceFor(BinaryData::SairaCondensedExtraBold_ttf, BinaryData::SairaCondensedExtraBold_ttfSize);
        store->logo[1] = juce::Typeface::createSystemTypefaceFor(BinaryData::SairaCondensedLight_ttf, BinaryData::SairaCondensedLight_ttfSize);
        store->tag = swtd::soft(juce::ImageFileFormat::loadFrom(BinaryData::swtdr34mztag_png, BinaryData::swtdr34mztag_pngSize));
    }
    return *store;
}
UiResources::~UiResources()
{
    rvart::releaseSprites();
    pony::releaseParts();
    /* (the last editor closed: the fonts, the coat and the tag let go here, on the message thread, never when the
     * host unloads the plugin: on Windows that runs under the loader's lock) */
    delete store;
    store = nullptr;
    juce::Typeface::clearTypefaceCache();
    juce::ImageCache::releaseUnusedImages();
}

juce::Font font(Face f, float height) { return juce::Font(juce::FontOptions(get().t[(int)f]).withHeight(height)); }
juce::Font logoFont(bool bold, float height) { return juce::Font(juce::FontOptions(get().logo[bold ? 0 : 1]).withHeight(height)); }

float textWidth(const juce::Font &f, const juce::String &t)
{
    juce::GlyphArrangement ga;
    ga.addLineOfText(f, t, 0.0f, 0.0f);
    return ga.getBoundingBox(0, -1, true).getWidth();
}

Look::Look()
{
    using namespace juce;
    setColour(ResizableWindow::backgroundColourId, col::panel);
    setColour(PopupMenu::backgroundColourId, Colour(0xff1f2023));
    setColour(PopupMenu::textColourId, col::legend);
    setColour(PopupMenu::highlightedBackgroundColourId, Colour(0xffc0281a));
    setColour(PopupMenu::highlightedTextColourId, Colours::white);
    setColour(PopupMenu::headerTextColourId, col::orange);
    setColour(AlertWindow::backgroundColourId, Colour(0xff1f2023));
    setColour(AlertWindow::textColourId, col::legend);
    setColour(TextEditor::backgroundColourId, Colour(0xff0b0b0c));
    setColour(TextEditor::textColourId, col::legend);
    setColour(TextButton::buttonColourId, Colour(0xff2d2e31));
}

juce::Typeface::Ptr Look::getTypefaceForFont(const juce::Font &) { return get().t[0]; }

void Look::drawPopupMenuBackground(juce::Graphics &g, int w, int h)
{
    g.fillAll(findColour(juce::PopupMenu::backgroundColourId));
    g.setColour(col::orange.withAlpha(0.7f));
    g.drawRect(0, 0, w, h, 1);
}

/* ------------------------------------------------------------------------------- the knob --- */
static constexpr float A0 = -2.62f, A1 = 2.62f;     /* a pot's travel: 300 degrees */

/* a knob's shape, seen from a little in front: the skirt's foot (and CUTOFF's dish) round the middle, the cap a touch
 * lower (it stands up toward the eye), so the skirt shows more above it than below */
struct KGeo
{
    juce::Point<float> c, cs, cc;                      /* the foot's middle, the skirt's, the cap's */
    float rb, rs, rk;                                  /* the outer edge (the dish's on CUTOFF), the skirt's, the cap's */
    bool big;
};
static KGeo knobGeo(juce::Rectangle<float> r, KnobKind kind)
{
    KGeo k;
    const float R = juce::jmin(r.getWidth(), r.getHeight()) * 0.5f;
    k.big = kind == KnobKind::big;
    k.c = r.getCentre();
    k.rb = R * (k.big ? 0.66f : 0.70f);
    if (k.big) {
        k.rs = k.rb * 0.70f;                           /* (from the photo of CUTOFF from above: the knob on its bell) */
        k.cs = k.c.translated(-k.rb * 0.006f, -k.rb * 0.088f);
        k.rk = k.rb * 0.528f;
        k.cc = k.cs;
    } else {   /* (the photo's knob, turned into a view from straight above: cap, crown and foot round one middle) */
        k.rs = k.rb;
        k.cs = k.c;
        k.rk = k.rb * 0.5026f;
        k.cc = k.c;
    }
    return k;
}
/* the small knobs are a photo of a real Take 5's knob (res/knob-take5.png, cut out): its foot circle and cap in the
 * picture's fractions, so the drawn pointer and the wear sit where the photo's cap and skirt are */
static constexpr float SPR_FX = 0.5f, SPR_FY = 0.5f, SPR_R = 0.4776f;
static juce::Image knobPhoto() { return swtd::soft(juce::ImageCache::getFromMemory(BinaryData::knobtake5_png, BinaryData::knobtake5_pngSize)); }
static juce::Image cutoffPhoto() { return swtd::soft(juce::ImageCache::getFromMemory(BinaryData::cutofftake5_png, BinaryData::cutofftake5_pngSize)); }
static juce::Image photoOf(const KGeo &G) { return G.big ? cutoffPhoto() : knobPhoto(); }
static juce::Rectangle<float> photoRect(const KGeo &G)
{
    if (G.big) {   /* CUTOFF: its photo's bell (radius 0.4932 of the picture) on the dish's circle */
        const float W = G.rb / 0.4932f;
        return {G.c.x - 0.5007f * W, G.c.y - 0.5007f * W, W, W};
    }
    const float W = G.rs / SPR_R;
    return {G.cs.x - SPR_FX * W, G.cs.y - SPR_FY * W, W, W};
}
static void clipToPhoto(juce::Graphics &g, const KGeo &G)
{
    auto img = photoOf(G);
    auto rr = photoRect(G);
    g.reduceClipRegion(img, juce::AffineTransform::scale(rr.getWidth() / (float)img.getWidth()).translated(rr.getX(), rr.getY()));
}
/* the knurled skirt's outline: round, a narrow notch where each flute reaches the edge */
static juce::Path serrated(juce::Point<float> c, float r, int teeth, float depth, float sharp = 6.0f)
{
    juce::Path p;
    const int n = teeth * 12;
    for (int i = 0; i <= n; i++) {
        float a = juce::MathConstants<float>::twoPi * (float)i / (float)n;
        float k = std::pow(juce::jmax(0.0f, std::cos((float)teeth * a)), sharp);
        auto q = c.getPointOnCircumference(r * (1.0f - depth * k), a);
        if (i == 0)
            p.startNewSubPath(q);
        else
            p.lineTo(q);
    }
    p.closeSubPath();
    return p;
}

void drawKnob(juce::Graphics &g, juce::Rectangle<float> r, KnobKind kind, bool scale)
{
    using namespace juce;
    const float d = jmin(r.getWidth(), r.getHeight()), R = d * 0.5f;
    const Point<float> c = r.getCentre();
    const bool big = kind == KnobKind::big;
    const float rb = R * (big ? 0.66f : 0.70f);       /* the skirt's foot */
    const float ro = rb * (big ? 0.58f : 0.64f);      /* the chrome ring */
    const float rc = ro * 0.86f;                       /* the cap */

    if (big) {                                         /* CUTOFF's accent ring: a band and its rays */
        g.setColour(col::orange);
        Path ring;
        ring.addCentredArc(c.x, c.y, R * 0.80f, R * 0.80f, 0.0f, A0 - 0.06f, A1 + 0.06f, true);
        g.strokePath(ring, PathStrokeType(R * 0.07f, PathStrokeType::curved, PathStrokeType::butt));
        for (int i = 0; i <= 10; i++) {
            float a = A0 + (A1 - A0) * (float)i / 10.0f;
            g.drawLine(Line<float>(c.getPointOnCircumference(R * 0.80f, a), c.getPointOnCircumference(R * (i % 5 == 0 ? 0.99f : 0.93f), a)),
                       jmax(1.4f, d * 0.022f));
        }
    } else if (scale && kind != KnobKind::encoder && kind != KnobKind::plain) {   /* the white scale */
        g.setColour(col::legend);
        for (int i = 0; i <= 10; i++) {
            float a = A0 + (A1 - A0) * (float)i / 10.0f;
            bool mid = kind == KnobKind::bipolar && i == 5;
            g.drawLine(Line<float>(c.getPointOnCircumference(R * 0.86f, a), c.getPointOnCircumference(R * (mid ? 1.0f : 0.97f), a)),
                       jmax(1.0f, d * (mid ? 0.034f : 0.026f)));
        }
    }
    /* its shadow on the panel (the light from the upper left): soft, several layers */
    for (int i = 0; i < 6; i++) {
        float s = rb * (1.03f + 0.055f * (float)i);    /* (kept inside the knob's square: no clipped edge on a dark plate) */
        g.setColour(Colours::black.withAlpha(0.13f - 0.018f * (float)i));
        g.fillEllipse(Rectangle<float>(s * 2.0f, s * 2.0f).withCentre(c.translated(rb * (0.04f + 0.02f * (float)i), rb * (0.08f + 0.035f * (float)i))));
    }
    const KGeo G = knobGeo(r, kind);
    juce::ignoreUnused(ro);
    if (!big) {
        g.setOpacity(1.0f);
        g.drawImage(knobPhoto(), photoRect(G), RectanglePlacement::stretchToFit);
        return;
    }
    if (big) {   /* CUTOFF: a photo of the real one from above, knob and bell, the pointer retouched out */
        g.setOpacity(1.0f);
        g.drawImage(cutoffPhoto(), photoRect(G), RectanglePlacement::stretchToFit);
        return;
    }
    const bool photoCutoff = true;
    if (big) {   /* CUTOFF's dish: a smooth black cup round the knob, its far wall in shade, its near wall catching light */
        auto dish = Rectangle<float>(rb * 2.0f, rb * 2.0f).withCentre(c);
        /* worked out point by point: a rounded lip (a quarter torus) running down into a smooth cup - the lamp at the
         * upper left lies on the lip as a soft glow that swells and fades with its curve, no edge anywhere */
        const float dens = jmax(1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        const int n = jmax(8, (int)std::ceil(rb * 2.0f * dens));
        Image im = swtd::picture(Image::ARGB, n, n, true);
        {
            Image::BitmapData bd(im, Image::BitmapData::writeOnly);
            const float px = 2.0f * rb / (float)n, lamp = -2.36f;
            for (int y = 0; y < n; y++)
                for (int x = 0; x < n; x++) {
                    float dx = ((float)x + 0.5f) * px - rb, dy = ((float)y + 0.5f) * px - rb;
                    float rr = std::sqrt(dx * dx + dy * dy) / rb;
                    if (rr > 1.0f)
                        continue;
                    float cd = std::cos(std::atan2(dy, dx) - lamp);
                    /* a smooth black bell, as on the Take 5: from the panel it swells up toward the knob, steepest
                     * halfway - the slope facing the lamp (upper left) takes a broad soft sheen, the far slope falls
                     * into shade; no lip, no edge, the knob simply standing on it */
                    float u = jlimit(0.0f, 1.0f, (1.0f - rr) / 0.36f);              /* 0 at the panel, 1 at the knob */
                    float slope = std::pow(std::sin(u * MathConstants<float>::pi * 0.92f), 0.9f);
                    float v = 0.045f + 0.012f * u
                              + 0.30f * std::pow(jmax(0.0f, cd), 1.6f) * slope
                              + 0.05f * std::exp(-std::pow((u - 0.35f) / 0.2f, 2.0f)) * jmax(0.0f, cd)
                              - 0.035f * jmax(0.0f, -cd) * slope;
                    float edge = jlimit(0.0f, 1.0f, (1.0f - rr) * rb * dens / 1.2f);
                    float g8 = jlimit(0.0f, 1.0f, v);
                    bd.setPixelColour(x, y, Colour::fromFloatRGBA(g8, g8, g8 * 1.03f, edge));
                }
        }
        g.setOpacity(1.0f);
        g.drawImage(im, dish, RectanglePlacement::stretchToFit);
        g.setColour(Colours::black.withAlpha(0.85f));
        g.drawEllipse(dish, jmax(0.8f, d * 0.01f));
        {   /* the knob's shadow in the cup: one soft falloff, down and to the right */
            auto sc = G.cs.translated(G.rs * 0.05f, G.rs * 0.09f);
            ColourGradient sh(Colours::black.withAlpha(0.45f), sc.x, sc.y, Colours::black.withAlpha(0.0f), sc.x + G.rs * 1.22f, sc.y, true);
            sh.addColour(0.75, Colours::black.withAlpha(0.30f));
            g.setGradientFill(sh);
            g.fillEllipse(Rectangle<float>(G.rs * 2.56f, G.rs * 2.56f).withCentre(sc));
        }
    }
    if (photoCutoff) {
        g.setOpacity(1.0f);
        g.drawImage(knobPhoto(), photoRect(G), RectanglePlacement::stretchToFit);
        return;
    }
    /* the skirt: soft-touch rubber, matte charcoal, a cone seen from above - broad flutes running down it, a notch
     * where each meets the edge; no shine, the light only shading its slopes */
    const int teeth = big ? 30 : 18;
    Path sk = serrated(G.cs, G.rs, teeth, big ? 0.025f : 0.008f);
    {
        ColourGradient cg(Colour(0xff434448), G.cs.x - G.rs * 0.75f, G.cs.y - G.rs * 0.85f, Colour(0xff17181a), G.cs.x + G.rs * 0.7f, G.cs.y + G.rs * 0.85f, false);
        g.setGradientFill(cg);
        g.fillPath(sk);
        ColourGradient cone(Colours::transparentBlack, G.cc.x, G.cc.y, Colours::black.withAlpha(0.5f), G.cc.x + G.rs * 1.08f, G.cc.y, true);
        cone.addColour(G.rk / (G.rs * 1.08f), Colours::transparentBlack);
        g.setGradientFill(cone);
        g.fillPath(sk);
    }
    for (int i = 0; i < teeth; i++) {
        float a = MathConstants<float>::twoPi * (float)i / (float)teeth;
        float lit = 0.5f + 0.5f * std::cos(a + 2.35f);
        auto q0 = G.cc.getPointOnCircumference(G.rk * (big ? 1.2f : 1.28f), a), q1 = G.cs.getPointOnCircumference(G.rs * 0.95f, a);
        auto n = Point<float>(std::cos(a + 1.5708f), std::sin(a + 1.5708f));
        float w0 = d * 0.003f, w1 = d * (big ? 0.006f : 0.008f);
        Path gr;
        gr.startNewSubPath(q0 + n * w0);
        gr.lineTo(q1 + n * w1);
        gr.lineTo(q1 - n * w1);
        gr.lineTo(q0 - n * w0);
        gr.closeSubPath();
        g.setColour(Colours::black.withAlpha(big ? 0.6f : 0.22f));
        g.fillPath(gr);
        g.setColour(Colour(0xff5c5e62).withAlpha(0.06f + 0.16f * lit * lit));
        g.drawLine(Line<float>(q0 + n * (w0 + 0.5f), q1 + n * (w1 + 0.6f)), jmax(0.5f, d * 0.008f));
    }
    {
        Random grain(7);                               /* the soft-touch finish's fine tooth */
        for (int i = 0; i < (int)(G.rs * G.rs * 0.6f); i++) {
            auto p = G.cs.getPointOnCircumference(G.rk + (G.rs - G.rk) * grain.nextFloat(), grain.nextFloat() * 6.2832f);
            g.setColour((grain.nextBool() ? Colours::white : Colours::black).withAlpha(0.03f));
            g.fillRect(p.x, p.y, 0.6f, 0.6f);
        }
    }
    g.setColour(Colours::black.withAlpha(0.8f));
    g.strokePath(sk, PathStrokeType(jmax(0.7f, d * 0.009f)));

    /* the cap: the Take 5's grey insert, matte plastic, flat, sitting in the skirt's top (its edge in shadow at the
     * upper left, catching a little light at the lower right); no metal, no shine */
    const float rk = G.rk;
    const Point<float> cc = G.cc;
    auto cap = Rectangle<float>(rk * 2.0f, rk * 2.0f).withCentre(cc);
    {   /* the crown: the skirt's flat top round the cap, its edge notched where each flute ends */
        Path cr = big ? serrated(cc, rk * 1.2f, teeth, 0.08f) : serrated(cc, rk * 1.28f, teeth, 0.13f, 10.0f);
        ColourGradient cg(Colour(0xff47484c), cc.x - rk, cc.y - rk, Colour(0xff222326), cc.x + rk, cc.y + rk, false);
        g.setGradientFill(cg);
        g.fillPath(cr);
        g.setColour(Colours::black.withAlpha(0.55f));
        g.strokePath(cr, PathStrokeType(jmax(0.5f, rk * 0.025f)));
    }
    g.setColour(Colour(0xff0c0c0e));                   /* the seat it sits in */
    g.fillEllipse(cap.expanded(rk * 0.03f));
    {
        ColourGradient cg(Colour(0xff9fa1a4), cc.x - rk * 0.6f, cc.y - rk * 0.7f, Colour(0xff7e8083), cc.x + rk * 0.7f, cc.y + rk * 0.8f, false);
        g.setGradientFill(cg);
        g.fillEllipse(cap);
        g.setColour(Colours::white.withAlpha(0.09f));  /* its chamfered edge, a shade lighter */
        g.drawEllipse(cap.reduced(rk * 0.05f), jmax(0.6f, rk * 0.07f));
    }
    {
        Path in;
        in.addCentredArc(cc.x, cc.y, rk * 0.96f, rk * 0.96f, 0.0f, -2.9f, -0.1f, true);
        g.setColour(Colours::black.withAlpha(0.22f));
        g.strokePath(in, PathStrokeType(jmax(0.7f, rk * 0.07f)));
        Path lo;
        lo.addCentredArc(cc.x, cc.y, rk * 0.97f, rk * 0.97f, 0.0f, 0.5f, 2.6f, true);
        g.setColour(Colours::white.withAlpha(0.18f));
        g.strokePath(lo, PathStrokeType(jmax(0.6f, rk * 0.04f)));
    }
    g.setColour(Colours::black.withAlpha(0.55f));
    g.drawEllipse(cap, jmax(0.6f, rk * 0.03f));
}

void drawKnobPointer(juce::Graphics &g, juce::Rectangle<float> r, float pos, KnobKind kind)
{
    using namespace juce;
    if (kind == KnobKind::encoder)
        return;                                        /* (an encoder has no line: it turns for ever) */
    const float d = jmin(r.getWidth(), r.getHeight());
    const KGeo G = knobGeo(r, kind);
    const float ang = A0 + jlimit(0.0f, 1.0f, pos) * (A1 - A0);
    /* the grey line moulded down the skirt: from the cap's edge across the crown and down the skirt */
    const float ws = jmax(1.5f, d * (G.big ? 0.03f : 0.04f));
    auto stripe = [&](Point<float> a0, Point<float> a1) {
        g.setColour(Colours::black.withAlpha(0.5f));
        g.drawLine(Line<float>(a0, a1), ws + jmax(0.8f, d * 0.016f));
        g.setColour(Colour(0xffa4a6a9));
        g.drawLine({a0, a1}, ws);
    };
    if (G.big)   /* (on CUTOFF it runs on down the knob's side, out across the bell) */
        stripe(G.cc.getPointOnCircumference(G.rk * 0.97f, ang), G.cc.getPointOnCircumference(G.rb * 0.86f, ang));
    else
        stripe(G.cc.getPointOnCircumference(G.rk * 0.97f, ang), G.cs.getPointOnCircumference(G.rs * 0.96f, ang));
    /* and its ridge across the cap, from near the middle to the edge: same grey, a soft shadow below it */
    auto q0 = G.cc.getPointOnCircumference(G.rk * (G.big ? 0.38f : 0.12f), ang), q1 = G.cc.getPointOnCircumference(G.rk * 1.0f, ang);
    const float w = jmax(1.3f, d * (G.big ? 0.028f : 0.04f));
    g.setColour(Colours::black.withAlpha(0.30f));
    g.drawLine(Line<float>(q0.translated(0.5f, 0.9f), q1.translated(0.5f, 0.9f)), w);
    g.setColour(Colour(0xffa2a4a7));
    g.drawLine({q0, q1}, w);
    g.setColour(Colours::white.withAlpha(0.22f));
    g.drawLine(Line<float>(q0.translated(-0.3f, -0.4f), q1.translated(-0.3f, -0.4f)), w * 0.35f);
}

/* ---------------------------------------------------------------------------- the button --- */
/* a Take 5 key: soft-touch rubber in a hole in the panel; lit, red light glows through it */
void drawButton(juce::Graphics &g, juce::Rectangle<float> r, bool lit, bool down, bool over)
{
    using namespace juce;
    /* the Take 5's key: a square soft-touch cap with a fine grid of dimples, lit from inside (cyan) */
    const float rad = jmin(r.getWidth(), r.getHeight()) * 0.16f + 1.0f;
    const Colour cy = col::cyan;
    if (lit) {                                         /* its light spilling onto the panel round it */
        auto c = r.getCentre();
        float rr = jmax(r.getWidth(), r.getHeight());
        ColourGradient halo(cy.withAlpha(0.55f), c.x, c.y, cy.withAlpha(0.0f), c.x + rr * 1.15f, c.y, true);
        halo.addColour(0.30, cy.withAlpha(0.30f));
        halo.addColour(0.60, cy.withAlpha(0.08f));
        g.setGradientFill(halo);
        g.fillEllipse(Rectangle<float>(rr * 2.3f, rr * 1.85f).withCentre(c));   /* (inside the key's component: no clipped edge) */
    }
    /* the hole: a dark gap, its lower lip catching the light (lit: the gap glows a little) */
    auto hole = r.expanded(2.0f);
    g.setColour(Colours::white.withAlpha(0.06f));
    g.fillRoundedRectangle(hole.translated(0.0f, 1.0f), rad + 1.8f);
    g.setColour(lit ? Colour(0xff3d0a06) : Colour(0xff030303));
    g.fillRoundedRectangle(hole, rad + 1.8f);
    /* the cap: raised, its sides below its face */
    auto key = r.translated(0.0f, down ? 0.9f : 0.0f);
    auto face = key.withTrimmedBottom(down ? 1.2f : 2.4f).reduced(0.6f, 0.0f);
    g.setGradientFill(ColourGradient(lit ? Colour(0xff84200d) : Colour(0xff1b1c1f), key.getX(), key.getY(),
                                     lit ? Colour(0xff3b0703) : Colour(0xff09090a), key.getX(), key.getBottom(), false));
    g.fillRoundedRectangle(key, rad);
    if (lit) {                                         /* the light inside: brightest at the middle, deeper to the edges */
        ColourGradient cg(Colour(0xfffff0e6), face.getCentreX(), face.getCentreY() - face.getHeight() * 0.06f, Colour(0xff9a1a0a),
                          face.getRight() + face.getWidth() * 0.08f, face.getBottom(), true);
        cg.addColour(0.22, Colour(0xffffb39a));
        cg.addColour(0.55, cy);
        cg.addColour(0.85, Colour(0xffd8341a));
        g.setGradientFill(cg);
    } else {
        ColourGradient cg(Colour(0xff3c3e43), face.getX(), face.getY(), Colour(0xff222326), face.getX(), face.getBottom(), false);
        cg.addColour(0.18, Colour(0xff34363a));
        g.setGradientFill(cg);
    }
    g.fillRoundedRectangle(face, rad);
    {   /* the dimple grid: small square pits in rows, each with a dark upper and a light lower edge (lit: the light
           shows brighter through the thin floor of each pit) */
        Graphics::ScopedSaveState ss(g);
        Path clip;
        clip.addRoundedRectangle(face.reduced(1.4f), rad * 0.8f);
        g.reduceClipRegion(clip);
        const float pitch = jmax(2.2f, face.getWidth() / 9.0f), d = pitch * 0.5f;
        const int nx = (int)(face.getWidth() / pitch), ny = (int)(face.getHeight() / pitch);
        const float ox = face.getCentreX() - (float)(nx - 1) * pitch * 0.5f, oy = face.getCentreY() - (float)(ny - 1) * pitch * 0.5f;
        for (int yi = 0; yi < ny; yi++)
            for (int xi = 0; xi < nx; xi++) {
                float x = ox + (float)xi * pitch - d * 0.5f, y = oy + (float)yi * pitch - d * 0.5f;
                if (lit) {
                    g.setColour(Colours::white.withAlpha(0.32f));
                    g.fillRect(x, y + d * 0.5f, d, d * 0.5f);
                    g.setColour(Colour(0xff5a0f06).withAlpha(0.40f));
                    g.fillRect(x, y, d, d * 0.4f);
                } else {
                    g.setColour(Colours::black.withAlpha(0.55f));
                    g.fillRect(x, y, d, d * 0.55f);
                    g.setColour(Colours::white.withAlpha(0.10f));
                    g.fillRect(x, y + d * 0.6f, d, d * 0.4f);
                }
            }
        Random rnd(1234);                              /* (and the soft-touch grain over it) */
        int n = (int)(face.getWidth() * face.getHeight() * 0.25f);
        for (int i = 0; i < n; i++) {
            float x = face.getX() + rnd.nextFloat() * face.getWidth(), y = face.getY() + rnd.nextFloat() * face.getHeight();
            g.setColour(rnd.nextBool() ? Colours::white.withAlpha(lit ? 0.08f : 0.035f) : Colours::black.withAlpha(lit ? 0.06f : 0.12f));
            g.fillRect(x, y, 0.7f, 0.7f);
        }
    }
    /* the bevel: the top edge lit, a soft sheen along the top */
    g.setColour(Colours::white.withAlpha(lit ? 0.55f : 0.18f));
    g.drawLine(face.getX() + rad, face.getY() + 0.7f, face.getRight() - rad, face.getY() + 0.7f, 1.0f);
    g.setColour(Colours::white.withAlpha(lit ? 0.20f : 0.06f));
    g.drawLine(face.getX() + 0.8f, face.getY() + rad, face.getX() + 0.8f, face.getBottom() - rad, 0.8f);
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(lit ? 0.18f : 0.07f), face.getX(), face.getY(),
                                     Colours::transparentWhite, face.getX(), face.getY() + face.getHeight() * 0.42f, false));
    g.fillRoundedRectangle(face.reduced(1.2f).withHeight(face.getHeight() * 0.42f), rad * 0.8f);
    g.setColour(lit ? Colour(0xff2e0702).withAlpha(0.7f) : Colours::black.withAlpha(0.55f));
    g.drawRoundedRectangle(key, rad, 0.8f);
    if (over && !down) {
        g.setColour(Colours::white.withAlpha(0.06f));
        g.fillRoundedRectangle(face, rad);
    }
}

void drawLed(juce::Graphics &g, juce::Point<float> c, float s, float level)
{
    using namespace juce;
    level = jlimit(0.0f, 1.0f, level);
    const float rr = s * 0.5f;
    if (level > 0.02f) {
        g.setGradientFill(ColourGradient(col::cyan.withAlpha(0.62f * level), c.x, c.y, Colours::transparentBlack, c.x + s * 2.4f, c.y, true));
        g.fillEllipse(Rectangle<float>(s * 4.8f, s * 4.8f).withCentre(c));
    }
    g.setColour(Colours::black.withAlpha(0.75f));
    g.fillEllipse(Rectangle<float>(rr * 2.5f, rr * 2.5f).withCentre(c.translated(0.2f, 0.5f)));
    ColourGradient cg(Colour(0xff3b1612).interpolatedWith(Colour(0xffffe6dc), level), c.x - rr * 0.3f, c.y - rr * 0.35f,
                      Colour(0xff170806).interpolatedWith(Colour(0xffe8361c), level), c.x + rr, c.y + rr, true);
    g.setGradientFill(cg);
    g.fillEllipse(Rectangle<float>(rr * 2.0f, rr * 2.0f).withCentre(c));
    g.setColour(Colours::white.withAlpha(0.35f + 0.3f * level));
    g.fillEllipse(Rectangle<float>(rr * 0.6f, rr * 0.45f).withCentre(c.translated(-rr * 0.32f, -rr * 0.38f)));
}

/* ------------------------------------------------------------------------- seven segments --- */
void drawSevenSeg(juce::Graphics &g, juce::Rectangle<float> r, const juce::String &text, const bool dots[3])
{
    using namespace juce;
    g.setColour(Colour(0xff0a0303));
    g.fillRoundedRectangle(r, 2.5f);
    g.setGradientFill(ColourGradient(Colour(0x30ff2010), r.getCentreX(), r.getCentreY(), Colour(0x00ff2010), r.getRight(), r.getCentreY(), true));
    g.fillRoundedRectangle(r, 2.5f);
    g.setColour(Colours::black);
    g.drawRoundedRectangle(r, 2.5f, 1.0f);
    /* a..g of each digit; the digits drawn slanted a little */
    static const uint8_t SEG[16] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f, 0x77, 0x7c, 0x39, 0x5e, 0x79, 0x71};
    auto in = r.reduced(r.getWidth() * 0.08f, r.getHeight() * 0.16f);
    float dw = in.getWidth() / 3.0f, h = in.getHeight(), w = dw * 0.62f, t = jmax(1.6f, h * 0.11f);
    for (int k = 0; k < 3; k++) {
        juce_wchar ch = k < text.length() ? text[k] : ' ';
        uint8_t m = 0;
        if (ch >= '0' && ch <= '9')
            m = SEG[ch - '0'];
        else if (ch == 'U' || ch == 'u')
            m = 0x3e;
        else if (ch == 'F')
            m = 0x71;
        else if (ch == 'P')
            m = 0x73;
        else if (ch == '-')
            m = 0x40;
        else if (ch == 'b')
            m = 0x7c;
        float x0 = in.getX() + dw * (float)k + (dw - w) * 0.3f, y0 = in.getY();
        auto seg = [&](int i, float ax, float ay, float bx, float by) {
            bool on = (m >> i) & 1;
            Path p;
            float sl = 0.08f;
            Point<float> a(x0 + ax * w - ay * h * sl + h * sl, y0 + ay * h), b(x0 + bx * w - by * h * sl + h * sl, y0 + by * h);
            p.startNewSubPath(a);
            p.lineTo(b);
            g.setColour(on ? Colour(0xffff3018) : Colour(0xff2a0805));
            g.strokePath(p, PathStrokeType(t, PathStrokeType::mitered, PathStrokeType::rounded));
            if (on) {
                g.setColour(Colour(0x60ff6040));
                g.strokePath(p, PathStrokeType(t * 2.2f, PathStrokeType::mitered, PathStrokeType::rounded));
                g.setColour(Colour(0xffff6a48));
                g.strokePath(p, PathStrokeType(t * 0.45f, PathStrokeType::mitered, PathStrokeType::rounded));
            }
        };
        const float e = 0.1f;
        seg(0, e, 0.0f, 1.0f - e, 0.0f);
        seg(1, 1.0f, e, 1.0f, 0.5f - e * 0.6f);
        seg(2, 1.0f, 0.5f + e * 0.6f, 1.0f, 1.0f - e);
        seg(3, e, 1.0f, 1.0f - e, 1.0f);
        seg(4, 0.0f, 0.5f + e * 0.6f, 0.0f, 1.0f - e);
        seg(5, 0.0f, e, 0.0f, 0.5f - e * 0.6f);
        seg(6, e, 0.5f, 1.0f - e, 0.5f);
        bool dt = dots && dots[k];
        g.setColour(dt ? Colour(0xffff3a20) : Colour(0xff2a0805));
        g.fillEllipse(Rectangle<float>(t * 1.15f, t * 1.15f).withCentre({x0 + w + t * 1.4f, y0 + h}));
    }
}

/* ------------------------------------------------------------------------------- legends --- */
void drawLegend(juce::Graphics &g, const juce::String &t, juce::Rectangle<float> r, float size, juce::Justification j, juce::Colour c)
{
    g.setColour(c);
    const float h = legendSize(size);
    g.setFont(font(Face::title, h).withExtraKerningFactor(0.03f));
    /* (the box grown with the print, around its middle, so the legend stays where it was) */
    auto box = r.withSizeKeepingCentre(r.getWidth(), juce::jmax(r.getHeight(), h * 1.15f));
    g.drawFittedText(t, box.toNearestInt(), j, 2, 0.75f);
}

void drawWide(juce::Graphics &g, const juce::String &t, juce::Rectangle<float> r, float height, float stretch, juce::Colour c,
              juce::Justification j)
{
    using namespace juce;
    GlyphArrangement ga;
    ga.addLineOfText(font(Face::logo, height).withExtraKerningFactor(0.04f), t, 0.0f, 0.0f);
    Path p;
    ga.createPath(p);
    auto b = p.getBounds();
    float w = b.getWidth() * stretch, h = b.getHeight();
    float x = j.testFlags(Justification::left) ? r.getX() : j.testFlags(Justification::right) ? r.getRight() - w : r.getCentreX() - w * 0.5f;
    float y = r.getCentreY() - h * 0.5f;
    p.applyTransform(AffineTransform::translation(-b.getX(), -b.getY()).scaled(stretch, 1.0f).translated(x, y));
    g.setColour(c);
    g.fillPath(p);
}

void drawSection(juce::Graphics &g, juce::Rectangle<float> r, const juce::String &title)
{
    using namespace juce;
    auto f = font(Face::title, 17.0f).withExtraKerningFactor(0.06f);
    float tw = textWidth(f, title), cx = r.getCentreX(), gl = cx - tw * 0.5f - 9.0f, gr = cx + tw * 0.5f + 9.0f, rad = 9.0f;
    Path p;
    p.startNewSubPath(gr, r.getY());
    p.lineTo(r.getRight() - rad, r.getY());
    p.quadraticTo(r.getRight(), r.getY(), r.getRight(), r.getY() + rad);
    p.lineTo(r.getRight(), r.getBottom() - rad);
    p.quadraticTo(r.getRight(), r.getBottom(), r.getRight() - rad, r.getBottom());
    p.lineTo(r.getX() + rad, r.getBottom());
    p.quadraticTo(r.getX(), r.getBottom(), r.getX(), r.getBottom() - rad);
    p.lineTo(r.getX(), r.getY() + rad);
    p.quadraticTo(r.getX(), r.getY(), r.getX() + rad, r.getY());
    if (title.isNotEmpty())
        p.lineTo(gl, r.getY());
    else
        p.closeSubPath();
    g.setColour(col::line.withAlpha(0.9f));
    g.strokePath(p, PathStrokeType(1.5f));
    if (title.isNotEmpty()) {
        g.setColour(col::legend);
        g.setFont(f);
        g.drawText(title, Rectangle<float>(gl, r.getY() - 11.0f, gr - gl, 22.0f), Justification::centred, false);
    }
}

/* ---------------------------------------------------------------------------------- the coat --- */
/* The finish: a powder coat, a dense, even field of tiny round bumps lit from the upper left (a bright crown, a dark
 * foot), the pigment's grain between them: at arm's length soft matte metal, close up a fine pebbling. Made at the
 * pixel density it is shown at, kept per density, tiling seamlessly. */
static juce::Image makeCoat(float sc, float strength)
{
    using namespace juce;
    const int T = 512;
    std::vector<float> h((size_t)(T * T), 0.0f);
    Random rnd(7719);
    const float spacing = jmax(1.6f, 1.05f * sc);
    const int n = (int)((float)T / spacing);
    const float cell = (float)T / (float)n;
    for (int gy = 0; gy < n; gy++)
        for (int gx = 0; gx < n; gx++) {
            float cx = ((float)gx + 0.2f + 0.6f * rnd.nextFloat()) * cell, cy = ((float)gy + 0.2f + 0.6f * rnd.nextFloat()) * cell;
            float rad = cell * (0.42f + 0.18f * rnd.nextFloat()), amp = 0.7f + 0.5f * rnd.nextFloat();
            int x0 = (int)std::floor(cx - rad * 1.8f), x1 = (int)std::ceil(cx + rad * 1.8f);
            int y0 = (int)std::floor(cy - rad * 1.8f), y1 = (int)std::ceil(cy + rad * 1.8f);
            for (int y = y0; y <= y1; y++)
                for (int x = x0; x <= x1; x++) {
                    float dx = ((float)x - cx) / rad, dy = ((float)y - cy) / rad, e = dx * dx + dy * dy;
                    if (e < 3.2f)
                        h[(size_t)(((y % T + T) % T) * T + ((x % T + T) % T))] += amp * std::exp(-e);
                }
        }
    Image im = swtd::picture(Image::ARGB, T, T, true);
    Image::BitmapData bd(im, Image::BitmapData::writeOnly);
    const float LX = -0.55f, LY = -0.68f, LZ = 0.48f, ln = std::sqrt(LX * LX + LY * LY + LZ * LZ);
    const float lx = LX / ln, ly = LY / ln, lz = LZ / ln, k = 0.9f;
    const float soft = jlimit(0.55f, 1.0f, sc * 0.5f) * strength;
    for (int y = 0; y < T; y++)
        for (int x = 0; x < T; x++) {
            float dx = h[(size_t)(y * T + (x + 1) % T)] - h[(size_t)(y * T + (x + T - 1) % T)];
            float dy = h[(size_t)(((y + 1) % T) * T + x)] - h[(size_t)(((y + T - 1) % T) * T + x)];
            float nx = -dx * k, ny = -dy * k, nl = std::sqrt(nx * nx + ny * ny + 1.0f);
            float v = (nx * lx + ny * ly + lz) / nl - lz + (rnd.nextFloat() - 0.5f) * 0.05f;
            Colour c = v > 0.0f ? Colour(0xffe8e6e0).withAlpha(soft * jmin(0.08f, v * 0.22f)) : Colours::black.withAlpha(soft * jmin(0.42f, -v * 0.75f));
            bd.setPixelColour(x, y, c);
        }
    return im;
}

static void coat(juce::Graphics &g, juce::Rectangle<float> r, float sc, int which, const juce::Path *clip = nullptr)
{
    using namespace juce;
    auto &cache = get().coat[which];
    int key = jlimit(4, 32, (int)std::lround(sc * 4.0f));
    auto it = cache.find(key);
    if (it == cache.end())
        it = cache.emplace(key, makeCoat((float)key / 4.0f, which ? 0.8f : 1.0f)).first;
    Graphics::ScopedSaveState ss(g);
    if (clip)
        g.reduceClipRegion(*clip);
    else
        g.reduceClipRegion(r.toNearestInt());
    float k = 4.0f / (float)key;
    g.setFillType(FillType(it->second, AffineTransform::scale(k).translated(r.getX(), r.getY())));
    g.fillRect(r);
}

void drawPanelFace(juce::Graphics &g, juce::Rectangle<float> r, float sc)
{
    using namespace juce;
    g.setColour(col::panel);
    g.fillRect(r);
    Random rnd(1923);                                  /* (the coat a little thicker and thinner in soft patches) */
    for (int i = 0; i < (int)(r.getWidth() * r.getHeight() / 30000.0f); i++) {
        float x = r.getX() + rnd.nextFloat() * r.getWidth(), y = r.getY() + rnd.nextFloat() * r.getHeight();
        float s = 40.0f + rnd.nextFloat() * 180.0f;
        Colour c = rnd.nextFloat() < 0.5f ? col::panel.brighter(0.35f) : col::panel.darker(0.4f);
        g.setGradientFill(ColourGradient(c.withAlpha(0.10f), x, y, c.withAlpha(0.0f), x + s, y, true));
        g.fillEllipse(x - s, y - s, s * 2.0f, s * 2.0f);
    }
    coat(g, r, sc, 0);
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.045f), r.getX(), r.getY(), Colours::black.withAlpha(0.15f), r.getRight(),
                                     r.getBottom(), false));
    g.fillRect(r);
    ColourGradient sheen(Colours::white.withAlpha(0.0f), r.getX(), r.getY() + r.getHeight() * 0.1f, Colours::white.withAlpha(0.0f),
                         r.getRight(), r.getBottom(), false);
    sheen.addColour(0.40, Colours::white.withAlpha(0.03f));
    g.setGradientFill(sheen);
    g.fillRect(r);
}

void drawPlate(juce::Graphics &g, juce::Rectangle<float> r, float radius, float sc)
{
    using namespace juce;
    Path p;
    p.addRoundedRectangle(r, radius);
    g.setColour(Colours::black.withAlpha(0.28f));       /* (printed thick: the faintest edge) */
    g.strokePath(p, PathStrokeType(1.6f), AffineTransform::translation(0.5f, 1.0f));
    g.setGradientFill(ColourGradient(col::plate.brighter(0.08f), r.getX(), r.getY(), col::plateDark, r.getX() + r.getWidth() * 0.3f, r.getBottom(), false));
    g.fillPath(p);
    coat(g, r, sc, 1, &p);
    ColourGradient sh(Colours::white.withAlpha(0.06f), r.getX(), r.getY(), Colours::black.withAlpha(0.10f), r.getRight(), r.getBottom(), false);
    g.setGradientFill(sh);
    g.fillPath(p);
    g.setColour(Colours::white.withAlpha(0.10f));
    g.strokePath(p, PathStrokeType(0.8f));
}

void drawEndCap(juce::Graphics &g, juce::Rectangle<float> r, bool left)
{
    using namespace juce;
    /* black anodized aluminium, brushed along its length, its chamfers catching the light */
    g.setGradientFill(ColourGradient(Colour(0xff1b1c1e), r.getX(), 0.0f, Colour(0xff0b0b0c), r.getRight(), 0.0f, false));
    g.fillRect(r);
    Random rnd(left ? 17 : 29);
    for (int i = 0; i < (int)(r.getWidth() * 3.0f); i++) {
        float x = r.getX() + rnd.nextFloat() * r.getWidth();
        g.setColour((rnd.nextBool() ? Colours::white : Colours::black).withAlpha(0.025f + 0.035f * rnd.nextFloat()));
        g.drawLine(x, r.getY(), x + rnd.nextFloat() * 0.6f - 0.3f, r.getBottom(), 0.6f);
    }
    float ix = left ? r.getRight() - 3.0f : r.getX() + 1.0f;
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.22f), ix, 0.0f, Colours::white.withAlpha(0.0f), ix + (left ? -6.0f : 6.0f), 0.0f, false));
    g.fillRect(left ? Rectangle<float>(r.getRight() - 8.0f, r.getY(), 8.0f, r.getHeight()) : Rectangle<float>(r.getX(), r.getY(), 8.0f, r.getHeight()));
    float ox = left ? r.getX() : r.getRight() - 4.0f;
    g.setColour(Colours::white.withAlpha(0.12f));
    g.fillRect(ox, r.getY(), 1.2f, r.getHeight());
    for (float y : {r.getY() + 28.0f, r.getBottom() - 28.0f}) /* two hex screws, as the module's */
        for (int k = 0; k < 1; k++) {
            Point<float> c(r.getCentreX(), y);
            g.setColour(Colours::black.withAlpha(0.7f));
            g.fillEllipse(Rectangle<float>(13.0f, 13.0f).withCentre(c.translated(0.4f, 0.8f)));
            g.setGradientFill(ColourGradient(Colour(0xff4a4b4e), c.x - 4.0f, c.y - 4.0f, Colour(0xff111112), c.x + 5.0f, c.y + 5.0f, false));
            g.fillEllipse(Rectangle<float>(12.0f, 12.0f).withCentre(c));
            Path hex;
            for (int s = 0; s < 6; s++) {
                auto q = c.getPointOnCircumference(3.2f, (float)s * MathConstants<float>::pi / 3.0f + 0.3f);
                s ? hex.lineTo(q) : hex.startNewSubPath(q);
            }
            hex.closeSubPath();
            g.setColour(Colour(0xff050505));
            g.fillPath(hex);
        }
}

void drawLip(juce::Graphics &g, juce::Rectangle<float> r)
{
    using namespace juce;
    /* the front extrusion: black anodized, the light along its upper chamfer */
    g.setGradientFill(ColourGradient(Colour(0xff1d1e20), 0.0f, r.getY(), Colour(0xff0c0c0d), 0.0f, r.getBottom(), false));
    g.fillRect(r);
    Random rnd(53);
    for (int i = 0; i < (int)(r.getHeight() * 5.0f); i++) {
        float y = r.getY() + rnd.nextFloat() * r.getHeight();
        g.setColour((rnd.nextBool() ? Colours::white : Colours::black).withAlpha(0.02f + 0.03f * rnd.nextFloat()));
        g.drawLine(r.getX(), y, r.getRight(), y + rnd.nextFloat() - 0.5f, 0.5f);
    }
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.20f), 0.0f, r.getY(), Colours::white.withAlpha(0.0f), 0.0f, r.getY() + 7.0f, false));
    g.fillRect(r.withHeight(7.0f));
    g.setColour(Colours::black);
    g.fillRect(r.withHeight(1.2f));
}

/* A few years of use, over the print: the coat rubbed glossy round the knobs played most, light scuffs, fine
 * scratches, a few chips at the edges, the print worn thin in pin-holes. Gentle: a cared-for instrument. Fixed seeds:
 * the same panel every time. */
void drawWear(juce::Graphics &g, juce::Rectangle<float> r, float px, const std::vector<juce::Point<float>> &played)
{
    using namespace juce;
    Random rnd(4242);
    auto P = [&](float mx, float my) { return Point<float>(r.getX() + mx * r.getWidth(), r.getY() + my * r.getHeight()); };
    for (auto c : played) {
        float rr = 30.0f + rnd.nextFloat() * 8.0f;
        ColourGradient cg(Colours::white.withAlpha(0.0f), c.x, c.y, Colours::white.withAlpha(0.0f), c.x + rr * 1.6f, c.y, true);
        cg.addColour(0.62, Colours::white.withAlpha(0.03f + 0.02f * rnd.nextFloat()));
        g.setGradientFill(cg);
        g.fillEllipse(Rectangle<float>(rr * 3.2f, rr * 3.2f).withCentre(c));
        for (int k = 0; k < 10; k++) {
            float a0 = rnd.nextFloat() * 6.283f, len = 0.3f + rnd.nextFloat() * 1.1f, rad = rr * (0.85f + rnd.nextFloat() * 0.6f);
            Path p;
            p.addCentredArc(c.x, c.y, rad, rad, 0.0f, a0, a0 + len, true);
            g.setColour(Colour(0xffcfccc4).withAlpha(0.04f + 0.06f * rnd.nextFloat()));
            g.strokePath(p, PathStrokeType(px));
        }
    }
    for (int i = 0; i < 9; i++) {
        auto c = P(rnd.nextFloat(), rnd.nextFloat());
        float w = 30.0f + rnd.nextFloat() * 120.0f, h = w * (0.2f + rnd.nextFloat() * 0.3f), ang = rnd.nextFloat() * 3.14f;
        Graphics::ScopedSaveState s(g);
        g.addTransform(AffineTransform::rotation(ang, c.x, c.y));
        float a = 0.02f + 0.035f * rnd.nextFloat();
        g.setGradientFill(ColourGradient(Colour(0xff8a8780).withAlpha(a), c.x, c.y, Colour(0xff8a8780).withAlpha(0.0f), c.x + w * 0.5f, c.y, true));
        g.fillEllipse(c.x - w * 0.5f, c.y - h * 0.5f, w, h);
        for (int k = 0; k < 10; k++) {
            float yy = c.y + (rnd.nextFloat() - 0.5f) * h * 0.8f, xx = c.x + (rnd.nextFloat() - 0.5f) * w * 0.6f;
            g.setColour(Colour(0xff9a968c).withAlpha(a * 0.9f));
            g.drawLine(xx - w * 0.2f, yy, xx + w * 0.2f, yy, px);
        }
    }
    for (int i = 0; i < 90; i++) {                    /* (fewer scratches: a cared-for panel) */
        auto a = P(rnd.nextFloat(), rnd.nextFloat());
        float len = rnd.nextFloat() < 0.85f ? 4.0f + rnd.nextFloat() * 30.0f : 30.0f + rnd.nextFloat() * 120.0f;
        float ang = rnd.nextFloat() < 0.6f ? -0.3f + rnd.nextFloat() * 0.6f : rnd.nextFloat() * 3.14f;
        auto b = a + Point<float>(std::cos(ang), std::sin(ang)) * len;
        Path p;
        p.startNewSubPath(a);
        p.quadraticTo((a + b) * 0.5f + Point<float>(rnd.nextFloat() - 0.5f, rnd.nextFloat() - 0.5f) * len * 0.15f, b);
        float w = px * (1.0f + rnd.nextFloat() * 0.6f);
        PathStrokeType st(w, PathStrokeType::curved, PathStrokeType::rounded);
        g.setColour(Colours::black.withAlpha(0.16f));
        g.strokePath(p, st, AffineTransform::translation(w * 0.7f, w * 0.7f));
        g.setColour(Colour(0xffc4c1b8).withAlpha(len > 50.0f ? 0.03f + 0.035f * rnd.nextFloat() : 0.045f + 0.09f * rnd.nextFloat()));
        g.strokePath(p, st);
    }
    for (int i = 0; i < 7; i++) {
        float t = rnd.nextFloat();
        int side = rnd.nextInt(2);
        Point<float> c = side == 0 ? P(t, 0.0f) : P(t, 1.0f);
        c.y += (side == 0 ? 1.0f : -1.0f) * rnd.nextFloat() * 3.0f;
        Path chip;
        int n = 7 + rnd.nextInt(4);
        float s = 0.8f + rnd.nextFloat() * rnd.nextFloat() * 3.5f;
        for (int k = 0; k < n; k++) {
            float a = (float)k / (float)n * 6.283f;
            auto q = c + Point<float>(std::cos(a), std::sin(a)) * s * (0.45f + rnd.nextFloat() * 0.7f);
            k ? chip.lineTo(q) : chip.startNewSubPath(q);
        }
        chip.closeSubPath();
        g.setColour(Colours::black.withAlpha(0.5f));
        g.strokePath(chip, PathStrokeType(px * 1.4f));
        g.setGradientFill(ColourGradient(Colour(0xffc8c9c4), c.x - s, c.y - s, Colour(0xff626360), c.x + s, c.y + s, false));
        g.fillPath(chip);
    }
    const int n = (int)(r.getWidth() * r.getHeight() * 0.002f / jmax(0.25f, px));
    for (int i = 0; i < n; i++) {
        auto c = P(rnd.nextFloat(), rnd.nextFloat());
        float s = px * (0.8f + rnd.nextFloat() * 1.4f);
        g.setColour(Colour(0xff2a2b2e).withAlpha(0.4f + 0.5f * rnd.nextFloat()));
        g.fillEllipse(c.x, c.y, s, s * (0.6f + rnd.nextFloat() * 0.8f));
    }
}

void drawScrew(juce::Graphics &g, juce::Point<float> c, float rr)
{
    using namespace juce;
    Random rnd((int64)(c.x * 13.0f + c.y * 7.0f));
    g.setColour(Colours::black.withAlpha(0.6f));
    g.fillEllipse(Rectangle<float>(rr * 2.3f, rr * 2.3f).withCentre(c.translated(0.4f, 0.7f)));
    ColourGradient hg(Colour(0xff6a6b6e), c.x - rr * 0.5f, c.y - rr * 0.6f, Colour(0xff141416), c.x + rr, c.y + rr, true);
    hg.addColour(0.35, Colour(0xff3a3b3e));
    g.setGradientFill(hg);
    g.fillEllipse(Rectangle<float>(rr * 2.0f, rr * 2.0f).withCentre(c));
    float a = 0.4f + rnd.nextFloat();
    Path p;                                            /* a hex socket */
    for (int s = 0; s < 6; s++) {
        auto q = Point<float>(0.0f, 0.0f).getPointOnCircumference(rr * 0.48f, (float)s * MathConstants<float>::pi / 3.0f);
        s ? p.lineTo(q) : p.startNewSubPath(q);
    }
    p.closeSubPath();
    g.setColour(Colour(0xff060606));
    g.fillPath(p, AffineTransform::rotation(a).translated(c));
    g.setColour(Colours::white.withAlpha(0.15f));
    g.strokePath(p, PathStrokeType(rr * 0.06f), AffineTransform::rotation(a).translated(c.translated(rr * 0.05f, rr * 0.08f)));
}

void drawTag(juce::Graphics &g, juce::Rectangle<float> r, juce::Colour c)
{
    const juce::Image &tag = get().tag;
    if (tag.isNull())
        return;
    auto fit = juce::RectanglePlacement(juce::RectanglePlacement::centred).appliedTo(tag.getBounds().toFloat(), r);
    g.setColour(c);
    g.drawImage(tag, fit, juce::RectanglePlacement::stretchToFit, true);
}

static std::vector<float> hmCoatHeight(float sc, juce::Random &rnd)
{
    using namespace juce;
    const int T = 512;
    std::vector<float> h((size_t)(T * T), 0.0f);
    const float spacing = jmax(1.6f, 1.05f * sc);
    const int n = (int)((float)T / spacing);
    const float cell = (float)T / (float)n;
    for (int gy = 0; gy < n; gy++)
        for (int gx = 0; gx < n; gx++) {
            float cx = ((float)gx + 0.2f + 0.6f * rnd.nextFloat()) * cell, cy = ((float)gy + 0.2f + 0.6f * rnd.nextFloat()) * cell;
            float rad = cell * (0.42f + 0.18f * rnd.nextFloat()), amp = 0.7f + 0.5f * rnd.nextFloat();
            int x0 = (int)std::floor(cx - rad * 1.8f), x1 = (int)std::ceil(cx + rad * 1.8f);
            int y0 = (int)std::floor(cy - rad * 1.8f), y1 = (int)std::ceil(cy + rad * 1.8f);
            for (int y = y0; y <= y1; y++)
                for (int x = x0; x <= x1; x++) {
                    float dx = ((float)x - cx) / rad, dy = ((float)y - cy) / rad, e = dx * dx + dy * dy;
                    if (e < 3.2f)
                        h[(size_t)(((y % T + T) % T) * T + ((x % T + T) % T))] += amp * std::exp(-e);
                }
        }
    return h;
}

static juce::Image hmMakeCoat(float sc)
{
    using namespace juce;
    const int T = 512;
    Random rnd(7719);
    auto h = hmCoatHeight(sc, rnd);
    Image im = swtd::picture(Image::ARGB, T, T, true);
    Image::BitmapData bd(im, Image::BitmapData::writeOnly);
    const float LX = -0.55f, LY = -0.68f, LZ = 0.48f, ln = std::sqrt(LX * LX + LY * LY + LZ * LZ);
    const float lx = LX / ln, ly = LY / ln, lz = LZ / ln, k = 0.9f;
    const float soft = jlimit(0.55f, 1.0f, sc * 0.5f);   /* (at one pixel a unit the bumps are pixels: quieter) */
    for (int y = 0; y < T; y++)
        for (int x = 0; x < T; x++) {
            float dx = h[(size_t)(y * T + (x + 1) % T)] - h[(size_t)(y * T + (x + T - 1) % T)];
            float dy = h[(size_t)(((y + 1) % T) * T + x)] - h[(size_t)(((y + T - 1) % T) * T + x)];
            float nx = -dx * k, ny = -dy * k, nl = std::sqrt(nx * nx + ny * ny + 1.0f);
            float v = (nx * lx + ny * ly + lz) / nl - lz + (rnd.nextFloat() - 0.5f) * 0.05f;
            /* (a fine satin coat: the grain felt more than seen - never a crinkle or a stone) */
            Colour c = v > 0.0f ? Colour(0xffe8e6e0).withAlpha(soft * jmin(0.04f, v * 0.11f)) : Colours::black.withAlpha(soft * jmin(0.28f, -v * 0.5f));
            bd.setPixelColour(x, y, c);
        }
    return im;
}

/* the studio lamp mirrored in the powder coat, worked out per pixel of the sheet at the coat tile's own density (so
 * every bump of the coat is the bump that catches it): the lamp a soft box up to the left, a little above the panel;
 * the eye in front of it at a desk's distance. Each point mirrors the way between the two (its half vector); the
 * coat's satin top blurs the box into a broad soft patch (a wide lobe), and inside it the crowns of the coat's bumps
 * turned to that way catch more of it than the hollows - the structure shows in the light, as on a real coat.
 * Dielectric: the reflection is the lamp's own white, not the coat's colour. Premultiplied white, over the coat */
static juce::Image hmMakeGlint(float tileSc, int W, int H)
{
    using namespace juce;
    const int T = 512;
    Random rnd(7719);
    auto h = hmCoatHeight(tileSc, rnd);
    std::vector<float> nxs((size_t)(T * T)), nys((size_t)(T * T));
    const float k = 0.9f;
    for (int y = 0; y < T; y++)
        for (int x = 0; x < T; x++) {
            nxs[(size_t)(y * T + x)] = -(h[(size_t)(y * T + (x + 1) % T)] - h[(size_t)(y * T + (x + T - 1) % T)]) * k;
            nys[(size_t)(y * T + x)] = -(h[(size_t)(((y + 1) % T) * T + x)] - h[(size_t)(((y + T - 1) % T) * T + x)]) * k;
        }
    Image im = swtd::picture(Image::ARGB, W, H, true);
    Image::BitmapData bd(im, Image::BitmapData::writeOnly);
    const float Wf = (float)W, Hf = (float)H;
    /* (the lamp: up left, a little in front, about half the sheet's width above it; the eye: in front, above the
     *  middle, a panel's width and a half away - all in the sheet's own pixels) */
    const float D = 1.5f * Wf, Ex = 0.5f * Wf, Ey = 0.5f * Hf + D * 0.36f, Ez = D;
    /* (the lamp placed where the flat sheet mirrors it at the left side, by the logo: P mirrored about the sheet along
     *  the eye's line, a third of the way to the eye's height) */
    const float Px = 0.11f * Wf, Py = 0.36f * Hf, t = 0.36f;
    const float Lx = Px - t * (Ex - Px), Ly = Py - t * (Ey - Py), Lz = t * Ez;
    auto nrm3 = [](float &x, float &y, float &z) { float l = std::sqrt(x * x + y * y + z * z); x /= l; y /= l; z /= l; };
    const int nThreads = jlimit(1, 8, (int)std::thread::hardware_concurrency());
    std::vector<std::thread> th;
    for (int t = 0; t < nThreads; t++)
        th.emplace_back([&, t] {
            for (int y = t; y < H; y += nThreads) {
                for (int x = 0; x < W; x++) {
                    float lx = Lx - x, ly = Ly - y, lz = Lz, vx = Ex - x, vy = Ey - y, vz = Ez;
                    nrm3(lx, ly, lz); nrm3(vx, vy, vz);
                    float hx = lx + vx, hy = ly + vy, hz = lz + vz;
                    nrm3(hx, hy, hz);
                    /* the satin top: a broad lobe round the flat sheet's mirror way */
                    float macro = std::pow(jmax(0.0f, hz), 60.0f);
                    if (macro < 0.004f) continue;
                    /* the bumps: their own normals tilt the lobe; crowns towards the half vector brighter */
                    size_t ti = (size_t)((y % T) * T + (x % T));
                    float nx = nxs[ti], ny = nys[ti], nz = 1.0f;
                    nrm3(nx, ny, nz);
                    float nh = jmax(0.0f, nx * hx + ny * hy + nz * hz);
                    float micro = std::pow(nh, 70.0f) / jmax(0.02f, std::pow(hz, 70.0f));   /* (relative to the flat: >1 on a crown) */
                    float fres = 0.04f + 0.96f * std::pow(1.0f - jmax(0.0f, vz), 5.0f);
                    float a = macro * (0.12f + 0.07f * jlimit(0.0f, 2.5f, micro)) * (0.8f + 4.0f * fres);
                    a = jlimit(0.0f, 0.30f, a);
                    if (a < 0.003f) continue;
                    uint8 A = (uint8)(a * 255.0f);
                    auto *p = bd.getPixelPointer(x, y);
                    p[0] = (uint8)(A * 0.98f); p[1] = A; p[2] = A; p[3] = A;   /* (B, G, R, A: the lamp a hair warm) */
                }
            }
        });
    for (auto &t : th) t.join();
    return im;
}


/* the face's coat as HOLYMOLY's (SOLARIS-23's): a dense even field of tiny round bumps lit from the upper left, the
   pigment's grain between them; the studio lamp mirrored in it per pixel, the bumps' crowns catching it */
void drawCoat(juce::Graphics &g, juce::Rectangle<float> r, float sc)
{
    using namespace juce;
    auto &cache = get().hcoat;
    int key = jlimit(4, 32, (int)std::lround(sc * 4.0f));
    auto it = cache.find(key);
    if (it == cache.end())
        it = cache.emplace(key, hmMakeCoat((float)key / 4.0f)).first;
    Graphics::ScopedSaveState ss(g);
    g.reduceClipRegion(r.toNearestInt());
    float k = 4.0f / (float)key;
    g.setFillType(FillType(it->second, AffineTransform::scale(k).translated(r.getX(), r.getY())));
    g.fillRect(r);
    const int W = (int)std::ceil(r.getWidth() / k), H = (int)std::ceil(r.getHeight() / k);
    const juce::int64 gk = ((juce::int64)key << 40) | ((juce::int64)W << 20) | (juce::int64)H;
    auto &gc = get().glint;
    auto gi = gc.find(gk);
    if (gi == gc.end()) {
        gc.clear();
        gi = gc.emplace(gk, hmMakeGlint((float)key / 4.0f, W, H)).first;
    }
    g.drawImageTransformed(gi->second, AffineTransform::scale(k).translated(r.getX(), r.getY()));
}

void drawLogo(juce::Graphics &g, juce::Rectangle<float> r, juce::Colour c)
{
    using namespace juce;
    juce::ignoreUnused(c);
    /* "BRUTKASTEN" as an 80s synth's name plate with Blade Runner ambitions: Krona One, wide and heavy, a
       sunset in it (pale gold at the top, amber, a burnt orange at the foot), its lower half cut by bands that grow
       towards the foot, the way the decade striped its chrome; a warm glow round it on the black lip */
    Font f(FontOptions(get().name).withHeight(100.0f));
    GlyphArrangement ga;
    ga.addLineOfText(f.withExtraKerningFactor(0.06f), String::fromUTF8("OBERB\xc3\x9cRGERMEISTER"), 0.0f, 0.0f);
    Path all;
    ga.createPath(all);
    auto b = all.getBounds();
    const float sc = jmin(r.getWidth() / b.getWidth(), r.getHeight() / b.getHeight());
    const float w = b.getWidth() * sc, h = b.getHeight() * sc;
    all.applyTransform(AffineTransform::translation(-b.getX(), -b.getY()).scaled(sc).translated(r.getRight() - w, r.getCentreY() - h * 0.5f));
    auto bb = all.getBounds();
    /* the glow */
    for (auto [wd, a] : {std::pair{h * 0.42f, 0.035f}, {h * 0.24f, 0.06f}, {h * 0.1f, 0.1f}}) {
        g.setColour(Colour(0xffff7a2a).withAlpha(a));
        g.strokePath(all, PathStrokeType(wd, PathStrokeType::curved, PathStrokeType::rounded));
    }
    /* the bands: none in the upper half, then thicker and closer towards the foot (the letters' own height, not the
       umlaut's dots) */
    const float top = bb.getY(), H = bb.getHeight();
    Path keep;
    float y = top - 2.0f;
    const float cuts[4][2] = {{0.58f, 0.035f}, {0.70f, 0.05f}, {0.81f, 0.065f}, {0.91f, 0.08f}};
    for (auto &cut : cuts) {
        float y0 = top + H * cut[0], y1 = y0 + H * cut[1];
        keep.addRectangle(bb.getX() - 4.0f, y, bb.getWidth() + 8.0f, y0 - y);
        y = y1;
    }
    keep.addRectangle(bb.getX() - 4.0f, y, bb.getWidth() + 8.0f, bb.getBottom() + 2.0f - y);
    Graphics::ScopedSaveState ss(g);
    g.reduceClipRegion(keep);
    ColourGradient sun(Colour(0xffffe6a0), 0.0f, top, Colour(0xffd2502a), 0.0f, bb.getBottom(), false);
    sun.addColour(0.5, Colour(0xffe8a546));
    g.setGradientFill(sun);
    g.fillPath(all);
    /* a thin bright edge at the top of each letter (the plate catching the lamp) */
    g.setColour(Colour(0xfffff4d6).withAlpha(0.35f));
    g.fillPath(all, AffineTransform::translation(0.0f, -0.6f));
    g.setGradientFill(sun);
    g.fillPath(all);
}

void drawWaveIcon(juce::Graphics &g, juce::Rectangle<float> r, int shape, float thick)
{
    using namespace juce;
    Path p;
    float x0 = r.getX(), x1 = r.getRight(), y0 = r.getY(), y1 = r.getBottom(), ym = r.getCentreY(), w = r.getWidth();
    switch (shape) {
    case 0: p.startNewSubPath(x0, ym); p.lineTo(x0 + w * 0.25f, y0); p.lineTo(x0 + w * 0.75f, y1); p.lineTo(x1, ym); break;
    case 1: p.startNewSubPath(x0, y1); p.lineTo(x0 + w * 0.5f, y0); p.lineTo(x0 + w * 0.5f, y1); p.lineTo(x1, y0); p.lineTo(x1, y1); break;
    case 2: p.startNewSubPath(x0, y0); p.lineTo(x0 + w * 0.5f, y1); p.lineTo(x0 + w * 0.5f, y0); p.lineTo(x1, y1); p.lineTo(x1, y0); break;
    case 3:
        p.startNewSubPath(x0, y1); p.lineTo(x0, y0); p.lineTo(x0 + w * 0.5f, y0); p.lineTo(x0 + w * 0.5f, y1); p.lineTo(x1, y1);
        p.lineTo(x1, y0);
        break;
    case 4: {
        const float hs[4] = {0.3f, 0.0f, 0.7f, 0.15f};
        p.startNewSubPath(x0, y0 + (y1 - y0) * hs[0]);
        for (int i = 0; i < 4; i++) {
            float xa = x0 + w * (float)i / 4.0f, xb = x0 + w * (float)(i + 1) / 4.0f, y = y0 + (y1 - y0) * hs[i];
            p.lineTo(xa, y);
            p.lineTo(xb, y);
        }
        break;
    }
    case 5:
        p.startNewSubPath(x0, ym);
        for (int i = 1; i <= 24; i++) {
            float t = (float)i / 24.0f;
            p.lineTo(x0 + w * t, ym - (y1 - y0) * 0.5f * std::sin(t * MathConstants<float>::twoPi));
        }
        break;
    default:
        p.startNewSubPath(x0, y1); p.lineTo(x0, y0); p.lineTo(x0 + w * 0.22f, y0); p.lineTo(x0 + w * 0.22f, y1); p.lineTo(x1, y1);
        p.lineTo(x1, y0);
    }
    g.strokePath(p, PathStrokeType(thick, PathStrokeType::mitered, PathStrokeType::square));
}

/* ------------------------------------------------------------------------- each part's own wear --- */
/* a knob's: how much it has been turned (seed: its place) - a thumb's shine on the cap, the skirt's crests polished at
 * one side, grime and a little dust in its ribs */
void drawKnobWear(juce::Graphics &g, juce::Rectangle<float> r, KnobKind kind, int seed)
{
    using namespace juce;
    Random rnd(seed * 7919 + 17);
    const KGeo G = knobGeo(r, kind);
    const Point<float> c = G.cs, cc = G.cc;
    const float rs = G.rs, rk = G.rk, band = rs - rk, rm = (rs + rk) * 0.5f;
    /* how much this one is turned: most a little, a few a lot (the ones every patch reaches for) */
    const float used = 0.05f + 0.95f * std::pow(rnd.nextFloat(), 1.6f);
    Graphics::ScopedSaveState clipSt(g);
    clipToPhoto(g, G);
    const float dusty = (1.0f - used) * (0.4f + 0.6f * rnd.nextFloat());   /* the ones left alone gather dust */
    {   /* the thumb's shine on the cap */
        float a = rnd.nextFloat() * 6.283f;
        auto p = cc.getPointOnCircumference(rk * 0.45f, a);
        ColourGradient cg(Colours::white.withAlpha(0.10f * used), p.x, p.y, Colours::white.withAlpha(0.0f), p.x + rk * 0.75f, p.y, true);
        g.setGradientFill(cg);
        g.fillEllipse(Rectangle<float>(rk * 1.5f, rk * 1.5f).withCentre(p));
    }
    {   /* the soft-touch rubbed to a faint gloss where the fingers grip: soft-edged patches, no outline */
        Graphics::ScopedSaveState st(g);
        Path ring;
        ring.addEllipse(Rectangle<float>(rs * 2.0f, rs * 2.0f).withCentre(c));
        ring.addEllipse(Rectangle<float>(rk * 2.1f, rk * 2.1f).withCentre(cc));
        ring.setUsingNonZeroWinding(false);
        g.reduceClipRegion(ring);
        int n = 1 + (int)(used * 2.99f);
        for (int i = 0; i < n; i++) {
            auto p = c.getPointOnCircumference(rm, rnd.nextFloat() * 6.283f);
            float rr = band * (0.9f + 0.9f * rnd.nextFloat());
            ColourGradient cg(Colour(0xffcfcac2).withAlpha(0.04f + 0.07f * used), p.x, p.y, Colour(0xffcfcac2).withAlpha(0.0f), p.x + rr, p.y, true);
            g.setGradientFill(cg);
            g.fillEllipse(Rectangle<float>(rr * 2.0f, rr * 2.0f).withCentre(p));
        }
    }
    {   /* skin left on the rubber: faint greasy smudges and the odd fingertip's arc of ridges */
        int n = (int)(used * 7.0f) + rnd.nextInt(2);
        for (int i = 0; i < n; i++) {
            auto p = c.getPointOnCircumference(rk + band * (0.2f + 0.7f * rnd.nextFloat()), rnd.nextFloat() * 6.283f);
            float w = band * (0.35f + 0.5f * rnd.nextFloat()), h = w * (0.5f + 0.4f * rnd.nextFloat());
            float al = 0.04f + 0.05f * rnd.nextFloat();
            ColourGradient sm(Colour(0xffb8aea2).withAlpha(al), p.x, p.y, Colour(0xffb8aea2).withAlpha(0.0f), p.x + w * 0.5f, p.y, true);
            g.setGradientFill(sm);
            g.fillEllipse(Rectangle<float>(w, h).withCentre(p));
        }
        if (used > 0.45f && rnd.nextFloat() < 0.7f) {
            float a = rnd.nextFloat() * 6.283f;
            auto p = c.getPointOnCircumference(rm, a);
            for (int k = 0; k < 4; k++) {
                Path ridge;
                float rr = band * (0.25f + 0.12f * (float)k);
                ridge.addCentredArc(p.x, p.y, rr, rr * 0.7f, a, -0.9f, 0.9f, true);
                g.setColour(Colour(0xffcfc6ba).withAlpha(0.05f));
                g.strokePath(ridge, PathStrokeType(0.45f));
            }
        }
    }
    for (int i = 0, n = (int)((4 + 22 * used + 20 * dusty) * (G.big ? 1.0f : 0.3f)); i < n; i++) {   /* grime in the flutes, dust on top */
        float a = rnd.nextFloat() * 6.283f, rr = rk * 1.05f + band * (0.1f + 0.85f * rnd.nextFloat());
        auto p = c.getPointOnCircumference(rr, a);
        bool dust = rnd.nextFloat() < 0.3f + 0.5f * dusty;
        g.setColour(dust ? Colour(0xffbdb8ac).withAlpha(0.15f + 0.25f * rnd.nextFloat()) : Colours::black.withAlpha(0.3f + 0.2f * used));
        float sz = 0.4f + rnd.nextFloat() * (dust ? 0.9f : 1.2f);
        g.fillEllipse(p.x, p.y, sz, sz);
    }
    if (dusty > 0.25f) {   /* a fine fluff caught at the cap's seat */
        float a = rnd.nextFloat() * 6.283f;
        Path fl;
        fl.addCentredArc(cc.x, cc.y, rk * 1.06f, rk * 1.06f, 0.0f, a, a + 0.3f + 0.5f * rnd.nextFloat(), true);
        g.setColour(Colour(0xffc9c4b8).withAlpha(0.18f * dusty + 0.05f));
        g.strokePath(fl, PathStrokeType(0.5f));
    }
    {   /* grime settled at its foot, round the lower edge */
        Path ft;
        float a = 1.5708f + (rnd.nextFloat() - 0.5f) * 1.5f;
        ft.addCentredArc(c.x, c.y, rs * 0.96f, rs * 0.96f, 0.0f, a - 0.8f, a + 0.8f, true);
        g.setColour(Colours::black.withAlpha(0.10f + 0.15f * used));
        g.strokePath(ft, PathStrokeType(band * 0.12f, PathStrokeType::curved, PathStrokeType::rounded));
    }
}

/* a key's: its soft-touch worn smooth (a faint shine) in the middle, grime at its foot, now and then a scuff */
void drawButtonWear(juce::Graphics &g, juce::Rectangle<float> face, bool lit, int seed)
{
    using namespace juce;
    Random rnd(seed * 104729 + 5);
    const float used = 0.1f + 0.9f * std::pow(rnd.nextFloat(), 1.5f);
    auto c = face.getCentre().translated((rnd.nextFloat() - 0.5f) * face.getWidth() * 0.25f, (rnd.nextFloat() - 0.4f) * face.getHeight() * 0.2f);
    float rr = face.getWidth() * (0.28f + 0.15f * rnd.nextFloat());
    g.setGradientFill(ColourGradient(Colours::white.withAlpha((lit ? 0.06f : 0.09f) * used), c.x, c.y, Colours::white.withAlpha(0.0f), c.x + rr, c.y, true));
    g.fillEllipse(Rectangle<float>(rr * 2.0f, rr * 1.4f).withCentre(c));
    g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.0f), 0.0f, face.getBottom() - face.getHeight() * 0.3f, Colours::black.withAlpha(0.18f * used), 0.0f,
                                     face.getBottom(), false));
    g.fillRect(face.withTop(face.getBottom() - face.getHeight() * 0.3f).reduced(1.5f, 0.0f));
    if (rnd.nextFloat() < 0.35f * used + 0.1f) {
        float x = face.getX() + face.getWidth() * (0.2f + 0.6f * rnd.nextFloat()), y = face.getY() + face.getHeight() * (0.25f + 0.5f * rnd.nextFloat());
        float len = 2.0f + rnd.nextFloat() * 5.0f, ang = (rnd.nextFloat() - 0.5f) * 1.2f;
        g.setColour(Colours::white.withAlpha(0.10f + 0.08f * rnd.nextFloat()));
        g.drawLine(x, y, x + std::cos(ang) * len, y + std::sin(ang) * len, 0.6f);
    }
}

/* ------------------------------------------------------------------------- the lamp in the metal --- */
/* A studio lamp to the synth's left, seen in the powder coat: not a beam, its reflection. The coat is matte, so the lamp
 * is no sharp spot but a broad, soft brightening where the angle mirrors it (low on the left, falling off across the
 * panel), the coat's grain showing through it. Made once per density as a white layer whose alpha is the light. */
juce::Image makeSheen(int w, int h, float density)
{
    using namespace juce;
    const int W = jmax(1, (int)std::ceil((float)w * density)), H = jmax(1, (int)std::ceil((float)h * density));
    Image im = swtd::picture(Image::ARGB, W, H, true);
    Image::BitmapData bd(im, Image::BitmapData::writeOnly);
    uint32_t seed = 0x9e3779b9u;
    auto rnd = [&seed] {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        return (float)(seed & 0xffffff) / 16777216.0f;
    };
    const float cx = 0.02f, cy = 0.40f;             /* (the reflection's middle, in the panel's fractions) */
    for (int y = 0; y < H; y++) {
        float fy = ((float)y / (float)H - cy) / 0.95f;
        for (int x = 0; x < W; x++) {
            float fx = ((float)x / (float)W - cx) / 0.55f;
            float lobe = std::exp(-(fx * fx + fy * fy));   /* the broad glow */
            float core = std::exp(-(fx * fx * 4.0f + fy * fy * 2.5f));   /* its brighter middle */
            /* a matte satin coat: the lamp a broad soft brightening, the coat's own grain barely breaking it up */
            float a = (0.085f * lobe + 0.055f * core) * (0.9f + 0.2f * rnd());
            bd.setPixelColour(x, y, Colour(0xfff4f2ee).withAlpha(jlimit(0.0f, 0.6f, a)));
        }
    }
    return im;
}

/* a knob's cap in the room's light (fx, fy: its place on the panel, 0..1): the studio lamp to the left, as mirrored in
 * the panel, lays a soft satin glow on the matte grey on the lamp's side and lights the cap's rounded edge there;
 * each cap its own grey, grain, dust and fine scuffs */
void drawKnobLight(juce::Graphics &g, juce::Rectangle<float> r, KnobKind kind, float fx, float fy, int seed)
{
    using namespace juce;
    Random rnd(seed * 4099 + 3);
    const KGeo G = knobGeo(r, kind);
    const Point<float> c = G.cc;
    const float rk = G.rk;
    {   /* the photo has its own rubber and light: only this knob's own grey, the lamp's strength here, dust */
        const float lx = (fx - 0.02f) / 0.75f, ly = (fy - 0.40f) / 1.1f;
        const float L = std::exp(-(lx * lx + ly * ly));
        Graphics::ScopedSaveState st(g);
        clipToPhoto(g, G);
        auto rr = photoRect(G);
        float t = rnd.nextFloat() - 0.5f;
        g.setColour((t > 0 ? Colour(0xfff2ece4) : Colour(0xff0a0c10)).withAlpha(std::fabs(t) * 0.10f));
        g.fillRect(rr);
        auto p = c.translated(-G.rb * 0.5f, -G.rb * 0.4f);   /* the lamp: a soft lift on the side toward it */
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.02f + 0.05f * L), p.x, p.y, Colours::white.withAlpha(0.0f), p.x + G.rb * 1.6f, p.y, true));
        g.fillRect(rr);
        for (int i = 0, n = rnd.nextInt(3); i < n; i++) {
            auto q = G.c.getPointOnCircumference(G.rb * std::sqrt(rnd.nextFloat()), rnd.nextFloat() * 6.2832f);
            float sz = 0.4f + rnd.nextFloat() * 0.7f;
            g.setColour(Colour(0xffe2ddd3).withAlpha(0.2f + 0.3f * rnd.nextFloat()));
            g.fillEllipse(q.x, q.y, sz, sz);
        }
        return;
    }
    auto cap = Rectangle<float>(rk * 2.0f, rk * 2.0f).withCentre(c);
    /* the lamp's strength here (the panel mirror's lobe, a little wider: the caps stand up into it) */
    const float lx = (fx - 0.02f) / 0.75f, ly = (fy - 0.40f) / 1.1f;
    const float L = 0.25f + 0.75f * std::exp(-(lx * lx + ly * ly));
    const float dir = std::atan2(-0.55f + (0.40f - fy) * 0.35f, -1.0f);   /* toward the lamp, in the panel's shape */
    const Point<float> u(std::cos(dir), std::sin(dir));
    {
        Path clip;
        clip.addEllipse(cap);
        Graphics::ScopedSaveState st(g);
        g.reduceClipRegion(clip);
        float t = rnd.nextFloat() - 0.5f;              /* its own grey: a touch warmer, cooler, lighter or darker */
        g.setColour((t > 0 ? Colour(0xfff2ece4) : Colour(0xff10141a)).withAlpha(std::fabs(t) * 0.12f));
        g.fillEllipse(cap);
        {   /* the satin glow: broad, soft, toward the lamp - matte plastic scatters it, no hard spot */
            auto p = c + u * (rk * 0.42f);
            ColourGradient cg(Colours::white.withAlpha(0.06f + 0.20f * L), p.x, p.y, Colours::white.withAlpha(0.0f), p.x + rk * 1.25f, p.y, true);
            g.setGradientFill(cg);
            g.fillEllipse(cap.expanded(rk * 0.3f));
            auto q = c - u * (rk * 0.55f);             /* and the far side falling off */
            ColourGradient sh(Colours::black.withAlpha(0.16f), q.x, q.y, Colours::black.withAlpha(0.0f), q.x + rk * 1.1f, q.y, true);
            g.setGradientFill(sh);
            g.fillEllipse(cap.expanded(rk * 0.3f));
        }
        const float dp = jmax(1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        int n = (int)(rk * rk * 2.2f * dp * dp);       /* the plastic's fine sandblasted sparkle, at the screen's pixels */
        for (int i = 0; i < n; i++) {
            auto p = c.getPointOnCircumference(rk * std::sqrt(rnd.nextFloat()), rnd.nextFloat() * 6.2832f);
            g.setColour((rnd.nextBool() ? Colours::white : Colours::black).withAlpha(0.04f + 0.06f * rnd.nextFloat()));
            g.fillRect(p.x, p.y, 1.0f / dp, 1.0f / dp);
        }
        n = rnd.nextInt(4);                            /* a few fine scuffs, catching the lamp */
        for (int i = 0; i < n; i++) {
            auto p = c.getPointOnCircumference(rk * 0.8f * std::sqrt(rnd.nextFloat()), rnd.nextFloat() * 6.2832f);
            float a = rnd.nextFloat() * 3.1416f, len = rk * (0.12f + 0.3f * rnd.nextFloat());
            g.setColour(Colours::white.withAlpha(0.05f + 0.08f * L));
            g.drawLine(Line<float>(p, p + Point<float>(std::cos(a), std::sin(a)) * len), 0.45f);
        }
        n = 1 + rnd.nextInt(4);                        /* dust on the flat top */
        for (int i = 0; i < n; i++) {
            auto p = c.getPointOnCircumference(rk * 0.9f * std::sqrt(rnd.nextFloat()), rnd.nextFloat() * 6.2832f);
            float s = 0.5f + rnd.nextFloat() * 0.8f;
            g.setColour(Colour(0xffe8e4dc).withAlpha(0.25f + 0.3f * rnd.nextFloat()));
            g.fillEllipse(p.x, p.y, s, s);
        }
    }
    /* the cap's rounded edge on the lamp's side: a faint soft light */
    const float m = dir + 1.5708f;
    Path rim;
    rim.addCentredArc(c.x, c.y, rk * 0.95f, rk * 0.95f, 0.0f, m - 0.8f, m + 0.8f, true);
    g.setColour(Colours::white.withAlpha(0.05f + 0.15f * L));
    g.strokePath(rim, PathStrokeType(jmax(0.5f, rk * 0.035f), PathStrokeType::curved, PathStrokeType::rounded));
    /* the lamp on the rubber, worked out point by point: a cone of matte soft-touch - a broad soft sheen on the
     * slope facing the lamp, strongest halfway down, fading round to the far side's shade; the flutes' channels
     * stay dark, their crests take the light */
    const int teeth = G.big ? 30 : 18;
    /* rubber: a fine matte tooth at the screen's own pixels (stipple on two scales, a little mottling), the light
     * broken up by it - and more contrast: the lit slope a clear grey, the far side and the channels near black */
    const float dens = jmax(1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const int n = jmax(8, (int)std::ceil(G.rs * 2.0f * dens));
    const uint32 sd = (uint32)seed * 2654435761u;
    auto hash = [sd](int x, int y) {
        uint32 h = (uint32)x * 374761393u + (uint32)y * 668265263u + sd;
        h = (h ^ (h >> 13)) * 1274126177u;
        return (float)((h ^ (h >> 16)) & 0xffff) / 65535.0f;
    };
    auto vnoise = [&hash](float x, float y) {
        int ix = (int)std::floor(x), iy = (int)std::floor(y);
        float fx = x - (float)ix, fy = y - (float)iy;
        fx = fx * fx * (3.0f - 2.0f * fx);
        fy = fy * fy * (3.0f - 2.0f * fy);
        float a = hash(ix, iy), b = hash(ix + 1, iy), c = hash(ix, iy + 1), d = hash(ix + 1, iy + 1);
        return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
    };
    Image im = swtd::picture(Image::ARGB, n, n, true);
    {
        Image::BitmapData bd(im, Image::BitmapData::writeOnly);
        const float px = 2.0f * G.rs / (float)n;
        for (int y = 0; y < n; y++)
            for (int x = 0; x < n; x++) {
                float dx = ((float)x + 0.5f) * px - G.rs, dy = ((float)y + 0.5f) * px - G.rs;
                float rad = std::sqrt(dx * dx + dy * dy);
                float ex = G.cs.x + dx - G.cc.x, ey = G.cs.y + dy - G.cc.y;
                float rc = std::sqrt(ex * ex + ey * ey);
                if (rad > G.rs || rc < G.rk * 1.03f)
                    continue;
                float angc = std::atan2(ey, ex);
                float crownR = G.big ? G.rk * 1.2f * (1.0f - 0.08f * std::pow(jmax(0.0f, std::cos((float)teeth * angc)), 6.0f))
                                     : G.rk * 1.28f * (1.0f - 0.13f * std::pow(jmax(0.0f, std::cos((float)teeth * angc)), 10.0f));
                float t = jlimit(0.0f, 1.0f, (rc - crownR) / jmax(0.1f, G.rs - crownR));
                float ang = std::atan2(dy, dx), cd = std::cos(ang - dir);
                float diffuse = 0.5f + 0.5f * cd;
                /* the tooth: per pixel, a 2-3 px stipple, a soft mottle across the knob */
                float fine = hash(x, y) - 0.5f;
                float stip = vnoise((float)x * 0.45f, (float)y * 0.45f) - 0.5f;
                float mott = vnoise(dx / G.rs * 3.0f + 50.0f, dy / G.rs * 3.0f + 50.0f) - 0.5f;
                float rough = 1.0f + 0.6f * stip + 0.35f * fine;
                float spec = std::pow(jmax(0.0f, cd), 3.0f) * std::pow(std::sin(MathConstants<float>::pi * (0.12f + 0.76f * t)), 1.2f);
                float groove = std::pow(jmax(0.0f, std::cos((float)teeth * ang)), 12.0f);
                float crest = std::pow(jmax(0.0f, std::cos((float)teeth * ang + MathConstants<float>::pi)), 3.0f);
                float lum = (0.05f + L * 0.10f) * diffuse * jmax(0.0f, rough) + L * (0.26f * spec * (0.75f + 0.5f * crest)) * jmax(0.0f, rough) * (1.0f - (G.big ? 0.8f : 0.3f) * groove);
                float dark = 0.30f * (1.0f - diffuse) * (1.0f - 0.35f * t) + (G.big ? 0.40f : 0.10f) * groove + 0.22f * (1.0f - t) * (1.0f - t) * (1.0f - t);
                float v = lum - dark + 0.035f * fine + 0.05f * stip + 0.03f * mott;
                if (rc < crownR) {                     /* the crown: flat, facing up, its outer edge a small bevel */
                    float e = jlimit(0.0f, 1.0f, (rc - crownR + G.rk * 0.06f) / (G.rk * 0.06f));
                    v = 0.09f + L * 0.08f * diffuse + 0.04f * fine + 0.05f * stip + 0.03f * mott + e * 0.22f * cd * L - e * 0.10f * (1.0f - diffuse);
                }
                if (hash(x + 7919, y) > 0.9965f)        /* a speck of dust caught in the tooth */
                    v += 0.25f;
                float edge = jlimit(0.0f, 1.0f, (G.rs - rad) / (G.rs * 0.035f)) * jlimit(0.0f, 1.0f, (rc - G.rk * 1.03f) / (G.rk * 0.05f));
                if (v > 0.0f)
                    bd.setPixelColour(x, y, Colour(0xffd9d6d0).withAlpha(jmin(1.0f, v * edge)));
                else
                    bd.setPixelColour(x, y, Colours::black.withAlpha(jmin(1.0f, -v * edge)));
            }
    }
    Graphics::ScopedSaveState st(g);
    g.reduceClipRegion(serrated(G.cs, G.rs, teeth, G.big ? 0.025f : 0.008f));
    g.setOpacity(1.0f);                                /* (drawImage takes the last colour's alpha) */
    g.drawImage(im, Rectangle<float>(G.rs * 2.0f, G.rs * 2.0f).withCentre(G.cs), RectanglePlacement::stretchToFit);
}

} // namespace f5ui
