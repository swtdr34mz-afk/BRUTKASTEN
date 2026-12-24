/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (FAKE5) */
/* BRUTKASTEN's engine: an Arturia PolyBrute 12 (manual 3.1), twelve voices or twenty-four, on OBERBUERGERMEISTER's
 * frame (band-limited oscillators, voice handling, arpeggiator, clock, the output stage).
 *
 *   VCOs       two, each SAW > TRI and SQUARE mixed, PULSE WIDTH; VCO 1's METALIZER folds its triangle, SYNC to VCO 2;
 *              VCO 2's SUB an octave down, FM 2 > 1 (exponential, at the filters' rate); noise with COLOR
 *   mixer      each source's level, sent to the STEINER, the LADDER or both; FILTER FM (VCO 2 > Steiner, noise > Ladder)
 *   filters    the STEINER-PARKER (2-pole, LP > HP > BP, its diodes; BRUTE FACTOR: the output fed back into the input,
 *              growling) and the LADDER (24 dB, its input driven by DISTO), SERIES > PARALLEL, MASTER CUTOFF, KEY TRACK
 *   envelopes  VCF (ADSR, velocity: both filters' ENV AMOUNT), VCA (ADSR, velocity), MOD (delay + ADSR, the matrix's)
 *   LFOs       three for all the voices; the MATRIX: twelve slots, sources per voice or for all
 *   MORPH      every sound knob has an A and a B side; MORPH (with what the matrix adds) blends them each chunk
 *   effects    DISTORTION (seven types), MODULATION, DELAY, REVERB (ObFx.h's machines), STEREO spread
 * The engine renders in chunks of 16 samples (the modulation's rate); notes land on the next chunk. All calls from
 * the audio thread. */
#pragma once
#include "Dsp.h"
#include "ObFx.h"
#include "Finish.h"
#include <cstdint>
#include <cmath>
#include "swtd_vcm.h"
#include "Params.h"

namespace f5
{
constexpr int MAXV = 24, NOSC = MAXV, CH = 16, NKEYS = 32;
/* the values ramped across a chunk */
enum {
    SM_G1, SM_G2, SM_GN, SM_RT1, SM_RT2, SM_RTN, SM_SCUT, SM_LCUT, SM_SENV, SM_LENV, SM_SRES, SM_LRES, SM_BRUTE,
    SM_DISTO, SM_SMODE, SM_SERPAR, SM_AMP, SM_PGM, SM_PANL, SM_PANR, SM_INC1, SM_INC2, SM_TS1, SM_SQ1, SM_TS2, SM_SQ2,
    SM_PW1, SM_PW2, SM_METAL, SM_FM, SM_SUB, SM_FFM2, SM_FFMN, NSM
};

/* the program as it sounds: a knob on its way (swtd::Glide) is between two steps. (Program's own p: whole numbers) */
struct Live : Program {
    float p[NPARAM];
    Live &operator=(const Program &o)
    {
        static_cast<Program &>(*this) = o;
        for (int i = 0; i < NPARAM; i++)
            p[i] = o.p[i];
        return *this;
    }
    void set(int i, float v)
    {
        p[i] = v;
        Program::p[i] = (int16_t)(v < 0.0f ? v - 0.5f : v + 0.5f);
    }
};

class Engine
{
public:
    float limiterGain() const { return limG; }
    float voiceAmp(int i) const { return V[i].e[1].v; }   /* (for the tests) */
    float voicePitch(int i) const { return V[i].p1; }
    long voiceStarts(int i) const { return V[i].starts; }
    int voiceKey(int i) const { return V[i].key; }
    Engine();
    void prepare(double sampleRate);
    void setProgram(const Program &p);
    const Program &program() const { return prog; }
    void setParam(int p, float v);
    void setVoices(int n);                       /* 12 or 24 */
    void setQuality(int q) { quality = q ? 1 : 0; }   /* 1 HIGH: 4x; 0 ECO: 2x */
    void setTune(int coarse, int fineCents) { tuneSemis = (float)coarse + (float)fineCents * 0.01f; }
    int voiceCount() const { return nVoices; }

    void noteOn(int note, float vel);            /* vel 0..1 */
    /* MPE: with it on, channels 2..16 are the notes' own - a note's bend (48 semitones), pressure and slide (CC 74:
       its cutoff) come on its channel; channel 1 stays for everything. noteChannel: the next note-on's channel */
    void setMpe(bool on) { mpe = on; }
    void noteChannel(int ch) { noteCh = ch >= 0 && ch <= 16 ? ch : 0; }
    void mpeBend(int ch, float v);
    void mpePressure(int ch, float v);
    void mpeSlide(int ch, float v);
    void noteOff(int note);
    void sustain(bool on);
    void bend(float v);                          /* -1..1 */
    void modWheel(float v);                      /* 0..1 */
    void pressure(float v);
    void breath(float v);
    void foot(float v);
    void expression(float v);
    void allOff();
    int keyDown(int note) const { return note >= 0 && note < 128 ? keyCount[note] : 0; }
    void panic();
    /* the host's transport: playing, its position (quarters), its tempo; sync: follow it (else the program's BPM) */
    void host(bool playing, double ppq, double bpm, bool sync);

