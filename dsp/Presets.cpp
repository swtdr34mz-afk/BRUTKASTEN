/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz */
/* BRUTKASTEN's factory: the INIT PATCH to start from and three SIGNATURE sounds to learn from (a poly, a pad, a bass).
 * Each has two sides, as the PolyBrute's sounds do: A, and B where it morphs to (the MOD WHEEL and the MORPH knob take
 * it there). What they show: the two filters against each other, BRUTE FACTOR's growl, the METALIZER, the matrix.
 * Units: CUTOFF 0..1023 over ten octaves from 20 Hz (400 about 300 Hz, 600 1.3 kHz, 750 3.7 kHz); ENV AMOUNT 64 is
 * none, each step an eighth of an octave; an envelope's 60 about 90 ms, 80 half a second, 100 three seconds. */
#include "Presets.h"
#include <cstdio>
#include <utility>
#include <vector>

namespace f5
{
namespace
{
using KV = std::pair<int, int>;
struct Def {
    const char *name;
    std::vector<KV> a, b;                        /* the A side; what B changes (the rest as A) */
};

Program make(const Def &d)
{
    Program p;
    programInit(p);
    std::snprintf(p.name, NAME_LEN, "%s", d.name);
    for (auto &kv : d.a)
        p.p[kv.first] = (int16_t)kv.second;
    programCopyAtoB(p);
    for (auto &kv : d.b)
        p.p[P_B0 + kv.first] = (int16_t)kv.second;
    return p;
}

std::vector<Def> defs()
{
    return {
        {"Init Patch", {}, {}},
        /* POLY: two sawtooths a hair apart into the ladder, its envelope biting; B: the Steiner takes over as a band-pass,
           Brute Factor growling, VCO 1 folded - the wheel turns a warm poly into a snarl */
        {"SIG Brut Poly",
         {{P_V1_TRISAW, 0}, {P_V2_TRISAW, 0}, {P_V2_SQUARE, 30}, {P_V2_FINE, 9}, {P_MX_V1, 108}, {P_MX_V2, 96},
          {P_RT_V1, 100}, {P_RT_V2, 100}, {P_L_CUT, 455}, {P_L_RES, 75}, {P_L_ENV, 98}, {P_L_DISTO, 28},
          {P_S_CUT, 700}, {P_S_RES, 20}, {P_S_MODE, 0}, {P_SERPAR, 127},
          {P_FE_ATT, 6}, {P_FE_DEC, 59}, {P_FE_SUS, 36}, {P_FE_REL, 49}, {P_FE_VEL, 70},
          {P_AE_ATT, 2}, {P_AE_DEC, 67}, {P_AE_SUS, 100}, {P_AE_REL, 53}, {P_AE_VEL, 50},
          {P_VINTAGE, 40}, {P_STEREO, 80},
          {P_MAT_S + 0, MS_WHEELX}, {P_MAT_D + 0, MD_MORPH}, {P_MAT_A + 0, 63},
          {P_MAT_S + 1, MS_LFO1}, {P_MAT_D + 1, MD_PW2}, {P_MAT_A + 1, 14}, {P_L1_RATE, 46},
          {P_MOD_TYPE, MT_CHORUS}, {P_MOD_MIX, 60}, {P_MOD_RATE, 30}, {P_MOD_DEPTH, 50},
          {P_DLY_MIX, 26}, {P_DLY_TIME, 82}, {P_DLY_FB, 40}, {P_DLY_SYNC, 1}, {P_REV_MIX, 22}, {P_REV_SIZE, 62}},
         {{P_RT_V1, 20}, {P_RT_V2, 40}, {P_S_CUT, 560}, {P_S_RES, 70}, {P_S_MODE, 110}, {P_S_BRUTE, 82}, {P_S_ENV, 92},
          {P_V1_TRISAW, 87}, {P_V1_METAL, 70}, {P_L_DISTO, 70}, {P_FE_DEC, 71}}},
        /* PAD: triangles slowly opening, the Metalizer breathing on LFO 2, both filters in parallel, the chorus and a long
           hall; B: the Steiner a high-pass shimmer, the folds deeper, the hall bigger */
        {"SIG Morph Cathedral",
         {{P_V1_TRISAW, 107}, {P_V2_TRISAW, 67}, {P_V2_TUNE, 12}, {P_V2_FINE, -7}, {P_MX_V1, 100}, {P_MX_V2, 80},
          {P_RT_V1, 64}, {P_RT_V2, 110}, {P_V1_METAL, 30},
          {P_L_CUT, 520}, {P_L_RES, 79}, {P_L_ENV, 78}, {P_S_CUT, 640}, {P_S_RES, 50}, {P_S_MODE, 20}, {P_SERPAR, 127},
          {P_FE_ATT, 92}, {P_FE_DEC, 87}, {P_FE_SUS, 70}, {P_FE_REL, 83},
          {P_AE_ATT, 88}, {P_AE_DEC, 87}, {P_AE_SUS, 120}, {P_AE_REL, 87}, {P_AE_VEL, 20},
          {P_L2_RATE, 30}, {P_L2_WAVE, LS_TRI}, {P_L2_FADE, 60}, {P_L3_RATE, 18},
          {P_MAT_S + 0, MS_WHEELX}, {P_MAT_D + 0, MD_MORPH}, {P_MAT_A + 0, 63},
          {P_MAT_S + 1, MS_LFO2}, {P_MAT_D + 1, MD_METAL}, {P_MAT_A + 1, 18},
          {P_MAT_S + 2, MS_LFO3}, {P_MAT_D + 2, MD_S_CUT}, {P_MAT_A + 2, 10},
          {P_VINTAGE, 50}, {P_STEREO, 110}, {P_PGM_VOL, 100},
          {P_MOD_TYPE, MT_CHORUS}, {P_MOD_MIX, 90}, {P_MOD_RATE, 22}, {P_MOD_DEPTH, 70},
          {P_REV_MIX, 70}, {P_REV_SIZE, 100}, {P_REV_DAMP, 40}, {P_DLY_MIX, 18}, {P_DLY_TIME, 70}, {P_DLY_FB, 55}},
         {{P_S_MODE, 64}, {P_S_CUT, 720}, {P_S_RES, 74}, {P_V1_METAL, 92}, {P_V2_TRISAW, 17}, {P_L_CUT, 600},
          {P_REV_SIZE, 120}, {P_MAT_A + 1, 30}}},
        /* BASS: a sawtooth and VCO 2's sub through the Steiner, Brute Factor a little in, the ladder's Disto behind it in
           series; B: FM 2 > 1 and Brute Factor up - the wheel makes it bark */
        {"SIG Brute Bass",
         {{P_V1_TRISAW, 0}, {P_V1_TUNE, -12}, {P_V2_TUNE, -12}, {P_V2_TRISAW, 127}, {P_V2_SQUARE, 100}, {P_V2_SUB, 90},
          {P_MX_V1, 115}, {P_MX_V2, 90}, {P_RT_V1, 0}, {P_RT_V2, 0}, {P_SERPAR, 0},
          {P_S_CUT, 470}, {P_S_RES, 46}, {P_S_BRUTE, 36}, {P_S_ENV, 100}, {P_L_CUT, 690}, {P_L_RES, 49}, {P_L_DISTO, 46},
          {P_FE_ATT, 0}, {P_FE_DEC, 49}, {P_FE_SUS, 20}, {P_FE_REL, 27}, {P_FE_VEL, 80},
          {P_AE_ATT, 0}, {P_AE_DEC, 57}, {P_AE_SUS, 110}, {P_AE_REL, 17}, {P_AE_VEL, 40},
          {P_UNISON, 1}, {P_UNI_VOICES, 2}, {P_VINTAGE, 25}, {P_PGM_VOL, 100}, {P_STEREO, UNI_OLD_STEREO}, {P_GLIDE, 1}, {P_GLIDE_RATE, 30},
          {P_GLIDE_MODE, GM_TIME_A},
          {P_MAT_S + 0, MS_WHEELX}, {P_MAT_D + 0, MD_MORPH}, {P_MAT_A + 0, 63},
          {P_MAT_S + 1, MS_VELO}, {P_MAT_D + 1, MD_BRUTE}, {P_MAT_A + 1, 16},
          {P_DIST_TYPE, DT_TUBE}, {P_DIST_AMT, 26}, {P_DIST_MIX, 90}},
         {{P_FM, 70}, {P_S_BRUTE, 90}, {P_S_RES, 70}, {P_S_CUT, 520}, {P_L_DISTO, 90}, {P_DIST_AMT, 46}}},
    };
}

/* whole programs from users (all their values, as saved): Da Bug's SP sounds */
struct Whole {
    const char *name;
    std::vector<int> v;
};
const std::vector<Whole> &wholes()
{
    static const std::vector<Whole> w = {
#include "PresetsSP.inc"
    };
    return w;
}

const std::vector<Program> &factory()
{
    static const std::vector<Program> v = [] {
        std::vector<Program> r;
        for (auto &d : defs())
            r.push_back(make(d));
        for (auto &w : wholes()) {
            Program p;
            programInit(p);
            std::snprintf(p.name, NAME_LEN, "%s", w.name);
            for (int i = 0; i < NPARAM && i < (int)w.v.size(); i++)
                p.p[i] = (int16_t)w.v[(size_t)i];
            r.push_back(p);
        }
        return r;
    }();
    return v;
}
} // namespace

const int NFACTORY = 8;
const Program *const FACTORY = factory().data();
const int NLEGACY = 0;
const Program *const LEGACY = nullptr;
} // namespace f5
