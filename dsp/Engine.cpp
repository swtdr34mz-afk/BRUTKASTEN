/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (OBERBUERGERMEISTER; the engine's frame from F1VE) */
#include "Engine.h"
#include <algorithm>
#include <vector>

namespace f5
{
/* ------------------------------------------------------------------ tables --- */
const float *blepTables()
{
    /* PROPHET 67's: a Kaiser-windowed sinc (cutoff 0.9 of Nyquist, beta 8) over 16 samples, integrated once (the
     * band-limited step) and its residual once more (the ramp's), 1024 points a sample. Made once, shared */
    static const std::vector<float> t = [] {
        const int H = BL_H, OS = BL_OS, N = BL_N;
        const double fc = 0.9, beta = 8.0, pi = 3.14159265358979323846;
        auto i0 = [](double x) {
            double s = 1, term = 1;
            for (int k = 1; k < 60; k++) {
                term *= (x / (2 * k)) * (x / (2 * k));
                s += term;
            }
            return s;
        };
        std::vector<double> h(N), B(N), R(N);
        for (int i = 0; i < N; i++) {
            double x = -H + (double)i / OS, r = x / H;
            double w = std::fabs(r) <= 1 ? i0(beta * std::sqrt(1 - r * r)) / i0(beta) : 0;
            double sc = x == 0 ? 1.0 : std::sin(pi * fc * x) / (pi * fc * x);
            h[i] = fc * sc * w;
        }
        double acc = 0;
        B[0] = 0;
        for (int i = 1; i < N; i++)
            B[i] = (acc += 0.5 * (h[i - 1] + h[i]) / OS);
        double total = B[2 * H * OS];
        for (int i = 0; i < N; i++)
            B[i] /= total;
        acc = 0;
        R[0] = 0;
        for (int i = 1; i < N; i++) {
            double x0 = -H + (double)(i - 1) / OS, x1 = -H + (double)i / OS;
            double e0 = B[i - 1] - (x0 >= 0 ? 1.0 : 0.0), e1 = B[i] - (x1 >= 0 ? 1.0 : 0.0);
            if (x0 < 0 && x1 >= 0)
                e0 = B[i - 1];
            R[i] = (acc += 0.5 * (e0 + e1) / OS);
        }
        double drift = R[2 * H * OS];
        std::vector<float> out(2 * N);
        for (int i = 0; i < N; i++) {
            out[i] = (float)B[i];
            out[N + i] = (float)(R[i] - drift * std::min(1.0, (double)i / (2 * H * OS)));
        }
        out[N - 1] = 1.0f;
        out[2 * N - 1] = 0.0f;
        return out;
    }();
    return t.data();
}

namespace
{
/* each unison voice's place in the detune */
const float U_DET[MAXV] = {0.0f, -1.0f, 1.0f, -0.5f, 0.5f, -0.75f, 0.75f, -0.25f, 0.25f, -0.9f, 0.9f, -0.1f,
                          -0.62f, 0.62f, -0.37f, 0.37f, -0.12f, 0.12f, -0.87f, 0.87f, -0.05f, 0.05f, -0.95f, 0.95f};
/* VOICE SPREAD: each voice's own value (-1..1), every other voice the other side */
const float SPREAD[MAXV] = {-1.0f, 1.0f, -0.6f, 0.6f, -0.2f, 0.2f, -0.8f, 0.8f, -0.4f, 0.4f, -0.1f, 0.1f,
                           -0.9f, 0.9f, -0.5f, 0.5f, -0.3f, 0.3f, -0.7f, 0.7f, -0.15f, 0.15f, -0.05f, 0.05f};
/* a synced LFO's cycle in beats (LFOSYNC_NAME's order) */
const float LFO_BEATS[16] = {16, 8, 4, 3, 2, 1.5f, 4.0f / 3.0f, 1, 0.75f, 2.0f / 3.0f, 0.5f, 0.375f, 1.0f / 3.0f,
                             0.25f, 1.0f / 6.0f, 0.125f};
const float DIV_SPB[NDIVIDE] = {0.5f, 1, 2, 4.0f / 3.0f, 2, 3, 4, 4, 6, 8};   /* steps a beat (the arp's VALUE) */
const bool DIV_SWING[NDIVIDE] = {false, false, false, false, true, false, false, true, false, false};

enum { K_ARP = 1000, K_UNI = 2000, K_SEQ = 3000 };
constexpr float VOICE_GAIN = 0.16f;           /* a voice's level: leaves room so a five-note chord passes the output clean (the limiter only rides it) */

/* the times as the Take 5 takes them: each stage's knob (0..127) to its time constant, from a table measured against
   a Take 5 with C0PYC4T (EnvCal.h: log2 seconds at 13 knob positions, a curve between them) */
#include "EnvCal.h"
inline float envCalSec(int stage, float v)
{
    float x = (v < 0.0f ? 0.0f : v > 127.0f ? 127.0f : v) * (12.0f / 127.0f);
    int i = (int)x;
    if (i > 11) i = 11;
    float f = x - (float)i;
    return std::exp2(ENV_CAL[stage][i] + (ENV_CAL[stage][i + 1] - ENV_CAL[stage][i]) * f);
}
inline float glideSec(float v) { return 0.0005f * std::exp2(v * (14.3f / 127.0f)); }                    /* .. 10 s */
/* an LFO's value at a phase, bipolar (-1..1); held: S&H's value, prev: the one before (SMOOTH glides between them) */
inline float lfoShape(int sh, float ph, float held, float prev)
{
    switch (sh) {
    case LS_SINE: return sinTurn(ph);
    case LS_TRI: return ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph;
    case LS_SAW: return 2.0f * ph - 1.0f;
    case LS_RAMP: return 1.0f - 2.0f * ph;
    case LS_SQUARE: return ph < 0.5f ? 1.0f : -1.0f;
    case LS_SH: return held;
    default: {
        float t = ph * ph * (3.0f - 2.0f * ph);
        return prev + (held - prev) * t;
    }
    }
}
inline float lfoRateHz(float v) { return 0.02f * std::exp2(v * (13.3f / 127.0f)); }   /* 0.02 .. ~200 Hz */
} // namespace

/* ------------------------------------------------------------------- setup --- */
Engine::Engine()
{
    programInit(prog);
    tab = blepTables();
    uint32_t s = 0x51F15EEDu;
    for (int i = 0; i < MAXV; i++) {
        V[i].seed = 0x1234567u + 7919u * (uint32_t)i;
        V[i].spread = SPREAD[i];
        V[i].idx = i;
        for (float &t : V[i].vt)                 /* VINTAGE: each voice's own, for good */
            t = rndF(s);
    }
    std::memset(splitMap, 0xFF, sizeof splitMap);
}

void Engine::prepare(double sampleRate)
{
    sr = (float)sampleRate;
    for (auto &v : V) {
        uint32_t s = v.seed;
        float sp = v.spread, vt[5];
        int ix = v.idx;
        std::memcpy(vt, v.vt, sizeof vt);
        v = Voice();
        v.seed = s;
        v.spread = sp;
        v.idx = ix;
        std::memcpy(v.vt, vt, sizeof vt);
    }
    od.prepare(sr);
    fxMod.prepare(sr);
    fxDly.prepare(sr);
    fxRev.prepare(sr);
    finish.prepare(sr);
    dcK = 1.0f - 2.0f * PI * 8.0f / sr;
    warmK = 1.0f - std::exp(-2.0f * PI * 120.0f / sr);
    hfK = 1.0f - std::exp(-2.0f * PI * 6000.0f / sr);
    dsK = 1.0f - std::exp(-2.0f * PI * 9000.0f / sr);
    limK = 1.0f - std::exp(-1.0f / (0.15f * sr));
    limA = 1.0f - std::exp(-1.0f / (0.0008f * sr));
    limG = 1.0f;
    std::memset(hfLP, 0, sizeof hfLP);
    hfL = hfR = hfE = 0.0f;
    warmL = warmR = 0.0f;
    dcL = dcR = dcxL = dcxR = 0.0f;
    for (float &c : ctl)
        c = 0.0f;
    gpos = CH;
}

void Engine::setProgram(const Program &p)
{
    if (playing)
        seqPlay(false);                          /* (a new program: the sequencer stops; PLAY starts it) */
    prog = p;
    prog.p[P_SEQ_PLAY] = 0;
    morphNow = -1.0f;
    morphChunk();
    setVoices(P[P_VOICES] == VC_24 ? 24 : 12);
    rec = false;
    seqTrans = 0;
}
void Engine::setParam(int p, int v)
{
    if (p < 0 || p >= NPARAM)
        return;
    int old = prog.p[p];
    prog.p[p] = (int16_t)clampf((float)v, (float)PARAMS[p].lo, (float)PARAMS[p].hi);
    morphNow = -1.0f;
    if (p == P_UNISON && old != prog.p[p])
        allOff();
    if (p == P_ARP_RELATCH && old && !prog.p[p] && !holdOn && !susOn && arpLatched) {
        arpLatched = false;                      /* (HOLD off: the latched notes go) */
        arpRebuild();
    }
}
void Engine::setVoices(int n)
{
    n = n <= 12 ? 12 : 24;
    if (n == nVoices)
        return;
    nVoices = n;
    for (int i = n; i < MAXV; i++)
        if (V[i].e[1].st != ES_IDLE || V[i].e[2].st != ES_IDLE) {
            V[i].pend = false;
            V[i].gate = V[i].sus = false;
            if (V[i].fade >= 1.0f)
                V[i].fade = 0.9999f;
        }
}

/* ------------------------------------------------------------------- notes --- */
void Engine::noteOn(int note, float vel)
{
    if (note >= 0 && note < 128 && vel > 0.0f && keyCount[note] > 0)
        keyAgain[note] = keyClock;
    if (note >= 0 && note < 128 && vel > 0.0f && keyCount[note] < 255)
        keyCount[note]++;
    note = note < 0 ? 0 : note > 127 ? 127 : note;
    int n = note;
    if (note < P[P_SPLIT_POINT])                  /* LOW SPLIT: under the split point an octave or two down */
        n -= P[P_SPLIT_2] ? 24 : P[P_SPLIT_1] ? 12 : 0;
    n = n < 0 ? 0 : n;
    splitMap[note] = (int8_t)n;
    key(n, vel, true);
}
void Engine::noteOff(int note)
{
    /* the same note again before its end (a DAW's next chord sharing a note, its note-on before the old note-off):
       the key counted twice, the old note-off does not cut the new note */
    if (note >= 0 && note < 128) {
        if (keyCount[note] > 1 && keyClock - keyAgain[note] < 1024) {
            keyCount[note]--;
            return;
        }
        keyCount[note] = 0;
    }
    note = note < 0 ? 0 : note > 127 ? 127 : note;
    int n = splitMap[note] >= 0 ? splitMap[note] : note;
    splitMap[note] = -1;
    key(n, 0.0f, false);
}

void Engine::key(int note, float vel, bool down)
{
    int at = -1;
    for (int i = 0; i < nKeys; i++)
        if (keys[i] == note)
            at = i;
    if (down) {
        if (at >= 0)
            return;
        bool wasHeld = nKeys > 0;
        if (playing && rec) {                    /* RECORD held while it plays: a key transposes (middle C as recorded) */
            seqTrans = note - 60;
            return;
        }
        if (nKeys < NKEYS) {
            keys[nKeys] = (int8_t)note;
            keyVel[nKeys++] = vel;
        }
        /* the LFO synced: its cycle from the start with the first key (as the OB-6's) */
        if (!wasHeld)
            l2Fade = 0.0f;                       /* (LFO 2's FADE IN: from the first key) */
        if (P[P_L2_MODE] == LM_RETRIG)
            lPh[1] = 0.0f;
        if (P[P_L3_RETRIG]) {
            lPh[2] = 0.0f;
            l3Done = false;
        }
        if ((P[P_LFO_SYNC] || P[P_L1_RETRIG] == LM_RETRIG) && !wasHeld) {
            lfoZero = pos;
            lPh[0] = 0.0f;
        }
        /* RECORD: into the sequence (and heard) */
        if (rec) {
            SeqData &s = prog.seq;
            if (recFresh) {
                for (int k = 0; k < SEQ_NOTES; k++)
                    s.note[recStep][k] = PN_REST;
                recFresh = false;
            }
            for (int k = 0; k < SEQ_NOTES; k++)
                if (s.note[recStep][k] == PN_REST) {
                    s.note[recStep][k] = (uint8_t)(note + 2);
                    s.vel[recStep][k] = (uint8_t)clampf(vel * 127.0f, 1.0f, 127.0f);
                    break;
                }
            recHeld++;
        }
        if (P[P_ARP_ON] && !playing) {
            /* the panel's HOLD (P_ARP_RELATCH) latches the arp's notes; a new chord after all keys were up takes
               their place. HOLD from the pedal or the phone without it adds to them instead */
            if (!wasHeld && (!holdOn || P[P_ARP_RELATCH]))
                arpLatched = false;
            arpRebuild();
            if (arpI < 0 && !(hostSync && hostPlaying)) {   /* the first note: at once, the clock from here */
                pos = 0.0;
                stepIdx = 0;
                stepHigh = true;
                arpStep();
            }
            return;
        }
        anyHeld = wasHeld;                       /* (glide's A modes: legato or not) */
        if (P[P_UNISON])
            unisonUpdate(!wasHeld);
        else
            playNote(note, note, vel);
    } else {
        if (at < 0)
            return;
        for (int i = at; i < nKeys - 1; i++) {
            keys[i] = keys[i + 1];
            keyVel[i] = keyVel[i + 1];
        }
        nKeys--;
        if (rec && recHeld > 0 && --recHeld == 0) {
            SeqData &s = prog.seq;
            recStep = (recStep + 1) % SEQ_STEPS;
            s.length = (uint8_t)std::max<int>(s.length, recStep == 0 ? SEQ_STEPS : recStep);
            recFresh = true;
        }
        if (P[P_ARP_ON] && !playing) {
            stopNote(note);                     /* (a voice the key started before the program switched the arp on) */
            if (nKeys == 0)
                stopNote(K_UNI);                /* (and the unison voices from before: with the arp on, its own notes play unison) */
            if (holdOn || susOn || P[P_ARP_RELATCH]) {
                arpLatched = true;
                return;
            }
            arpRebuild();
            return;
        }
        if (P[P_UNISON]) {
            unisonUpdate(false, true);
            stopNote(note);                     /* (a voice the key started before the program switched unison on) */
        } else {
            stopNote(note);
            if (nKeys == 0) {                   /* the last key up: the unison's and the arp's voices of the program before */
                stopNote(K_UNI);
                if (!playing)
                    stopNote(K_ARP);
            }
        }
    }
}

void Engine::playNote(int k, int note, float vel)
{
    /* the arp's and the sequencer's notes with UNISON on: each a stack of its own */
    int n = 1;
    float det = 0.0f;
    if (P[P_UNISON] && k >= K_ARP) {
        n = std::max(1, std::min<int>(P[P_UNI_VOICES], nVoices));
        det = 2.0f + (float)P[P_VINTAGE] * 0.26f;
        uniN = n;
    }
    for (int j = 0; j < n; j++) {
        int i = findVoice(note);
        if (i < 0)
            return;
        startVoice(V[i], k, note, vel, n > 1 ? U_DET[j] * det : 0.0f, true);
    }
}

void Engine::stopNote(int k)
{
    for (int i = 0; i < MAXV; i++) {
        Voice &v = V[i];
        if (v.pend && v.pkey == k) {
            v.pend = false;                      /* (the note it was taken for, let go before it began) */
            continue;
        }
        if (v.key == k && v.gate) {
            if (susOn || holdOn)
                v.sus = true;
            else
                releaseVoice(v);
            v.gate = false;
        }
    }
}

int Engine::findVoice(int note)
{
    /* a free one (the one that last played this note, else the longest silent), else the oldest let go, else the
     * oldest */
    int best = -1;
    uint32_t bestAge = 0xFFFFFFFFu;
    for (int i = 0; i < nVoices; i++) {
        Voice &v = V[i];
        bool idle = v.e[1].st == ES_IDLE && v.e[2].st == ES_IDLE && !v.pend && !v.gate;
        if (idle && v.note == note && v.used)
            return i;
        if (idle && v.age < bestAge) {
            best = i;
            bestAge = v.age;
        }
    }
    if (best >= 0)
        return best;
    for (int pass = 0; pass < 2 && best < 0; pass++) {
        bestAge = 0xFFFFFFFFu;
        for (int i = 0; i < nVoices; i++) {
            Voice &v = V[i];
            if (pass == 0 && (v.gate || v.sus))
                continue;
            if (v.age < bestAge) {
                best = i;
                bestAge = v.age;
            }
        }
    }
    return best;
}

void Engine::envGate(Env &e, int ei)
{
    if (ei == 3 && P[P_ME_DLY] > 0) {           /* the MOD envelope's DELAY: up to 4 s */
        e.dly = 0.004f * std::exp2((float)P[P_ME_DLY] * (10.0f / 127.0f));
        e.st = ES_DELAY;
        return;
    }
    if (ei == 2) {
        e.dly = 0.0f;
        e.st = ES_ATT;
        return;
    }
    e.dly = 0.0f;
    e.st = ES_ATT;
}

void Engine::startVoice(Voice &v, int k, int note, float vel, float det, bool retrig)
{
    v.kSh1 = v.kSh2 = -1.0f;
    bool busy = (v.e[1].st != ES_IDLE || v.e[2].st != ES_IDLE) && v.key >= 0;
    {   /* MPE: a note on its own channel starts with that channel's bend, pressure and slide */
        const bool own = mpe && noteCh >= 2;
        v.ch = noteCh;
        v.mbend = own ? chBend[noteCh] : 0.0f;
        v.mpress = own ? chPress[noteCh] : 0.0f;
        v.mslide = own ? chSlide[noteCh] : 0.0f;
    }
    float lvl = maxf(v.e[1].v, v.e[2].v);
    if (busy && v.key != k && retrig && lvl > 0.001f && v.note != note) {
        /* taken while it sounds: out in 4.5 ms, then this note */
        v.pend = true;
        v.pnote = note;
        v.pkey = k;
        v.pvel = vel;
        v.pdet = det;
        if (v.fade >= 1.0f)
            v.fade = 0.9999f;
        v.gate = false;
        v.age = ++ageN;
        return;
    }
    bool fresh = v.e[1].st == ES_IDLE && v.e[2].st == ES_IDLE;
    float from = v.used ? v.p1 : lastPitch;      /* (polyphonic glide: each voice from where it was) */
    float from2 = v.used ? v.p2 : lastPitch;
    v.key = k;
    v.note = note;
    v.vel = vel;
    v.uniDet = det;
    v.gate = true;
    v.sus = false;
    v.age = ++ageN;
    v.fade = 1.0f;
    v.pend = false;
    v.rnd = rndF(v.seed);
    v.prnd = rndF(v.seed);
    v.starts++;
    /* glide */
    int gm = P[P_GLIDE_MODE];
    bool legatoOnly = gm == GM_RATE_A || gm == GM_TIME_A;
    bool glideOn = P[P_GLIDE] && P[P_GLIDE_RATE] > 0 && (!legatoOnly || anyHeld);
    v.t1 = v.t2 = (float)note;
    if (glideOn) {
        bool timeMode = gm >= GM_TIME;
        float r1 = (float)P[P_GLIDE_RATE], r2 = r1;
        float T1 = glideSec(r1), T2 = glideSec(r2);
        v.p1 = r1 > 0.0f ? from : (float)note;
        v.p2 = r2 > 0.0f ? from2 : (float)note;
        v.gr1 = r1 > 0.0f ? (timeMode ? maxf(std::fabs((float)note - from), 0.01f) / T1 : 12.0f / T1) : 0.0f;
        v.gr2 = r2 > 0.0f ? (timeMode ? maxf(std::fabs((float)note - from2), 0.01f) / T2 : 12.0f / T2) : 0.0f;
    } else {
        v.p1 = v.p2 = (float)note;
        v.gr1 = v.gr2 = 0.0f;
    }
    v.used = true;
    lastPitch = (float)note;
    if (retrig || fresh) {
        for (int i = 0; i < 4; i++)
            envGate(v.e[i], i);
    }
    if (fresh) {
        v.smOk = false;
        v.e[0].v = v.e[1].v = v.e[2].v = v.e[3].v = 0.0f;
        v.fs[0] = v.fs[1] = v.fs[2] = v.fs[3] = v.sfb = v.sdc = 0.0f;
    }
}

void Engine::releaseVoice(Voice &v)
{
    for (auto &e : v.e)
        if (e.st != ES_IDLE)
            e.st = ES_REL;
    v.sus = false;
}

void Engine::unisonUpdate(bool newKey, bool keyUp)
{
    if (nKeys == 0) {
        stopNote(K_UNI);
        anyHeld = false;
        uniNote = -1;
        return;
    }
    /* the note with priority */
    int km = P[P_UNI_KEYMODE], pick = nKeys - 1;
    for (int i = 0; i < nKeys; i++) {
        if (km == KM_LOW && keys[i] < keys[pick])
            pick = i;
        if (km == KM_HIGH && keys[i] > keys[pick])
            pick = i;
    }
    int note = keys[pick];
    float vel = keyVel[pick];
    /* a key let go: if the stack still plays the right note, nothing happens; if it falls back to a held key, it
       moves there legato. (It used to strike again on every key let go, so fast playing left extra notes behind.) */
    if (keyUp && note == uniNote)
        return;
    bool retrig = !keyUp && (newKey || P[P_UNI_RETRIG]);
    uniNote = note;
    /* the voices: N stacked, or CHORD MEMORY's notes (doubled when there are voices for it) */
    int offs[MAXV], n = 0, want = std::min<int>(P[P_UNI_VOICES], nVoices);
    float dets[MAXV];
    float det = 2.0f + (float)P[P_VINTAGE] * 0.26f;
    int cc = chordCount(prog);
    if (cc > 1) {
        int reps = std::max(1, std::min(want / cc, nVoices / cc));
        for (int r = 0; r < reps; r++)
            for (int i = 0; i < CHORD_N && n < nVoices; i++)
                if (prog.chord[i] >= 0) {
                    offs[n] = prog.chord[i];
                    dets[n++] = r ? (r & 1 ? det * 0.6f : -det * 0.6f) : 0.0f;
                }
    } else {
        n = std::max(1, want);
        for (int i = 0; i < n; i++) {
            offs[i] = 0;
            dets[i] = n > 1 ? U_DET[i] * det : 0.0f;
        }
    }
    /* voices already on the unison: move them (legato) or strike again */
    int k = 0;
    for (int i = 0; i < nVoices && k < n; i++) {
        Voice &v = V[i];
        if (v.key == K_UNI && (v.gate || v.sus) && !retrig) {
            float tgt = (float)(note + offs[k]);
            v.t1 = v.t2 = tgt;
            int gm = P[P_GLIDE_MODE];
            if (P[P_GLIDE] && P[P_GLIDE_RATE] > 0) {
                bool tm = gm >= GM_TIME;
                float r1 = (float)P[P_GLIDE_RATE], r2 = r1;
                v.gr1 = r1 > 0 ? (tm ? std::fabs(tgt - v.p1) / glideSec(r1) : 12.0f / glideSec(r1)) : 0.0f;
                v.gr2 = r2 > 0 ? (tm ? std::fabs(tgt - v.p2) / glideSec(r2) : 12.0f / glideSec(r2)) : 0.0f;
            } else {
                v.p1 = v.p2 = tgt;
                v.gr1 = v.gr2 = 0.0f;
            }
            v.note = note + offs[k];
            v.vel = vel;
            v.gate = true;
            v.sus = false;
            k++;
        }
    }
    uniN = n;
    if (k == 0) {
        for (int i = 0; i < MAXV; i++)
            if (V[i].key == K_UNI && i >= n) {
                V[i].key = -1;
                if (V[i].gate || V[i].sus)
                    releaseVoice(V[i]);
                V[i].gate = V[i].sus = false;
            }
        /* a stack starts together: if one of its voices still rings and has to fade out first (4.5 ms), the others
           wait for it, or the stack would flam like two players a hair apart */
        bool wait = false;
        for (int j = 0; j < n && j < nVoices; j++) {
            const Voice &v = V[j];
            wait = wait || ((v.e[1].st != ES_IDLE || v.e[2].st != ES_IDLE) && maxf(v.e[1].v, v.e[2].v) > 0.001f);
        }
        for (int j = 0; j < n && j < nVoices; j++) {
            Voice &v = V[j];
            if (!wait) {
                startVoice(v, K_UNI, note + offs[j], vel, dets[j], true);
                continue;
            }
            v.pend = true;
            v.pnote = note + offs[j];
            v.pkey = K_UNI;
            v.pvel = vel;
            v.pdet = dets[j];
            v.key = K_UNI;
            if (v.fade >= 1.0f)
                v.fade = 0.9999f;
            v.gate = false;
            v.age = ++ageN;
        }
    }
}

void Engine::sustain(bool on)
{
    susOn = on;
    if (!on && !holdOn) {
        for (auto &v : V)
            if (v.sus) {
                releaseVoice(v);
                v.sus = false;
            }
        if (arpLatched && !P[P_ARP_RELATCH]) {   /* (the panel's HOLD keeps the arp's notes) */
            arpLatched = false;
            arpRebuild();
        }
    }
}
void Engine::hold(bool on)
{
    holdOn = on;
    if (!on)
        sustain(susOn);
}
void Engine::bend(float v) { bendV = clampf(v, -1.0f, 1.0f); }
void Engine::mpeBend(int ch, float x)
{
    if (!mpe || ch < 2 || ch > 16) { bend(x); return; }
    chBend[ch] = clampf(x, -1.0f, 1.0f);
    for (auto &v : V)
        if (v.ch == ch) v.mbend = chBend[ch];
}
void Engine::mpePressure(int ch, float x)
{
    if (!mpe || ch < 2 || ch > 16) { pressure(x); return; }
    chPress[ch] = clampf(x, 0.0f, 1.0f);
    for (auto &v : V)
        if (v.ch == ch) v.mpress = chPress[ch];
}
void Engine::mpeSlide(int ch, float x)
{
    if (!mpe || ch < 2 || ch > 16) return;
    chSlide[ch] = clampf(x, 0.0f, 1.0f) - 0.5f;
    for (auto &v : V)
        if (v.ch == ch) v.mslide = chSlide[ch];
}
void Engine::modWheel(float v) { mwV = clampf(v, 0.0f, 1.0f); }
void Engine::pressure(float v) { prV = clampf(v, 0.0f, 1.0f); }
void Engine::breath(float v) { brV = clampf(v, 0.0f, 1.0f); }
void Engine::foot(float v) { ftV = clampf(v, 0.0f, 1.0f); }
void Engine::expression(float v) { exV = clampf(v, 0.0f, 1.0f); }

void Engine::allOff()
{
    for (auto &k : keyCount)
        k = 0;
    nKeys = 0;
    arpN = 0;
    arpI = -1;
    arpLatched = false;
    anyHeld = false;
    recHeld = 0;
    for (auto &s : sounding)
        s = 0;
    for (auto &v : V) {
        v.gate = v.sus = false;
        v.pend = false;
        releaseVoice(v);
    }
}
void Engine::panic()
{
    allOff();
    for (auto &v : V) {
        for (auto &e : v.e) {
            e.v = 0.0f;
            e.st = ES_IDLE;
        }
        v.key = -1;
        v.fade = 1.0f;
        v.amp = 0.0f;
    }
    for (auto &v : V) {                          /* (a broken number: everything from the start) */
        v.s1 = v.s2 = 0.0f;
        v.smOk = false;
        v.o1.clear();
        v.o2.clear();
        v.subR.clear();
        v.os1 = HalfBand();
        v.os2 = HalfBand();
    }
    od.clear();
    fxMod.clear();
    fxDly.clear();
    fxRev.clear();
    finish.clear();
    playing = false;
    prog.p[P_SEQ_PLAY] = 0;
    std::memset(splitMap, 0xFF, sizeof splitMap);
}

void Engine::host(bool playing_, double ppq, double bpm, bool sync)
{
    hostSync = sync;
    if (bpm > 10.0)
        hostBpm = bpm;
    if (playing_ && !hostPlaying) {
        stepIdx = -1;
        pStep = -1;                              /* (the sequencer starts with the DAW's play, from its first step) */
    }
    hostPlaying = playing_;
    hostPpq = ppq;
    if (sync && playing_)
        pos = ppq;
}

/* ----------------------------------------------------------------- the sequencer --- */
void Engine::seqPlay(bool on)
{
    if (on == playing)
        return;
    playing = on;
    prog.p[P_SEQ_PLAY] = on ? 1 : 0;
    if (on) {
        pStep = -1;
        if (rec) {                               /* (PLAY ends a recording: RECORD then transposes) */
            rec = false;
            recHeld = 0;
        }
        if (!hostSync) {                         /* (host sync: it waits for the DAW's play) */
            pos = 0.0;
            stepIdx = 0;
            stepHigh = true;
            seqStepNext();
        }
    } else {
        for (int k = 0; k < SEQ_NOTES; k++)
            if (sounding[k]) {
                stopNote(K_SEQ + k);
                sounding[k] = 0;
            }
        pStep = -1;
        seqTrans = 0;
    }
}
void Engine::seqRecord(bool on)
{
    rec = on;
    if (on && !playing) {
        recStep = 0;
        recHeld = 0;
        recFresh = true;
        prog.seq.length = 0;
        for (auto &st : prog.seq.note)
            for (auto &n : st)
                n = PN_REST;
    }
}
void Engine::seqRest()
{
    if (!rec || playing)
        return;
    for (int k = 0; k < SEQ_NOTES; k++)
        prog.seq.note[recStep][k] = PN_REST;
    recStep = (recStep + 1) % SEQ_STEPS;
    prog.seq.length = (uint8_t)std::max<int>(prog.seq.length, recStep == 0 ? SEQ_STEPS : recStep);
    recFresh = true;
}
void Engine::seqTie()
{
    if (!rec || playing)
        return;
    for (int k = 0; k < SEQ_NOTES; k++)
        prog.seq.note[recStep][k] = k == 0 ? PN_TIE : PN_REST;
    recStep = (recStep + 1) % SEQ_STEPS;
    prog.seq.length = (uint8_t)std::max<int>(prog.seq.length, recStep == 0 ? SEQ_STEPS : recStep);
    recFresh = true;
}
void Engine::seqBack()
{
    if (rec && recStep > 0) {
        recStep--;
        recFresh = true;
    }
}
void Engine::storeChord()
{
    for (auto &c : prog.chord)
        c = -1;
    if (nKeys < 2)
        return;                                  /* (one key: CHORD MEMORY cleared) */
    int8_t sorted[NKEYS];
    int n = nKeys;
    for (int i = 0; i < n; i++)
        sorted[i] = keys[i];
    std::sort(sorted, sorted + n);
    for (int i = 0; i < CHORD_N && i < n; i++)
        prog.chord[i] = (int8_t)(sorted[i] - sorted[0]);
}

int Engine::seqStep() const { return playing ? pStep : (rec ? recStep : -1); }
bool Engine::clockBeat() const { return pos - std::floor(pos) < 0.5; }

void Engine::clockChunk()
{
    float dt = (float)CH / sr;
    bpmCur = hostSync ? (float)hostBpm : (float)P[P_BPM];
    pos += (double)(dt * bpmCur / 60.0f);
    float spb = DIV_SPB[P[P_DIVIDE]];
    double x = pos * spb;
    if (DIV_SWING[P[P_DIVIDE]]) {                /* swing: of each pair of steps the first two thirds of the time */
        double pr = x * 0.5, base = std::floor(pr), f = pr - base;
        x = base * 2.0 + (f < 2.0 / 3.0 ? f * 1.5 : 1.0 + (f - 2.0 / 3.0) * 3.0);
    }
    long s = (long)std::floor(x);
    if (s < stepIdx - 1 || s > stepIdx + 64)     /* (the host jumped: from here) */
        stepIdx = s - 1;
    bool arp = P[P_ARP_ON] && !playing && arpN > 0;
    if (s != stepIdx) {
        stepIdx = s;
        stepHigh = true;
        if (arp)
            arpStep();
        /* HOST SYNC with the DAW stopped: the sequencer waits (silent) and starts with the DAW's play */
        if (playing && !(hostSync && !hostPlaying))
            seqStepNext();
        else if (playing)
            for (int k = 0; k < SEQ_NOTES; k++)
                if (sounding[k]) {
                    stopNote(K_SEQ + k);
                    sounding[k] = 0;
                }
    } else if (stepHigh && x - (double)s >= (double)P[P_ARP_GATE] * 0.01 - 0.001) {
        stepHigh = false;
        /* the gate's second half: the arp's note let go, the sequencer's (unless the next step is a tie) */
        if (arpPlaying >= 0) {
            stopNote(K_ARP);
            arpPlaying = -1;
        }
        if (playing && pStep >= 0) {
            const SeqData &sd = prog.seq;
            int nx = sd.length ? (pStep + 1) % sd.length : 0;
            if (sd.note[nx][0] != PN_TIE)
                for (int k = 0; k < SEQ_NOTES; k++)
                    if (sounding[k]) {
                        stopNote(K_SEQ + k);
                        sounding[k] = 0;
                    }
        }
    }
}

void Engine::arpRebuild()
{
    if (arpLatched && nKeys == 0)
        return;                                  /* (held: the notes stay) */
    if (arpLatched && nKeys > 0 && !P[P_ARP_RELATCH]) {
        for (int i = 0; i < nKeys; i++) {        /* held, more keys: added */
            bool in = false;
            for (int j = 0; j < arpN; j++)
                in |= arpNotes[j] == keys[i];
            if (!in && arpN < NKEYS) {
                arpNotes[arpN] = keys[i];
                arpVel[arpN++] = keyVel[i];
            }
        }
        return;
    }
    arpN = nKeys;
    for (int i = 0; i < nKeys; i++) {
        arpNotes[i] = keys[i];
        arpVel[i] = keyVel[i];
    }
    if (arpN == 0) {
        arpI = -1;
        if (arpPlaying >= 0) {
            stopNote(K_ARP);
            arpPlaying = -1;
        }
    }
}

void Engine::arpStep()
{
    if (arpN == 0)
        return;
    if (arpPlaying >= 0) {
        stopNote(K_ARP);
        arpPlaying = -1;
    }
    int8_t order[NKEYS];
    float ov[NKEYS];
    int n = arpN;
    for (int i = 0; i < n; i++) {
        order[i] = arpNotes[i];
        ov[i] = arpVel[i];
    }
    int mode = P[P_ARP_MODE];
    if (mode != AM_ASSIGN)
        for (int i = 1; i < n; i++)
            for (int j = i; j > 0 && order[j] < order[j - 1]; j--) {
                std::swap(order[j], order[j - 1]);
                std::swap(ov[j], ov[j - 1]);
            }
    int oct = std::max(1, (int)P[P_ARP_OCT]), rep = 0;
    int total = n * oct;
    if (arpRep < rep && arpI >= 0)
        arpRep++;                                /* REPEAT: each note again */
    else {
        arpRep = 0;
        switch (mode) {
        case AM_DOWN: arpI = arpI <= 0 ? total - 1 : arpI - 1; break;
        case AM_UPDOWN:
            if (total == 1)
                arpI = 0;
            else if (arpI < 0) {
                arpI = 0;
                arpDir = 1;
            } else {
                arpI += arpDir;
                if (arpI >= total) {
                    arpI = total - 2;
                    arpDir = -1;
                } else if (arpI < 0) {
                    arpI = 1;
                    arpDir = 1;
                }
            }
            break;
        case AM_RANDOM: arpI = (int)(rndU(noiseSeed) % (uint32_t)total); break;
        default: arpI = arpI + 1 >= total ? 0 : arpI + 1;
        }
    }
    if (arpI >= total || arpI < 0)
        arpI = 0;
    int o = arpI / n, k = arpI % n;
    int note = order[k] + 12 * o;
    while (note > 127)
        note -= 12;
    arpPlaying = note;
    anyHeld = false;
    playNote(K_ARP, note, ov[k]);
}

void Engine::seqStepNext()
{
    const SeqData &s = prog.seq;
    if (s.length == 0)
        return;
    pStep = (pStep + 1) % s.length;
    const uint8_t *st = s.note[pStep];
    if (st[0] == PN_TIE)
        return;                                 /* the notes before go on */
    for (int k = 0; k < SEQ_NOTES; k++)
        if (sounding[k]) {
            stopNote(K_SEQ + k);
            sounding[k] = 0;
        }
    for (int k = 0; k < SEQ_NOTES; k++)
        if (st[k] >= 2) {
            int note = std::min(127, std::max(0, st[k] - 2 + seqTrans));
            playNote(K_SEQ + k, note, s.vel[pStep][k] / 127.0f);
            sounding[k] = st[k];
        }
}

/* --------------------------------------------------------------- modulation --- */
float Engine::lfoHz() const { return lfoRateHz((float)P[P_L1_RATE]); }

/* the matrix's sources that are the same for every voice (-1..1 or 0..1) */
float Engine::matSrcGlobal(int s) const
{
    const int mm = prog.p[P_MPH_MODE];          /* (MORPHEE adds to the matrix's rows only in its MATRIX mode) */
    const float mx = mm == MM_MATRIX ? (float)prog.p[P_MPH_X] / 127.0f : 0.0f, my = mm == MM_MATRIX ? (float)prog.p[P_MPH_Y] / 127.0f : 0.0f,
                mz = mm == MM_MATRIX ? (float)prog.p[P_MPH_Z] / 127.0f : 0.0f;
    const float wheel = prog.p[P_WHEEL_MODE] == WH_MATRIX ? ctl[1] : 0.0f;   /* (the wheel is the matrix's in MATRIX mode) */
    switch (s) {
    case MS_LFO1: return lOut[0];
    case MS_LFO2: return lOut[1];
    case MS_LFO3: return lOut[2];
    case MS_AT: return ctl[2];
    case MS_WHEELX: return clampf(wheel + mx, 0.0f, 1.0f);
    case MS_RIBBONY: return clampf(((float)prog.p[P_RIBBON] - 64.0f) / 63.0f + my, -1.0f, 1.0f);
    case MS_EXPZ: return clampf(ctl[5] + mz, 0.0f, 1.0f);
    default: return 0.0f;
    }
}

static inline bool srcPerVoice(int s)
{
    return s == MS_MODENV || s == MS_VCFENV || s == MS_VELO || s == MS_KEY || s == MS_VOICES || s == MS_AT;
}

/* MORPH: MORPH plus what the matrix sends there (from the A side's slots: the matrix morphs too), the program as it
   sounds made from both sides - numbers blended, switches and lists turning over in the middle */
void Engine::morphChunk()
{
    const int16_t *A = prog.p;
    float m = (float)A[P_MORPH] / 127.0f;
    for (int i = 0; i < NMAT; i++)
        if (A[P_MAT_D + i] == MD_MORPH && A[P_MAT_S + i] != MS_OFF && !srcPerVoice(A[P_MAT_S + i]))
            m += matSrcGlobal(A[P_MAT_S + i]) * (float)A[P_MAT_A + i] / 63.0f;
    if (A[P_MPH_MODE] == MM_MORPH)
        m += (float)A[P_MPH_X] / 127.0f;
    m = clampf(m, 0.0f, 1.0f);
    if (std::fabs(m - morphNow) < 1e-4f)
        return;
    morphNow = m;
    for (int i = 0; i < NMORPH; i++) {
        const int a = A[i], b = A[P_B0 + i];
        const Kind k = PARAMS[i].kind;
        if (k == K_CHOICE || k == K_ONOFF)
            eff[i] = (int16_t)(m < 0.5f ? a : b);
        else
            eff[i] = (int16_t)std::lround((float)a + (float)(b - a) * m);
    }
    for (int i = NMORPH; i < NPARAM; i++)
        eff[i] = A[i];
}

float Engine::morphValue() const { return morphNow < 0.0f ? 0.0f : morphNow; }

void Engine::envChunk(Env &e, int ei, const Voice &v, float *tgt, float *k, int *mode)
{
    *mode = 0;
    float dt = (float)CH / sr;
    /* the drift: each voice's envelopes a little faster or slower */
    float tsc = (1.0f + v.vt[3] * 0.06f * (float)P[P_VINTAGE] / 127.0f) * vcm[v.idx].env;
    if (v.key == K_UNI || (v.key >= K_ARP && P[P_UNISON]))
        tsc = 1.0f;
    if (e.st == ES_DELAY) {
        e.dly -= dt;
        if (e.dly <= 0.0f)
            e.st = ES_ATT;
        else {
            *tgt = 0.0f;
            *k = 0.0f;
            return;
        }
    }
    if (ei == 2) {                               /* the gate: on, off */
        float T = e.st == ES_REL ? 0.004f : 0.0015f;
        *tgt = e.st == ES_REL || e.st == ES_IDLE ? 0.0f : 1.0f;
        *k = 1.0f - std::exp(-1.0f / (T * sr));
        *mode = 1;
        return;
    }
    const int16_t *Q = P + (ei == 0 ? P_FE_ATT : ei == 1 ? P_AE_ATT : P_ME_ATT);   /* attack, decay, sustain, release */
    float sus = (float)Q[2] / 127.0f;
    if (e.st == ES_ATT && e.v >= 1.0f)
        e.st = ES_DEC;
    switch (e.st) {
    case ES_ATT: {
        float T = envCalSec(0, (float)Q[0]) * tsc;
        *tgt = 1.3f;
        *k = 1.0f - std::exp(-1.609f / (T * sr));
        *mode = 2;
        break;
    }
    case ES_DEC: {
        float T = envCalSec(1, (float)Q[1]) * tsc * 1.8f;   /* (measured on a PolyBrute 12: its decays some 1.8x the Take 5's) */
        *tgt = sus;
        *k = 1.0f - std::exp(-4.6f / (T * sr));
        *mode = 1;
        break;
    }
    case ES_REL: {
        float T = envCalSec(2, (float)Q[3]) * tsc * 1.8f;   /* (its release on the same curve) */
        *tgt = 0.0f;
        *k = 1.0f - std::exp(-4.6f / (T * sr));
        *mode = 1;
        break;
    }
    default:
        *tgt = e.v;
        *k = 0.0f;
    }
}

/* --------------------------------------------------------------- the voice --- */
void Engine::voiceChunk(Voice &v, float *Lo, float *Ro)
{
    const float dt = (float)CH / sr, isr = 1.0f / sr;
    /* the matrix for this voice: the sums for all, plus the sources that are its own */
    float M[NMATDST];
    std::memcpy(M, gMod, sizeof M);
    {
        const float at = mpe && v.ch >= 2 ? v.mpress : ctl[2];
        for (int i = 0; i < NMAT; i++) {
            const int s = P[P_MAT_S + i], d = P[P_MAT_D + i];
            if (s == MS_OFF || d == MD_OFF || !srcPerVoice(s))
                continue;
            float x = 0.0f;
            switch (s) {
            case MS_MODENV: x = v.e[3].v; break;
            case MS_VCFENV: x = v.e[0].v; break;
            case MS_VELO: x = v.vel; break;
            case MS_KEY: x = ((float)v.note - 60.0f) / 60.0f; break;
            case MS_VOICES: x = v.prnd; break;
            case MS_AT: x = at; break;
            default: break;
            }
            M[d] += x * (float)P[P_MAT_A + i] / 63.0f;
        }
    }
    /* the drift: a slow wander, each voice its own */
    const float slop = (float)P[P_VINTAGE] / 127.0f;
    {
        if (--v.drn <= 0) {
            v.dt1 = rndF(v.seed);
            v.dt2 = rndF(v.seed);
            v.drn = (int)((1.5f + 2.5f * (float)(rndU(v.seed) & 1023u) / 1023.0f) / dt);
        }
        float kd = 1.0f - std::exp(-dt / 1.2f);
        v.dr1 += (v.dt1 - v.dr1) * kd;
        v.dr2 += (v.dt2 - v.dr2) * kd;
    }
    float c1 = slop * (v.dr1 * 9.0f + v.vt[0] * 4.0f) + 0.4f * v.dr1, c2 = slop * (v.dr2 * 9.0f + v.vt[1] * 4.0f) + 0.4f * v.dr2;
    if (v.gr1 > 0.0f)
        v.p1 = v.p1 < v.t1 ? minf(v.p1 + v.gr1 * dt, v.t1) : maxf(v.p1 - v.gr1 * dt, v.t1);
    else
        v.p1 = v.t1;
    if (v.gr2 > 0.0f)
        v.p2 = v.p2 < v.t2 ? minf(v.p2 + v.gr2 * dt, v.t2) : maxf(v.p2 - v.gr2 * dt, v.t2);
    else
        v.p2 = v.t2;
    float bendS = ctl[0] * (float)P[P_PB_RANGE] + (mpe && v.ch >= 2 ? v.mbend * 48.0f : 0.0f);
    float pm = M[MD_PITCH] * 24.0f + 12.0f * (float)P[P_OCTAVE];
    float n1 = v.p1 + (float)P[P_V1_TUNE] + (float)P[P_V1_FINE] * 0.01f + tuneSemis + (c1 + v.uniDet + swtd_vcm_cents(&vcm[v.idx], v.p1)) * 0.01f +
               bendS + pm + M[MD_V1_PITCH] * 24.0f;
    float n2 = v.p2 + (float)P[P_V2_TUNE] + (float)P[P_V2_FINE] * 0.01f + tuneSemis + (c2 - v.uniDet * 0.8f + swtd_vcm_cents(&vcm[v.idx], v.p2)) * 0.01f +
               bendS + pm + M[MD_V2_PITCH] * 24.0f;
    int os = quality ? 4 : 2;
    if (sr > 80000.0f)
        os /= 2;
    if (sr > 160000.0f)
        os = 1;
    const float fos = sr * (float)os, iso = 1.0f / (float)os;
    float inc1 = minf(hzOf(n1) * isr, 0.45f), inc2 = minf(hzOf(n2) * isr, 0.45f);
    /* the envelopes */
    float et[4], ek[4];
    int em[4];
    for (int i = 0; i < 4; i++)
        envChunk(v.e[i], i, v, &et[i], &ek[i], &em[i]);
    /* both filters: CUTOFF ten octaves from 20 Hz, MASTER CUTOFF, KEY TRACK, the matrix, MPE's slide */
    const float fvel = 1.0f - (float)P[P_FE_VEL] / 127.0f * (1.0f - v.vel);
    const float trk = (float)P[P_KTRACK] / 127.0f * (v.p1 - 60.0f) / 12.0f;
    const float mcut = ((float)P[P_M_CUT] - 64.0f) / 64.0f * 5.0f + M[MD_M_CUT] * 5.0f + (mpe && v.ch >= 2 ? v.mslide * 5.0f : 0.0f);
    const float common = mcut + trk + vcm[v.idx].cutoff + slop * 0.12f * v.dr2;
    float sCut = (float)P[P_S_CUT] * (10.0f / 1023.0f) + common + M[MD_S_CUT] * 5.0f;
    /* (measured on a PolyBrute 12: the ladder's cutoff runs exponentially from about 16 Hz to 24 kHz, 10.6 octaves) */
    float lCut = (float)P[P_L_CUT] * (10.6f / 1023.0f) - 0.28f + common + M[MD_L_CUT] * 5.0f;
    float sEnv = ((float)P[P_S_ENV] - 64.0f) / 64.0f * 8.0f * fvel, lEnv = ((float)P[P_L_ENV] - 64.0f) / 64.0f * 8.0f * fvel;
    /* the amplifier: velocity, the matrix */
    float ampAmt = (1.0f - (float)P[P_AE_VEL] / 127.0f * (1.0f - v.vel)) * clampf(1.0f + M[MD_AMP], 0.0f, 2.0f) * vcm[v.idx].level;
    float pgm = P[P_PGM_VOL] <= 0 ? 0.0f : VOICE_GAIN * std::pow((float)P[P_PGM_VOL] * 0.01f, 1.3f);
    if ((v.key == K_UNI || (v.key >= K_ARP && P[P_UNISON])) && uniN > 1)
        pgm *= 1.0f / std::sqrt((float)uniN);
    /* STEREO: every other voice the other way, the matrix's pan on top (unison too: at 0 it is mono) */
    float spr = (float)P[P_STEREO] / 127.0f;
    float pan = clampf(v.spread * spr + M[MD_PAN], -1.0f, 1.0f), th = (pan + 1.0f) * (0.25f * PI);
    auto u01 = [](float x) { return clampf(x, 0.0f, 1.0f); };
    auto route = [](int16_t r, float &toS, float &toL) {   /* 0: Steiner only, 64: both, 127: Ladder only */
        float x = (float)r / 127.0f;
        toS = minf(1.0f, 2.0f * (1.0f - x));
        toL = minf(1.0f, 2.0f * x);
    };
    float tgt[NSM];
    float lv1 = u01((float)P[P_MX_V1] / 127.0f + M[MD_V1_LVL]), lv2 = u01((float)P[P_MX_V2] / 127.0f + M[MD_V2_LVL]),
          lvn = u01((float)P[P_MX_N] / 127.0f + M[MD_NOISE]);
    tgt[SM_G1] = 0.55f * lv1 * lv1;
    tgt[SM_G2] = 0.55f * lv2 * lv2;
    tgt[SM_GN] = 0.5f * lvn * lvn;
    float a1, b1, a2, b2, an, bn;
    route(P[P_RT_V1], a1, b1);
    route(P[P_RT_V2], a2, b2);
    route(P[P_RT_N], an, bn);
    tgt[SM_RT1] = b1 - a1;                       /* (kept as one number: S = 1 - max(0,x), L = 1 + min(0,x)) */
    tgt[SM_RT2] = b2 - a2;
    tgt[SM_RTN] = bn - an;
    tgt[SM_SCUT] = sCut;
    tgt[SM_LCUT] = lCut;
    tgt[SM_SENV] = sEnv;
    tgt[SM_LENV] = lEnv;
    tgt[SM_SRES] = u01((float)P[P_S_RES] / 127.0f + M[MD_S_RES] + vcm[v.idx].reso);
    tgt[SM_LRES] = u01((float)P[P_L_RES] / 127.0f + M[MD_L_RES] + vcm[v.idx].reso);
    tgt[SM_BRUTE] = u01((float)P[P_S_BRUTE] / 127.0f + M[MD_BRUTE]);
    tgt[SM_DISTO] = u01((float)P[P_L_DISTO] / 127.0f + M[MD_DISTO]);
    tgt[SM_SMODE] = u01((float)P[P_S_MODE] / 127.0f + M[MD_S_MODE]);
    tgt[SM_SERPAR] = u01((float)P[P_SERPAR] / 127.0f + M[MD_SERPAR]);
    tgt[SM_AMP] = ampAmt;
    tgt[SM_PGM] = pgm;
    tgt[SM_PANL] = std::cos(th) * 1.41421f;
    tgt[SM_PANR] = std::sin(th) * 1.41421f;
    tgt[SM_INC1] = inc1;
    tgt[SM_INC2] = inc2;
    tgt[SM_TS1] = u01(1.0f - ((float)P[P_V1_TRISAW] / 127.0f + M[MD_V1_SHAPE]));   /* (the knob: left saw, right triangle, as on the original; SM_TS: how much saw) */
    tgt[SM_SQ1] = (float)P[P_V1_SQUARE] / 127.0f;
    tgt[SM_TS2] = u01(1.0f - ((float)P[P_V2_TRISAW] / 127.0f + M[MD_V2_SHAPE]));
    tgt[SM_SQ2] = (float)P[P_V2_SQUARE] / 127.0f;
    tgt[SM_PW1] = u01((float)P[P_V1_PW] / 127.0f + 0.5f * M[MD_PW1]);
    tgt[SM_PW2] = u01((float)P[P_V2_PW] / 127.0f + 0.5f * M[MD_PW2]);
    tgt[SM_METAL] = u01((float)P[P_V1_METAL] / 127.0f + M[MD_METAL]);
    tgt[SM_FM] = u01((float)P[P_FM] / 127.0f + M[MD_FM]);
    tgt[SM_SUB] = u01((float)P[P_V2_SUB] / 127.0f + M[MD_SUB]);
    tgt[SM_FFM2] = (float)P[P_FFM_V2] / 127.0f;
    tgt[SM_FFMN] = (float)P[P_FFM_N] / 127.0f;
    if (!v.smOk) {
        for (int i = 0; i < NSM; i++)
            v.sm[i] = tgt[i];
        v.smOk = true;
    }
    float cur[NSM], stp[NSM];
    const float inv = 1.0f / (float)CH;
    for (int i = 0; i < NSM; i++) {
        cur[i] = v.sm[i];
        stp[i] = (tgt[i] - v.sm[i]) * inv;
        v.sm[i] = tgt[i];
    }
    /* the noise's COLOR: under the middle a low-pass (red), over it a high-pass (blue) */
    const float col = ((float)P[P_N_COLOR] - 64.0f) / 64.0f;
    const float nLoK = col < 0.0f ? 1.0f - std::exp(-2.0f * PI * (200.0f * std::exp2((1.0f + col) * 6.6f)) / fos) : 1.0f;
    const float nHiK = col > 0.0f ? 1.0f - std::exp(-2.0f * PI * (60.0f * std::exp2(col * 7.0f)) / fos) : 0.0f;
    const bool sync = P[P_SYNC] != 0;
    const float steal = 1.0f / (0.0045f * sr);
    const float fmax = 0.42f * fos, wk = PI / fos;
    OWave w1, w2;
    float amax = 0.0f;
    for (int s = 0; s < CH; s++) {
        for (int i = 0; i < NSM; i++)
            cur[i] += stp[i];
        for (int i = 0; i < 4; i++) {
            Env &e = v.e[i];
            if (em[i] == 2) {
                e.v += (et[i] - e.v) * ek[i];
                if (e.v >= 1.0f) {
                    e.v = 1.0f;
                    if (i != 2)
                        e.st = ES_DEC;
                    ek[i] = 0.0f;
                }
            } else if (em[i] == 1)
                e.v += (et[i] - e.v) * ek[i];
        }
        float ae = v.e[1].v;
        if (v.fade < 1.0f) {
            v.fade -= steal;
            if (v.fade <= 0.0f) {
                v.fade = 1.0f;
                for (auto &e : v.e) {
                    e.v = 0.0f;
                    e.st = ES_IDLE;
                }
                if (v.pend) {
                    v.pend = false;
                    startVoice(v, v.pkey, v.pnote, v.pvel, v.pdet, true);
                    for (int i = 0; i < 4; i++)
                        envChunk(v.e[i], i, v, &et[i], &ek[i], &em[i]);
                } else
                    v.key = -1;
                continue;
            }
            float f = v.fade;
            ae *= f * f * (3.0f - 2.0f * f);
        }
        const float fe = v.e[0].v;
        /* the waves: SAW > TRI, then the SQUARE over it */
        auto setW = [](OWave &w, float ts, float sq, float pwk) {
            sq = clampf(sq, 0.0f, 1.0f);
            w.wTri = (1.0f - ts) * (1.0f - sq);
            w.wSaw = ts * (1.0f - sq);
            w.wPul = 0.9f * sq;
            w.pw = 0.5f + 0.47f * (2.0f * clampf(pwk, 0.0f, 1.0f) - 1.0f);
            w.dc = 2.0f * w.pw - 1.0f;
        };
        setW(w1, cur[SM_TS1], cur[SM_SQ1], cur[SM_PW1]);
        setW(w2, cur[SM_TS2], cur[SM_SQ2], cur[SM_PW2]);
        const float i1 = cur[SM_INC1] * iso, i2 = cur[SM_INC2] * iso;
        const float sO = cur[SM_SCUT] + cur[SM_SENV] * fe, lO = cur[SM_LCUT] + cur[SM_LENV] * fe;
        const float sk = 2.0f - 1.98f * std::sqrt(maxf(0.0f, cur[SM_SRES]));
        const float rL = clampf(cur[SM_LRES], 0.0f, 1.0f);   /* (the smoothing can land a hair under 0: pow/sqrt of it is NaN) */
        const float kL = 5.4f * std::pow(rL, 2.3f);
        const float rGain = 1.0f + 1.2f * std::pow(rL, 6.0f);   /* (measured: at full resonance it sings some 7 dB over the plain sound) */   /* (measured: little peak below 3/4, self-oscillation only at the top) */
        /* DISTO sits behind the ladder (measured: the overtones it adds are not filtered away): first more level, then
           the clipping; the ceiling stays, so past the middle it gets denser, not louder */
        const float dK = clampf(cur[SM_DISTO], 0.0f, 1.0f);
        const float dA = 1.0f + 1.09f * std::pow(dK, 0.6f) + 1.8f * dK * dK * dK, dM = minf(1.0f, dK * 4.0f), dC = 1.9f * (1.0f - 0.74f * dK * dK), dB = -0.6f * dK, dB0 = softT(dB);
        /* BRUTE FACTOR: the clipped output fed back into the input through a capacitor (no DC in the loop, or it latches
           and the sound is gone), behind the VCA as on the hardware: the growl dies away with the note */
        const float bK = clampf(cur[SM_BRUTE], 0.0f, 1.0f);
        const float bFb = 0.8f * bK * bK * bK * clampf(ae, 0.0f, 1.0f), bM = minf(1.0f, bK * 4.0f);
        const float bDr = 1.0f + 20.0f * bK * std::sqrt(bK), bBias = 0.35f * bK, bB0 = softT(bBias);
        const float bMk = 1.0f / bDr + 0.6f * (1.0f - 1.0f / bDr);
        const float bHp = 2.0f * PI * 14.0f / fos;
        const float metal = cur[SM_METAL], fm = cur[SM_FM] * cur[SM_FM] * 5.0f, subG = cur[SM_SUB];
        const float mode = cur[SM_SMODE], sp = cur[SM_SERPAR];
        const float sLv = 1.15f * (float)P[P_S_LEVEL] / 127.0f, lLv = 1.15f * (float)P[P_L_LEVEL] / 127.0f;
        const float r1 = cur[SM_RT1], r2 = cur[SM_RT2], rn = cur[SM_RTN];
        const float s1g = 1.0f - maxf(0.0f, r1), l1g = 1.0f + minf(0.0f, r1);
        const float s2g = 1.0f - maxf(0.0f, r2), l2g = 1.0f + minf(0.0f, r2);
        const float sng = 1.0f - maxf(0.0f, rn), lng = 1.0f + minf(0.0f, rn);
        float yos[4];
        for (int q = 0; q < os; q++) {
            int wr1 = 0, wr2 = 0;
            float wd1 = 0.0f, wd2 = 0.0f;
            float o2 = v.o2.tick(tab, w2, i2, -1.0f, wr2, wd2);
            if (wr2) {                           /* VCO 2's SUB: a square an octave down */
                v.flip = -v.flip;
                v.subR.add(tab, 2.0f * v.flip, minf(wd2, 0.999f), 0);
            }
            o2 += subG * v.subR.out(v.flip);
            float ii = fm > 0.0f ? clampf(i1 * fexp2(clampf(v.lastO2, -1.5f, 1.5f) * fm), 1e-7f, 0.45f) : i1;
            float o1 = v.o1.tick(tab, w1, ii, sync && wr2 ? wd2 : -1.0f, wr1, wd1);
            if (metal > 0.0f && w1.wTri > 0.0f) {   /* METALIZER: the triangle folded back on itself, more and more */
                float ph = v.o1.ph, tr = ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph;
                float f = sinTurn(0.25f * tr * (1.0f + 5.0f * metal));
                o1 += w1.wTri * metal * (f - tr);
            }
            v.lastO2 = o2;
            /* the noise, coloured */
            float nz = rndF(v.seed);
            v.nzLo += (nz - v.nzLo) * nLoK;
            float nc = v.nzLo;
            if (nHiK > 0.0f) {
                v.nzHi += (nc - v.nzHi) * nHiK;
                nc = (nc - v.nzHi) * 1.4f;
            }
            nc += 2e-5f * nz;
            const float g1 = cur[SM_G1] * o1, g2 = cur[SM_G2] * o2, gn = cur[SM_GN] * nc;
            float inS = g1 * s1g + g2 * s2g + gn * sng, inL = g1 * l1g + g2 * l2g + gn * lng;
            /* the STEINER-PARKER: a 2-pole whose input stage is a pair of diodes; BRUTE FACTOR feeds its output back
               into its input through them - more growl, then a howl */
            float x = inS + bFb * v.sfb;
            x = softT(x * 0.9f) * 1.11f;
            float so = sO + cur[SM_FFM2] * o2 * 4.0f;
            float g = tanW(wk * minf(20.0f * fexp2(clampf(so, -1.0f, 10.4f)), fmax));
            float u = (x - sk * v.s1 - v.s2) * 0.38f;
            float sl = std::fabs(u) < 1e-6f ? 1.0f : softT(u) / u;
            float gg = g * sl, a1c = 1.0f / (1.0f + gg * (gg + sk)), a2c = gg * a1c;
            float v3 = x - v.s2, vv1 = a1c * v.s1 + a2c * v3, vv2 = v.s2 + gg * vv1;
            v.s1 = 2.0f * vv1 - v.s1;
            v.s2 = 2.0f * vv2 - v.s2;
            if (std::fabs(v.s1) > 5.0f)
                v.s1 = std::copysign(5.0f + 3.0f * softT((std::fabs(v.s1) - 5.0f) / 3.0f), v.s1);
            float lp = vv2, bp = vv1, hp = x - sk * vv1 - vv2;
            float yS = mode < 0.5f ? lp + (hp - lp) * mode * 2.0f : hp + (bp * 1.4f - hp) * (mode - 0.5f) * 2.0f;
            if (bM > 0.0f) {
                float d = (softT(yS * bDr + bBias) - bB0) * bMk;
                v.sdc += (d - v.sdc) * bHp;
                d -= v.sdc;
                v.sfb = d;
                yS += bM * (d - yS);
            } else
                v.sfb = v.sdc = 0.0f;
            /* the LADDER: four one-poles (zero-delay), its loop solved, DISTO clipping what comes out; in SERIES the
               Steiner feeds it, in PARALLEL the two add up */
            float xl = (inL + (1.0f - sp) * yS) * 0.5f;
            float lo2 = lO + cur[SM_FFMN] * nc * 4.0f;
            float fc = clampf(20.0f * fexp2(lo2), 10.0f, fmax);
            float G0 = tanW(PI * fc / fos), G = G0 / (1.0f + G0);
            float S = G * G * G * v.fs[0] / (1.0f + G0) + G * G * v.fs[1] / (1.0f + G0) + G * v.fs[2] / (1.0f + G0) + v.fs[3] / (1.0f + G0);
            float G4 = G * G * G * G;
            float lc = clampf(lo2, 0.0f, 10.0f);
            float km = kL * (lc < 7.5f ? 0.95f + 0.25f * lc / 7.5f : 1.2f - 0.3f * minf(1.0f, (lc - 7.5f) / 1.9f));
            float uu = softT((xl * (1.0f + 0.45f * km) - km * S) / (1.0f + km * G4));   /* (the measured ladder loses only 2-3 dB of body at high resonance) */
            float y0 = uu;
            for (int st = 0; st < 4; st++) {
                float vs = (y0 - v.fs[st]) * G;
                float y = vs + v.fs[st];
                v.fs[st] = y + vs;
                y0 = st == 0 ? softT(y * 1.15f) * (1.0f / 1.15f) : y;
            }
            float yL = y0 * 2.0f * (1.0f + (rGain - 1.0f) * clampf(9.5f - lc, 0.0f, 1.0f));
            if (dM > 0.0f)
                yL += dM * (dC * (softT(yL * dA / dC + dB) - dB0) - yL);
            yos[q] = sp * yS * sLv + yL * lLv;
        }
        float y;
        if (os == 4)
            y = v.os1.down(v.os2.down(yos[0], yos[1]), v.os2.down(yos[2], yos[3]));
        else if (os == 2)
            y = v.os1.down(yos[0], yos[1]);
        else
            y = yos[0];
        float amp = clampf(cur[SM_AMP] * ae, 0.0f, 1.6f);
        amax = maxf(amax, amp);
        float out = knee(y, 1.0f, 1.6f) * amp * cur[SM_PGM];
        Lo[s] += out * cur[SM_PANL];
        Ro[s] += out * cur[SM_PANR];
    }
    v.amp = amax;
    Env &A = v.e[1];
    if (A.st == ES_REL && A.v < 3.2e-4f && !v.pend) {
        for (auto &e : v.e) {
            e.v = 0.0f;
            e.st = ES_IDLE;
        }
        if (!v.gate)
            v.key = -1;
    }
    v.s1 = flushDn(v.s1);
    v.s2 = flushDn(v.s2);
    v.sfb = flushDn(v.sfb);
    v.sdc = flushDn(v.sdc);
    for (float &f : v.fs)
        f = flushDn(f);
    v.os1.flush();
    v.os2.flush();
}

/* ------------------------------------------------------------------ render --- */
/* DISTORTION: seven curves, each with its own make-up (x: the signal already driven) */
static inline float distCurve(int t, float x)
{
    switch (t) {
    case DT_SOFT: return softT(x);
    case DT_HARD: return clampf(x, -1.0f, 1.0f);
    case DT_FOLD: return sinTurn(0.25f * clampf(x, -8.0f, 8.0f));
    case DT_RECT: return softT(std::fabs(x) * 1.3f - 0.3f);
    case DT_TUBE: return softT(x + 0.25f * x * x) - 0.06f;
    case DT_FUZZ: return softT(x * 3.0f + 0.4f) - softT(0.4f);
    default: {                                   /* CRUSH: the level in steps */
        float q = 0.06f;
        return softT(std::round(x / q) * q);
    }
    }
}

void Engine::chunk()
{
    const float dt = (float)CH / sr;
    {
        const float in[6] = {bendV, mwV, prV, brV, ftV, exV}, kc = 1.0f - std::exp(-dt / 0.005f);
        for (int i = 0; i < 6; i++)
            ctl[i] = flushDn(ctl[i] + (in[i] - ctl[i]) * kc);
    }
    morphChunk();
    setVoices(P[P_VOICES] == VC_24 ? 24 : 12);
    if (P[P_VCM] != vcmAmt) {
        vcmAmt = P[P_VCM];
        swtd_vcm_make(vcm, MAXV, 1, swtd_vcm_seed("brutkasten"), (float)vcmAmt / 100.0f);
    }
    clockChunk();
    /* the matrix's sums for all (from last chunk's LFOs: a chunk late, unheard) */
    std::memset(gMod, 0, sizeof gMod);
    for (int i = 0; i < NMAT; i++) {
        const int s = P[P_MAT_S + i], d = P[P_MAT_D + i];
        if (s != MS_OFF && d != MD_OFF && !srcPerVoice(s))
            gMod[d] += matSrcGlobal(s) * (float)P[P_MAT_A + i] / 63.0f;
    }
    /* the three LFOs (free or on the clock) */
    {
        const int rP[3] = {P_L1_RATE, P_L2_RATE, P_L3_RATE}, sP[3] = {P_LFO_SYNC, P_L2_SYNC, P_L3_SYNC};
        const int dR[3] = {MD_LFO1_RATE, MD_LFO2_RATE, MD_LFO3_RATE};
        for (int l = 0; l < 3; l++) {
            float old = lPh[l];
            if (P[sP[l]]) {
                int i = (int)clampf((float)P[rP[l]] * 16.0f / 128.0f, 0.0f, 15.0f);
                double ph = (pos - lfoZero) / LFO_BEATS[i];
                lPh[l] = (float)(ph - std::floor(ph));
            } else {
                lPh[l] += lfoRateHz((float)P[rP[l]]) * fexp2(clampf(gMod[dR[l]], -1.0f, 1.0f) * 3.0f) * dt;
                lPh[l] -= std::floor(lPh[l]);
            }
            if (lPh[l] < old) {
                lSm[l] = lSh[l];
                lSh[l] = rndF(lfoSeed);
            }
        }
        float ph1 = lPh[0] + (float)P[P_L1_PHASE] / 128.0f;
        lOut[0] = lfoShape(P[P_L1_WAVE], ph1 - std::floor(ph1), lSh[0], lSm[0]);
        float fadeT = 0.01f + 10.0f * std::pow((float)P[P_L2_FADE] / 127.0f, 2.0f);
        l2Fade = P[P_L2_FADE] ? minf(1.0f, l2Fade + dt / fadeT) : 1.0f;
        lOut[1] = lfoShape(P[P_L2_WAVE], lPh[1], lSh[1], lSm[1]) * l2Fade;
        /* LFO 3: SYMMETRY moves the peak, CURVE bends the slopes (log .. lin .. exp) */
        {
            float sym = clampf((float)P[P_L3_SYM] / 127.0f, 0.02f, 0.98f), ph = lPh[2];
            float t = ph < sym ? ph / sym : 1.0f - (ph - sym) / (1.0f - sym);
            float c = ((float)P[P_L3_CURVE] - 64.0f) / 64.0f;
            t = std::pow(clampf(t, 0.0f, 1.0f), std::exp2(c * 2.0f));
            lOut[2] = 2.0f * t - 1.0f;
            if (P[P_L3_SINGLE]) {                /* SINGLE: one cycle from the key, then it rests */
                if (l3Done)
                    lOut[2] = -1.0f;
                else if (lPh[2] < l3Last)
                    l3Done = true;
            }
            l3Last = lPh[2];
            if (P[P_L3_XL1])                     /* x LFO 1: LFO 1 rides on it */
                lOut[2] *= 0.5f + 0.5f * lOut[0];
        }
        /* the WHEEL's own jobs (MATRIX: it is a matrix row instead) */
        const float wh = ctl[1];
        switch (P[P_WHEEL_MODE]) {
        case WH_CUTOFF: gMod[MD_M_CUT] += wh * 0.8f; break;
        case WH_VIBRATO: gMod[MD_PITCH] += lOut[0] * wh * 0.02f; break;
        case WH_LFO1AMP: lOut[0] *= wh; break;
        default: break;
        }
    }
    std::memset(outL, 0, sizeof outL);
    std::memset(outR, 0, sizeof outR);
    float trackLo = 1e9f;
    bool anyVoice = false;
    for (int i = 0; i < MAXV; i++) {
        Voice &v = V[i];
        if (v.key < 0 && v.e[1].st == ES_IDLE && !v.pend) {
            v.amp = 0.0f;
            continue;
        }
        if (v.e[1].st == ES_IDLE && !v.pend && v.fade >= 1.0f) {
            if (!v.gate)
                v.key = -1;
            v.amp = 0.0f;
            continue;
        }
        voiceChunk(v, outL, outR);
        anyVoice = true;
        if (v.gate)
            trackLo = minf(trackLo, (float)v.note);
    }
    if (anyVoice)
        idleN = 0;
    else if (idleN > 6 * (int)sr) {              /* (six seconds: a long reverb's tail is still heard) */
        meterLvl *= 0.985f;
        lastOut = 0.0f;
        return;
    }
    for (int i = 0; i < CH; i++) {
        float xl = outL[i], xr = outR[i];
        dcL = xl - dcxL + dcK * dcL;
        dcR = xr - dcxR + dcK * dcR;
        dcxL = xl;
        dcxR = xr;
        outL[i] = dcL;
        outR[i] = dcR;
    }
    dcL = flushDn(dcL);
    dcR = flushDn(dcR);
    for (int i = 0; i < CH; i++) {
        warmL += (outL[i] - warmL) * warmK;
        warmR += (outR[i] - warmR) * warmK;
        outL[i] = knee(outL[i] + 0.2f * warmL, 0.9f, 1.3f);
        outR[i] = knee(outR[i] + 0.2f * warmR, 0.9f, 1.3f);
    }
    warmL = flushDn(warmL);
    warmR = flushDn(warmR);
    /* DISTORTION (before the effects; its drive and mix, the matrix's share) */
    {
        float amt = clampf((float)P[P_DIST_AMT] / 127.0f + gMod[MD_DIST], 0.0f, 1.0f);
        if (amt > 0.0f) {
            const int t = P[P_DIST_TYPE];
            const float drive = 1.0f + 24.0f * amt * amt, mix = (float)P[P_DIST_MIX] / 127.0f;
            const float c0 = distCurve(t, 0.0f), mk = 0.55f / maxf(0.35f, std::fabs(distCurve(t, drive * 0.5f) - c0));
            for (int i = 0; i < CH; i++) {
                float l = (distCurve(t, outL[i] * drive) - c0) * mk * 0.5f, r = (distCurve(t, outR[i] * drive) - c0) * mk * 0.5f;
                dsL += (l - dsL) * dsK;           /* (a gentle top cut after the curve: no fizz) */
                dsR += (r - dsR) * dsK;
                outL[i] += (dsL - outL[i]) * mix;
                outR[i] += (dsR - outR[i]) * mix;
            }
            dsL = flushDn(dsL);
            dsR = flushDn(dsR);
        }
    }
    const float th = trackLo < 1e8f ? hzOf(trackLo) : 0.0f;
    {   /* MODULATION */
        static const int MT[NMODTYPE] = {FX_CHO, FX_PH1, FX_FL1};   /* (the panel: Chor / Pha / Alt = chorus, phaser, flanger) */
        int t = P[P_MOD_TYPE];
        float depth = (float)P[P_MOD_DEPTH] + 0.0f;
        float mix = clampf((float)P[P_MOD_MIX] + gMod[MD_FXMOD] * 127.0f, 0.0f, 127.0f) * 0.5f;
        if (P[P_FX_MODE] == FXM_BYPASS)
            mix = 0.0f;
        fxMod.set(mix > 0.5f, MT[t < 0 || t >= NMODTYPE ? 0 : t], mix, (float)P[P_MOD_RATE], clampf(depth, 0.0f, 127.0f), false, bpmCur, th);
        fxMod.process(outL, outR, CH);
    }
    {   /* DELAY: its level a send (the dry stays) */
        float mix = clampf((float)P[P_DLY_MIX] + gMod[MD_DELAY] * 127.0f, 0.0f, 127.0f) * 0.5f;
        if (P[P_FX_MODE] == FXM_BYPASS)
            mix = 0.0f;
        fxDly.set(mix > 0.5f, P[P_DLY_TYPE] == DY_BBD ? FX_BBD : FX_DDL, mix, (float)P[P_DLY_TIME], (float)P[P_DLY_FB], P[P_DLY_SYNC] != 0, bpmCur, th);
        fxDly.process(outL, outR, CH);
    }
    {   /* REVERB: TIME, DAMPING, its level a send */
        float mix = clampf((float)P[P_REV_MIX] + gMod[MD_REVERB] * 127.0f, 0.0f, 127.0f) * 0.5f;
        fxRev.dampOv = (float)P[P_REV_DAMP] * 0.8f;
        if (P[P_FX_MODE] == FXM_BYPASS)
            mix = 0.0f;
        fxRev.set(mix > 0.5f, P[P_REV_TYPE] == RV_PLATE ? FX_PLA : P[P_REV_TYPE] == RV_ALT ? FX_ROO : FX_HAL, mix, (float)P[P_REV_SIZE], 30.0f, false, bpmCur, th);
        fxRev.process(outL, outR, CH);
    }
    if (P[P_FINISH]) {
        int lo = 127;
        for (int i = 0; i < nKeys; i++)
            lo = keys[i] < lo ? keys[i] : lo;
        finish.setContext(nKeys, lo);
        finish.process(outL, outR, CH);
    }
    /* hearing protection: nothing broken out (a broken number: silence, the engine from the start), loud shrill highs
       (over about 5 kHz) turned down by themselves, never past -3 dBFS */
    for (int i = 0; i < CH; i++) {
        if (!std::isfinite(outL[i]) || !std::isfinite(outR[i])) {
            panic();
            std::memset(outL, 0, sizeof outL);
            std::memset(outR, 0, sizeof outR);
            hfL = hfR = hfE = 0.0f;
            std::memset(hfLP, 0, sizeof hfLP);
            break;
        }
        /* (the lows: three one-poles at 6 kHz - 18 dB an octave; the highs what is left. A one-pole alone left the
            mids in "the highs" and dulled every loud chord: the guard now hears only what is really shrill) */
        float lo2[2] = {outL[i], outR[i]};
        for (int c = 0; c < 2; c++)
            for (int st = 0; st < 3; st++) {
                hfLP[c][st] += (lo2[c] - hfLP[c][st]) * hfK;
                lo2[c] = hfLP[c][st];
            }
        float hl = outL[i] - lo2[0], hr = outR[i] - lo2[1], a = maxf(std::fabs(hl), std::fabs(hr));
        hfE = a > hfE ? hfE + (a - hfE) * 0.02f : hfE * 0.9995f;
        float cut = clampf((hfE - 0.25f) * 2.5f, 0.0f, 0.85f);   /* (only when the highs alone are loud) */
        /* the limiter: it rides the gain (down within a millisecond, back up over 150 ms) instead of shaping the wave - a big chord
           comes out quieter, never distorted; a soft knee only as the last safety, above -3.5 dBFS */
        float l = outL[i] - cut * hl, r = outR[i] - cut * hr, pk = maxf(std::fabs(l), std::fabs(r));
        float want = pk > 0.62f ? 0.62f / pk : 1.0f;
        limG += (want - limG) * (want < limG ? limA : limK);
        outL[i] = knee(l * limG, 0.67f, 0.708f);
        outR[i] = knee(r * limG, 0.67f, 0.708f);
    }
    for (auto &c : hfLP)
        for (float &v : c)
            v = flushDn(v);
    float pk = 0.0f;
    for (int i = 0; i < CH; i++)
        pk = maxf(pk, maxf(std::fabs(outL[i]), std::fabs(outR[i])));
    meterLvl = maxf(pk, meterLvl * 0.985f);
    if (!anyVoice)
        idleN = pk < 1e-5f ? idleN + CH : 0;
    lastOut = 0.5f * (outL[CH - 1] + outR[CH - 1]);
}

void Engine::render(float *L, float *R, int n)
{
    keyClock += (unsigned)n;
    while (n > 0) {
        if (gpos >= CH) {
            chunk();
            gpos = 0;
        }
        int k = std::min(CH - gpos, n);
        std::memcpy(L, outL + gpos, sizeof(float) * (size_t)k);
        std::memcpy(R, outR + gpos, sizeof(float) * (size_t)k);
        gpos += k;
        L += k;
        R += k;
        n -= k;
    }
}

int Engine::voicesSounding() const
{
    int n = 0;
    for (int i = 0; i < MAXV; i++)
        n += V[i].key >= 0 && (V[i].e[1].st != ES_IDLE || V[i].e[2].st != ES_IDLE);
    return n;
}
} // namespace f5
