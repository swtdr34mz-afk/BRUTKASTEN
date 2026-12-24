/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (BRUTKASTEN; the panel's frame from F1VE) */
#include "PluginEditor.h"
#include "BrkParts.h"
#include "PbArt.h"
#include "SwtdMidiLearn.h"
#include "SwtdPresets.h"
#include "PanelDialog.h"
#include "PatchFolderIO.h"
#include "WindowSize.h"
#include "StudioView.h"
#include "ui/P6Parts.h"
#include "ui/Render.h"
#include "../common/SwtdPicture.h"

using namespace f5ui;
using namespace f5;
using Panel = BrkPanel;
namespace L
{
/* the matrix (placed): two blocks of six rows side by side, A-F and G-L */
constexpr float MX0 = 924, MY0 = 710, LABW = 74, PITCH = 19, HALFW = LABW + 8 * PITCH, MGAP = 8, RP = 19;
inline juce::Point<float> padCentre(int r, int c)
{
    return {MX0 + (float)(r / 6) * (HALFW + MGAP) + LABW + PITCH * ((float)c + 0.5f), MY0 + RP * ((float)(r % 6) + 0.5f)};
}
} // namespace L

namespace
{
constexpr float KD = 70.0f;                      /* a knob's size (with its scale) */
constexpr float BW = 30.0f, BH = 17.0f;          /* a button's cap (the OB-6's small oblong keys) */
constexpr float LS = 11.0f;                      /* the legends' size */
constexpr double SHOW_FOR = 1.6;                 /* a touched control's value on the display: seconds */

/* ------------------------------------------------------------------------- a right click --- */
/* a right click on a control: the host's own menu for its parameter (MIDI learn, automation, ...), as the DAW offers
 * it; the value never changes. True: it was a right click (the control does nothing else with it). */
static bool hostMenu(juce::Component &c, const juce::MouseEvent &e, juce::RangedAudioParameter *p)
{
    return swtd::MidiLearn::showMenu(c, e, p);   /* MIDI Learn / Forget MIDI, then the host's menu */
}

/* ------------------------------------------------------------------------------- a knob --- */
/* a parameter's knob (target: which, now: the LFO chosen), or an endless encoder (onTurn, or a parameter stepped) */
class Knob : public juce::Component, public Panel::Live
{
public:
    using Target = std::function<juce::RangedAudioParameter *()>;
    Knob(Panel &p, Target t, std::function<void(juce::RangedAudioParameter *)> touched, KnobKind k = KnobKind::pot)
        : panel(p), target(std::move(t)), onTouch(std::move(touched)), kind(k), shownKind(k), bodyKind(k)
    {
    }
    Knob(Panel &p, std::function<void(int)> turn)
        : panel(p), onTurn(std::move(turn)), kind(KnobKind::encoder), shownKind(KnobKind::encoder), bodyKind(KnobKind::pot)
    {
        shownPos = 0.5f;                         /* (an endless encoder: its dot at the top) */
    }
    bool stepped = false;
    float wheelAcc = 0.0f;                       /* (a trackpad's small wheel deltas, summed up) */                        /* an encoder bound to a parameter: each detent one step */
    bool wing = false;                           /* (the pointer knob: RANGE, WAVEFORM) */
    bool big = false;                            /* (the large knob: MORPH) */
    bool petrol = false;                         /* (the filters' cutoffs, as on the PolyBrute) */
    int bodySkin = -1;
    int pstyle = -1;                             /* the PolyBrute's knobs (PbArt.h: 0 black, 1 white, 2/3 silver, 4 on a dial) */
    bool zero = false;                           /* (its 0 printed at the top) */
    float wear = 0.2f;                           /* (how much it is played: the cutoffs most, the mixer and master more) */

    /* the knob's cap (its body is rendered into the panel's picture, PROBLEM 6's way): 68 % of its square */
    juce::Rectangle<float> cap() const
    {
        auto r = getLocalBounds().toFloat();
        float d = juce::jmin(r.getWidth(), r.getHeight()) * 0.68f;
        return r.withSizeKeepingCentre(d, d);
    }
    bool scaled() const { return kind != KnobKind::encoder && kind != KnobKind::plain; }
    bool bipolarNow() const { return shownKind == KnobKind::bipolar; }
    void paint(juce::Graphics &g) override
    {
        /* the PolyBrute's knob: its body (all that does not turn) drawn once at this size and skin, the white line on it */
        const float pos = juce::jlimit(0.0f, 1.0f, shownPos), ang = -2.36f + pos * 4.72f;
        if (pstyle >= 0) {
            pb::knob(g, getLocalBounds().toFloat(), -2.618f + pos * 5.236f, pstyle, 1 + getX() * 7 + getY() * 131, wear);
            return;
        }
        const float sc = juce::jmax(1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        if (!body.isValid() || bodyScale != sc || bodySkin != panel.skin) {
            bodyScale = sc;
            bodySkin = panel.skin;
            body = juce::Image(juce::Image::ARGB, juce::jmax(1, (int)std::ceil(getWidth() * sc)), juce::jmax(1, (int)std::ceil(getHeight() * sc)), true,
                               juce::SoftwareImageType());
            juce::Graphics bg(body);
            bg.addTransform(juce::AffineTransform::scale(sc));
            pbk::knobBody(bg, cap(), 1 + getX() * 7 + getY() * 131, petrol, big, panel.skin, scaled());
        }
        g.drawImage(body, getLocalBounds().toFloat());
        pbk::knobPointer(g, cap(), ang, big);
    }
    void poll() override
    {
        if (!target)
            return;
        auto *p = target();
        float pos = p ? p->getValue() : 0.0f;
        KnobKind k = kind;
        if (kind == KnobKind::pot)
            if (auto *ip = dynamic_cast<juce::AudioParameterInt *>(p))
                k = ip->getRange().getStart() < 0 ? KnobKind::bipolar : KnobKind::pot;
        if (pos != shownPos || k != shownKind) {
            shownPos = pos;
            shownKind = k;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        rightClick = hostMenu(*this, e, target ? target() : nullptr);
        if (rightClick)
            return;
        startY = e.position.y;
        acc = 0.0f;
        if (!target)
            return;
        if (auto *p = target()) {
            startV = p->getValue();
            if (!stepped)              /* (a stepped one: each step is its own change, turn() sets it) */
                p->beginChangeGesture();
            if (onTouch)
                onTouch(p);
        }
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (rightClick || e.mods.isPopupMenu())   /* (a right drag turns nothing) */
            return;
        float dy = startY - e.position.y;
        bool fine = e.mods.isShiftDown();
        if (!target || stepped) {
            float step = fine ? 14.0f : 7.0f;
            int n = (int)((dy - acc) / step);
            if (n != 0) {
                acc += (float)n * step;
                turn(n);
            }
            return;
        }
        auto *p = target();
        if (!p)
            return;
        if (auto *ip = dynamic_cast<juce::AudioParameterInt *>(p)) {
            int lo = ip->getRange().getStart(), hi = ip->getRange().getEnd(), range = hi - lo;
            if (range <= 40) {                       /* a few values: a step every so many pixels */
                float px = juce::jlimit(3.0f, 18.0f, 200.0f / (float)juce::jmax(1, range)) * (fine ? 3.0f : 1.0f);
                int v0 = (int)std::lround(p->convertFrom0to1(startV));
                set(p, juce::jlimit(lo, hi, v0 + (int)std::lround(dy / px)));
            } else {                                 /* many: the travel in 220 pixels (fine: 900) */
                float v = juce::jlimit(0.0f, 1.0f, startV + dy / (fine ? 900.0f : 220.0f));
                set(p, (int)std::lround(p->convertFrom0to1(v)));
            }
        } else                                       /* a continuous one (VOLUME): its travel in 220 pixels */
            p->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, startV + dy / (fine ? 900.0f : 220.0f)));
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (rightClick) {
            rightClick = false;
            return;
        }
        if (target && !stepped)
            if (auto *p = target())
                p->endChangeGesture();
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        int d = gest::wheelSteps(wheelAcc, w);
        if (d == 0)
            return;
        if (!target || stepped) {
            turn(d);
            return;
        }
        if (auto *p = target()) {
            if (onTouch)
                onTouch(p);
            if (auto *ip = dynamic_cast<juce::AudioParameterInt *>(p)) {
                int range = ip->getRange().getEnd() - ip->getRange().getStart();
                int step = range > 300 ? 8 : 1;
                panel.proc.gestures.touch(p);   /* (the whole turn one gesture) */
                set(p, juce::jlimit(ip->getRange().getStart(), ip->getRange().getEnd(), ip->get() + d * step));
            } else {
                panel.proc.gestures.touch(p);
                p->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, p->getValue() + (float)d * 0.01f));
            }
        }
    }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu() || !target || stepped)
            return;
        if (auto *p = target()) {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->getDefaultValue());
            p->endChangeGesture();
        }
    }

private:
    void turn(int n)
    {
        if (onTurn) {
            onTurn(n);
            return;
        }
        if (auto *p = target())
            if (auto *ip = dynamic_cast<juce::AudioParameterInt *>(p)) {
                if (onTouch)
                    onTouch(p);
                p->beginChangeGesture();
                set(p, juce::jlimit(ip->getRange().getStart(), ip->getRange().getEnd(), ip->get() + n));
                p->endChangeGesture();
            }
    }
    void set(juce::RangedAudioParameter *p, int v)
    {
        const float n = p->convertTo0to1((float)v);
        if (std::abs(n - p->getValue()) > 1e-6f)   /* (a drag sends only real changes, not every pixel) */
            p->setValueNotifyingHost(n);
    }
    Panel &panel;
    Target target;
    std::function<void(juce::RangedAudioParameter *)> onTouch;
    std::function<void(int)> onTurn;
    KnobKind kind, shownKind, bodyKind;
    float shownPos = -1.0f, startY = 0.0f, acc = 0.0f, bodyScale = 0.0f, startV = 0.0f;
    bool rightClick = false;
    juce::Image body;
public:
    /* the tooltip's parameter (SwtdHelp.h): as the host's right-click menu has it */
    swtd::Found tip() { swtd::Found f; f.param = target ? target() : nullptr; return f; }
};

/* ------------------------------------------------------------------------------ a button --- */
/* most keys sit straight in their holes; about every third or fourth one a hair turned or aside, now and then one pressed
   in a little deeper (from where it is on the panel: the same every time) */
struct Pose {
    float ang, dx, dy;
    bool sunk;
};
static Pose poseOf(int x, int y)
{
    juce::Random r(x * 7919 + y * 104729 + 17);
    Pose p;
    /* every one a hair off (a fraction of a degree, under a pixel), now and then one a little more */
    const float odd = r.nextInt(7) < 2 ? 1.8f : 1.0f;
    p.ang = (r.nextFloat() - 0.5f) * 0.022f * odd;
    p.dx = (r.nextFloat() - 0.5f) * 1.1f * odd;
    p.dy = (r.nextFloat() - 0.5f) * 0.8f * odd;
    p.sunk = r.nextFloat() < 0.12f;
    return p;
}
class Btn : public juce::Component, public Panel::Live
{
public:
    Btn(std::function<void()> press, std::function<bool()> on) : onPress(std::move(press)), isOn(std::move(on))
    {
        setRepaintsOnMouseActivity(true);
    }
    std::function<juce::RangedAudioParameter *()> param;   /* the parameter it sets (none: a function key) */
    float fw = BW, fh = BH;                                /* its key's size (PROGRAM SELECT's are small and square) */
    bool key = false;                                     /* a program key (0-9): PROBLEM 6's stepped key with its LED */
    int style = 0;                                        /* 0 a black key, 1 the chorus's yellow, 2 a red key, 3 a red pad */
    juce::Colour glow;                                    /* (lit: its colour; none: the panel's cyan) */
    int pstyle = -1;                                      /* the PolyBrute's keys (PbArt.h: 0 black ... 4 PLAY) */
    bool roundK = false, smallRound = false;              /* (the matrix's round keys, the eight above it) */
    juce::String text;                                    /* (printed on it: < > , 1-8) */
    juce::Rectangle<float> cap() const { return getLocalBounds().toFloat().withSizeKeepingCentre(fw, fh); }
    void paint(juce::Graphics &g) override
    {
        if (roundK || pstyle >= 0) {
            if (roundK)
                pb::roundKey(g, cap(), lit, down, smallRound);
            else
                pb::key(g, cap(), pstyle == 5 ? 0 : pstyle, pstyle == 5 ? false : lit, down, isMouseOver());
            if (pstyle == 5) {   /* (the eight keys: their numbers glow cyan, bright when chosen) */
                const juce::Colour cy(0xff4ff0ff);
                auto r = cap().translated(0.0f, down ? 0.6f : 0.0f);
                g.setFont(f5ui::font(Face::label, r.getHeight() * 0.8f).boldened());
                if (lit) {
                    g.setGradientFill(juce::ColourGradient(cy.withAlpha(0.35f), r.getCentreX(), r.getCentreY(), cy.withAlpha(0.0f), r.getCentreX() + r.getHeight() * 0.7f, r.getCentreY(), true));
                    g.fillEllipse(r.withSizeKeepingCentre(r.getHeight() * 1.4f, r.getHeight() * 1.4f));
                }
                g.setColour(lit ? cy.interpolatedWith(juce::Colours::white, 0.35f) : cy.withAlpha(0.45f));
                g.drawText(text, r, juce::Justification::centred, false);
                return;
            }
            if (text.isNotEmpty()) {
                g.setColour(roundK ? pb::col::ink : pb::col::print);
                g.setFont(f5ui::font(Face::label, cap().getHeight() * (roundK ? 0.5f : 0.75f)).boldened());
                g.drawText(text, cap().translated(0.0f, down ? 0.6f : 0.0f), juce::Justification::centred, false);
            }
            return;
        }
        if (key) {   /* (PROBLEM 6's tall stepped key, its LED in the top; it sits its own way by itself) */
            p6p::drawStepKey(g, cap(), juce::Colour(0xff1d1e21), lit, true, down, isMouseOver());
            return;
        }
        const Pose ps = poseOf(getX(), getY());
        juce::Graphics::ScopedSaveState ss(g);
        g.addTransform(juce::AffineTransform::rotation(ps.ang, cap().getCentreX(), cap().getCentreY()).translated(ps.dx, ps.dy));
        if (style == 1) {
            pony::yellowKey(g, cap(), down || ps.sunk, getX() + getY());
            return;
        }
        if (style >= 2) {
            pony::redKey(g, cap(), lit, down, style == 3, getX() * 3 + getY(), glow);
            return;
        }
        p6p::drawButtonLight(g, cap(), lit, down || ps.sunk, isMouseOver());   /* (its body is in the panel's picture) */
    }
    bool hitTest(int x, int y) override
    {
        return cap().expanded(5.0f, 5.0f).contains((float)x, (float)y);
    }
    void poll() override
    {
        bool l = isOn ? isOn() : false;
        if (l != lit) {
            lit = l;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (hostMenu(*this, e, param ? param() : nullptr))
            return;
        down = true;
        repaint();
        if (onPress)
            onPress();
        poll();
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (!down)
            return;
        down = false;
        repaint();
    }

private:
    std::function<void()> onPress;
    std::function<bool()> isOn;
    bool lit = false, down = false;
public:
    /* the tooltip's parameter (SwtdHelp.h): as the host's right-click menu has it */
    swtd::Found tip() { swtd::Found f; f.param = param ? param() : nullptr; return f; }
};

/* ----------------------------------------------------------------------------- LEDs --- */
class Leds : public juce::Component, public Panel::Live
{
public:
    Leds(std::vector<juce::Point<float>> at, std::function<float(int)> level, std::function<void(int)> pick = {})
        : pts(std::move(at)), level(std::move(level)), pick(std::move(pick)), shown(pts.size(), -1.0f)
    {
    }
    std::function<juce::RangedAudioParameter *()> param;   /* the parameter it chooses (none: it only shows) */
    bool yellow = false;                                  /* (the sequencer's page lamps) */
    juce::Colour colour{0xffeaf6ff};                      /* (the PolyBrute's lamps: white; the mixer's rings orange and teal) */
    float size = 18.0f;
    bool ringLed = false;
    const std::vector<juce::Point<float>> &points() const { return pts; }   /* (in the panel's units) */
    void shift(float dx, float dy)                          /* (the panel's two rows: its LEDs moved with it) */
    {
        for (auto &q : pts)
            q += juce::Point<float>(dx, dy);
        setTopLeftPosition(getX() + (int)std::lround(dx), getY() + (int)std::lround(dy));
    }
    void moveBy(float dy)                                   /* (its LEDs with it: they are kept in the panel's places) */
    {
        for (auto &q : pts)
            q.y += dy;
        setTopLeftPosition(getX(), getY() + (int)std::lround(dy));
    }
    void paint(juce::Graphics &g) override
    {
        for (size_t i = 0; i < pts.size(); i++) {
            auto c = pts[i] - getPosition().toFloat();
            pony::led(g, juce::Rectangle<float>(size, size).withCentre(c), colour, shown[i], ringLed);   /* (every lamp cyan: the one light colour) */
        }
    }
    void poll() override
    {
        bool ch = false;
        for (size_t i = 0; i < pts.size(); i++) {
            float v = std::round(juce::jlimit(0.0f, 1.0f, level((int)i)) * 16.0f) / 16.0f;
            if (v != shown[i]) {
                shown[i] = v;
                ch = true;
            }
        }
        if (ch)
            repaint();
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (hostMenu(*this, e, param ? param() : nullptr) || !pick)
            return;
        float best = 1e9f;
        int bi = 0;
        for (size_t i = 0; i < pts.size(); i++) {
            float d = (pts[i] - getPosition().toFloat()).getDistanceFrom(e.position);
            if (d < best) {
                best = d;
                bi = (int)i;
            }
        }
        pick(bi);
    }
    void fit()
    {
        float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;   /* (a union of empty rectangles stays empty: by hand) */
        for (auto &p : pts) {
            x0 = juce::jmin(x0, p.x);
            y0 = juce::jmin(y0, p.y);
            x1 = juce::jmax(x1, p.x);
            y1 = juce::jmax(y1, p.y);
        }
        setBounds(juce::Rectangle<float>(x0, y0, x1 - x0, y1 - y0).expanded(16.0f).toNearestInt());
    }

private:
    std::vector<juce::Point<float>> pts;
    std::function<float(int)> level;
    std::function<void(int)> pick;
    std::vector<float> shown;
public:
    /* the tooltip's parameter (SwtdHelp.h): as the host's right-click menu has it */
    swtd::Found tip() { swtd::Found f; f.param = param ? param() : nullptr; return f; }
};

/* --------------------------------------------------------------------- the program display --- */
class Seg : public juce::Component, public Panel::Live
{
public:
    Seg(Panel &p, std::function<juce::String()> what = {}, int digits = 3) : panel(p), custom(std::move(what)), n(digits) {}
    void poll() override
    {
        juce::String s = text();
        if (s != last) {
            last = s;
            repaint();
        }
    }
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat().reduced(4.0f);
        p6p::drawSegWindow(g, r);
        p6p::drawSegText(g, r.reduced(3.0f, 2.0f), last.upToFirstOccurrenceOf(".", false, false), n);
        p6p::drawSegGlass(g, r);
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (!custom && !e.mods.isPopupMenu())
            panel.programMenu(getScreenBounds());
    }

private:
    juce::String text() const
    {
        if (custom)
            return custom();
        int pr = panel.proc.getCurrentProgram();
        bool fac = pr < NFACTORY;
        int idx = fac ? pr : pr - NFACTORY;
        /* as the OB-6 counts: three digits from 000 (the factory), yours from 100 */
        juce::String s = juce::String(fac ? idx : 100 + idx).paddedLeft('0', 3);
        return s + (panel.proc.edited() ? "." : "");
    }
    Panel &panel;
    std::function<juce::String()> custom;
    int n = 3;
    juce::String last;
};
/* --------------------------------------------------------------------- rocker and slide switches --- */
/* a parameter's switch: a coloured rocker (the Poly D's) or a black slide; a click steps it (a rocker of three: the
   side clicked), the host's menu on a right click */
