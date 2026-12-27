/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz */
/* The first start: a new player gets a one-time welcome card (this is an instrument to learn, not a preset
 * dispenser: start from the INIT PATCH, learn from the three SIGNATURE sounds, show your own on Discord).
 * A player who had the plugin before gets no card; the caller keeps the old factory bank for them instead.
 * State: one small file per plugin in the user's app data ("new" -> card pending, "existing", "seen"). */
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace welcome
{
inline juce::File stateFile(const juce::String &plugin)
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile(plugin).getChildFile("welcome.txt");
}

/* call once at start-up; usedBefore: anything of the plugin's on disk already (window size, program folder).
 * Returns true exactly once, for a player who had the plugin before this version (keep the old bank for them). */
inline bool firstRun(const juce::String &plugin, bool usedBefore)
{
    auto f = stateFile(plugin);
    if (f.existsAsFile())
        return false;
    f.getParentDirectory().createDirectory();
    f.replaceWithText(usedBefore ? "existing" : "new");
    return usedBefore;
}

inline bool pending(const juce::String &plugin) { return stateFile(plugin).loadFileAsString().trim() == "new"; }
inline void seen(const juce::String &plugin) { stateFile(plugin).replaceWithText("seen"); }

/* the card: drawn over the whole editor (a dimmed panel behind), three steps, two buttons */
class Card : public juce::Component
{
  public:
    struct Info {
        juce::String plugin, title;            /* the state file's key; the name on the card */
        juce::StringArray signature;           /* the three SIGNATURE sounds' names */
        juce::Colour glow{0xff22e3ff};         /* the plugin's one light colour */
        juce::String discord{"https://discord.gg/QEp8KqBcdG"};
    };
    explicit Card(Info i) : info(std::move(i))
    {
        for (auto *b : {&go, &chat}) {
            b->setColour(juce::TextButton::buttonColourId, juce::Colour(0xff10161b));
            b->setColour(juce::TextButton::textColourOffId, juce::Colours::white);
            addAndMakeVisible(*b);
        }
        go.setColour(juce::TextButton::buttonColourId, info.glow.withAlpha(0.85f));
        go.setColour(juce::TextButton::textColourOffId, juce::Colours::black);
        go.onClick = [this] { close(); };
        chat.onClick = [this] { juce::URL(info.discord).launchInDefaultBrowser(); };
        setWantsKeyboardFocus(true);
        setLookAndFeel(&lnf);
    }
    ~Card() override { setLookAndFeel(nullptr); }
    std::function<void()> onClose;

    void resized() override
    {
        card = getLocalBounds().toFloat().withSizeKeepingCentre(juce::jmin(getWidth() * 0.86f, 760.0f * k()),
                                                                 juce::jmin(getHeight() * 0.86f, 390.0f * k()));
        auto r = card.reduced(28 * k()).toNearestInt();
        auto row = r.removeFromBottom(juce::roundToInt(44 * k()));
        int w = juce::roundToInt(200 * k()), gap = juce::roundToInt(14 * k());
        auto both = row.withSizeKeepingCentre(w * 2 + gap, row.getHeight());
        chat.setBounds(both.removeFromLeft(w));
        both.removeFromLeft(gap);
        go.setBounds(both);
    }