    void render(float *L, float *R, int n);

    /* the panel's buttons that act on the engine */
    void seqPlay(bool on);
    void seqRecord(bool on);                     /* RECORD: played notes into the sequence (while it plays: transpose) */
    void seqRest();
    void seqTie();
    void seqBack();
    int seqRecStep() const { return recStep; }
    bool seqRecording() const { return rec; }
    bool seqPlaying() const { return playing; }
    int seqTransposition() const { return seqTrans; }
    void hold(bool on);
    bool holding() const { return holdOn; }
    void storeChord();                           /* UNISON pressed with keys held: CHORD MEMORY (one key: cleared) */
    const SeqData &seqData() const { return prog.seq; }
    /* (the panel frame's calls that this synth has no use for: no warm-up, no step grid) */
    void startWarmUp() {}
    void stopWarmUp() {}
    float warmUp() const { return 0.0f; }
    void seqAccent() {}
    void seqToggleStep(int) {}
    void seqSetNote(int, int, int) {}
    void seqToggleAccentAt(int) {}
    void seqSetLength(int) {}
    bool overload() const { return limG < 0.7f; }   /* (the limiter riding hard: the OUTPUT LED) */

    /* for the editor */
    int voicesSounding() const;
    float voiceLevel(int v) const { return v >= 0 && v < MAXV ? V[v].amp : 0.0f; }
    int seqStep() const;                         /* the step playing (-1 none) */
    bool clockBeat() const;                      /* the TAP TEMPO LED: the first half of a beat */
    float bpmNow() const { return bpmCur; }
    float lfoValue(int i) const { return lOut[i < 0 ? 0 : i > 2 ? 2 : i]; }
    float meter() const { return meterLvl; }

private:
    struct Env {
        float v = 0.0f, dly = 0.0f;
        uint8_t st = 0;                          /* ES_* */
    };
    enum { ES_IDLE, ES_DELAY, ES_ATT, ES_DEC, ES_REL };

    struct Voice {
        int note = -1, key = -1;                 /* key: the id of what plays it (a key, the arp, the sequencer) */
        long starts = 0;                         /* (how often it was struck: for the tests) */
        int ch = 0;                              /* MPE: its channel; its own bend, pressure, slide (around 0) */
        float mbend = 0.0f, mpress = 0.0f, mslide = 0.0f;
        bool gate = false, sus = false, used = false;
        float vel = 0.0f, uniDet = 0.0f, rnd = 0.0f;
        float kSh1 = -1.0f, kSh2 = -1.0f;      /* the SHAPE knobs, glided (12 ms): a jump is no click (-1: not yet) */
        float p1 = 60.0f, p2 = 60.0f, t1 = 60.0f, t2 = 60.0f;   /* the oscillators' pitch now, where it glides */
        float gr1 = 0.0f, gr2 = 0.0f;            /* glide speed (semitones a second), 0: none */
        OOsc o1, o2;
        BlRing subR;
        float flip = 1.0f;
        Env e[4];                                /* VCF, VCA, (a gate), MOD */
        float fs[4] = {};                        /* the ladder's four stages */
        float sfb = 0.0f, sdc = 0.0f, nzLo = 0.0f, nzHi = 0.0f, prnd = 0.0f;   /* Brute Factor's loop, the noise's colour, the note's random */
        float lph = 0.0f;
        float s1 = 0.0f, s2 = 0.0f;              /* the SVF's two states */
        HalfBand os1, os2;
        float sm[NSM] = {};
        bool smOk = false;
        float vt[5] = {};                        /* VINTAGE's own: VCO 1 and 2, cutoff, env times, level */
        float dr1 = 0, dr2 = 0, dt1 = 0, dt2 = 0;
        int drn = 0;
        uint32_t seed = 1, age = 0;
        float fade = 1.0f, amp = 0.0f;
        int pnote = -1, pkey = -1;
        float pvel = 0.0f, pdet = 0.0f;
        bool pend = false;
        float spread = 0.0f;
        int idx = 0;
        float lastO2 = 0.0f;
    };