class Rocker : public juce::Component, public Panel::Live
{
public:
    Rocker(Panel &p, int prm, juce::Colour c, int positions, bool vert, bool slider = false)
        : panel(p), param(prm), colour(c), n(positions), vertical(vert), slideSw(slider)
    {
        setRepaintsOnMouseActivity(true);
    }
    juce::Rectangle<float> cap() const { return getLocalBounds().toFloat().reduced(4.0f); }
    void paint(juce::Graphics &g) override
    {
        int lo = PARAMS[param].lo;
        int pos = juce::jlimit(0, n - 1, shown - lo);
        if (invert)
            pos = n - 1 - pos;
        if (slideSw)
            pony::slide(g, cap(), n, pos, vertical);
        else {
            const Pose ps = poseOf(getX() + 3, getY() + 5);
            juce::Graphics::ScopedSaveState ss(g);
            g.addTransform(juce::AffineTransform::rotation(ps.ang, cap().getCentreX(), cap().getCentreY()).translated(ps.dx, ps.dy));
            pony::rocker(g, cap(), colour, n, n == 2 ? 1 - pos : pos, vertical, getX() + getY() * 3, isMouseOver());
        }
    }
    void poll() override
    {
        int v = panel.proc.value(param);
        if (v != shown) {
            shown = v;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (hostMenu(*this, e, panel.proc.param(param)))
            return;
        int lo = PARAMS[param].lo, v = panel.proc.value(param) - lo;
        if (n == 2)
            v = 1 - v;
        else {
            float t = vertical ? e.position.y / (float)getHeight() : e.position.x / (float)getWidth();
            v = juce::jlimit(0, n - 1, (int)(t * (float)n));
            if (invert)
                v = n - 1 - v;
        }
        panel.proc.setValue(param, lo + v);
        panel.touch(param);
        poll();
    }
    swtd::Found tip() { swtd::Found f; f.param = panel.proc.param(param); return f; }
    bool invert = false;                         /* (a vertical TRANSPOSE: UP at the top) */

private:
    Panel &panel;
    int param;
    juce::Colour colour;
    int n;
    bool vertical, slideSw;
    int shown = -99;
};

/* ------------------------------------------------------------------------------- the wheels --- */
/* PITCH (back to the middle when let go) and MOD: as MIDI from the panel, as a keyboard's wheels would send it */
class Wheel : public juce::Component, public Panel::Live
{
public:
    Wheel(Panel &p, bool pitchWheel) : panel(p), pitch(pitchWheel) { pos = pitch ? 0.5f : 0.0f; }
    void paint(juce::Graphics &g) override { pb::wheel(g, getLocalBounds().toFloat().reduced(1.0f), pos, pitch); }
    void poll() override {}
    void mouseDown(const juce::MouseEvent &e) override { startY = e.position.y; start = pos; }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        set(juce::jlimit(0.0f, 1.0f, start + (startY - e.position.y) / (float)getHeight()));
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (pitch)
            set(0.5f);
    }

private:
    void set(float v)
    {
        if (v == pos)
            return;
        pos = v;
        repaint();
        auto m = pitch ? juce::MidiMessage::pitchWheel(1, juce::jlimit(0, 16383, (int)std::lround(v * 16383.0f)))
                       : juce::MidiMessage::controllerEvent(1, 1, juce::jlimit(0, 127, (int)std::lround(v * 127.0f)));
        m.setTimeStamp(juce::Time::getMillisecondCounterHiRes() * 0.001);
        panel.proc.uiMidi.addMessageToQueue(m);
    }
    Panel &panel;
    bool pitch;
    float pos = 0.0f, start = 0.0f, startY = 0.0f;
};
/* ---------------------------------------------------------------------- an envelope fader --- */
class Fader : public juce::Component, public Panel::Live
{
public:
    Fader(Panel &pn, std::function<juce::RangedAudioParameter *()> t, std::function<void(juce::RangedAudioParameter *)> touch)
        : panel(pn), target(std::move(t)), onTouch(std::move(touch)) {}
    juce::Rectangle<float> track() const { return getLocalBounds().toFloat().reduced(0.0f, 10.0f); }
    void paint(juce::Graphics &g) override { pb::faderCap(g, track(), shown, getX() * 13 + getY()); }
    void poll() override
    {
        auto *p = target();
        float v = p ? p->getValue() : 0.0f;
        if (v != shown) {
            shown = v;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        rightClick = hostMenu(*this, e, target());
        if (rightClick)
            return;
        if (auto *p = target()) {
            p->beginChangeGesture();
            if (onTouch)
                onTouch(p);
            startV = p->getValue();
            startY = e.position.y;
        }
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (rightClick)
            return;
        if (auto *p = target())
            p->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, startV + (startY - e.position.y) / (track().getHeight() * (e.mods.isShiftDown() ? 4.0f : 1.0f))));
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (!rightClick)
            if (auto *p = target())
                p->endChangeGesture();
        rightClick = false;
    }
    void mouseDoubleClick(const juce::MouseEvent &) override
    {
        if (auto *p = target()) {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->getDefaultValue());
            p->endChangeGesture();
        }
    }
    swtd::Found tip() { swtd::Found f; f.param = target(); return f; }

private:
    Panel &panel;
    std::function<juce::RangedAudioParameter *()> target;
    std::function<void(juce::RangedAudioParameter *)> onTouch;
    float shown = -1.0f, startV = 0.0f, startY = 0.0f;
    bool rightClick = false;
};

/* ------------------------------------------------------------------- MORPHÉE, the RIBBON --- */
/* MORPHÉE: the black glass plate; where the finger is sets X and Y, pressing (holding the mouse) brings Z up, letting go
 * lets Z fall; the wheel sets Z by hand. A cyan light where it is touched */
class Morphee : public juce::Component, public Panel::Live, private juce::Timer
{
public:
    explicit Morphee(Panel &pn) : panel(pn) {}
    void paint(juce::Graphics &g) override
    {
        pb::morphee(g, getLocalBounds().toFloat().reduced(3.0f), (float)panel.proc.value(P_MPH_X) / 127.0f, (float)panel.proc.value(P_MPH_Y) / 127.0f,
                    (float)panel.proc.value(P_MPH_Z) / 127.0f);
    }
    void poll() override
    {
        int h = panel.proc.value(P_MPH_X) | (panel.proc.value(P_MPH_Y) << 8) | (panel.proc.value(P_MPH_Z) << 16);
        if (h != shown) {
            shown = h;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu())   /* (a right click is the host's menu: it moves nothing) */
            return;
        pressed = true;
        for (int p : {P_MPH_X, P_MPH_Y, P_MPH_Z})   /* (the whole press one gesture each; Z until its ramp is down) */
            panel.proc.gestures.hold(panel.proc.param(p), true);
        set(e.position);
        startTimerHz(60);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (pressed)
            set(e.position);
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (!pressed)
            return;
        pressed = false;
        for (int p : {P_MPH_X, P_MPH_Y})
            panel.proc.gestures.hold(panel.proc.param(p), false);
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        if (int d = gest::wheelSteps(wheelAcc, w))
            panel.proc.setValue(P_MPH_Z, juce::jlimit(0, 127, panel.proc.value(P_MPH_Z) + d * 6));
    }

private:
    void set(juce::Point<float> p)
    {
        auto r = getLocalBounds().toFloat().reduced(10.0f);
        panel.proc.setValue(P_MPH_X, juce::jlimit(0, 127, (int)std::lround((p.x - r.getX()) / r.getWidth() * 127.0f)));
        panel.proc.setValue(P_MPH_Y, juce::jlimit(0, 127, (int)std::lround((r.getBottom() - p.y) / r.getHeight() * 127.0f)));
        panel.touch(P_MPH_X);
    }
    void timerCallback() override   /* (Z: up while pressed, down after, both over about a third of a second) */
    {
        int z = panel.proc.value(P_MPH_Z), t = pressed ? 127 : 0;
        if (z == t) {
            if (!pressed) {
                stopTimer();
                panel.proc.gestures.hold(panel.proc.param(P_MPH_Z), false);   /* (the ramp is down: Z's gesture ends) */
            }
            return;
        }
        panel.proc.setValue(P_MPH_Z, z < t ? juce::jmin(t, z + 8) : juce::jmax(t, z - 8));
    }
    Panel &panel;
    int shown = -1;
    bool pressed = false;
    float wheelAcc = 0.0f;
};

class Ribbon : public juce::Component, public Panel::Live
{
public:
    explicit Ribbon(Panel &pn) : panel(pn) {}
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat().reduced(1.0f);
        g.setColour(Colour(0xff0b0b0c));
        g.fillRoundedRectangle(r, 3.0f);
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.08f), r.getX(), r.getY(), Colours::white.withAlpha(0.0f), r.getX(), r.getCentreY(), false));
        g.fillRoundedRectangle(r, 3.0f);
        g.setColour(Colours::white.withAlpha(0.14f));
        g.drawRoundedRectangle(r, 3.0f, 0.9f);
        float v = (float)panel.proc.value(P_RIBBON) / 127.0f;
        float x = r.getX() + 4.0f + v * (r.getWidth() - 8.0f);
        const Colour cy(0xffeaf6ff);
        g.setGradientFill(ColourGradient(cy.withAlpha(0.45f), x, r.getCentreY(), cy.withAlpha(0.0f), x + 18.0f, r.getCentreY(), true));
        g.fillEllipse(Rectangle<float>(36.0f, r.getHeight()).withCentre({x, r.getCentreY()}));
        g.setColour(cy);
        g.fillRect(Rectangle<float>(2.0f, r.getHeight() - 6.0f).withCentre({x, r.getCentreY()}));
    }
    void poll() override
    {
        int v = panel.proc.value(P_RIBBON);
        if (v != shown) {
            shown = v;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        right = hostMenu(*this, e, panel.proc.param(P_RIBBON));
        if (right)
            return;
        panel.proc.gestures.hold(panel.proc.param(P_RIBBON), true);   /* (touch to let go: one gesture) */
        set(e.position.x);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (!right)
            set(e.position.x);
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (std::exchange(right, false))
            return;
        panel.proc.setValue(P_RIBBON, 64);   /* (let go: back to the middle) */
        panel.proc.gestures.hold(panel.proc.param(P_RIBBON), false);
    }

private:
    void set(float x)
    {
        auto r = getLocalBounds().toFloat().reduced(4.0f, 0.0f);
        panel.proc.setValue(P_RIBBON, juce::jlimit(0, 127, (int)std::lround((x - r.getX()) / r.getWidth() * 127.0f)));
        panel.touch(P_RIBBON);
    }
    Panel &panel;
    bool right = false;
    int shown = -1;
};

/* ------------------------------------------------------------------------ the MATRIX list --- */
/* the twelve slots on a small display behind glass: SOURCE, DESTINATION, AMOUNT; the chosen slot lit (a click chooses
 * it; the three knobs under it turn it) */
