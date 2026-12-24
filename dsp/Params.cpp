/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz */
#include "Params.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <cmath>

namespace f5
{
const char *const LFOSHAPE_NAME[NLFOSHAPE] = {"Sine", "Triangle", "Square", "Ramp Down", "Saw Up", "Random", "Smooth Random"};
static const char *const LFOMODE[] = {"Mono", "Poly", "Retrig"};
static const char *const DLYTYPE[] = {"BBD", "Ping Pong", "Digital"};
static const char *const REVTYPE[] = {"Hall", "Plate", "Room"};
static const char *const FXMODE[] = {"Insert", "Send", "Bypass"};
static const char *const WHEELMODE[] = {"Matrix", "Cutoff", "Vibrato", "LFO 1 Amp"};
static const char *const MPHMODE[] = {"Matrix", "Arp / Seq", "Morph"};
static const char *const ONOFF[] = {"Off", "On"};
static const char *const GLIDEMODE[] = {"Fixed Rate", "Fixed Rate A", "Fixed Time", "Fixed Time A"};
static const char *const KEYMODE[] = {"Low", "High", "Last"};
static const char *const ARPMODE[] = {"Up", "Down", "Up+Down", "Random", "Order"};
static const char *const VOICECOUNT[] = {"12 Voices", "24 Voices"};
const char *const DISTTYPE_NAME[NDISTTYPE] = {"Soft Clip", "Hard Clip", "Wavefold", "Rectify", "Tube", "Fuzz", "Crush"};
const char *const MODTYPE_NAME[NMODTYPE] = {"Chorus", "Phaser", "Flanger"};
const char *const MATSRC_NAME[NMATSRC] = {"Off", "VCF Env", "Mod Env", "Voices", "LFO 1", "LFO 2", "LFO 3", "Key / Seq", "Velocity", "Aftertouch", "Wheel + X", "Ribbon + Y", "Exp 2 + Z"};
const char *const MATDST_NAME[NMATDST] = {
    "Off",          "Pitch",        "VCO 1 Pitch",  "VCO 2 Pitch",  "VCO 1 Shape",  "VCO 2 Shape", "VCO 1 PW",
    "VCO 2 PW",     "Metalizer",    "FM 2 > 1",     "Sub",          "VCO 1 Level",  "VCO 2 Level", "Noise Level",
    "Steiner Cut",  "Ladder Cut",   "Master Cut",   "Steiner Reso", "Ladder Reso",  "Brute Factor", "Ladder Disto",
    "Steiner Mode", "Series > Par", "Amp",          "Pan",          "LFO 1 Rate",   "LFO 2 Rate",  "LFO 3 Rate",
    "Morph",        "Distortion",   "Mod FX",       "Delay",        "Reverb"};
static const char *const DIVIDE_NAME_[NDIVIDE] = {"Half", "Qtr", "8th", "8th D", "8th S", "8th T", "16th", "16th S", "16th T", "32nd"};
const char *const DIVIDE_NAME[NDIVIDE] = {DIVIDE_NAME_[0], DIVIDE_NAME_[1], DIVIDE_NAME_[2], DIVIDE_NAME_[3], DIVIDE_NAME_[4],
                                          DIVIDE_NAME_[5], DIVIDE_NAME_[6], DIVIDE_NAME_[7], DIVIDE_NAME_[8], DIVIDE_NAME_[9]};
const char *const LFOSYNC_NAME[16] = {"4 Bars", "2 Bars", "1 Bar", "1/2 Dot", "1/2", "1/4 Dot", "1/2 T", "1/4",
                                      "1/8 Dot", "1/4 T", "1/8", "1/16 Dot", "1/8 T", "1/16", "1/16 T", "1/32"};
const char *const DLYSYNC_NAME[11] = {"1 Bar", "1/2 Dot", "1/2", "1/4 Dot", "1/4", "1/2 T", "1/8 Dot", "1/8", "1/4 T", "1/16 Dot", "1/16"};

#define N(id, name, lo, hi, def) {id, name, lo, hi, def, K_NUM, nullptr}
#define S(id, name, lo, hi, def) {id, name, lo, hi, def, K_SIGNED, nullptr}
#define BI(id, name, def) {id, name, 0, 127, def, K_BIPOLAR, nullptr}
#define C(id, name, n, def, list) {id, name, 0, (n) - 1, def, K_CHOICE, list}
#define B(id, name, def) {id, name, 0, 1, def, K_ONOFF, ONOFF}
#define MS(i) C("m" #i "_src", "Matrix " #i " Source", NMATSRC, MS_OFF, MATSRC_NAME)
#define MD(i) C("m" #i "_dst", "Matrix " #i " Destination", NMATDST, MD_OFF, MATDST_NAME)
#define MA(i) S("m" #i "_amt", "Matrix " #i " Amount", -63, 63, 0)

static const ParamDef A_SIDE[P_B0] = {
    /* VCO 1 */
    {"v1_tune", "VCO 1 Tune", -24, 24, 0, K_SEMIS, nullptr},
    S("v1_fine", "VCO 1 Fine", -50, 50, 0),
    N("v1_trisaw", "VCO 1 Saw > Tri", 0, 127, 0),
    N("v1_square", "VCO 1 Square", 0, 127, 0),
    N("v1_pw", "VCO 1 Pulse Width", 0, 127, 64),
    N("v1_metal", "VCO 1 Metalizer", 0, 127, 0),
    B("sync", "VCO 1 Sync", 0),
    /* VCO 2 */
    {"v2_tune", "VCO 2 Tune", -24, 24, 0, K_SEMIS, nullptr},
    S("v2_fine", "VCO 2 Fine", -50, 50, 0),
    N("v2_trisaw", "VCO 2 Saw > Tri", 0, 127, 0),
    N("v2_square", "VCO 2 Square", 0, 127, 0),
    N("v2_pw", "VCO 2 Pulse Width", 0, 127, 64),
    N("v2_sub", "VCO 2 Sub", 0, 127, 0),
    N("fm", "FM 2 > 1", 0, 127, 0),
    BI("n_color", "Noise Color", 64),
    /* MIXER */
    N("mx_v1", "Mixer VCO 1", 0, 127, 110),
    N("mx_v2", "Mixer VCO 2", 0, 127, 0),
    N("mx_n", "Mixer Noise", 0, 127, 0),
    BI("rt_v1", "VCO 1 Steiner > Ladder", 64),
    BI("rt_v2", "VCO 2 Steiner > Ladder", 64),
    BI("rt_n", "Noise Steiner > Ladder", 64),
    N("ffm_v2", "Filter FM VCO 2 > Steiner", 0, 127, 0),
    N("ffm_n", "Filter FM Noise > Ladder", 0, 127, 0),
    /* STEINER */
    N("s_cut", "Steiner Cutoff", 0, 1023, 1023),
    N("s_res", "Steiner Resonance", 0, 127, 0),
    N("s_brute", "Steiner Brute Factor", 0, 127, 0),
    N("s_mode", "Steiner LP > HP > BP", 0, 127, 0),
    BI("s_env", "Steiner Env Amount", 64),
    /* LADDER */
    N("l_cut", "Ladder Cutoff", 0, 1023, 1023),
    N("l_res", "Ladder Resonance", 0, 127, 0),
    N("l_disto", "Ladder Disto", 0, 127, 0),
    BI("l_env", "Ladder Env Amount", 64),
    N("s_level", "Steiner Level", 0, 127, 110),
    N("l_level", "Ladder Level", 0, 127, 110),
    /* both */
    N("serpar", "Filters Series > Parallel", 0, 127, 127),
    BI("m_cut", "Master Cutoff", 64),
    N("ktrack", "Key Track", 0, 127, 64),
    /* VCF ENV */
    N("fe_att", "VCF Env Attack", 0, 127, 0),
    N("fe_dec", "VCF Env Decay", 0, 127, 60),
    N("fe_sus", "VCF Env Sustain", 0, 127, 0),
    N("fe_rel", "VCF Env Release", 0, 127, 40),
    N("fe_vel", "VCF Env Velocity", 0, 127, 40),
    /* VCA ENV */
    N("ae_att", "VCA Env Attack", 0, 127, 0),
    N("ae_dec", "VCA Env Decay", 0, 127, 60),
    N("ae_sus", "VCA Env Sustain", 0, 127, 127),
    N("ae_rel", "VCA Env Release", 0, 127, 30),
    N("ae_vel", "VCA Env Velocity", 0, 127, 50),
    /* MOD ENV */
    N("me_dly", "Mod Env Delay", 0, 127, 0),
    N("me_att", "Mod Env Attack", 0, 127, 0),
    N("me_dec", "Mod Env Decay", 0, 127, 60),
    N("me_sus", "Mod Env Sustain", 0, 127, 0),
    N("me_rel", "Mod Env Release", 0, 127, 40),
    /* LFO 1, 2, 3 */
    {"l1_rate", "LFO 1 Rate", 0, 127, 64, K_LFOFREQ, nullptr},
    C("l1_wave", "LFO 1 Wave", NLFOSHAPE, LS_SINE, LFOSHAPE_NAME),
    N("l1_phase", "LFO 1 Phase", 0, 127, 0),
    C("l1_mode", "LFO 1 Mode", NLFOMODE, LM_MONO, LFOMODE),
    B("l1_sync", "LFO 1 Sync", 0),
    {"l2_rate", "LFO 2 Rate", 0, 127, 50, K_LFOFREQ, nullptr},
    C("l2_wave", "LFO 2 Wave", NLFOSHAPE, LS_TRI, LFOSHAPE_NAME),
    N("l2_fade", "LFO 2 Fade In", 0, 127, 0),
    B("l2_sync", "LFO 2 Sync", 0),
    C("l2_mode", "LFO 2 Mode", NLFOMODE, LM_MONO, LFOMODE),
    {"l3_rate", "LFO 3 Rate", 0, 127, 40, K_LFOFREQ, nullptr},
    BI("l3_curve", "LFO 3 Curve", 64),
    N("l3_sym", "LFO 3 Symmetry", 0, 127, 64),
    B("l3_sync", "LFO 3 Sync", 0),
    B("l3_retrig", "LFO 3 Retrig", 0),
    B("l3_single", "LFO 3 Single", 0),
    B("l3_xl1", "LFO 3 x LFO 1", 0),
    /* MATRIX */
    MS(1), MS(2), MS(3), MS(4), MS(5), MS(6), MS(7), MS(8), MS(9), MS(10), MS(11), MS(12), MS(13), MS(14), MS(15), MS(16), MS(17), MS(18), MS(19), MS(20), MS(21), MS(22), MS(23), MS(24), MS(25), MS(26), MS(27), MS(28), MS(29), MS(30), MS(31), MS(32),
    MD(1), MD(2), MD(3), MD(4), MD(5), MD(6), MD(7), MD(8), MD(9), MD(10), MD(11), MD(12), MD(13), MD(14), MD(15), MD(16), MD(17), MD(18), MD(19), MD(20), MD(21), MD(22), MD(23), MD(24), MD(25), MD(26), MD(27), MD(28), MD(29), MD(30), MD(31), MD(32),
    MA(1), MA(2), MA(3), MA(4), MA(5), MA(6), MA(7), MA(8), MA(9), MA(10), MA(11), MA(12), MA(13), MA(14), MA(15), MA(16), MA(17), MA(18), MA(19), MA(20), MA(21), MA(22), MA(23), MA(24), MA(25), MA(26), MA(27), MA(28), MA(29), MA(30), MA(31), MA(32),
    /* EFFECTS */
    C("dist_type", "Distortion Type", NDISTTYPE, DT_SOFT, DISTTYPE_NAME),
    N("dist_amt", "Distortion Drive", 0, 127, 0),
    N("dist_mix", "Distortion Mix", 0, 127, 127),
    C("mod_type", "Mod FX Type", NMODTYPE, MT_CHORUS, MODTYPE_NAME),
    N("mod_rate", "Mod FX Rate", 0, 127, 40),
    N("mod_depth", "Mod FX Depth", 0, 127, 60),
    N("mod_mix", "Mod FX Mix", 0, 127, 0),
    {"dly_time", "Delay Time", 0, 127, 60, K_DLYTIME, nullptr},
    N("dly_fb", "Delay Regeneration", 0, 127, 40),
    N("dly_mix", "Delay Level", 0, 127, 0),
    B("dly_sync", "Delay Sync", 1),
    C("dly_type", "Delay Type", NDLYTYPE, DY_BBD, DLYTYPE),
    N("rev_size", "Reverb Time", 0, 127, 70),
    N("rev_damp", "Reverb Damping", 0, 127, 50),
    N("rev_mix", "Reverb Level", 0, 127, 0),
    C("rev_type", "Reverb Type", NREVTYPE, RV_HALL, REVTYPE),
    C("fx_mode", "FX", NFXMODE, FXM_INSERT, FXMODE),
    N("stereo", "Stereo Spread", 0, 127, 50),
    N("pgm_vol", "Program Volume", 0, 100, 75),
    /* MORPH, the touch plate, the ribbon */
    N("morph", "Morph", 0, 127, 0),
    N("mph_x", "Morphee X", 0, 127, 0),
    N("mph_y", "Morphee Y", 0, 127, 0),
    N("mph_z", "Morphee Z", 0, 127, 0),
    BI("ribbon", "Ribbon", 64),
    /* PLAY */
    C("voices", "Voices", NVOICECOUNT, VC_12, VOICECOUNT),
    B("unison", "Unison", 0),
    {"uni_voices", "Unison Voices", 1, 24, 4, K_UNIVOICES, nullptr},
    C("uni_keymode", "Unison Key Mode", NKEYMODE, KM_LAST, KEYMODE),
    B("uni_retrig", "Unison Retrigger", 1),
    N("vintage", "Analog Drift", 0, 127, 30),
    B("glide", "Glide", 0),
    N("glide_rate", "Glide Time", 0, 127, 40),
    C("glide_mode", "Glide Mode", NGLIDEMODE, GM_TIME, GLIDEMODE),
    N("pb_range", "Pitch Bend Range", 0, 12, 2),
    N("vcm", "VCM", 0, 100, 60),
    B("finish", "Finish", 1),
    C("wheel_mode", "Wheel", NWHEELMODE, WH_MATRIX, WHEELMODE),
    C("mph_mode", "Morphee", NMPHMODE, MM_MATRIX, MPHMODE),
    S("octave", "Octave", -2, 2, 0),
    /* CLOCK, ARP, LOW SPLIT */
    N("bpm", "Tempo", 30, 250, 120),
    C("divide", "Arp Rate", NDIVIDE, DV_16, DIVIDE_NAME_),
    B("arp_on", "Arpeggiator", 0),
    C("arp_mode", "Arp Mode", NARPMODE, AM_UP, ARPMODE),
    N("arp_oct", "Arp Octaves", 1, 4, 1),
    B("arp_relatch", "Arp Hold", 0),
    N("arp_gate", "Arp Gate", 5, 100, 50),
    B("seq_play", "Sequencer Play", 0),
    B("split1", "Low Split -1 Oct", 0),
    B("split2", "Low Split -2 Oct", 0),
    {"split_point", "Low Split Point", 0, 127, 0, K_NOTE, nullptr},
};

static ParamDef ALL[NPARAM];
static bool fillParams()
{
    /* (the B side's ids and names live here, not in a static of the file: the factory sounds are made by another file's
       static initialiser, which may run before this file's - the order of those is not defined) */
    static std::string BNAME[NMORPH][2];
    static const bool done = [] {
    for (int i = 0; i < P_B0; i++)
        ALL[i] = A_SIDE[i];
    for (int i = 0; i < NMORPH; i++) {
        BNAME[i][0] = std::string("b_") + A_SIDE[i].id;
        BNAME[i][1] = std::string(A_SIDE[i].name) + " (B)";
        ALL[P_B0 + i] = A_SIDE[i];
        ALL[P_B0 + i].id = BNAME[i][0].c_str();
        ALL[P_B0 + i].name = BNAME[i][1].c_str();
    }
    return true;
    }();
    return done;
}
static const bool built = fillParams();
const ParamDef *const PARAMS = ALL;          /* (an address: set before any code runs; filled by fillParams) */

static const char *const NOTE12[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

void paramText(int p, int v, char *out, int n, bool synced)
{
    fillParams();
    const ParamDef &d = PARAMS[p];
    switch (d.kind) {
    case K_SIGNED: std::snprintf(out, (size_t)n, v > 0 ? "+%d" : "%d", v); break;
    case K_BIPOLAR: std::snprintf(out, (size_t)n, v > 64 ? "+%d" : "%d", v - 64); break;
    case K_CHOICE:
    case K_ONOFF: std::snprintf(out, (size_t)n, "%s", d.choice[v < d.lo ? d.lo : v > d.hi ? d.hi : v]); break;
    case K_NOTE: std::snprintf(out, (size_t)n, "%s%d", NOTE12[((v % 12) + 12) % 12], v / 12 - 2); break;
    case K_SEMIS: std::snprintf(out, (size_t)n, v > 0 ? "+%d st" : "%d st", v); break;
    case K_LFOFREQ:
        if (synced)
            std::snprintf(out, (size_t)n, "%s", LFOSYNC_NAME[v * 16 / 128]);
        else
            std::snprintf(out, (size_t)n, "%d", v);
        break;
    case K_DLYTIME:
        if (synced)
            std::snprintf(out, (size_t)n, "%s", DLYSYNC_NAME[v * 11 / 128]);
        else
            std::snprintf(out, (size_t)n, "%d ms", (int)(4.0f * std::exp2((float)v / 127.0f * 7.95f)));
        break;
    case K_UNIVOICES: std::snprintf(out, (size_t)n, v == 1 ? "1 Voice" : "%d Voices", v); break;
    default: std::snprintf(out, (size_t)n, "%d", v);
    }
}

void seqClear(SeqData &s) { std::memset(&s, 0, sizeof s); }

int chordCount(const Program &p)
{
    int n = 0;
    for (int8_t c : p.chord)
        n += c >= 0;
    return n;
}

void programCopyAtoB(Program &p)
{
    for (int i = 0; i < NMORPH; i++)
        p.p[P_B0 + i] = p.p[i];
}

bool unisonWasWider(bool unison, int uniVoices, bool arp, int stereo)
{
    return unison && uniVoices > 1 && !arp && stereo < UNI_OLD_STEREO;
}

void programInit(Program &p)
{
    fillParams();
    std::memset(&p, 0, sizeof p);
    std::snprintf(p.name, NAME_LEN, "Init Patch");
    for (int i = 0; i < NPARAM; i++)
        p.p[i] = (int16_t)PARAMS[i].def;
    seqClear(p.seq);
    for (auto &c : p.chord)
        c = -1;
}
} // namespace f5
