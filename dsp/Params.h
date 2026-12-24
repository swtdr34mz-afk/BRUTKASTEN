/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz */
/* BRUTKASTEN's parameters, laid out as the panel of an Arturia PolyBrute 12 (its manual 3.1, the CC chart 13.1):
 *   VCO 1      TUNE, SAW > TRI, SQUARE, PULSE WIDTH, METALIZER (a folder on the triangle), SYNC (to VCO 2)
 *   VCO 2      TUNE, SAW > TRI, SQUARE, PULSE WIDTH, SUB (an octave down), FM 2 > 1
 *   NOISE      COLOR (red .. white .. blue)
 *   MIXER      each source's LEVEL and where it goes (STEINER .. both .. LADDER); FILTER FM (VCO 2 > STEINER, NOISE > LADDER)
 *   STEINER    CUTOFF, RESONANCE, BRUTE FACTOR (the output fed back, growling), MODE (LP > HP > BP), ENV AMOUNT
 *   LADDER     CUTOFF, RESONANCE, DISTO (its input driven), ENV AMOUNT
 *   FILTERS    SERIES > PARALLEL, MASTER CUTOFF, KEY TRACK
 *   ENVELOPES  VCF (ADSR, VELO), VCA (ADSR, VELO), MOD (DELAY, ADSR)
 *   LFOs       1 (wave, rate, phase, retrig), 2 (wave, rate, fade in), 3 (curve, symmetry, rate); each synced or free
 *   MATRIX     twelve slots: a source, a destination, an amount (both ways)
 *   MORPH      every sound knob has an A and a B side (the program's b[]): MORPH blends between them; MORPHEE X / Y / Z
 *              (the 3D touch plate) and the RIBBON are sources for the matrix
 *   EFFECTS    DISTORTION (seven types), MODULATION (chorus, flanger, phaser, ensemble), DELAY, REVERB, STEREO spread
 *   play       12 or 24 voices, POLY / UNISON / MONO, GLIDE, the ARPEGGIATOR, LOW SPLIT, the clock; MPE
 * Every value an integer, most knobs 0..127. The B side and the matrix's source/destination are parameters too, so a
 * host keeps all of it. */
#pragma once
#include <cstdint>