class MatrixView : public juce::Component, public Panel::Live
{
public:
    explicit MatrixView(Panel &pn) : panel(pn) {}
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat();
        g.setColour(Colour(0xff030405));
        g.fillRoundedRectangle(r, 3.0f);
        auto in = r.reduced(6.0f, 4.0f);
        const float rh = in.getHeight() / (float)NMAT;
        const Colour on(0xff3fe8ff), dim(0xff1d6f7c);
        for (int i = 0; i < NMAT; i++) {
            auto row = Rectangle<float>(in.getX(), in.getY() + rh * (float)i, in.getWidth(), rh);
            const int s = panel.proc.value(panel.side(P_MAT_S + i)), d = panel.proc.value(panel.side(P_MAT_D + i)), a = panel.proc.value(panel.side(P_MAT_A + i));
            const bool sel = i == panel.matSel, used = s != MS_OFF && d != MD_OFF;
            if (sel) {
                g.setColour(on.withAlpha(0.16f));
                g.fillRect(row);
            }
            g.setColour(sel ? on : used ? dim.brighter(0.5f) : dim.withAlpha(0.6f));
            g.setFont(font(Face::mono, jmin(12.5f, rh * 0.9f)));
            g.drawText(String(i + 1).paddedLeft('0', 2), row.withWidth(22.0f), Justification::centredLeft, false);
            g.drawText(String(MATSRC_NAME[jlimit(0, NMATSRC - 1, s)]).toUpperCase(), row.withTrimmedLeft(24.0f).withWidth(in.getWidth() * 0.40f), Justification::centredLeft, true);
            g.drawText(String(MATDST_NAME[jlimit(0, NMATDST - 1, d)]).toUpperCase(), row.withTrimmedLeft(24.0f + in.getWidth() * 0.40f).withWidth(in.getWidth() * 0.40f), Justification::centredLeft, true);
            g.drawText(a > 0 ? "+" + String(a) : String(a), row, Justification::centredRight, false);
        }
        /* the glass over it: a soft reflection, darker at the bottom */
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.07f), r.getX(), r.getY(), Colours::white.withAlpha(0.0f), r.getX() + r.getWidth() * 0.5f, r.getY() + r.getHeight() * 0.45f, false));
        g.fillRoundedRectangle(r, 3.0f);
    }
    void poll() override
    {
        uint32_t h = (uint32_t)panel.matSel * 2654435761u + (panel.editB ? 7u : 0u);
        for (int i = 0; i < NMAT * 3; i++)
            h = h * 31u + (uint32_t)panel.proc.value(panel.side(P_MAT_S + i));
        if (h != shown) {
            shown = h;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        auto in = getLocalBounds().toFloat().reduced(6.0f, 4.0f);
        panel.matSel = juce::jlimit(0, NMAT - 1, (int)((e.position.y - in.getY()) / (in.getHeight() / (float)NMAT)));
        panel.touch(P_MAT_D + panel.matSel);
        repaint();
    }

private:
    Panel &panel;
    uint32_t shown = 0;
};

/* ----------------------------------------------------------------- the matrix's pad grid --- */
/* twelve rows (the sources A-L) of eight pads. MODS: each pad a route from its row to a destination of the page the keys
 * 1-4 chose; lit where a route is, the chosen one pink (AMOUNT turns it, a second click takes it out). PRESETS: the pads
 * call up the programs (the keys 1-8 their bank). SEQUENCER: not in this version */
class MatrixGrid : public juce::Component, public Panel::Live
{
public:
    explicit MatrixGrid(Panel &pn) : panel(pn) {}
    juce::Rectangle<float> padAt(int r, int c) const
    {
        return juce::Rectangle<float>(16.0f, 14.0f).withCentre(L::padCentre(r, c) - getPosition().toFloat());
    }
    int slotOf(int r, int c) const
    {
        const int src = r + 1, dst = panel.matPage * 8 + c + 1;
        for (int i = 0; i < NMAT; i++)
            if (panel.proc.value(panel.side(P_MAT_S + i)) == src && panel.proc.value(panel.side(P_MAT_D + i)) == dst)
                return i;
        return -1;
    }
    int stateOf(int r, int c) const
    {
        if (panel.gridMode == 0) {
            const int n = panel.presetBank * 96 + r * 8 + c;
            return n == panel.proc.getCurrentProgram() ? 2 : n < panel.proc.programCount() ? 1 : 0;
        }
        if (panel.gridMode != 1)
            return 0;
        const int i = slotOf(r, c);
        return i < 0 ? 0 : i == panel.matSel ? 2 : 1;
    }
    void paint(juce::Graphics &g) override
    {
        for (int r = 0; r < 12; r++)
            for (int c = 0; c < 8; c++)
                pb::pad(g, padAt(r, c), stateOf(r, c), downR == r && downC == c, r * 31 + c * 7 + 5);
    }
    void poll() override
    {
        uint32_t h = (uint32_t)(panel.gridMode * 7 + panel.matPage * 31 + panel.presetBank * 131 + panel.matSel * 17) + (panel.editB ? 3u : 0u);
        h = h * 31u + (uint32_t)panel.proc.getCurrentProgram();
        for (int i = 0; i < NMAT * 2; i++)
            h = h * 31u + (uint32_t)panel.proc.value(panel.side(P_MAT_S + i));
        if (h != shown) {
            shown = h;
            repaint();
        }
    }
    /* the pad under p: its whole cell counts (half the spacing to each neighbour), not only the lit square */
    bool cellAt(juce::Point<float> p, int &r, int &c) const
    {
        for (r = 0; r < 12; r++)
            for (c = 0; c < 8; c++) {
                const auto m = L::padCentre(r, c) - getPosition().toFloat();
                if (std::abs(p.x - m.x) <= L::PITCH * 0.5f && std::abs(p.y - m.y) <= L::RP * 0.5f)
                    return true;
            }
        return false;
    }
    void mouseMove(const juce::MouseEvent &e) override
    {
        int r, c;
        if (panel.gridMode == 1 && cellAt(e.position, r, c) && (r != hoverR || c != hoverC)) {
            hoverR = r;
            hoverC = c;
            panel.message(juce::String(MATSRC_NAME[r + 1]).toUpperCase() + " > " + juce::String(MATDST_NAME[panel.matPage * 8 + c + 1]).toUpperCase());
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        int r, c;
        if (!cellAt(e.position, r, c))
            return;
        /* (every click counts, however fast: on, off, on ... - no double-click guard) */
        const bool doubled = e.getNumberOfClicks() > 1 && r == lastR && c == lastC;
        lastR = r;
        lastC = c;
        downR = r;
        downC = c;
        repaint();
        if (panel.gridMode == 0) {
            const int n = panel.presetBank * 96 + r * 8 + c;
            if (n < panel.proc.programCount() && !doubled)   /* (a double click loads it once) */
                panel.gotoProgram(n);
            return;
        }
        if (panel.gridMode == 2) {
            panel.message("SEQUENCER: NOT IN THIS VERSION");
            return;
        }
        const int i = slotOf(r, c);
        /* a lit pad: a right click takes the route out at once; a left click picks it (AMOUNT turns it), a
           left click on the picked one takes it out */
        if (i >= 0 && (i == panel.matSel || e.mods.isPopupMenu())) {
            panel.proc.setValue(panel.side(P_MAT_S + i), MS_OFF);
            panel.proc.setValue(panel.side(P_MAT_D + i), MD_OFF);
            panel.proc.setValue(panel.side(P_MAT_A + i), 0);
            panel.message("ROUTE REMOVED");
            return;
        }
        if (i >= 0) {
            panel.matSel = i;
            panel.touch(panel.side(P_MAT_A + i));
            return;
        }
        if (e.mods.isPopupMenu())   /* (a right click on a dark pad: nothing) */
            return;
        for (int k = 0; k < NMAT; k++)
            if (panel.proc.value(panel.side(P_MAT_S + k)) == MS_OFF || panel.proc.value(panel.side(P_MAT_D + k)) == MD_OFF) {
                panel.proc.setValue(panel.side(P_MAT_S + k), r + 1);
                panel.proc.setValue(panel.side(P_MAT_D + k), panel.matPage * 8 + c + 1);
                panel.proc.setValue(panel.side(P_MAT_A + k), 0);
                panel.matSel = k;
                panel.touch(panel.side(P_MAT_A + k));
                return;
            }
        panel.message("MATRIX FULL (32 ROUTES)");
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        downR = downC = -1;
        repaint();
    }

private:
    Panel &panel;
    uint32_t shown = 0;
    int downR = -1, downC = -1, hoverR = -1, hoverC = -1, lastR = -1, lastC = -1;

};
} // namespace

/* ---------------------------------------------------------------------------------- OLED --- */
class Oled : public juce::Component, public Panel::Live
{
public:
    explicit Oled(Panel &p) : panel(p) {}
    void paintWarm(juce::Graphics &g)
    {
        /* the warm-up, as on a cold synth just switched on: WARMING UP with steam either side, a cursor across */
        using namespace juce;
        const float w = panel.proc.warmNow.load();
        if (w <= 0.0f || panel.page != Panel::P_HOME)
            return;
        auto r = getLocalBounds().toFloat().reduced(7.0f, 5.0f);
        auto band = r.removeFromBottom(24.0f);
        g.setColour(Colours::black);
        g.fillRect(band.expanded(2.0f, 1.0f));
        const float t = (float)(Time::getMillisecondCounterHiRes() * 0.001);
        auto f = font(Face::mono, 10.5f);
        g.setFont(f);
        g.setColour(col::oled);
        auto txt = band.removeFromTop(13.0f);
        g.drawText("WARMING UP", txt, Justification::centred, false);
        for (int side = 0; side < 2; side++) {   /* the steam: three wisps rising and wavering, as over a hot cup */
            float cx = side == 0 ? txt.getX() + 12.0f : txt.getRight() - 12.0f;
            for (int k = 0; k < 3; k++) {
                Path p;
                float x0 = cx + (float)(k - 1) * 4.0f, y0 = txt.getBottom();
                p.startNewSubPath(x0, y0);
                for (int j = 1; j <= 8; j++) {
                    float yy = y0 - (float)j * 1.4f;
                    p.lineTo(x0 + 1.4f * std::sin(t * 3.0f + (float)j * 0.9f + (float)k * 2.1f), yy);
                }
                g.setColour(col::oled.withAlpha(0.35f + 0.25f * std::sin(t * 2.0f + (float)k)));
                g.strokePath(p, PathStrokeType(0.9f));
            }
        }
        auto bar = band.reduced(6.0f, 3.5f);
        g.setColour(col::oledDim);
        g.drawRect(bar, 0.8f);
        g.setColour(col::oled);
        g.fillRect(bar.reduced(1.5f).withWidth((bar.getWidth() - 3.0f) * (1.0f - w)));
    }
    void poll() override
    {
        if (panel.proc.warmNow.load() > 0.0f || warmShown) {
            warmShown = panel.proc.warmNow.load() > 0.0f;
            repaint();
        }
        juce::String s = signature();
        if (s != last) {
            last = s;
            repaint();
        }
    }
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat();
        g.setColour(Colour(0xff000000));
        g.fillRoundedRectangle(r, 2.0f);
        auto in = r.reduced(7.0f, 5.0f);
        auto &proc = panel.proc;
        auto mono = [&](float h) { return font(Face::mono, h); };
        auto sans = [&](float h) { return font(Face::label, h); };
        bool transient = Time::getMillisecondCounterHiRes() * 0.001 - panel.shownAt < SHOW_FOR;
        auto page = panel.page;
        if (page == Panel::P_HOME && panel.msg.isNotEmpty() && transient) {
            g.setColour(col::oled);
            g.setFont(sans(15.0f));
            g.drawFittedText(panel.msg, in.toNearestInt(), Justification::centred, 3, 0.8f);
            return;
        }
        if (page == Panel::P_HOME) {
            /* the corners: BPM, CLK DIVIDE; ARP, EFFECT; the program large between */
            const bool small = in.getHeight() < 80.0f;   /* (a low screen: the values without their captions) */
            g.setColour(col::oledDim);
            g.setFont(sans(10.5f));
            if (!small) {
                g.drawText("BPM", in.withHeight(12.0f), Justification::centredLeft, false);
                g.drawText("VALUE", in.withHeight(12.0f), Justification::centredRight, false);
            }
            g.setColour(col::oled);
            g.setFont(mono(14.0f));
            auto row2 = in.withTrimmedTop(small ? 0.0f : 12.0f).withHeight(15.0f);
            g.drawText(String((int)std::lround(proc.bpmNow.load())), row2, Justification::centredLeft, false);
            g.drawText(DIVIDE_NAME[jlimit(0, NDIVIDE - 1, proc.value(P_DIVIDE))], row2, Justification::centredRight, false);
            auto mid = small ? in.withTrimmedTop(16.0f).withTrimmedBottom(16.0f) : in.withTrimmedTop(30.0f).withTrimmedBottom(30.0f);
            if (panel.shownParam >= 0 || panel.shownGlobal) {
                String n, v;
                what(n, v);
                if (false) {
                } else if (transient) {
                    g.setFont(sans(12.5f));
                    g.drawText(n, mid.removeFromTop(14.0f), Justification::centred, true);
                    g.setFont(sans(v.length() > 11 ? 16.0f : 21.0f));
                    g.drawFittedText(v, mid.toNearestInt(), Justification::centred, 1, 0.6f);
                } else
                    nameAndScope(g, mid);
            } else
                nameAndScope(g, mid);
            auto bot = in.withTrimmedTop(in.getHeight() - (small ? 15.0f : 28.0f));
            g.setFont(mono(13.0f));
            g.setColour(proc.value(P_ARP_ON) ? col::oled : col::oledDim);
            g.drawText(PARAMS[P_ARP_MODE].choice[jlimit(0, NARPMODE - 1, proc.value(P_ARP_MODE))], bot.withHeight(15.0f), Justification::centredLeft, false);
            g.setColour(col::oled);
            {
                String mt = String(proc.value(P_VOICES) == VC_24 ? "24" : "12") + (proc.value(P_UNISON) ? " UNI" : " POLY") + (panel.editB ? "  B" : "  A");
                g.drawText(mt, bot.withHeight(15.0f), Justification::centredRight, false);
            }
            if (small)
                return;
            g.setColour(col::oledDim);
            g.setFont(sans(10.5f));
            g.drawText("ARP", bot.withTrimmedTop(15.0f), Justification::centredLeft, false);
            g.drawText("VOICES  EDIT", bot.withTrimmedTop(15.0f), Justification::centredRight, false);
            return;
        }
        if (page == Panel::P_SEQ) {
            auto s = proc.seqCopy();
            bool rec = proc.recording.load();
            int st = rec ? proc.recStepNow.load() : jmax(0, proc.seqStepNow.load());
            g.setColour(col::oled);
            g.setFont(sans(13.5f));
            String head = rec ? (proc.value(P_SEQ_PLAY) ? "TRANSPOSE: play a key" : "RECORD") : "SEQUENCER";
            g.drawText(head, in.removeFromTop(16.0f), Justification::centredLeft, true);
            g.setFont(mono(13.0f));
            g.drawText("Step " + String(st + 1) + " / " + String(jmax<int>(s.length, rec ? st + 1 : 1)) +
                           (proc.seqTransNow.load() ? "  T" + String(proc.seqTransNow.load() > 0 ? "+" : "") + String(proc.seqTransNow.load()) : String()),
                       in.removeFromTop(16.0f), Justification::centredLeft, false);
            static const char *const N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
            int show = rec && st > 0 ? st - 1 : st;
            String notes;
            for (int k = 0; k < SEQ_NOTES; k++) {
                int n = s.note[show % SEQ_STEPS][k];
                if (n == PN_TIE && k == 0)
                    notes = "tie";
                else if (n >= 2)
                    notes += String(N[(n - 2) % 12]) + String((n - 2) / 12 - 2) + " ";
            }
            g.drawFittedText(notes.isEmpty() ? String("rest") : notes, in.removeFromTop(30.0f).toNearestInt(), Justification::centredTop, 2, 0.7f);
            g.setColour(col::oledDim);
            g.setFont(sans(10.5f));
            g.drawText(rec ? "program: rest   write: tie" : "PLAY starts, RECORD records", in, Justification::centredLeft, true);
            return;
        }
        /* a page of lines: the one in hand large */
        auto es = panel.entries();
        if (es.empty())
            return;
        int it = jlimit(0, (int)es.size() - 1, panel.item);
        String title = page == Panel::P_PROGRAM ? "PROGRAM" : "GLOBALS";
        g.setColour(col::oledDim);
        g.setFont(sans(11.0f));
        g.drawText(title, in.removeFromTop(13.0f), Justification::centredLeft, false);
        g.setColour(col::oled);
        g.setFont(sans(14.0f));
        g.drawText(String(it + 1) + ". " + es[(size_t)it].label, in.removeFromTop(18.0f), Justification::centredLeft, true);
        auto &e = es[(size_t)it];
        int v = e.get();
        g.setFont(sans(22.0f));
        g.drawFittedText(e.text ? e.text(v) : String(v), in.removeFromTop(32.0f).toNearestInt(), Justification::centred, 1, 0.6f);
        if (it + 1 < (int)es.size()) {
            g.setColour(col::oledDim);
            g.setFont(sans(11.5f));
            g.drawText(String(it + 2) + ". " + es[(size_t)it + 1].label, in, Justification::centredLeft, true);
        }
    }
    /* the glass over it (as on PROBLEM 6): the room's window out of focus, the lamp's soft diagonal band, the top a touch
       brighter, its lip lit, its foot in the bezel's shadow; a little dust */
    void paintOverChildren(juce::Graphics &g) override
    {
        paintWarm(g);
        using namespace juce;
        auto r = getLocalBounds().toFloat();
        Graphics::ScopedSaveState ss(g);
        Path clip;
        clip.addRoundedRectangle(r, 2.0f);
        g.reduceClipRegion(clip);
        const float w = r.getWidth(), h = r.getHeight();
        {   /* the window, far out of focus: a soft cool glow at the top right, no edges */
            float cx = r.getX() + w * 0.74f, cy = r.getY() + h * 0.05f;
            ColourGradient win(Colour(0xffe6efff).withAlpha(0.10f), cx, cy, Colour(0xffe6efff).withAlpha(0.0f), cx + w * 0.30f, cy, true);
            win.addColour(0.45, Colour(0xffe6efff).withAlpha(0.05f));
            g.setGradientFill(win);
            g.fillEllipse(Rectangle<float>(w * 0.62f, h * 0.9f).withCentre({cx, cy}));
        }
        {   /* the lamp's sheen: a wide diagonal band, its edges fading out softly */
            Graphics::ScopedSaveState s2(g);
            g.addTransform(AffineTransform::shear(-0.55f, 0.0f).translated(h * 0.55f * 0.5f + r.getY() * 0.55f, 0.0f));
            float bx = r.getX() + w * 0.30f, bw = w * 0.30f;
            ColourGradient bg(Colours::white.withAlpha(0.0f), bx - bw * 0.5f, 0.0f, Colours::white.withAlpha(0.0f), bx + bw * 0.5f, 0.0f, false);
            bg.addColour(0.30, Colours::white.withAlpha(0.025f));
            bg.addColour(0.50, Colours::white.withAlpha(0.06f));
            bg.addColour(0.70, Colours::white.withAlpha(0.025f));
            g.setGradientFill(bg);
            g.fillRect(Rectangle<float>(bx - bw * 0.5f, r.getY(), bw, h));
        }
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.06f), 0.0f, r.getY(), Colours::transparentWhite, 0.0f, r.getY() + h * 0.5f, false));
        g.fillRect(r);
        g.setColour(Colours::white.withAlpha(0.16f));
        g.drawHorizontalLine((int)r.getY() + 1, r.getX() + 2.0f, r.getRight() - 2.0f);
        g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.35f), 0.0f, r.getBottom(), Colours::transparentBlack, 0.0f, r.getBottom() - 4.0f, false));
        g.fillRect(r.withTop(r.getBottom() - 4.0f));
        Random rnd(4711);                              /* a little dust, mostly near the edges */
        for (int i = 0; i < 26; i++) {
            float x = r.getX() + rnd.nextFloat() * w, y = r.getY() + rnd.nextFloat() * h;
            float edge = jmin(jmin(x - r.getX(), r.getRight() - x), jmin(y - r.getY(), r.getBottom() - y));
            if (edge > 18.0f && rnd.nextFloat() < 0.7f)
                continue;
            float s = rnd.nextFloat() < 0.9f ? 0.6f + rnd.nextFloat() * 0.6f : 1.3f + rnd.nextFloat() * 0.8f;
            g.setColour(Colours::white.withAlpha(0.10f + rnd.nextFloat() * 0.14f));
            g.fillEllipse(x, y, s, s * (0.7f + rnd.nextFloat() * 0.5f));
        }
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        if (int d = gest::wheelSteps(wheelAcc, w))
            panel.valueTurn(d);
    }
    float wheelAcc = 0.0f;
    void mouseDown(const juce::MouseEvent &e) override
    {
        /* a right click on the home page: PARA (the original's paraphony) or true POLY with 4 or 8 voices */
        if (e.mods.isPopupMenu() && panel.page == Panel::P_HOME && !panel.shownGlobal && panel.shownParam < 0) {
            panel.voiceMenu(getScreenBounds());
            return;
        }
        /* a right click: the host's menu for the parameter on show */
        if (hostMenu(*this, e, panel.shownGlobal ? panel.shownGlobal : panel.shownParam >= 0 ? panel.proc.param(panel.shownParam) : nullptr))
            return;
        dragged = false;
        dragFrom = 0;
        if (panel.page == Panel::P_HOME)
            panel.programMenu(getScreenBounds());
        else if (panel.page != Panel::P_SEQ)
            panel.entryMenu(getScreenBounds());
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (dragFrom == 0)
            return;
        int px = e.mods.isShiftDown() ? 8 : 2;  /* 2 px a step; shift for fine */
        int steps = (dragFrom - e.getPosition().y) / px;
        if (steps != 0) {
            panel.valueTurn(steps);
            dragFrom -= steps * px;
            dragged = true;
        }
    }