    Live prog;
    const float *P = eff;
    Voice V[MAXV];
    int nVoices = 12, quality = 1;
    float sr = 44100.0f, tuneSemis = 0.0f;
    const float *tab = nullptr;
    uint32_t ageN = 0, noiseSeed = 0x2545F491u, lfoSeed = 0x9E3779B9u;
    float bendV = 0, mwV = 0, prV = 0, brV = 0, ftV = 0, exV = 0;
    float ctl[6] = {};
    bool mpe = false;
    int noteCh = 0;
    float chBend[17] = {}, chPress[17] = {}, chSlide[17] = {};
    bool susOn = false, holdOn = false;
    bool hostPlaying = false, hostSync = true;
    double hostPpq = 0.0, hostBpm = 120.0;
    float outL[CH] = {}, outR[CH] = {};
    int gpos = CH;
    /* the keys held, in order */
    int8_t keys[NKEYS];
    int8_t splitMap[128];                        /* (LOW SPLIT: the note each key played, for its release) */
    float keyVel[NKEYS];
    int nKeys = 0;
    float lastPitch = 60.0f;
    bool anyHeld = false;
    /* the LFO (one for all) */
    float lfo1Ph = 0.0f, lfo1Sh = 0.0f, lfo1Out = 0.0f;
    double lfoZero = 0.0;                        /* (synced: where the first key put its start) */
    /* the clock */
    double pos = 0.0;
    float bpmCur = 120.0f;
    long stepIdx = -1;
    bool stepHigh = false;
    /* the arp */
    int8_t arpNotes[NKEYS];
    float arpVel[NKEYS];
    int arpN = 0, arpI = -1, arpDir = 1, arpRep = 0, arpPlaying = -1;
    bool arpLatched = false;
    /* the sequencer */
    bool playing = false, rec = false;
    int pStep = -1, recStep = 0, recHeld = 0, seqTrans = 0;
    bool recFresh = true;
    uint8_t sounding[SEQ_NOTES] = {};
    /* the output */
    float lastOut = 0.0f, meterLvl = 0.0f;
    float dcL = 0, dcR = 0, dcxL = 0, dcxR = 0, dcK = 0.999f;
    float warmL = 0, warmR = 0, warmK = 0.01f;   /* the output stage's low warmth */
    float hfL = 0, hfR = 0, hfE = 0, hfK = 0.5f; /* the output's guard against shrill highs */
    float hfLP[2][3] = {};
    float limG = 1.0f, limK = 0.001f, limA = 0.03f;            /* (the output limiter: its gain, its release) */
    int idleN = 0;                               /* (samples of silence with no voice: past a second the output stage rests) */                       /* (its lows: three one-poles at 6 kHz, so only the real highs are left) */
    int uniN = 1;
    Overdrive od;
    obfin::Finish finish;                        /* FINISH: the console at the end (EQ, an exciter that listens) */
    swtd_vcm_card_t vcm[MAXV];                   /* VCM: each voice its card */
    int vcmAmt = -1;
    ObFx fxMod, fxDly, fxRev;
    /* MORPH: the program as it sounds this chunk (A and B blended); P points here */
    float eff[NPARAM] = {};
    float morphNow = -1.0f;
    /* the LFOs (for all the voices), the matrix's sums of the sources that are the same for every voice */
    float lPh[3] = {}, lSh[3] = {}, lSm[3] = {}, lOut[3] = {}, l2Fade = 1.0f, rndG = 0.0f;
    float gMod[NMATDST] = {};
    float l3Last = 0.0f;
    bool l3Done = false;
    float matSrcGlobal(int s) const;
    void morphChunk();
    float dsL = 0.0f, dsR = 0.0f, dsK = 0.5f;   /* (the distortion's top cut) */

    void key(int note, float vel, bool down);
    void playNote(int key, int note, float vel);
    void stopNote(int key);
    void startVoice(Voice &v, int key, int note, float vel, float det, bool retrig);
    int findVoice(int note);
    void unisonUpdate(bool newKey, bool keyUp = false);
    int uniNote = -1;                            /* (the note the unison stack plays) */
    void releaseVoice(Voice &v);
    void chunk();
    void clockChunk();
    void arpStep();
    void arpRebuild();
    void seqStepNext();
    void voiceChunk(Voice &v, float *L, float *R);
    float lfoHz() const;
public:
    float morphValue() const;                    /* MORPH as it sounds (0 A .. 1 B), for the panel */
private:
    void envGate(Env &e, int ei);
    void envChunk(Env &e, int ei, const Voice &v, float *tgt, float *k, int *mode);
    unsigned char keyCount[128] = {};   /* how often a key is down: a DAW may start a note again before ending it */
    unsigned keyAgain[128] = {};   /* when it came again (the old note-off follows at once, in a DAW) */
    unsigned keyClock = 0;
};
} // namespace f5