namespace f5
{
/* ------------------------------------------------------------------ choices --- */
enum LfoShape { LS_SINE, LS_TRI, LS_SQUARE, LS_RAMP, LS_SAW, LS_SH, LS_SMOOTH, NLFOSHAPE };   /* (the panel's LED row, left to right) */
enum LfoMode { LM_MONO, LM_POLY, LM_RETRIG, NLFOMODE };
enum DlyType { DY_BBD, DY_PING, DY_ALT, NDLYTYPE };
enum RevType { RV_HALL, RV_PLATE, RV_ALT, NREVTYPE };
enum FxMode { FXM_INSERT, FXM_SEND, FXM_BYPASS, NFXMODE };
enum WheelMode { WH_MATRIX, WH_CUTOFF, WH_VIBRATO, WH_LFO1AMP, NWHEELMODE };
enum MphMode { MM_MATRIX, MM_ARPSEQ, MM_MORPH, NMPHMODE };
enum GlideMode { GM_RATE, GM_RATE_A, GM_TIME, GM_TIME_A, NGLIDEMODE };
enum KeyMode { KM_LOW, KM_HIGH, KM_LAST, NKEYMODE };
enum ArpMode { AM_UP, AM_DOWN, AM_UPDOWN, AM_RANDOM, AM_ASSIGN, NARPMODE };
enum Divide { DV_HALF, DV_QTR, DV_8, DV_8D, DV_8S, DV_8T, DV_16, DV_16S, DV_16T, DV_32, NDIVIDE };
enum DistType { DT_SOFT, DT_HARD, DT_FOLD, DT_RECT, DT_TUBE, DT_FUZZ, DT_CRUSH, NDISTTYPE };
enum ModType { MT_CHORUS, MT_PHASER, MT_FLANGER, NMODTYPE };   /* (the panel: Chor / Pha / Alt) */
/* the effect machines (ObFx.h) under the panel's MODULATION, DELAY and REVERB */
enum FxType { FX_OFF, FX_BBD, FX_DDL, FX_CHO, FX_FL1, FX_FL2, FX_PH1, FX_PH2, FX_PH3, FX_RIN, FX_HAL, FX_ROO, FX_PLA, FX_SPR, NFXTYPE };
enum VoiceCount { VC_12, VC_24, NVOICECOUNT };

/* the matrix: what modulates (sources) and what it moves (destinations) */
enum MatSrc {   /* the matrix's twelve rows, A to L, as on the panel (Wheel + X: the mod wheel and MORPHEE's X together) */
    MS_OFF, MS_VCFENV, MS_MODENV, MS_VOICES, MS_LFO1, MS_LFO2, MS_LFO3, MS_KEY, MS_VELO, MS_AT, MS_WHEELX, MS_RIBBONY, MS_EXPZ,
    NMATSRC
};
enum MatDst {
    MD_OFF, MD_PITCH, MD_V1_PITCH, MD_V2_PITCH, MD_V1_SHAPE, MD_V2_SHAPE, MD_PW1, MD_PW2, MD_METAL, MD_FM, MD_SUB,
    MD_V1_LVL, MD_V2_LVL, MD_NOISE, MD_S_CUT, MD_L_CUT, MD_M_CUT, MD_S_RES, MD_L_RES, MD_BRUTE, MD_DISTO, MD_S_MODE,
    MD_SERPAR, MD_AMP, MD_PAN, MD_LFO1_RATE, MD_LFO2_RATE, MD_LFO3_RATE, MD_MORPH, MD_DIST, MD_FXMOD, MD_DELAY, MD_REVERB,
    NMATDST
};
constexpr int NMAT = 32;                          /* (slots: the grid's lit pads) */

/* ------------------------------------------------------------- the parameters --- */
enum Param {
    /* VCO 1, VCO 2, NOISE */
    P_V1_TUNE, P_V1_FINE, P_V1_TRISAW, P_V1_SQUARE, P_V1_PW, P_V1_METAL, P_SYNC,
    P_V2_TUNE, P_V2_FINE, P_V2_TRISAW, P_V2_SQUARE, P_V2_PW, P_V2_SUB, P_FM,
    P_N_COLOR,
    /* MIXER: levels, routing (0 STEINER .. 64 both .. 127 LADDER), FILTER FM */
    P_MX_V1, P_MX_V2, P_MX_N, P_RT_V1, P_RT_V2, P_RT_N, P_FFM_V2, P_FFM_N,
    /* STEINER, LADDER, both */
    P_S_CUT, P_S_RES, P_S_BRUTE, P_S_MODE, P_S_ENV,
    P_L_CUT, P_L_RES, P_L_DISTO, P_L_ENV,
    P_S_LEVEL, P_L_LEVEL,
    P_SERPAR, P_M_CUT, P_KTRACK,
    /* ENVELOPES: VCF, VCA (attack .. release in a row), MOD (delay first) */
    P_FE_ATT, P_FE_DEC, P_FE_SUS, P_FE_REL, P_FE_VEL,
    P_AE_ATT, P_AE_DEC, P_AE_SUS, P_AE_REL, P_AE_VEL,
    P_ME_DLY, P_ME_ATT, P_ME_DEC, P_ME_SUS, P_ME_REL,
    /* LFOs */
    P_L1_RATE, P_L1_WAVE, P_L1_PHASE, P_L1_RETRIG, P_LFO_SYNC,
    P_L2_RATE, P_L2_WAVE, P_L2_FADE, P_L2_SYNC, P_L2_MODE,
    P_L3_RATE, P_L3_CURVE, P_L3_SYM, P_L3_SYNC, P_L3_RETRIG, P_L3_SINGLE, P_L3_XL1,
    /* MATRIX: twelve slots, source / destination / amount (-63..63) each */
    P_MAT_S, P_MAT_D = P_MAT_S + NMAT, P_MAT_A = P_MAT_D + NMAT,
    /* EFFECTS */
    P_DIST_TYPE = P_MAT_A + NMAT, P_DIST_AMT, P_DIST_MIX,
    P_MOD_TYPE, P_MOD_RATE, P_MOD_DEPTH, P_MOD_MIX,
    P_DLY_TIME, P_DLY_FB, P_DLY_MIX, P_DLY_SYNC, P_DLY_TYPE,
    P_REV_SIZE, P_REV_DAMP, P_REV_MIX, P_REV_TYPE, P_FX_MODE,
    P_STEREO, P_PGM_VOL,
    /* the last of the morphing ones; from here on the play settings (one side only) */
    P_MORPH_END,
    P_MORPH = P_MORPH_END, P_MPH_X, P_MPH_Y, P_MPH_Z, P_RIBBON,
    /* PLAY: voices, GLIDE, UNISON, the drift, VCM */
    P_VOICES, P_UNISON, P_UNI_VOICES, P_UNI_KEYMODE, P_UNI_RETRIG, P_VINTAGE,
    P_GLIDE, P_GLIDE_RATE, P_GLIDE_MODE, P_PB_RANGE, P_VCM, P_FINISH, P_WHEEL_MODE, P_MPH_MODE, P_OCTAVE,
    /* CLOCK, ARPEGGIATOR, LOW SPLIT (the sequencer is the engine's, not on the panel) */
    P_BPM, P_DIVIDE, P_ARP_ON, P_ARP_MODE, P_ARP_OCT, P_ARP_RELATCH, P_ARP_GATE, P_SEQ_PLAY,
    P_SPLIT_1, P_SPLIT_2, P_SPLIT_POINT,
    /* the B side: one parameter for each morphing one (P_B0 + i) */
    P_B0,
    NPARAM = P_B0 + P_MORPH_END
};
constexpr int NMORPH = P_MORPH_END;

enum Kind : uint8_t {
    K_NUM,      /* a number as it is */
    K_SIGNED,   /* with its sign (+12, -3) */
    K_CHOICE,   /* a name from the list */
    K_ONOFF,
    K_NOTE,     /* a MIDI note's name (C3, F#4) */
    K_SEMIS,    /* a tune knob: semitones */
    K_LFOFREQ,  /* 0..127, a note value when synced */
    K_DLYTIME,  /* the delay's time (synced: a note value) */
    K_UNIVOICES,
    K_BIPOLAR   /* 0..127 shown as -64 .. +63 */
};

struct ParamDef {
    const char *id;           /* the host's id (stable: saved projects) */
    const char *name;         /* the host's and the display's name */
    int lo, hi, def;
    Kind kind;
    const char *const *choice;
};

extern const ParamDef *const PARAMS;          /* NPARAM of them (the B side made from the A side) */
extern const char *const DIVIDE_NAME[NDIVIDE];
extern const char *const LFOSYNC_NAME[16];
extern const char *const DLYSYNC_NAME[11];
extern const char *const LFOSHAPE_NAME[NLFOSHAPE];
extern const char *const MATSRC_NAME[NMATSRC];
extern const char *const MATDST_NAME[NMATDST];
extern const char *const DISTTYPE_NAME[NDISTTYPE];
extern const char *const MODTYPE_NAME[NMODTYPE];

/* the value as the display shows it (synced: an LFO's or the delay's note value) */
void paramText(int p, int v, char *out, int n, bool synced = false);
/* a morphing parameter's B side, and back */
inline int bOf(int p) { return p >= 0 && p < NMORPH ? P_B0 + p : -1; }
inline int aOf(int p) { return p >= P_B0 && p < NPARAM ? p - P_B0 : p; }

/* the sequencer: in the program, not on the panel (kept for the engine's frame) */
constexpr int SEQ_STEPS = 64, SEQ_NOTES = 12;
constexpr uint8_t PN_REST = 0, PN_TIE = 1;          /* a step's note slot: 0 rest, 1 tie, else note + 2 */
struct SeqData {
    uint8_t note[SEQ_STEPS][SEQ_NOTES];
    uint8_t vel[SEQ_STEPS][SEQ_NOTES];
    uint8_t accent[SEQ_STEPS];
    uint8_t length;
};
void seqClear(SeqData &s);

/* a whole program: its parameters (both sides), its sequence, its chord memory */
constexpr int NAME_LEN = 20, CHORD_N = 12;
struct Program {
    char name[NAME_LEN];
    int16_t p[NPARAM];
    SeqData seq;
    int8_t chord[CHORD_N];
};
void programInit(Program &p);                        /* the INIT PATCH (B = A) */
/* up to 2.6 unison played from the keys was at least this wide, whatever STEREO said: older sounds get it on the knob */
constexpr int UNI_OLD_STEREO = 76;
bool unisonWasWider(bool unison, int uniVoices, bool arp, int stereo);
void programCopyAtoB(Program &p);
int chordCount(const Program &p);

} // namespace f5