private:
    int dragFrom = 0;
    bool dragged = false;
    /* the program's name; while it sounds, the output's scope under it */
    void nameAndScope(juce::Graphics &g, juce::Rectangle<float> mid)
    {
        auto &proc = panel.proc;
        if (proc.scopeLevel.load() < 0.0005f) {
            name(g, mid);
            return;
        }
        g.setColour(col::oled);
        g.setFont(font(Face::label, 15.0f));
        g.drawFittedText(proc.programName(), mid.removeFromTop(17.0f).toNearestInt(), juce::Justification::centred, 1, 0.65f);
        std::vector<float> ys(BrkProcessor::SCOPE_N);
        float pk = 0.0f;
        for (size_t i = 0; i < ys.size(); i++) {
            ys[i] = proc.scope[i].load(std::memory_order_relaxed);
            pk = std::max(pk, std::fabs(ys[i]));
        }
        trace(g, mid.reduced(2.0f, 1.0f), ys, 1.0f / std::max(0.05f, pk));   /* (scaled to fill it: a quiet sound shows too) */
    }
    /* a wave drawn across r (values -1..1 times gain), one line */
    static void trace(juce::Graphics &g, juce::Rectangle<float> r, const std::vector<float> &ys, float gain)
    {
        if (ys.size() < 2) return;
        juce::Path p;
        for (size_t i = 0; i < ys.size(); i++) {
            float x = r.getX() + r.getWidth() * (float)i / (float)(ys.size() - 1);
            float y = r.getCentreY() - juce::jlimit(-1.0f, 1.0f, ys[i] * gain) * r.getHeight() * 0.5f;
            if (i == 0) p.startNewSubPath(x, y); else p.lineTo(x, y);
        }
        g.setColour(col::oledDim);
        g.fillRect(r.getX(), r.getCentreY() - 0.25f, r.getWidth(), 0.5f);
        g.setColour(col::oled);
        g.strokePath(p, juce::PathStrokeType(1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    void name(juce::Graphics &g, juce::Rectangle<float> mid)
    {
        g.setColour(col::oled);
        g.setFont(font(Face::label, 20.0f));
        g.drawFittedText(panel.proc.programName(), mid.toNearestInt(), juce::Justification::centred, 1, 0.65f);
    }
    void what(juce::String &name, juce::String &val) const
    {
        if (panel.shownGlobal) {
            name = panel.shownGlobal->getName(30);
            val = panel.shownGlobal->getCurrentValueAsText();
            return;
        }
        int p = panel.shownParam;
        name = PARAMS[p].name;
        val = panel.valueText(p, panel.proc.value(p));
    }
    juce::String signature() const
    {
        auto &proc = panel.proc;
        bool transient = juce::Time::getMillisecondCounterHiRes() * 0.001 - panel.shownAt < SHOW_FOR;
        juce::String s;
        s << (int)panel.page << "|" << panel.item << "|" << proc.getCurrentProgram() << "|" << (int)std::lround(proc.bpmNow.load()) << "|"
          << (int)transient << "|" << panel.shownParam << "|" << panel.msg << "|"
          << proc.value(P_DIVIDE) << proc.value(P_ARP_MODE) << proc.value(P_ARP_ON) << proc.value(P_VOICES) << proc.value(P_UNISON) << (int)panel.editB;
        juce::String n, v;
        if (panel.page == Panel::P_HOME) {
            if (panel.shownParam >= 0 || panel.shownGlobal)
                what(n, v);
            s << n << v << proc.programName();
            if (proc.scopeLevel.load() >= 0.0005f)
                s << "|" << proc.scopeSeq.load();          /* (the scope moves: repaint) */
        } else if (panel.page == Panel::P_SEQ) {
            auto sd = proc.seqCopy();
            uint64_t h = 1469598103934665603ull;
            for (size_t i = 0; i < sizeof sd; i++)
                h = (h ^ reinterpret_cast<const uint8_t *>(&sd)[i]) * 1099511628211ull;
            s << (juce::int64)h << proc.seqStepNow.load() << "|" << proc.recStepNow.load() << (int)proc.recording.load()
              << proc.seqTransNow.load() << proc.value(P_SEQ_PLAY);
        } else {
            for (auto &e : panel.entries())
                s << e.get() << ",";
        }
        return s;
    }
    bool warmShown = false;
    Panel &panel;
    juce::String last;
};

/* ============================================================================ the panel === */
template <class T, class... A> T *Panel::add(A &&...a)
{
    auto c = std::make_unique<T>(std::forward<A>(a)...);
    T *raw = c.get();
    addAndMakeVisible(*raw);
    if (auto *lv = dynamic_cast<Live *>(raw))
        live.push_back(lv);
    parts.push_back(std::move(c));
    return raw;
}

Panel::BrkPanel(BrkProcessor &p) : proc(p)
{
    f5ui::printScale = 1.2f;             /* (the desktop panel's legends: larger, readable on a 1080p screen) */
    setLookAndFeel(&look);
    setSize(W, H);
    bank = bankOf(proc.getCurrentProgram());
    build();
    for (auto *c : getChildren()) {           /* (each control to its band's place) */
        if (firstOrder)
            break;
        auto b = c->getBounds();
        const float dy = bandShift((float)b.getCentreY());
        if (auto *l = dynamic_cast<Leds *>(c))
            l->moveBy(dy);
        else
            c->setTopLeftPosition(b.getX(), b.getY() + (int)dy);
    }
    startTimerHz(30);
}
Panel::~BrkPanel()
{
    stopTimer();
    if (dialog != nullptr)                       /* (an open WRITE dialog goes with the editor: it uses its look) */
        delete dialog.getComponent();
    setLookAndFeel(nullptr);
}

juce::String Panel::valueText(int p, int v) const
{
    const int a = aOf(p);   /* (synced: a note value, as the side's own SYNC says) */
    const bool synced = (a == P_L1_RATE && proc.value(side(P_LFO_SYNC))) || (a == P_L2_RATE && proc.value(side(P_L2_SYNC))) ||
                        (a == P_L3_RATE && proc.value(side(P_L3_SYNC))) || (a == P_DLY_TIME && proc.value(side(P_DLY_SYNC)));
    char t[40];
    paramText(p, v, t, sizeof t, synced);
    return juce::String(t);
}

void Panel::message(const juce::String &m)
{
    msg = m;
    shownParam = -1;
    shownGlobal = nullptr;
    shownAt = juce::Time::getMillisecondCounterHiRes() * 0.001;
    page = P_HOME;
}

void Panel::touch(int p)
{
    shownParam = p;
    shownGlobal = nullptr;
    msg.clear();
    shownAt = juce::Time::getMillisecondCounterHiRes() * 0.001;
    if (page != P_SEQ)
        page = P_HOME;
}
void Panel::touchGlobal(juce::RangedAudioParameter *p)
{
    shownGlobal = p;
    shownParam = -1;
    msg.clear();
    shownAt = juce::Time::getMillisecondCounterHiRes() * 0.001;
    if (page != P_SEQ)
        page = P_HOME;
}

int Panel::bankOf(int pr) const { return pr < NFACTORY ? pr / 10 : (pr - NFACTORY) / 10; }

void Panel::gotoProgram(int index)
{
    if (index < 0 || index >= proc.programCount())
        return;
    proc.setCurrentProgram(index);
    bank = bankOf(index);
    shownParam = -1;
    shownGlobal = nullptr;
    msg.clear();
    page = P_HOME;
}

/* the pages' lines */
std::vector<Panel::Entry> Panel::entries() const
{
    std::vector<Entry> es;
    auto *self = const_cast<Panel *>(this);
    auto pe = [&](int p, const char *label = nullptr) {
        Entry e;
        e.label = label ? label : PARAMS[p].name;
        e.lo = PARAMS[p].lo;
        e.hi = PARAMS[p].hi;
        e.get = [self, p] { return self->proc.value(p); };
        e.set = [self, p](int v) { self->proc.setValue(p, v); };
        e.text = [self, p](int v) { return self->valueText(p, v); };
        es.push_back(e);
    };
    switch (page) {
    case P_PROGRAM:
        /* what the OB-6 keeps behind a held button or in its globals, here per program */
        for (int p : std::initializer_list<int>{P_VOICES, P_UNI_VOICES, P_UNI_KEYMODE, P_UNI_RETRIG, P_PB_RANGE, P_VINTAGE, P_VCM, P_GLIDE,
                      P_GLIDE_MODE, P_V1_FINE, P_V2_FINE, P_PGM_VOL, P_ARP_MODE, P_ARP_OCT, P_DIVIDE, P_BPM, P_SPLIT_2, P_FINISH})
            pe(p);
        break;
    case P_GLOBAL: {
        auto gp = [&](const char *id, const char *label) {
            auto *q = proc.apvts.getParameter(id);
            Entry e;
            e.label = label;
            auto *ip = dynamic_cast<juce::AudioParameterInt *>(q);
            auto *cp = dynamic_cast<juce::AudioParameterChoice *>(q);
            e.lo = ip ? ip->getRange().getStart() : 0;
            e.hi = ip ? ip->getRange().getEnd() : cp ? cp->choices.size() - 1 : 1;
            e.get = [q, ip, cp] { return ip ? ip->get() : cp ? cp->getIndex() : (q->getValue() > 0.5f ? 1 : 0); };
            e.set = [q, ip, cp](int v) {
                q->beginChangeGesture();
                if (ip)
                    q->setValueNotifyingHost(q->convertTo0to1((float)v));
                else if (cp)
                    q->setValueNotifyingHost(q->convertTo0to1((float)v));
                else
                    q->setValueNotifyingHost(v ? 1.0f : 0.0f);
                q->endChangeGesture();
            };
            e.text = [q, ip, cp](int v) { return (ip || cp) ? q->getText(q->convertTo0to1((float)v), 20) : q->getText(v ? 1.0f : 0.0f, 20); };
            es.push_back(e);
        };
        gp("quality", "Quality (CPU)");
        gp("host_sync", "Host Sync");
        gp("warmup", "Warm-Up on start");
        gp("transpose", "Transpose");
        gp("master_coarse", "Master Coarse");
        gp("master_fine", "Master Fine");
        {
            Entry e;
            e.label = "Window Size";
            e.lo = 5;
            e.hi = 16;
            e.get = [self] { return (int)std::lround(self->proc.uiScale.load() * 10.0f); };
            e.set = [self](int v) {
                if (auto *ed = self->findParentComponentOfClass<BrkEditor>())
                    ed->setSize((int)std::lround(W * v / 10.0), (int)std::lround(H * v / 10.0));
            };
            e.text = [](int v) { return juce::String(v * 10) + " %"; };
            es.push_back(e);
        }
        {
            Entry e;
            e.label = "Compare (the saved sound)";
            e.lo = 0;
            e.hi = 1;
            e.get = [self] { return self->proc.compare ? 1 : 0; };
            e.set = [self](int v) { self->proc.setCompare(v != 0); };
            e.text = [](int v) { return juce::String(v ? "On" : "Off"); };
            es.push_back(e);
        }
        {
            Entry e;
            e.label = "MPE";
            e.lo = 0;
            e.hi = 1;
            e.get = [self] { return self->proc.mpeOn.load() ? 1 : 0; };
            e.set = [self](int v) { self->proc.mpeOn = v != 0; };
            e.text = [](int v) { return juce::String(v ? "On" : "Off"); };
            es.push_back(e);
        }
        {
            Entry e;
            e.label = "Panic (all notes off)";
            e.lo = 0;
            e.hi = 1;
            e.get = [] { return 0; };
            e.set = [self](int) { self->proc.command(BrkProcessor::C_PANIC); };
            e.text = [](int) { return juce::String("turn VALUE"); };
            es.push_back(e);
        }
        {
            Entry e;
            e.label = "Init Patch";
            e.lo = 0;
            e.hi = 1;
            e.get = [] { return 0; };
            e.set = [self](int) { self->gotoProgram(0); };
            e.text = [](int) { return juce::String("turn VALUE"); };
            es.push_back(e);
        }
        break;
    }
    default: break;
    }
    return es;
}

void Panel::openPage(Page p, int at)
{
    page = p;
    item = at;
    msg.clear();
}

void Panel::selectTurn(int d)
{
    if (page == P_HOME) {
        openPage(P_PROGRAM);
        return;
    }
    if (page == P_SEQ) {
        if (d < 0)
            proc.command(BrkProcessor::C_BACK);
        return;
    }
    auto es = entries();
    item = juce::jlimit(0, juce::jmax(0, (int)es.size() - 1), item + d);
}

void Panel::valueTurn(int d)
{
    if (page == P_HOME) {
        if (shownGlobal) {
            proc.gestures.touch(shownGlobal);   /* (a turn or drag: one gesture) */
            if (auto *ip = dynamic_cast<juce::AudioParameterInt *>(shownGlobal))
                shownGlobal->setValueNotifyingHost(shownGlobal->convertTo0to1((float)(ip->get() + d)));
            else
                shownGlobal->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, shownGlobal->getValue() + 0.01f * (float)d));
            shownAt = juce::Time::getMillisecondCounterHiRes() * 0.001;
        } else if (shownParam >= 0) {
            int range = PARAMS[shownParam].hi - PARAMS[shownParam].lo;
            proc.setValue(shownParam, proc.value(shownParam) + d * (range > 300 ? 4 : 1));
            shownAt = juce::Time::getMillisecondCounterHiRes() * 0.001;
        } else
            gotoProgram(((proc.getCurrentProgram() + d) % proc.programCount() + proc.programCount()) % proc.programCount());
        return;
    }
    if (page == P_SEQ)
        return;
    auto es = entries();
    if (es.empty())
        return;
    auto &e = es[(size_t)juce::jlimit(0, (int)es.size() - 1, item)];
    e.set(juce::jlimit(e.lo, e.hi, e.get() + d));
}

