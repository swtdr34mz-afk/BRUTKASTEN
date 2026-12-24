/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (BRUTKASTEN) */
/* The editor: BRUTKASTEN's front panel, drawn at 1960 x 690 and scaled to the window (drag the corner): the
 * PolyBrute 12's sections (MORPH, VCO 1, VCO 2, MIXER, STEINER, LADDER; MORPHEE and the RIBBON, the three envelopes,
 * the LFOs, the MATRIX, the EFFECTS), the strip under it (ARP, LOW SPLIT, VOICES, the display, the programs). Two skins:
 * NOIR and the original's champagne. No keys: played from MIDI. */
#pragma once
#include "ui/Render.h"
#include "TipsText.h"
#include "ManualText.h"
#include "PluginProcessor.h"
#include "ui/Look.h"
#include "SectionZoom.h"
#include "Welcome.h"
#include "../common/SwtdPicture.h"

class StudioView;
class BrkPanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = 1610, H = 872;   /* (the PolyBrute 12's parts as the photo shows them, its pixels the units; swtdr34mz's layout) */
    explicit BrkPanel(BrkProcessor &);
    ~BrkPanel() override;
    void paint(juce::Graphics &) override;

    BrkProcessor &proc;
    szoom::Sharp sharp;                      /* (the section zoom: the shown section drawn sharp) */
    std::vector<szoom::Section> zoomSections();
    std::function<void()> onStudio;              /* STUDIO: the mouse's view */
    /* the layout's own check: every printed line against every control (a knob with its scale, a button's cap, an
       LED, a display), and the controls against each other; empty: clean (tools/snapshot.cpp prints it) */
    juce::StringArray layoutProblems();
    std::vector<juce::Rectangle<float>> printedLines;   /* (the lines paintBackgroundRaw drew, for the check) */
    std::vector<std::pair<juce::Rectangle<float>, juce::String>> printedLabels;   /* (and its legends' ink) */
    static inline bool firstOrder = false;   /* (the MPC skin's renderer: the bands as written, it cuts its pages from them) */

    /* what the display shows */
    enum Page { P_HOME, P_PROGRAM, P_GLOBAL, P_SEQ };
    struct Entry {
        juce::String label;
        std::function<int()> get;
        std::function<void(int)> set;
        int lo = 0, hi = 127;
        std::function<juce::String(int)> text;
    };
    Page page = P_HOME;
    int item = 0;
    std::vector<Entry> entries() const;
    void openPage(Page p, int at = 0);
    void selectTurn(int d);
    void valueTurn(int d);
    void voiceMenu(juce::Rectangle<int> screen);   /* PARA / POLY 4 / POLY 8 (a right click on the display) */
    void touch(int p);                           /* a parameter in hand */
    void touchGlobal(juce::RangedAudioParameter *);
    void entryMenu(juce::Rectangle<int> screen);
    void programMenu(juce::Rectangle<int> screen);
    void writeDialog();
    void message(const juce::String &);          /* a line on the display for a moment */
    juce::String valueText(int p, int v) const;
    int bankOf(int program) const;               /* (banks of 16: factory 1.., your programs 1..) */
    void gotoProgram(int index);

    int bank = 0;
    /* the skin (0 NOIR, 1 the original's champagne with walnut: one for all instances, as the window size), the side
       the knobs edit (MORPH's A or B), the matrix slot the three knobs turn */
    int skin = 0;
    bool editB = false;
    int matSel = 0;
    int side(int p) const { return editB && p >= 0 && p < f5::NMORPH ? f5::bOf(p) : p; }
    void setSkin(int s);
    int fxSel = 0;
    int seqPage = 0;
    /* the matrix grid: 0 PRESETS, 1 MODS, 2 SEQUENCER; MODS: the page of eight destinations (keys 1-4); PRESETS: the bank */
    int gridMode = 1, matPage = 0, presetBank = 0;
    double tapAt = 0.0;
    /* the panel's print (build() writes it, paintBackgroundRaw() draws it) */
    struct Legend { float x, y; juce::String t; float size; bool ring; int align; };
    std::vector<Legend> legends;
    struct Glyph { juce::Rectangle<float> r; int what; };
    std::vector<Glyph> glyphs;
    juce::Rectangle<float> phoneKey;                             /* (the sequencer page the pads show: eight steps each) */                               /* EFFECT: the slot the knobs edit (0 A, 1 B), as on the OB-6 */
    int shownParam = -1;
    juce::RangedAudioParameter *shownGlobal = nullptr;
    double shownAt = -10.0;
    juce::String msg;
    juce::Component *oledView = nullptr;

    struct Live {
        virtual ~Live() = default;
        virtual void poll() = 0;
    };

private:
    void timerCallback() override;
    void build();
    void paintBackground(juce::Graphics &, float sc);
    void paintBackgroundRaw(juce::Graphics &, float sc);
    juce::Image sheen;                       /* (the lamp's reflection in the metal, at its density) */
    float sheenDensity = 0.0f;
    static constexpr float BAND_S = 0.0f, BAND_E = 0.0f;   /* (no bands moved: the panel as written) */
    static float bandY(float y) { return y < BAND_S ? y + (BAND_E - BAND_S) : (y < BAND_E ? y - BAND_S : y); }
    static float bandShift(float y) { return bandY(y) - y; }

    f5ui::Look look;
    std::vector<std::unique_ptr<juce::Component>> parts;
    std::vector<Live *> live;
    juce::Image background;
    float backgroundScale = 0.0f;
    std::vector<double> taps;
    juce::Component::SafePointer<juce::AlertWindow> dialog;
    std::unique_ptr<juce::FileChooser> chooser;
    template <class T, class... A> T *add(A &&...a);
    friend class Oled;
};

class BrkEditor : public juce::AudioProcessorEditor
{
public:
    explicit BrkEditor(BrkProcessor &);
    void resized() override;
    bool sized = false;                      /* (resizes during the constructor keep nothing) */

private:
    BrkProcessor &proc;
    juce::SharedResourcePointer<f5ui::UiResources> resources;   // (before the panel: freed after it)
    /* the rendered knobs', buttons' and panels' pictures: freed with the last editor (no images left in statics when
       the host unloads the plugin - FL Studio hung on closing otherwise) */
    struct Rendered {
        ~Rendered() { rvart::releaseRendered(); }
    };
    juce::SharedResourcePointer<Rendered> rendered;
    BrkPanel panel;
    szoom::Driver zoom{*this, panel, (float)BrkPanel::W, (float)BrkPanel::H, f5ui::col::legend, f5ui::col::legend, &panel.sharp};   /* (the section zoom) */
    /* tooltips (the control under the mouse: its name and the manual's line) and the ? button (SwtdHelp.h) */
    swtd::Tips tips { this, "brutkasten", kTips };
    swtd::ValueEntry values { this, tips };     /* Cmd/Ctrl-click a control: type its value */
    swtd::HelpButton help { "brutkasten" };
    /* the first start of a new player: the welcome card over everything (Welcome.h) */
    std::unique_ptr<welcome::Card> welcomeCard;
    std::unique_ptr<StudioView> studio;
    std::unique_ptr<szoom::Driver> studioZoom;   /* (STUDIO's own section zoom; after studio: it goes first) */
public:
    void showView(int v);                    /* 0: the panel, 1: STUDIO */
    ~BrkEditor() override;
private:
    swtd::SoftWindow softWindow{*this};          /* Windows: drawn in software (SwtdPicture.h) */
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BrkEditor)
};