    void paint(juce::Graphics &g) override
    {
        const float s = k();
        g.fillAll(juce::Colours::black.withAlpha(0.72f));
        /* the card: dark glass, a soft lamp from the upper left, a thin bright rim */
        juce::Path p;
        p.addRoundedRectangle(card, 14 * s);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff1a2228), card.getX(), card.getY(), juce::Colour(0xff0a0e11),
                                               card.getRight(), card.getBottom(), false));
        g.fillPath(p);
        g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.07f), card.getX(), card.getY(),
                                               juce::Colours::transparentWhite, card.getCentreX(), card.getCentreY(), true));
        g.fillPath(p);
        g.setColour(info.glow.withAlpha(0.35f));
        g.strokePath(p, juce::PathStrokeType(1.2f * s));

        auto r = card.reduced(28 * s);
        g.setColour(juce::Colours::white);
        g.setFont(juce::FontOptions(26 * s, juce::Font::bold));
        g.drawText("WELCOME TO " + info.title.toUpperCase(), r.removeFromTop(34 * s), juce::Justification::centred);
        g.setColour(juce::Colour(0xffb7c6ce));
        g.setFont(juce::FontOptions(15 * s));
        g.drawFittedText("This is an instrument to learn, not a preset dispenser. The sound is yours to make.",
                         r.removeFromTop(40 * s).toNearestInt(), juce::Justification::centred, 2);
        r.removeFromTop(10 * s);
        r.removeFromBottom(60 * s);

        const juce::String heads[3] = {"1  START FROM INIT", "2  LEARN FROM 3 SIGNATURES", "3  SHARE ON DISCORD"};
        const juce::String text[3] = {
            "Pick the INIT PATCH and turn one knob at a time - listen to what each one does.",
            "Open " + info.signature.joinIntoString(", ") + ". Each shows a trick - change it, break it, rebuild it.",
            "Post your best sound in the preset channel. Every month the best one ships in the next update, with your name."};
        float cw = (r.getWidth() - 2 * 16 * s) / 3.0f;
        for (int i = 0; i < 3; i++) {
            auto c = juce::Rectangle<float>(r.getX() + i * (cw + 16 * s), r.getY(), cw, r.getHeight());
            g.setColour(juce::Colours::white.withAlpha(0.04f));
            g.fillRoundedRectangle(c, 10 * s);
            auto ic = c.removeFromTop(c.getHeight() * 0.40f).reduced(0, 14 * s).withSizeKeepingCentre(48 * s, 48 * s);
            icon(g, i, ic);
            c = c.reduced(12 * s, 4 * s);
            g.setColour(info.glow);
            g.setFont(juce::FontOptions(14 * s, juce::Font::bold));
            g.drawFittedText(heads[i], c.removeFromTop(22 * s).toNearestInt(), juce::Justification::centred, 1, 0.85f);
            g.setColour(juce::Colour(0xffd3dde2));
            g.setFont(juce::FontOptions(15.0f * s));
            g.drawFittedText(text[i], c.toNearestInt(), juce::Justification::centredTop, 5, 0.9f);
        }
    }

    bool keyPressed(const juce::KeyPress &key) override
    {
        if (key == juce::KeyPress::escapeKey || key == juce::KeyPress::returnKey) {
            close();
            return true;
        }
        return false;
    }

  private:
    struct Lnf : juce::LookAndFeel_V4 {
        juce::Font getTextButtonFont(juce::TextButton &, int h) override { return juce::FontOptions(h * 0.36f, juce::Font::bold); }
    } lnf;
    Info info;
    juce::TextButton go{"LET'S MAKE A SOUND"}, chat{"OPEN DISCORD"};
    juce::Rectangle<float> card;

    float k() const { return juce::jlimit(0.6f, 1.6f, juce::jmin(getWidth() / 1000.0f, getHeight() / 560.0f)); }

    void close()
    {
        seen(info.plugin);
        if (onClose)
            juce::MessageManager::callAsync(onClose);   /* (the owner deletes the card: not from inside its click) */
    }

    /* the three pictures, in the light colour: a knob, a waveform with a magnifier, a speech bubble with a star */
    void icon(juce::Graphics &g, int i, juce::Rectangle<float> b)
    {
        const float s = b.getWidth() / 54.0f;
        g.setColour(info.glow.withAlpha(0.18f));
        g.fillEllipse(b.expanded(6 * s));
        g.setColour(info.glow);
        juce::PathStrokeType st(2.4f * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        if (i == 0) {
            auto k = b.reduced(8 * s);
            g.drawEllipse(k, 2.4f * s);
            auto c = k.getCentre();
            float a = juce::MathConstants<float>::pi * 1.25f;
            g.drawLine(c.x, c.y, c.x + std::sin(a) * k.getWidth() * 0.42f, c.y - std::cos(a) * k.getWidth() * 0.42f, 2.6f * s);
        } else if (i == 1) {
            juce::Path w;
            auto r = b.reduced(4 * s, 14 * s);
            w.startNewSubPath(r.getX(), r.getBottom());
            for (int n = 0; n < 3; n++) {
                float x = r.getX() + r.getWidth() * n / 3.0f, x2 = r.getX() + r.getWidth() * (n + 1) / 3.0f;
                w.lineTo(x2, r.getY());
                w.lineTo(x2, r.getBottom());
                juce::ignoreUnused(x);
            }
            g.strokePath(w, st);
            g.drawEllipse(b.getRight() - 22 * s, b.getBottom() - 22 * s, 14 * s, 14 * s, 2.2f * s);
            g.drawLine(b.getRight() - 10 * s, b.getBottom() - 10 * s, b.getRight() - 2 * s, b.getBottom() - 2 * s, 2.6f * s);
        } else {
            juce::Path bub;
            auto r = b.reduced(6 * s, 9 * s);
            bub.addRoundedRectangle(r.getX(), r.getY(), r.getWidth(), r.getHeight() - 6 * s, 6 * s);
            bub.startNewSubPath(r.getX() + 12 * s, r.getBottom() - 6 * s);
            bub.lineTo(r.getX() + 8 * s, r.getBottom() + 2 * s);
            bub.lineTo(r.getX() + 20 * s, r.getBottom() - 6 * s);
            g.strokePath(bub, st);
            juce::Path star;
            star.addStar(r.getCentre().translated(0, -3 * s), 5, 4 * s, 9 * s);
            g.fillPath(star);
        }
    }
};
} // namespace welcome