void Panel::entryMenu(juce::Rectangle<int> screen)
{
    auto es = entries();
    if (es.empty())
        return;
    int it = juce::jlimit(0, (int)es.size() - 1, item);
    auto e = es[(size_t)it];
    juce::PopupMenu m;
    m.addSectionHeader(e.label);
    int cur = e.get();
    if (e.hi - e.lo > 64) {                      /* a long range: in groups of 32 */
        for (int g0 = e.lo; g0 <= e.hi; g0 += 32) {
            juce::PopupMenu sub;
            int g1 = juce::jmin(e.hi, g0 + 31);
            for (int v = g0; v <= g1; v++)
                sub.addItem(v - e.lo + 1, e.text ? e.text(v) : juce::String(v), true, v == cur);
            m.addSubMenu((e.text ? e.text(g0) : juce::String(g0)) + "  ..  " + (e.text ? e.text(g1) : juce::String(g1)), sub, true,
                         nullptr, cur >= g0 && cur <= g1);
        }
    } else {
        for (int v = e.lo; v <= e.hi; v++)
            m.addItem(v - e.lo + 1, e.text ? e.text(v) : juce::String(v), true, v == cur);
    }
    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(screen).withMinimumWidth(200), [self, e](int r) {
        if (self && r > 0)
            e.set(e.lo + r - 1);
    });
}

void Panel::voiceMenu(juce::Rectangle<int> screen)
{
    juce::PopupMenu m;
    const int vc = proc.value(P_VOICES);
    m.addSectionHeader("VOICES");
    m.addItem(1, "12 voices (as the PolyBrute 12)", true, vc == VC_12);
    m.addItem(2, "24 voices", true, vc == VC_24);
    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(screen).withMinimumWidth(220), [self](int r) {
        if (!self || r <= 0)
            return;
        self->proc.setValue(P_VOICES, r == 2 ? VC_24 : VC_12);
        self->touch(P_VOICES);
    });
}

void Panel::programMenu(juce::Rectangle<int> screen)
{
    juce::PopupMenu m;
    m.addSectionHeader("FACTORY");
    for (int i = 0; i < NFACTORY; i++)
        m.addItem(i + 1, juce::String(i).paddedLeft('0', 3) + "   " + proc.getProgramName(i), true, i == proc.getCurrentProgram());
    m.addSeparator();
    m.addSectionHeader("YOUR PROGRAMS");
    swtd::presets::addGrouped(m, proc.userCategories, proc.getCurrentProgram() - NFACTORY, [this](juce::PopupMenu &t, int u) {
        int i = NFACTORY + u;
        t.addItem(i + 1, juce::String(100 + u) + "   " + proc.getProgramName(i), true, i == proc.getCurrentProgram());
    });
    if (proc.userPrograms.empty())
        m.addItem(-1, "(WRITE keeps the sound as a program of your own)", false, false);
    m.addSeparator();
    m.addItem(900000, "MPE (each note its own bend, pressure, slide)", true, proc.mpeOn.load());
    proc.mpeSlide.addTo(m, 900100, proc.mpeOn.load());
    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(screen).withMinimumWidth(260), [self](int r) {
        if (self && r == 900000)
            self->proc.mpeOn = !self->proc.mpeOn.load();
        else if (self && self->proc.mpeSlide.handle(r, 900100))
            ;
        else if (self && r > 0)
            self->gotoProgram(r - 1);
    });
}

void Panel::writeDialog()
{
    auto *w = new juce::AlertWindow("WRITE", "Keep the sound as a program of your own:", juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel(&look);
    w->addTextEditor("name", proc.programName(), "Name");
    w->addButton("Write", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    pfio::addButtons(*w);   /* Folder, Import... */
    juce::Component::SafePointer<Panel> self(this);
    dialog = w;
    pdlg::showInside(*this, w);
    w->enterModalState(true, juce::ModalCallbackFunction::create([self, w](int r) {
                           if (self && pfio::handle(r, *self, BrkProcessor::programFolder(), ".obm", "program", [self] { if (self) { self->proc.rescanUser(); self->repaint(); } }))
                               return;
                           if (self && r == 1) {
                               int k = pdlg::checked(self->proc.writeProgram(w->getTextEditorContents("name")), *self);
                               if (k >= 0) {
                                   self->bank = self->bankOf(k);
                                   self->message("Written: U" + juce::String(k - NFACTORY + 1).paddedLeft('0', 2));
                               }
                           }
                       }),
                       true);
}

/* ------------------------------------------------------------------------------- the build --- */
namespace L
{
/* the places: the PolyBrute 12's top as the photo shows it, its pixels the panel's units (2576 x 604). Each field:
 * its frame, its fill (0 black, 1 grey, 2 light grey, 3 the effects' black), its name and the strip's colour
 * (0 light grey, 1 STEINER's orange, 2 LADDER's teal) */
struct Fld { float x0, y0, x1, y1; int fill; const char *name; int stripe; float tab; };
constexpr Fld FIELDS[] = {
    {330, 65, 435, 350, 2, "", 0, 0},
    {440, 65, 680, 245, 0, "VCO 1", 0, 0},      {440, 250, 680, 430, 0, "VCO 2", 0, 0},
    {435, 437, 590, 527, 0, "FILTER FM", 0, 0}, {595, 437, 680, 527, 0, "NOISE", 0, 0},
    {683, 65, 775, 527, 0, "MIXER", 0, 0},
    {780, 65, 1018, 245, 0, "STEINER FILTER", 1, 0}, {780, 350, 1018, 527, 0, "LADDER FILTER", 2, 0},
    {1022, 65, 1280, 220, 1, "VCF ENV", 0, 0},  {1022, 225, 1280, 375, 1, "VCA ENV", 0, 0}, {1022, 380, 1280, 527, 1, "MOD ENV", 0, 0},
    {1285, 65, 1545, 220, 1, "LFO 1", 0, 0},    {1285, 225, 1545, 375, 1, "LFO 2", 0, 0},   {1285, 380, 1545, 527, 1, "LFO 3", 0, 0},
    {2020, 152, 2428, 322, 3, "EFFECTS", 0, 2081},
    {2020, 326, 2115, 524, 1, "MOTION REC", 0, 0}, {2120, 326, 2432, 524, 1, "SEQ / ARP", 0, 0},
};
constexpr float LIP = 846;                      /* the walnut lip along the front */
constexpr float BAND = 552;                     /* the blue band under the fields (in the photo's places): the ribbon, STUDIO, PHONE */
/* the layout (swtdr34mz's drawing): on top the sound as on the original (POLYPHONY to LFO 3, a little air between its parts), the
   master knobs in a column on the right; under it EFFECTS, MOTION REC with SEQ / ARP, the display over the matrix, MORPHEE
   upright in the corner; the ribbon, STUDIO, PHONE along the front. Parts are placed where the photo has them, then
   moved by their part's offset (0-5 the top row's parts, 6 EFFECTS, 7 MOTION REC, 8 SEQ / ARP, 9 the display); the
   rest (matrix, master column, MORPHEE, the front) is placed where it goes */
constexpr float DX[10] = {-255, -235, -215, -195, -175, -155, -1950, -1530, -1525, -628},
                DY[10] = {-20, -20, -20, -20, -20, -20, 370, 196, 196, 472};
inline int regionOf(float x, float y)
{
    if (x >= 2015.0f)
        return y < 324.0f ? 6 : x < 2117.0f ? 7 : 8;
    if (x >= 1548.0f)
        return 9;
    return x < 437.0f ? 0 : x < 681.0f ? 1 : x < 778.0f ? 2 : x < 1020.0f ? 3 : x < 1283.0f ? 4 : 5;
}
constexpr float RIGHT = 1470;                   /* the master column's middle */
inline juce::Point<float> mapPt(float x, float y) { const int r = regionOf(x, y); return {x + DX[r], y + DY[r]}; }
inline juce::Rectangle<float> mapRect(juce::Rectangle<float> a) { const int r = regionOf(a.getCentreX(), a.getCentreY()); return a.translated(DX[r], DY[r]); }
constexpr float KS = 74;                        /* a knob's place: its body and its scale */
} // namespace L

void Panel::setSkin(int) {}

void Panel::build()
{
    using juce::Rectangle;
    using namespace L;
    skin = 0;
    legends.clear();
    glyphs.clear();
    /* a knob, fader and key edit the side MORPH's key chose (A, or B while MORPH is lit) */
    auto P = [this](int p) { return [this, p]() -> juce::RangedAudioParameter * { return proc.param(side(p)); }; };
    auto touchP = [this](int p) { return [this, p](juce::RangedAudioParameter *) { touch(side(p)); }; };
    auto place = [](juce::Component *c, float x, float y, float w, float h) { c->setBounds(Rectangle<float>(w, h).withCentre({x, y}).toNearestInt()); };
    auto lab = [this](float x, float y, const juce::String &t, float size = 11.5f, bool ring = false, int align = 0) { legends.push_back({x, y, t, size, ring, align}); };
    auto knob = [&](float x, float y, int p, const juce::String &name, int style = 0, bool zero = false, float s = KS, bool ring = false) {
        auto *c = add<Knob>(*this, P(p), touchP(p), KnobKind::pot);
        c->pstyle = style;
        c->zero = zero;
        place(c, x, y, s, s);
        /* how much it is played: the filters' cutoffs most, the mixer more, the rest each a little its own */
        c->wear = p == P_S_CUT || p == P_L_CUT ? 0.8f : p == P_MX_V1 || p == P_MX_V2 || p == P_MX_N ? 0.55f
                                                    : 0.08f + 0.25f * juce::Random((int)(x * 13 + y * 7)).nextFloat();
        if (name.isNotEmpty())
            lab(x, y + s * (style == 2 || style == 4 ? 0.56f : 0.47f), name, 11.5f, ring);
        return c;
    };
    auto globalKnob = [&](float x, float y, const char *id, const juce::String &name, int style, bool zero, float s, bool ring) {
        auto *c = add<Knob>(*this, [this, id] { return proc.apvts.getParameter(id); }, [this](juce::RangedAudioParameter *q) { touchGlobal(q); }, KnobKind::pot);
        c->pstyle = style;
        c->zero = zero;
        place(c, x, y, s, s);
        lab(x, y + s * (style == 4 ? 0.55f : 0.47f), name, 11.5f, ring);
        return c;
    };
    auto key = [&](float x, float y, std::function<void()> press, std::function<bool()> on, float w = 36, float h = 14, int style = 0) {
        auto *b = add<Btn>(std::move(press), std::move(on));
        b->pstyle = style;
        b->fw = w;
        b->fh = h;
        place(b, x, y, w + 10.0f, h + 10.0f);
        return b;
    };
    auto toggle = [&](float x, float y, int p) {
        auto *b = key(x, y, [this, p] { proc.setValue(side(p), proc.value(side(p)) ? 0 : 1); touch(side(p)); }, [this, p] { return proc.value(side(p)) != 0; });
        b->param = P(p);
        return b;
    };
    /* a key that steps a choice round (its lamps show which) */
    auto cycle = [&](float x, float y, int p, int n, int d = 1) {
        auto *b = key(x, y, [this, p, n, d] { proc.setValue(side(p), (proc.value(side(p)) + d + n) % n); touch(side(p)); }, [] { return false; });
        b->param = P(p);
        return b;
    };
    auto leds = [&](std::vector<juce::Point<float>> pts, std::function<float(int)> level, juce::Colour c = pb::col::led, bool ring = false, float size = 16.0f) {
        auto *l = add<Leds>(pts, std::move(level));
        l->colour = c;
        l->ringLed = ring;
        l->size = size;
        l->fit();
        return l;
    };
    auto choiceLeds = [&](std::vector<juce::Point<float>> pts, int p, int offset = 0) {
        return leds(pts, [this, p, offset](int i) { return proc.value(side(p)) - offset == i ? 1.0f : 0.0f; });
    };
    auto inert = [this](const char *what) { return [this, what] { message(juce::String(what) + ": NOT IN THIS VERSION"); }; };
    auto off = [] { return false; };

    /* ---- the grey block: POLYPHONY, TIMBRALITY, WHEEL, MORPHEE (each a key, its lamps), GLIDE, MORPH */
    {
        const float ky[4] = {99, 166, 238, 314};
        const char *names[4] = {"Polyphony", "Timbrality", "Wheel", "Morphee"};
        auto *pk = key(358, ky[0], [this] {
            const int st = !proc.value(P_UNISON) ? 0 : proc.value(P_UNI_VOICES) > 1 ? 1 : 2;
            if (st == 0) { proc.setValue(P_UNISON, 1); proc.setValue(P_UNI_VOICES, juce::jmax(2, proc.value(P_UNI_VOICES))); }
            else if (st == 1) proc.setValue(P_UNI_VOICES, 1);
            else { proc.setValue(P_UNISON, 0); proc.setValue(P_UNI_VOICES, 4); }
            touch(P_UNISON); }, off, 40, 15);
        pk->param = P(P_UNISON);
        auto *tk = key(358, ky[1], [this] { proc.setValue(P_SPLIT_1, proc.value(P_SPLIT_1) ? 0 : 1); touch(P_SPLIT_1); }, off, 40, 15);
        tk->param = P(P_SPLIT_1);
        cycle(358, ky[2], P_WHEEL_MODE, NWHEELMODE)->fw = 40;
        cycle(358, ky[3], P_MPH_MODE, NMPHMODE)->fw = 40;
        for (int i = 0; i < 4; i++)
            lab(358, ky[i] + 20.0f, names[i], 10.5f, true);
        const std::vector<std::vector<const char *>> L4 = {{"Poly", "Unison", "Mono"}, {"Single", "Layer", "Split"}, {"Matrix", "Cutoff", "Vibrato", "LFO1 Amp"}, {"Matrix", "Arp / Seq", "Morph"}};
        const float y0[4] = {84, 151, 215, 299};
        for (int b = 0; b < 4; b++) {
            std::vector<juce::Point<float>> pts;
            for (size_t i = 0; i < L4[(size_t)b].size(); i++) {
                pts.push_back({391.0f, y0[b] + 15.5f * (float)i});
                lab(398.0f, y0[b] + 15.5f * (float)i, L4[(size_t)b][i], 8.5f, false, 1);
            }
            std::function<float(int)> lv;
            if (b == 0) lv = [this](int i) { const int st = !proc.value(P_UNISON) ? 0 : proc.value(P_UNI_VOICES) > 1 ? 1 : 2; return st == i ? 1.0f : 0.0f; };
            else if (b == 1) lv = [this](int i) { return (proc.value(P_SPLIT_1) ? 2 : 0) == i ? 1.0f : 0.0f; };
            else if (b == 2) lv = [this](int i) { return proc.value(P_WHEEL_MODE) == i ? 1.0f : 0.0f; };
            else lv = [this](int i) { return proc.value(P_MPH_MODE) == i ? 1.0f : 0.0f; };
            leds(pts, lv, pb::col::led, false, 13.0f);
        }
        knob(378, 393, P_GLIDE_RATE, "Glide", 0, false, KS, true);
        auto *m = add<Knob>(*this, [this] { return proc.param(P_MORPH); }, [this](juce::RangedAudioParameter *) { touch(P_MORPH); }, KnobKind::pot);
        m->pstyle = 0;
        place(m, 378, 478, KS, KS);
        lab(355, 501, "A", 9.0f);
        lab(401, 501, "B", 9.0f);
        lab(378, 514, "Morph", 11.5f, true);
    }
    /* ---- VCO 1, VCO 2 */
    knob(480, 113, P_V1_TUNE, "Tune", 0, true, KS, true);
    knob(560, 113, P_V1_METAL, "Metalizer");
    knob(637, 113, P_V1_PW, "Pulse Width");
    knob(480, 200, P_SYNC, "Sync 2 > 1")->stepped = true;
    knob(560, 200, P_V1_TRISAW, "");
    knob(637, 200, P_V1_SQUARE, "");
    knob(477, 297, P_V2_TUNE, "Tune", 0, true, KS, true);
    knob(555, 297, P_V2_SUB, "Sub", 0, false, KS, true);
    knob(633, 297, P_V2_PW, "Pulse Width");
    knob(477, 383, P_FM, "FM 2 > 1");
    knob(555, 383, P_V2_TRISAW, "");
    knob(633, 383, P_V2_SQUARE, "");
    for (float y : {236.0f, 419.0f}) {   /* the wave marks under SAW > TRI and SQUARE */
        const float d = y < 300.0f ? 0.0f : -4.0f;
        glyphs.push_back({Rectangle<float>(9, 7).withCentre({546 + d, y}), 0});
        glyphs.push_back({Rectangle<float>(9, 7).withCentre({574 + d, y}), 1});
        glyphs.push_back({Rectangle<float>(8, 8).withCentre({623 + d, y}), 2});
        glyphs.push_back({Rectangle<float>(10, 7).withCentre({651 + d, y}), 3});
        glyphs.push_back({Rectangle<float>(574 + d, y + 6.0f, 49, 0), 100});   /* (the bracket from TRI to the sum) */
    }
    /* ---- FILTER FM, NOISE */
    knob(473, 483, P_FFM_V2, "VCO 2 > VCF 1");
    knob(553, 483, P_FFM_N, "Noise > VCF 2");
    knob(637, 483, P_N_COLOR, "Noise Colour");
    /* ---- MIXER: each source's level, its key sends it to STEINER (orange), LADDER (teal) or both */
    {
        const int lv[3] = {P_MX_V1, P_MX_V2, P_MX_N}, rt[3] = {P_RT_V1, P_RT_V2, P_RT_N};
        const float ky[3] = {128, 272, 418};
        const char *nm[3] = {"VCO 1", "VCO 2", "Noise"};
        for (int i = 0; i < 3; i++) {
            knob(728, ky[i], lv[i], nm[i]);
            const int p = rt[i];
            auto *b = key(716, ky[i] + 69.0f, [this, p] {
                const int v = proc.value(side(p));
                proc.setValue(side(p), v < 43 ? 64 : v < 86 ? 127 : 0);
                touch(side(p)); }, off, 36, 14);
            b->param = P(p);
            leds({{755.0f, ky[i] + 62.0f}}, [this, p](int) { return proc.value(side(p)) <= 85 ? 1.0f : 0.0f; }, pb::col::orange, true, 17.0f);
            leds({{755.0f, ky[i] + 78.0f}}, [this, p](int) { return proc.value(side(p)) >= 43 ? 1.0f : 0.0f; }, pb::col::teal, true, 17.0f);
        }
    }
    /* ---- STEINER, the middle (KEY TRACK, MASTER CUTOFF), LADDER */
    knob(818, 112, P_S_CUT, "Cutoff");
    knob(898, 112, P_S_RES, "Resonance");
    knob(976, 112, P_S_BRUTE, "Brute Factor");
    knob(818, 198, P_S_MODE, "");
    lab(818, 163, "HP", 9.0f);
    lab(803, 234, "LP", 10.5f);
    lab(834, 234, "BP", 10.5f);
    knob(898, 198, P_S_ENV, "VCF Env Amt", 0, true);
    knob(976, 198, P_S_LEVEL, "Level");
    knob(816, 295, P_KTRACK, "Key Track");
    knob(932, 297, P_M_CUT, "Master Cutoff", 2, false, 80);
    knob(815, 395, P_L_CUT, "Cutoff");
    knob(895, 395, P_L_RES, "Resonance");
    knob(975, 395, P_L_DISTO, "Disto");
    knob(815, 482, P_SERPAR, "");
    lab(794, 517, "Series", 10.5f);
    lab(840, 517, "Para", 10.5f);
    knob(895, 482, P_L_ENV, "VCF Env Amt", 0, true);
    knob(975, 482, P_L_LEVEL, "Level");
    /* ---- the envelopes: VELO / DELAY in the black, A D S R */
    {
        const int ps[3][5] = {{P_FE_VEL, P_FE_ATT, P_FE_DEC, P_FE_SUS, P_FE_REL}, {P_AE_VEL, P_AE_ATT, P_AE_DEC, P_AE_SUS, P_AE_REL},
                              {P_ME_DLY, P_ME_ATT, P_ME_DEC, P_ME_SUS, P_ME_REL}};
        const char *nm[5] = {"Velo", "Attack", "Decay", "Sustain", "Release"};
        const float x[5] = {1051, 1110, 1157, 1204, 1251}, top[3] = {98, 255, 410}, lb[3] = {208, 362, 515};
        for (int e = 0; e < 3; e++)
            for (int i = 0; i < 5; i++) {
                auto *f = add<Fader>(*this, P(ps[e][i]), touchP(ps[e][i]));
                f->setBounds(Rectangle<float>(x[i] - 15.0f, top[e] - 10.0f, 30.0f, 88.0f + 20.0f).toNearestInt());
                lab(x[i], lb[e], e == 2 && i == 0 ? "Delay" : nm[i], 10.5f, true);
            }
    }
    /* ---- LFO 1, 2, 3 */
    {
        const float T[2] = {65, 225};
        const int knobA[2] = {P_L1_PHASE, P_L2_FADE}, rate[2] = {P_L1_RATE, P_L2_RATE}, sync[2] = {P_LFO_SYNC, P_L2_SYNC},
                  wave[2] = {P_L1_WAVE, P_L2_WAVE}, mode[2] = {P_L1_RETRIG, P_L2_MODE};
        const int wg[7] = {4, 1, 3, 5, 0, 6, 7};
        for (int l = 0; l < 2; l++) {
            const float t = T[l];
            knob(1335, t + 47, knobA[l], l == 0 ? "Phase" : "Fade In");
            toggle(1415, t + 47, sync[l]);
            lab(1415, t + 65, "Sync", 10.5f, true);
            knob(1495, t + 47, rate[l], "Rate");
            const int li = l;
            leds({{1534.0f, t + 20.0f}}, [this, li](int) { return juce::jlimit(0.0f, 1.0f, 0.5f + 0.5f * proc.lfoNow[li].load()); }, pb::col::led, false, 13.0f);
            std::vector<juce::Point<float>> pts;
            for (int i = 0; i < 7; i++) {
                pts.push_back({1322.0f + 16.0f * (float)i, t + 93.0f});
                glyphs.push_back({Rectangle<float>(9, 6).withCentre({1322.0f + 16.0f * (float)i, t + 105.0f}), wg[i]});
            }
            choiceLeds(pts, wave[l])->size = 13.0f;
            choiceLeds({{1473.0f, t + 93.0f}, {1495.0f, t + 93.0f}, {1517.0f, t + 93.0f}}, mode[l])->size = 13.0f;
            lab(1473, t + 105, "Mono", 8.5f);
            lab(1495, t + 105, "Poly", 8.5f);
            lab(1518, t + 105, "Retrig", 8.5f);
            cycle(1328, t + 125, wave[l], NLFOSHAPE, -1);
            cycle(1408, t + 125, wave[l], NLFOSHAPE, 1);
            lab(1368, t + 143, "Waveform", 10.5f);
            cycle(1495, t + 125, mode[l], NLFOMODE);
            lab(1495, t + 143, "Mode", 10.5f, true);
        }
        knob(1335, 425, P_L3_CURVE, "Curve");
        knob(1415, 425, P_L3_SYM, "Symmetry");
        knob(1495, 425, P_L3_RATE, "Rate");
        leds({{1534.0f, 400.0f}}, [this](int) { return juce::jlimit(0.0f, 1.0f, 0.5f + 0.5f * proc.lfoNow[2].load()); }, pb::col::led, false, 13.0f);
        const int k3[4] = {P_L3_RETRIG, P_L3_SINGLE, P_L3_SYNC, P_L3_XL1};
        const char *n3[4] = {"Retrig", "Single", "Sync", "x LFO1"};
        for (int i = 0; i < 4; i++) {
            toggle(1319.0f + 64.0f * (float)i, 492, k3[i])->fw = 34;
            lab(1319.0f + 64.0f * (float)i, 510, n3[i], 10.5f, i == 0 || i == 2);
        }
    }
    /* ---- the display block: the program's number, SAVE, SETTINGS, PANEL < >, the screen, the eight keys */
    {
        auto *sg = add<Seg>(*this);
        sg->setBounds(Rectangle<float>(1576, 80, 100, 50).toNearestInt());
        key(1708, 83, [this] { writeDialog(); }, off, 34, 14);
        lab(1708, 101, "Save", 10.0f, true);
        key(1708, 125, [this] { openPage(page == P_HOME ? P_GLOBAL : page == P_GLOBAL ? P_PROGRAM : P_HOME); }, [this] { return page != P_HOME && page != P_SEQ; }, 34, 14);
        lab(1708, 144, "Settings", 10.0f, true);
        auto stepProg = [this](int d) {
            return [this, d] {
                if (page != P_HOME && page != P_SEQ) {
                    selectTurn(d);
                    return;
                }
                const int n = proc.programCount();
                if (n > 0)
                    gotoProgram((juce::jlimit(0, n - 1, proc.getCurrentProgram()) + d + n) % n);
            };
        };
        key(1598, 149, stepProg(-1), off, 30, 12)->text = "<";
        key(1652, 149, stepProg(1), off, 30, 12)->text = ">";
        lab(1625, 165, "Panel", 10.0f);
        auto *o = add<Oled>(*this);
        o->setBounds(Rectangle<float>(1760, 62, 218, 74).toNearestInt());
        oledView = o;
        for (int k = 0; k < 8; k++) {
            const float kx = 1773.0f + 27.3f * (float)k;
            auto *b = key(kx, 159, [this, k] {
                if (gridMode == 1) {
                    if (k < 4) { matPage = k; message("MATRIX PAGE " + juce::String(k + 1) + ": " + juce::String(MATDST_NAME[k * 8 + 1]).toUpperCase() + " ..."); }
                } else if (gridMode == 0)
                    presetBank = k;
            }, [this, k] { return gridMode == 1 ? matPage == k : gridMode == 0 && presetBank == k; }, 21, 13, 5);
            b->text = juce::String(k + 1);
        }
    }
    /* ---- EFFECTS: MODULATION, DELAY, REVERB */
    knob(2065, 213, P_MOD_MIX, "Intensity", 0, false, 64);
    choiceLeds({{2044.0f, 260.0f}, {2066.0f, 260.0f}, {2088.0f, 260.0f}}, P_MOD_TYPE)->size = 13.0f;
    lab(2044, 271, "Chor", 8.5f);
    lab(2066, 271, "Pha", 8.5f);
    lab(2088, 271, "Alt", 8.5f);
    cycle(2066, 290, P_MOD_TYPE, NMODTYPE);
    lab(2066, 307, "Type", 10.5f);
    knob(2160, 202, P_DLY_MIX, "Delay Level", 0, false, 66);
    knob(2238, 202, P_DLY_TIME, "Delay Time", 0, false, 66, true);
    choiceLeds({{2290.0f, 182.0f}, {2312.0f, 182.0f}, {2334.0f, 182.0f}}, P_DLY_TYPE)->size = 13.0f;
    lab(2290, 171, "BBD", 8.5f);
    lab(2312, 171, "Ping", 8.5f);
    lab(2334, 171, "Alt", 8.5f);
    cycle(2312, 206, P_DLY_TYPE, NDLYTYPE);
    lab(2312, 224, "Type", 10.5f, true);
    knob(2390, 202, P_DLY_FB, "Regeneration", 0, false, 66, true);
    knob(2160, 283, P_REV_MIX, "Reverb Level", 0, false, 66);
    knob(2238, 283, P_REV_SIZE, "Reverb Time", 0, false, 66);
    choiceLeds({{2290.0f, 264.0f}, {2312.0f, 264.0f}, {2334.0f, 264.0f}}, P_REV_TYPE)->size = 13.0f;
    lab(2290, 253, "Hall", 8.5f);
    lab(2312, 253, "Plate", 8.5f);
    lab(2334, 253, "Alt", 8.5f);
    cycle(2312, 288, P_REV_TYPE, NREVTYPE);
    lab(2312, 306, "Type", 10.5f);
    knob(2390, 283, P_REV_DAMP, "Damping", 0, false, 66, true);
    /* ---- MOTION REC (on the panel as on the original, not in this version) */
    {
        auto *r = add<Knob>(*this, [] { return (juce::RangedAudioParameter *)nullptr; }, [](juce::RangedAudioParameter *) {}, KnobKind::pot);
        r->pstyle = 0;
        place(r, 2068, 372, KS, KS);
        lab(2068, 406, "Rate", 11.0f);
        key(2068, 427, inert("MOTION REC"), off);
        lab(2068, 444, "REC Arm", 10.0f);
        leds({{2046.0f, 461.0f}, {2068.0f, 461.0f}, {2090.0f, 461.0f}}, [](int i) { return i == 0 ? 1.0f : 0.0f; }, pb::col::led, false, 13.0f);
        lab(2046, 472, "Off", 8.5f);
        lab(2068, 472, "Once", 8.5f);
        lab(2090, 472, "Loop", 8.5f);
        key(2068, 492, inert("MOTION REC"), off);
        lab(2068, 510, "Play", 10.0f);
    }
    /* ---- SEQ / ARP: the arpeggiator's keys (the sequencer's not in this version), TAP, the transport, RATE, GATE */
    {
        const float kx[4] = {2162, 2220, 2278, 2336};
        key(kx[0], 372, inert("SEQUENCER"), off, 38, 15);
        toggle(kx[1], 372, P_ARP_ON)->fw = 38;
        toggle(kx[2], 372, P_ARP_RELATCH)->fw = 38;
        key(kx[3], 372, inert("METRONOME"), off, 38, 15);
        cycle(kx[0], 422, P_ARP_MODE, NARPMODE)->fw = 38;
        cycle(kx[1], 422, P_DIVIDE, NDIVIDE)->fw = 38;
        auto *ol = key(kx[2], 422, [this] { proc.setValue(P_ARP_OCT, proc.value(P_ARP_OCT) % 4 + 1); touch(P_ARP_OCT); }, off, 38, 15);
        ol->param = P(P_ARP_OCT);
        key(kx[3], 422, inert("SWING"), off, 38, 15);
        const char *n1[4] = {"SEQ", "ARP", "Hold", "Metro"}, *n2[4] = {"Play Mode", "Time Div", "Seq Length", "Swing"};
        for (int i = 0; i < 4; i++) {
            lab(kx[i], 391, n1[i], 10.5f, i == 3);
            lab(kx[i], 441, n2[i], 10.5f);
        }
        key(kx[0], 490, [this] {   /* TAP: the time between two taps */
            const double t = juce::Time::getMillisecondCounterHiRes() * 0.001, d = t - tapAt;
            if (d < 0.2)   /* (a bounce: the earlier tap stays the start) */
                return;
            tapAt = t;
            if (d > 0.2 && d < 2.0) {
                proc.setValue(P_BPM, juce::jlimit(30, 250, (int)std::lround(60.0 / d)));
                touch(P_BPM);
            }
        }, off, 44, 22, 1);
        key(kx[1], 490, inert("SEQUENCER RECORD"), off, 44, 22, 2);
        key(kx[2], 490, [this] { proc.setValue(P_ARP_ON, 0); touch(P_ARP_ON); }, off, 44, 22, 3);
        key(kx[3], 490, [this] { proc.setValue(P_ARP_ON, 1); touch(P_ARP_ON); }, [this] { return proc.value(P_ARP_ON) != 0; }, 44, 22, 4);
        knob(2398, 370, P_BPM, "Rate", 1, false, KS, true);
        knob(2398, 455, P_ARP_GATE, "Gate");
    }
    /* the two rows: each part to its place */
    for (auto *c : getChildren()) {
        const auto ctr = c->getBounds().toFloat().getCentre();
        const int r = regionOf(ctr.x, ctr.y);
        if (auto *l = dynamic_cast<Leds *>(c))
            l->shift(DX[r], DY[r]);
        else
            c->setBounds(c->getBounds().translated((int)DX[r], (int)DY[r]));
    }
    for (auto &l : legends) {
        const int r = regionOf(l.x, l.y);
        l.x += DX[r];
        l.y += DY[r];
    }
    for (auto &gl : glyphs)
        gl.r = mapRect(gl.r);

    /* ---- the master column: MASTER VOLUME, FINE TUNE, PHONES, STEREO, FX */
    globalKnob(RIGHT, 80, "volume", "Master Volume", 4, false, KS, false)->wear = 0.55f;
    globalKnob(RIGHT, 190, "master_fine", "Fine Tune", 0, true, KS, true);
    knob(RIGHT, 300, P_PGM_VOL, "Phones");
    knob(RIGHT, 410, P_STEREO, "Stereo");
    {
        auto *fx = key(RIGHT, 498, [this] { proc.setValue(P_FX_MODE, proc.value(P_FX_MODE) == FXM_BYPASS ? FXM_INSERT : FXM_BYPASS); touch(P_FX_MODE); }, off);
        fx->param = P(P_FX_MODE);
        choiceLeds({{RIGHT - 26.0f, 478.0f}, {RIGHT, 478.0f}, {RIGHT + 26.0f, 478.0f}}, P_FX_MODE)->size = 13.0f;
        lab(RIGHT - 26.0f, 467, "Insert", 8.5f);
        lab(RIGHT, 467, "Send", 8.5f);
        lab(RIGHT + 26.0f, 467, "Bypass", 8.5f);
        lab(RIGHT, 516, "FX", 10.5f);
    }
    /* ---- the matrix: AMOUNT and the four round keys on a row, the pads under them */
    {
        auto *a = add<Knob>(*this, [this] { return proc.param(side(P_MAT_A + matSel)); }, [this](juce::RangedAudioParameter *) { touch(side(P_MAT_A + matSel)); }, KnobKind::pot);
        a->pstyle = 3;
        place(a, 958, 682, 50, 50);
        lab(990, 682, "Amount", 10.5f, false, 1);
        const char *rk[4] = {"Presets", "Mods", "Sequencer", "Morph"};
        for (int i = 0; i < 4; i++) {
            const float x = 1090.0f + 80.0f * (float)i;
            Btn *b;
            if (i < 3)
                b = key(x, 675, [this, i] { gridMode = i; if (i == 2) message("SEQUENCER: NOT IN THIS VERSION"); }, [this, i] { return gridMode == i; }, 22, 22);
            else
                b = key(x, 675, [this] { editB = !editB; message(editB ? "MORPH: EDITING B" : "MORPH: EDITING A"); }, [this] { return editB; }, 22, 22);
            b->roundK = true;
            lab(x, 697, rk[i], 9.5f);
        }
        auto *gr = add<MatrixGrid>(*this);
        gr->setBounds(Rectangle<float>(MX0, MY0, 2.0f * HALFW + MGAP, 6.0f * RP).toNearestInt());
    }
    /* ---- MORPHEE, upright in the corner */
    {
        auto *m = add<Morphee>(*this);
        m->setBounds(Rectangle<float>(1412, 522, 116, 308).toNearestInt());
    }
    /* ---- under EFFECTS, MOTION REC and SEQ / ARP: the ribbon across, under it the name and STUDIO / PHONE (the ? and
       Ko-fi beside it) */
    {
        const float y = 752;
        auto *r = add<Ribbon>(*this);
        r->setBounds(Rectangle<float>(132, y - 9.0f, 775, 18).toNearestInt());
        lab(100, y, "Ribbon", 10.5f);
        const float mid = 132.0f + 775.0f * 0.5f;   /* (STUDIO and PHONE in the middle under the ribbon, in sight) */
        key(mid - 28.0f, 800, [this] { if (onStudio) onStudio(); }, off, 40, 15);
        lab(mid - 28.0f, 817, "Studio", 9.5f);
        key(mid + 28.0f, 800, [this, mid] { proc.remote.showPanel(*this, juce::Rectangle<int>(40, 15).withCentre({(int)(mid + 28.0f), 800})); }, [this] { return proc.remote.isEnabled(); }, 40, 15);
        lab(mid + 28.0f, 817, "Phone", 9.5f);
        phoneKey = Rectangle<float>(40, 15).withCentre({mid + 28.0f, 800});
    }
}

/* ------------------------------------------------------------------------------ painting --- */
void Panel::paintBackground(juce::Graphics &g, float sc)
{
    paintBackgroundRaw(g, sc);
}

void Panel::paintBackgroundRaw(juce::Graphics &g, float sc)
{
    using namespace juce;
    using namespace L;
    ignoreUnused(sc);
    auto all = Rectangle<float>(0.0f, 0.0f, (float)W, (float)H);
    pb::coat(g, all);
    printedLabels.clear();
    printedLines.clear();
    auto line = [&](Rectangle<float> r, Colour c) {
        r = mapRect(r);
        g.setColour(c);
        g.fillRect(r);
        printedLines.push_back(r);
    };
    /* the fields */
    const Colour fills[4] = {pb::col::black, pb::col::grey, pb::col::greyLight, pb::col::blackFx};
    const Colour stripes[3] = {pb::col::header, pb::col::orange, pb::col::teal};
    for (auto &f : FIELDS) {
        auto r = mapRect(Rectangle<float>(f.x0, f.y0, f.x1 - f.x0, f.y1 - f.y0));
        pb::field(g, r, fills[f.fill], f.name, stripes[f.stripe], true, f.tab > 0.0f ? f.tab + DX[6] : -1.0f);   /* (EFFECTS: its tab over MODULATION) */
        printedLines.push_back(r.withHeight(3.0f));
    }
    /* the black parts of the envelopes (VELO, DELAY) */
    for (float y : {65.0f, 225.0f, 380.0f}) {
        auto r = mapRect(Rectangle<float>(1022, y + 13.0f, 58, (y < 100 ? 220.0f : y < 300 ? 375.0f : 527.0f) - y - 13.0f));
        g.setColour(Colour(0xff23282e));
        g.fillRect(r);
    }
    /* the thin lines: the grey block's parts, GLIDE / MORPH, the mixer's thirds, the effects' parts */
    for (float y : {134.5f, 202.5f, 281.5f})
        line(Rectangle<float>(332, y, 101, 1.2f), Colour(0xff45464b));
    line(Rectangle<float>(332, 438, 100, 1.2f), pb::col::printDim.withAlpha(0.7f));
    line(Rectangle<float>(332, 527, 100, 1.2f), pb::col::printDim.withAlpha(0.7f));
    for (float y : {235.0f, 380.0f})
        line(Rectangle<float>(686, y, 86, 1.2f), pb::col::header.withAlpha(0.8f));
    line(Rectangle<float>(2120, 158, 1.2f, 164), pb::col::header.withAlpha(0.5f));
    line(Rectangle<float>(2121, 241, 307, 1.2f), pb::col::header.withAlpha(0.5f));
    {
        Graphics::ScopedSaveState ss(g);   /* (the effects' boxed names, in the photo's places) */
        g.addTransform(AffineTransform::translation(DX[6], DY[6]));
        pb::box(g, Rectangle<float>(2033, 167, 64, 13), "Modulation", 9.0f, pb::col::print);
        pb::box(g, Rectangle<float>(2180, 159, 40, 12), "Delay", 9.0f, pb::col::print);
        pb::box(g, Rectangle<float>(2177, 244, 46, 12), "Reverb", 9.0f, pb::col::print);
    }
    {
        Graphics::ScopedSaveState ss(g);   /* (the display block, in the photo's places) */
        g.addTransform(AffineTransform::translation(DX[9], DY[9]));
        auto d = Rectangle<float>(1552, 50, 456, 122);
        g.setColour(Colours::black.withAlpha(0.4f));
        g.fillRoundedRectangle(d.translated(1.0f, 2.0f), 5.0f);
        g.setColour(Colour(0xff26282b));
        g.fillRoundedRectangle(d, 5.0f);
        auto bez = Rectangle<float>(1756, 58, 226, 82);
        g.setColour(Colour(0xff0d0e0f));
        g.fillRoundedRectangle(bez, 3.0f);
    }
    {   /* the matrix's frame and its rows' names */
        auto m = Rectangle<float>(MX0 - 4.0f, 653, 2.0f * HALFW + MGAP + 8.0f, 177);
        g.setColour(Colour(0xff2a3d51));
        g.fillRect(m);
        g.setColour(pb::col::print.withAlpha(0.75f));
        g.drawRect(m, 1.2f);
        printedLines.push_back(m.withHeight(1.2f));
        printedLines.push_back(m.withY(m.getBottom() - 1.2f).withHeight(1.2f));
        {   /* its name on a tab at the top, like every other section (a click on it zooms the matrix) */
            auto f = f5ui::font(Face::label, 10.5f).boldened();
            const float tw = f5ui::textWidth(f, "MOD MATRIX") + 30.0f, th = 12.0f, cx = m.getCentreX();
            juce::Path tab;
            tab.startNewSubPath(cx - tw * 0.5f, m.getY());
            tab.lineTo(cx + tw * 0.5f, m.getY());
            tab.lineTo(cx + tw * 0.5f - 5.0f, m.getY() + th);
            tab.lineTo(cx - tw * 0.5f + 5.0f, m.getY() + th);
            tab.closeSubPath();
            g.setColour(pb::col::header);
            g.fillPath(tab);
            g.setColour(pb::col::ink);
            g.setFont(f);
            g.drawText("MOD MATRIX", Rectangle<float>(tw, th - 1.0f).withCentre({cx, m.getY() + th * 0.5f + 0.5f}), Justification::centred, false);
        }
        const char *rows[12] = {"VCF Env", "Mod Env", "Voices", "LFO 1", "LFO 2", "LFO 3", "Key / Seq", "Velocity", "Aftertouch", "Wheel + X", "Ribbon + Y", "Exp 2 + Z"};
        for (int i = 0; i < 12; i++) {
            const float y = padCentre(i, 0).y, x0 = MX0 + (float)(i / 6) * (HALFW + MGAP);
            g.setColour(pb::col::print);
            g.drawEllipse(Rectangle<float>(14, 14).withCentre({x0 + 8.0f, y}), 0.9f);
            g.setFont(font(Face::label, 9.5f).boldened());
            g.drawText(String::charToString((juce_wchar)('A' + i)), Rectangle<float>(14, 14).withCentre({x0 + 8.0f, y}), Justification::centred, false);
            g.setFont(font(Face::label, 12.0f).boldened());   /* (readable at the standard size: a user could not read them at 7) */
            g.drawFittedText(rows[i], Rectangle<float>(x0 + 18.0f, y - 8.0f, LABW - 19.0f, 16).toNearestInt(), Justification::centredLeft, 1, 0.8f);
        }
    }
    /* the faders' slots */
    for (auto *c : getChildren())
        if (auto *f = dynamic_cast<Fader *>(c))
            pb::faderSlot(g, f->track() + f->getPosition().toFloat());
    /* the knobs' print (their scale, the dials, AMOUNT's black disc) */
    for (auto *c : getChildren())
        if (auto *k = dynamic_cast<Knob *>(c))
            if (k->pstyle >= 0)
                pb::knobPrint(g, k->getBounds().toFloat(), k->pstyle, k->zero, k->getX() * 3 + k->getY());
    /* the wheels' surround, the glyphs, the legends */
    for (auto &gl : glyphs) {
        if (gl.what == 100) {
            g.setColour(pb::col::printDim);
            g.drawLine(gl.r.getX(), gl.r.getY(), gl.r.getRight(), gl.r.getY(), 0.9f);
            g.drawLine(gl.r.getX(), gl.r.getY() - 3.0f, gl.r.getX(), gl.r.getY(), 0.9f);
            g.drawLine(gl.r.getRight(), gl.r.getY() - 3.0f, gl.r.getRight(), gl.r.getY(), 0.9f);
        } else
            pb::glyph(g, gl.r, gl.what, pb::col::print);
    }
    for (auto &l : legends) {
        auto f = font(Face::label, l.size);   /* (the original's light print: regular weight) */
        const float tw = textWidth(f, l.t);
        auto r = l.align == 1 ? Rectangle<float>(l.x, l.y - l.size * 0.6f, tw + 2.0f, l.size * 1.2f)
                              : Rectangle<float>(tw + 4.0f, l.size * 1.2f).withCentre({l.x + (l.ring ? 4.0f : 0.0f), l.y});
        g.setColour(pb::col::print);
        g.setFont(f);
        g.drawText(l.t, r, l.align == 1 ? Justification::centredLeft : Justification::centred, false);
        if (l.ring) {
            g.setColour(Colour(0xffb9d36c).withAlpha(0.8f));   /* (the small ring before a name, as printed on the original) */
            g.drawEllipse(Rectangle<float>(5.0f, 5.0f).withCentre({r.getX() - 3.0f, l.y}), 0.9f);
        }
        printedLabels.push_back({r.reduced(2.0f, l.size * 0.25f), l.t});
    }
    pb::logo(g, Rectangle<float>(70, 778, 300, 56));   /* (the name, as the original prints its own) */
    /* the lamp up left: its reflection in the paint, and every knob and key casting its soft shadow away from it */
    {
        Graphics::ScopedSaveState lampState(g);   /* (the shadows leave a faint colour set: the wood after them is drawn whole) */
        const auto pan = Rectangle<float>(44, 0, (float)W - 108.0f, LIP);
        pb::lamp(g, pan);
        std::vector<pb::Caster> casters;
        for (auto *c : getChildren()) {
            if (!c->isVisible())
                continue;
            Path foot;
            float h = 0.0f;
            if (auto *k = dynamic_cast<Knob *>(c)) {
                const auto b = k->getBounds().toFloat();
                const float s = jmin(b.getWidth(), b.getHeight());
                const bool spun = k->pstyle == 2 || k->pstyle == 3;
                if (k->pstyle < 0)
                    continue;
                const float R = s * (k->pstyle == 2 ? 0.31f : k->pstyle == 3 ? 0.29f : 0.295f);
                foot.addEllipse(Rectangle<float>(R * 2.0f, R * 2.0f).withCentre(b.getCentre() + Point<float>(R * 0.05f, R * 0.09f)));
                h = R * (spun ? 0.75f : 1.15f);
            } else if (auto *bt = dynamic_cast<Btn *>(c)) {
                if (!(bt->roundK || bt->pstyle >= 0))
                    continue;
                const auto r = bt->cap() + bt->getPosition().toFloat();
                if (bt->roundK)
                    foot.addEllipse(r);
                else
                    foot.addRoundedRectangle(r, jmin(r.getHeight() * 0.22f, 3.0f));
                h = jmin(r.getWidth(), r.getHeight()) * 0.45f;
            } else
                continue;
            casters.push_back({foot, h});
        }
        pb::castShadows(g, casters, pan);
    }
    /* the cheeks and the walnut lip, the maker's tag on it */
    p6p::drawWoodCheek(g, Rectangle<float>(0, 0, 44, (float)H), false, 11);
    p6p::drawWoodCheek(g, Rectangle<float>((float)W - 64.0f, 0, 64, (float)H), true, 23);
    {
        auto lip = Rectangle<float>(44, LIP, (float)W - 64.0f - 44.0f, (float)H - LIP);
        Graphics::ScopedSaveState ss(g);
        g.addTransform(AffineTransform::rotation(-MathConstants<float>::halfPi, lip.getCentreX(), lip.getCentreY()));
        p6p::drawWoodCheek(g, Rectangle<float>(lip.getHeight(), lip.getWidth()).withCentre(lip.getCentre()), false, 31);
    }
    g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.5f), 0.0f, LIP, Colours::black.withAlpha(0.0f), 0.0f, LIP + 6.0f, false));
    g.fillRect(Rectangle<float>(44, LIP, (float)W - 108.0f, 6.0f));
    for (float x : {44.0f, (float)W - 64.0f}) {   /* (the cheeks' shadow on the panel) */
        const bool left = x < 100.0f;
        g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.45f), x, 0.0f, Colours::transparentBlack, x + (left ? 10.0f : -10.0f), 0.0f, false));
        g.fillRect(left ? Rectangle<float>(x, 0.0f, 10.0f, LIP) : Rectangle<float>(x - 10.0f, 0.0f, 10.0f, LIP));
    }
    drawTag(g, Rectangle<float>(150.0f, 18.0f).withCentre({150.0f, (LIP + (float)H) * 0.5f}), Colour(0xffe9dccb));
    /* use: dust and wear only between the parts */
    std::vector<Rectangle<float>> keepOut;
    std::vector<Point<float>> played;
    for (auto *c : getChildren())
        if (c->isVisible())
            keepOut.push_back(c->getBounds().toFloat());
    {   /* dust between the parts: around a knob only outside the knob itself (it lies among the scale's ticks) */
        std::vector<Rectangle<float>> tight;
        for (auto *c : getChildren())
            if (c->isVisible()) {
                auto b = c->getBounds().toFloat();
                if (auto *k = dynamic_cast<Knob *>(c); k != nullptr && k->pstyle >= 0 && k->pstyle != 3)
                    b = b.withSizeKeepingCentre(jmin(b.getWidth(), b.getHeight()) * 0.72f, jmin(b.getWidth(), b.getHeight()) * 0.72f);
                tight.push_back(b);
            }
        pb::dust(g, Rectangle<float>(48, 4, (float)W - 116.0f, LIP - 6.0f), tight, 600, 4711);
    }
    pb::hairs(g, Rectangle<float>(50, 4, (float)W - 120.0f, LIP - 8.0f), keepOut, 16, 77);
    rvart::wear(g, Rectangle<float>(44, 0, (float)W - 108.0f, LIP), 1.0f / jmax(1.0f, g.getInternalContext().getPhysicalPixelScaleFactor()), played, keepOut);
}

void Panel::paint(juce::Graphics &g)
{
    float sc = g.getInternalContext().getPhysicalPixelScaleFactor();
    /* (under the section zoom: the whole panel at the size without the zoom, the shown section sharp on top) */
    float full = sharp.full(sc);
    if (sharp.remake(background, backgroundScale, full)) {
        backgroundScale = full;
        background = swtd::picture(juce::Image::RGB, juce::jmax(1, (int)std::ceil(W * full)), juce::jmax(1, (int)std::ceil(H * full)), true);
        juce::Graphics bg(background);
        bg.addTransform(juce::AffineTransform::scale(full));
        paintBackground(bg, full);
    }
    g.drawImage(background, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    sharp.draw(g, sc, backgroundScale, [this](juce::Graphics &zg, float d) { paintBackground(zg, d); });
}

void Panel::timerCallback()
{
    for (auto *l : live)
        l->poll();
    /* (a moment's message gone: home again) */
    if (msg.isNotEmpty() && juce::Time::getMillisecondCounterHiRes() * 0.001 - shownAt > SHOW_FOR + 0.8)
        msg.clear();
}

/* ============================================================================== the editor === */
BrkEditor::BrkEditor(BrkProcessor &p) : AudioProcessorEditor(&p), proc(p), panel(p)
{
    addAndMakeVisible(panel);
    panel.setBounds(0, 0, BrkPanel::W, BrkPanel::H);
    zoom.setSections(panel.zoomSections());   /* (the section zoom: a click on a section's name) */
    const double W = BrkPanel::W, H = BrkPanel::H;
    /* the window: never larger than the screen it opens on (a MacBook Air too); the first time as large as the screen
     * comfortably allows, after that as it was left */
    auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        area = d->userArea;
    double fit = juce::jmin((area.getWidth() - 40) / W, (area.getHeight() - 90) / H);
    fit = juce::jlimit(0.4, 1.6, fit);
    /* the size it was left at, read before the limits below resize the empty window (that resize would otherwise
     * overwrite it with the smallest size); a new instance: the size last used anywhere */
    const double keptScale = (double)proc.uiScale.load();
    const bool keptSet = proc.uiScaleSet;
    setResizable(true, true);
    setResizeLimits((int)(W * 0.4), (int)(H * 0.4), (int)(W * juce::jmax(0.5, fit)), (int)(H * juce::jmax(0.5, fit)));
    getConstrainer()->setFixedAspectRatio(W / H);
    double s = keptSet ? keptScale : winsize::last("BRUTKASTEN", juce::jmin(1.0, juce::jmin(0.7 * area.getWidth() / W, 0.7 * area.getHeight() / H)));
    s = juce::jlimit(0.4, fit, s);
    sized = true;
    setSize((int)std::lround(W * s), (int)std::lround(H * s));
    help.withManual(kManual, "BRUTKASTEN");
    addAndMakeVisible(help);
    if (!studio || !studio->isVisible())   /* (? and Ko-fi as a pair in the middle of the top edge) */
        help.place(((float)BrkPanel::W * 0.5f - 11.5f) / (float)BrkPanel::W, 23.0f / (float)BrkPanel::H, 18.0f / (float)BrkPanel::W);
    swtd::fitToScreen(*this);   /* never larger than the screen it opens on */
    studio = std::make_unique<StudioView>(proc, panel);
    addChildComponent(*studio);
    studioZoom = std::make_unique<szoom::Driver>(*this, *studio, (float)StudioView::W, (float)StudioView::H, f5ui::col::legend, f5ui::col::legend);
    studioZoom->setSections(studio->zoomSections());
    studio->onPanel = [this] { showView(0); };
    panel.onStudio = [this] { showView(1); };
    if (proc.uiView.load() == 1)
        showView(1);
    tips.setFinder([this](juce::Component &c, juce::Point<int> pt) -> swtd::Found {
        juce::ignoreUnused(c, pt);
        swtd::Found f;
        if (studio != nullptr && studio->isParentOf(&c))
            return studio->tipAt(c, pt);
        if (auto *k = dynamic_cast<Knob *>(&c)) f = k->tip(); else if (auto *k = dynamic_cast<Btn *>(&c)) f = k->tip(); else if (auto *k = dynamic_cast<Leds *>(&c)) f = k->tip();
        return f;
    });
    if (welcome::pending("BRUTKASTEN")) {
        welcome::Card::Info wi;
        wi.plugin = "BRUTKASTEN";
        wi.title = "BRUTKASTEN";
        wi.glow = f5ui::col::cyan;
        for (int i = 1; i < f5::NFACTORY && i <= 3; i++)
            wi.signature.add(juce::String(f5::FACTORY[i].name).fromFirstOccurrenceOf("SIG ", false, false));
        welcomeCard = std::make_unique<welcome::Card>(wi);
        welcomeCard->onClose = [sp = juce::Component::SafePointer<BrkEditor>(this)] {
            if (sp != nullptr)
                sp->welcomeCard.reset();
        };
        addAndMakeVisible(*welcomeCard);
        welcomeCard->setBounds(getLocalBounds());
    }
}

BrkEditor::~BrkEditor()
{
    studioZoom.reset();
    studio.reset();
}

void BrkEditor::showView(int v)
{
    proc.uiView = v;
    const bool st = v == 1;
    zoom.setPanelSize((float)BrkPanel::W, (float)BrkPanel::H);   /* (a view change ends either zoom) */
    if (studioZoom != nullptr)
        studioZoom->setPanelSize((float)StudioView::W, (float)StudioView::H);
    studio->setVisible(st);
    panel.setVisible(!st);
    help.setVisible(!st);
    help.kofiButton().setVisible(!st);
    /* the panel is very wide, STUDIO is not: the window takes the shape of the view, keeping its width */
    const double vw = st ? StudioView::W : BrkPanel::W, vh = st ? StudioView::H : BrkPanel::H;
    const int w = getWidth();
    getConstrainer()->setFixedAspectRatio(vw / vh);
    setResizeLimits((int)(vw * 0.3), (int)(vh * 0.3), (int)(vw * 1.6), (int)(vh * 1.6));
    sized = false;
    setSize(w, (int)std::lround(w * vh / vw));
    sized = true;
    resized();
}

void BrkEditor::resized()
{
    if (studio != nullptr) {
        studio->setBounds(0, 0, StudioView::W, StudioView::H);
        if (studioZoom != nullptr)
            studioZoom->resized();   /* (STUDIO's scale, or its zoomed card's) */
        else
            studio->setTransform(juce::AffineTransform::scale((float)getWidth() / (float)StudioView::W));
    }
    if (welcomeCard != nullptr)
        welcomeCard->setBounds(getLocalBounds());
    if (!studio || !studio->isVisible())
        help.place(((float)BrkPanel::W * 0.5f - 11.5f) / (float)BrkPanel::W, 23.0f / (float)BrkPanel::H, 18.0f / (float)BrkPanel::W);
    float s = (float)getWidth() / (float)BrkPanel::W;
    if (studio != nullptr && studio->isVisible()) {
        if (welcomeCard == nullptr && sized)
            winsize::remember("BRUTKASTEN", (double)s);
        return;
    }
    zoom.resized();                          /* (the panel\'s scale, or the zoomed section\'s) */
    if (!sized)
        return;
    proc.uiScale = s;
    proc.uiScaleSet = true;
    winsize::remember("BRUTKASTEN", (double)s);
}

/* the section zoom's sections: each frame and its name, as the panel's picture draws them */
juce::StringArray BrkPanel::layoutProblems()
{
    juce::StringArray out;
    {   /* (the background drawn once: its lines recorded) */
        juce::Image im = swtd::picture(juce::Image::RGB, 8, 8, true);
        juce::Graphics g(im);
        g.addTransform(juce::AffineTransform::scale(8.0f / (float)W));
        paintBackgroundRaw(g, 1.0f);
    }
    struct Part { juce::String what; juce::Point<float> c; float r; juce::Rectangle<float> box; };
    std::vector<Part> parts;
    for (auto *c : getChildren()) {
        if (!c->isVisible())
            continue;
        auto b = c->getBounds().toFloat();
        juce::String nm = juce::String(typeid(*c).name()).fromLastOccurrenceOf("N", false, false) + " at " + juce::String((int)b.getCentreX()) + "," + juce::String((int)b.getCentreY());
        if (auto *k = dynamic_cast<Knob *>(c))
            parts.push_back({nm, b.getCentre(), (k->scaled() ? 0.45f : 0.36f) * b.getWidth(), {}});
        else if (auto *bt = dynamic_cast<Btn *>(c))
            parts.push_back({nm, {}, 0.0f, (bt->cap() + b.getPosition()).expanded(2.0f)});
        else if (auto *l = dynamic_cast<Leds *>(c)) {
            for (auto &q : l->points())                  /* (each LED: its body, not the glow's room) */
                parts.push_back({nm, {}, 0.0f, juce::Rectangle<float>(9.0f, 7.0f).withCentre(q)});
        }
        else if (dynamic_cast<szoom::Tab *>(c) == nullptr)   /* (a section's name: a click area over its title) */
            parts.push_back({nm, {}, 0.0f, b});
    }
    auto hits = [](const Part &p, juce::Rectangle<float> r) {
        if (p.r > 0.0f) {
            float x = juce::jlimit(r.getX(), r.getRight(), p.c.x), y = juce::jlimit(r.getY(), r.getBottom(), p.c.y);
            return p.c.getDistanceFrom({x, y}) < p.r;
        }
        return p.box.intersects(r);
    };
    for (auto &l : printedLines)
        for (auto &p : parts)
            if (hits(p, l))
                out.add("line " + l.toString() + " crosses " + p.what);
    for (size_t i = 0; i < printedLabels.size(); i++) {
        auto &a = printedLabels[i];
        for (auto &l : printedLines)
            if (a.first.intersects(l))
                out.add("legend '" + a.second + "' on a line " + l.toString());
        for (size_t j = i + 1; j < printedLabels.size(); j++)
            if (a.first.reduced(1.0f).intersects(printedLabels[j].first.reduced(1.0f)))
                out.add("legend '" + a.second + "' touches '" + printedLabels[j].second + "'");
        for (auto &p : parts) {
            Part q = p;
            if (q.r > 0.0f)
                q.r = q.r / 0.45f * 0.36f;   /* (a legend may sit by the scale's ticks, not on the knob) */
            if (hits(q, a.first.reduced(1.0f)))
                out.add("legend '" + a.second + "' on " + p.what);
        }
    }
    for (size_t i = 0; i < parts.size(); i++)
        for (size_t j = i + 1; j < parts.size(); j++) {
            auto &a = parts[i], &b = parts[j];
            bool o = a.r > 0.0f && b.r > 0.0f ? a.c.getDistanceFrom(b.c) < a.r + b.r - 2.0f
                   : a.r > 0.0f ? hits(a, b.box) : b.r > 0.0f ? hits(b, a.box) : a.box.intersects(b.box);
            if (o)
                out.add(a.what + " overlaps " + b.what);
        }
    return out;
}

std::vector<szoom::Section> BrkPanel::zoomSections()
{
    using namespace L;
    std::vector<szoom::Section> v;
    for (auto &f : FIELDS)
        if (f.name[0] != 0) {
            const float cx = f.tab > 0.0f ? f.tab : (f.x0 + f.x1) * 0.5f;
            v.push_back({mapRect({f.x0, f.y0, f.x1 - f.x0, f.y1 - f.y0}), mapRect(juce::Rectangle<float>(cx - 50.0f, f.y0, 100.0f, 14.0f))});
        }
    /* the matrix (with its display and keys): a click on its rows' names zooms it */
    const auto mx = juce::Rectangle<float>(MX0 - 4.0f, 653, 2.0f * HALFW + MGAP + 8.0f, 177);
    v.push_back({mx.withTop(mx.getY() - 150.0f), juce::Rectangle<float>(100.0f, 12.0f).withCentre({mx.getCentreX(), mx.getY() + 6.0f})});   /* (its MOD MATRIX tab) */
    return v;
}
