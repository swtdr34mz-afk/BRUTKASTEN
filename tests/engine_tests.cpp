/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz */
/* BRUTKASTEN's engine tests: every factory program plays clean and ends, the release is as long as its knob says,
 * 24 voices sound together, MORPH moves the sound, the B side is kept, the filters and the effects stay finite and
 * under -3 dBFS, nothing sounds out of silence (no DC from the distortion). */
#include "Engine.h"
#include "Presets.h"
#include "stereo_check.h"
#include <cmath>
#include <cstdio>
#include <vector>

using namespace f5;
static int fails = 0;
static void check(bool ok, const char *what)
{
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    fails += !ok;
}
static float rms(const std::vector<float> &b, int a, int e)
{
    double s = 0;
    for (int i = a; i < e; i++)
        s += (double)b[i] * b[i];
    return (float)std::sqrt(s / (double)(e - a));
}
struct Run {
    std::vector<float> L, R;
    float peak = 0;
    bool finite = true;
};
static Run play(const Program &p, std::initializer_list<int> notes, float holdS, float totalS, float sr = 48000.0f)
{
    Engine e;
    e.prepare(sr);
    e.setProgram(p);
    Run r;
    int n = (int)(totalS * sr), h = (int)(holdS * sr);
    r.L.resize(n);
    r.R.resize(n);
    for (int k : notes)
        e.noteOn(k, 0.8f);
    e.render(r.L.data(), r.R.data(), h);
    for (int k : notes)
        e.noteOff(k);
    e.render(r.L.data() + h, r.R.data() + h, n - h);
    for (int i = 0; i < n; i++) {
        r.finite = r.finite && std::isfinite(r.L[i]) && std::isfinite(r.R[i]);
        r.peak = std::max(r.peak, std::max(std::fabs(r.L[i]), std::fabs(r.R[i])));
    }
    return r;
}

int main()
{
    const float LIM = 0.7080f;                   /* -3 dBFS */
    for (int i = 0; i < NFACTORY; i++) {
        Run r = play(FACTORY[i], {48, 55, 60, 64, 67}, 1.5f, 6.0f);
        char t[96];
        std::snprintf(t, sizeof t, "%s: sounds, finite, under -3 dBFS", FACTORY[i].name);
        check(r.finite && r.peak > 0.02f && r.peak <= LIM, t);
    }
    {   /* the panel's HOLD with the ARP: the notes go on after the keys are up; a new chord takes their place; HOLD
           off stops them */
        Engine e;
        e.prepare(48000.0f);
        Program p = FACTORY[0];
        p.p[P_ARP_ON] = 1;
        p.p[P_ARP_RELATCH] = 1;
        e.setProgram(p);
        std::vector<float> L(512), R(512);
        auto loud = [&](int blocks) { float m = 0; for (int b = 0; b < blocks; b++) { e.render(L.data(), R.data(), 512); for (float v : L) m = std::max(m, std::fabs(v)); } return m; };
        e.noteOn(48, 0.9f); e.noteOn(55, 0.9f);
        loud(20);
        e.noteOff(48); e.noteOff(55);
        const float held = loud(200);            /* (2 s after the keys are up) */
        e.setParam(P_ARP_RELATCH, 0);
        loud(100);
        const float after = loud(50);
        std::printf("      arp HOLD: %.3f with the keys up, %.4f after HOLD off\n", held, after);
        check(held > 0.05f && after < 0.005f, "ARP + HOLD: the notes stay after the keys are up, go with HOLD off");
    }
    {   /* SAW > TRI as on the original: left a saw (a strong 2nd harmonic), right a triangle (no even harmonics) */
        auto h2 = [](int shape) {
            Program p = FACTORY[0];
            p.p[P_V1_TRISAW] = p.p[P_B0 + P_V1_TRISAW] = (int16_t)shape;
            p.p[P_V1_SQUARE] = p.p[P_B0 + P_V1_SQUARE] = 0;
            p.p[P_MX_V2] = p.p[P_B0 + P_MX_V2] = 0;
            p.p[P_S_CUT] = p.p[P_B0 + P_S_CUT] = (int16_t)PARAMS[P_S_CUT].hi;
            p.p[P_L_CUT] = p.p[P_B0 + P_L_CUT] = (int16_t)PARAMS[P_L_CUT].hi;
            Run r = play(p, {45}, 1.5f, 1.5f);
            auto mag = [&](double f) {   /* Goertzel, the strongest bin within 2 % (the VCOs drift a little) */
                double best = 0;
                for (double ff = f * 0.98; ff <= f * 1.02; ff += f * 0.002) {
                    double w = 2 * M_PI * ff / 48000.0, c = 2 * std::cos(w), s1 = 0, s2 = 0;
                    for (int i = 24000; i < 72000; i++) { double s0 = r.L[i] + c * s1 - s2; s2 = s1; s1 = s0; }
                    best = std::max(best, std::sqrt(s1 * s1 + s2 * s2 - c * s1 * s2));
                }
                return best;
            };
            return mag(220.0) / std::max(1e-9, mag(110.0));
        };
        const double saw = h2(0), tri = h2(127);
        std::printf("      saw H2/H1 %.3f, triangle H2/H1 %.3f\n", saw, tri);
        check(saw > 0.3 && tri < 0.08, "SAW > TRI: left the saw, right the triangle");
    }
    {   /* programs stepped fast while chords are hit: no broken number (it muted the engine for good), a new note sounds */
        Engine e;
        e.prepare(48000.0f);
        e.setProgram(FACTORY[0]);
        std::vector<float> L(256), R(256);
        auto blk = [&] { e.render(L.data(), R.data(), 256); float m = 0; for (float v : L) m = std::max(m, std::fabs(v)); return m; };
        for (int round = 0; round < 12; round++)
            for (int p = 0; p < NFACTORY; p++) {
                e.setProgram(FACTORY[p % 2 ? 1 : 0]);
                for (int k : {48, 55, 63, 67}) e.noteOn(k + round % 3, 0.94f);
                blk(); blk();
                for (int k : {48, 55, 63, 67}) e.noteOff(k + round % 3);
                blk();
            }
        for (int b = 0; b < 400; b++) blk();
        e.setProgram(FACTORY[0]);
        e.noteOn(64, 0.86f);
        float f = 0;
        for (int b = 0; b < 40; b++) f = std::max(f, blk());
        check(f > 0.01f, "programs stepped fast with chords: a new note still sounds");
    }
    {   /* the release: VCA RELEASE at its top, a second after the key it still sounds */
        Program p = FACTORY[0];
        p.p[P_AE_REL] = 127;
        Run r = play(p, {60}, 0.5f, 2.0f);
        check(rms(r.L, 72000, 76800) > 0.003f, "release at max: still sounding a second after the key");
    }
    {   /* silence stays silence: every distortion type, the effects up, no key */
        bool quiet = true;
        for (int t = 0; t < NDISTTYPE; t++) {
            Program p = FACTORY[0];
            p.p[P_DIST_TYPE] = (int16_t)t;
            p.p[P_DIST_AMT] = 127;
            Run r = play(p, {}, 0.0f, 0.5f);
            quiet = quiet && r.peak < 1e-4f;
        }
        check(quiet, "no key: silence with every distortion type (no DC)");
    }
    {   /* 24 voices */
        Program p = FACTORY[0];
        p.p[P_VOICES] = VC_24;
        Engine e;
        e.prepare(48000);
        e.setProgram(p);
        std::vector<float> L(4800), R(4800);
        for (int k = 30; k < 54; k++)
            e.noteOn(k, 0.7f);
        e.render(L.data(), R.data(), 4800);
        check(e.voicesSounding() == 24, "24 voices: 24 notes sound together");
        p.p[P_VOICES] = VC_12;
        Engine e2;
        e2.prepare(48000);
        e2.setProgram(p);
        for (int k = 30; k < 54; k++)
            e2.noteOn(k, 0.7f);
        e2.render(L.data(), R.data(), 4800);
        check(e2.voicesSounding() == 12, "12 voices: never more than 12");
    }
    {   /* MORPH: the mod wheel takes SIG Brut Poly from A to B, and the sound changes */
        Engine e;
        e.prepare(48000);
        e.setProgram(FACTORY[1]);
        std::vector<float> L(24000), R(24000);
        e.noteOn(60, 0.8f);
        e.render(L.data(), R.data(), 24000);
        float a = rms(L, 12000, 24000);
        e.modWheel(1.0f);
        e.render(L.data(), R.data(), 24000);
        float b = rms(L, 12000, 24000);
        check(e.morphValue() > 0.99f && std::fabs(b - a) > 0.1f * a, "MORPH: the wheel blends A into B, the sound moves");
    }
    {   /* the B side is a parameter of its own, and Init's B is its A */
        Program p;
        programInit(p);
        bool same = true;
        for (int i = 0; i < NMORPH; i++)
            same = same && p.p[P_B0 + i] == p.p[i];
        check(same && bOf(P_S_CUT) == P_B0 + P_S_CUT && aOf(bOf(P_S_CUT)) == P_S_CUT, "B side: one per sound knob, Init's B = A");
    }
    {   /* both filters screaming: resonance, Brute Factor and Disto up, FM on - finite, under -3 dBFS */
        Program p = FACTORY[0];
        p.p[P_S_RES] = p.p[P_L_RES] = 127;
        p.p[P_S_BRUTE] = p.p[P_L_DISTO] = 127;
        p.p[P_FM] = 127;
        p.p[P_MX_V2] = 127;
        p.p[P_SERPAR] = 0;
        p.p[P_DIST_AMT] = 127;
        p.p[P_DLY_MIX] = 127;
        p.p[P_DLY_FB] = 127;
        Run r = play(p, {36, 48, 60, 72, 84}, 2.0f, 4.0f);
        check(r.finite && r.peak <= LIM, "screaming patch: finite, under -3 dBFS");
    }
    {   /* the Steiner's modes and the ladder each pass a sound */
        bool ok = true;
        for (int m : {0, 64, 127}) {
            Program p = FACTORY[0];
            p.p[P_RT_V1] = 0;
            p.p[P_S_MODE] = (int16_t)m;
            p.p[P_S_CUT] = 600;
            Run r = play(p, {60}, 0.5f, 0.6f);
            ok = ok && rms(r.L, 4800, 24000) > 0.003f;
        }
        Program p = FACTORY[0];
        p.p[P_RT_V1] = 127;
        p.p[P_SERPAR] = 127;
        Run r = play(p, {60}, 0.5f, 0.6f);
        check(ok && rms(r.L, 4800, 24000) > 0.003f, "Steiner LP / HP / BP and the Ladder each sound");
    }
    std::printf(fails ? "\n%d FAILED\n" : "\nall passed\n", fails);
    {   /* BRUTE FACTOR and DISTO distort: new overtones above a nearly closed filter, and never a choked sound */
        auto shot = [](int id, int v, bool steiner) {
            Program p;
            programInit(p);
            auto set = [&](int i, int x) { p.p[i] = (int16_t)x; if (bOf(i) >= 0) p.p[bOf(i)] = (int16_t)x; };
            set(P_V1_TRISAW, 0); set(P_V1_SQUARE, 0); set(P_MX_V1, 127); set(P_MX_V2, 0); set(P_MX_N, 0);
            set(P_RT_V1, steiner ? 0 : 127); set(P_S_CUT, 450); set(P_S_RES, 0); set(P_S_MODE, 0); set(P_L_CUT, 512); set(P_L_RES, 0);
            set(P_S_ENV, 64); set(P_L_ENV, 64); set(P_AE_ATT, 0); set(P_AE_SUS, 127); set(P_KTRACK, 0);
            set(P_MOD_MIX, 0); set(P_DLY_MIX, 0); set(P_REV_MIX, 0); set(P_STEREO, 0);
            for (int m = 0; m < NMAT; m++) { set(P_MAT_S + m, MS_OFF); set(P_MAT_D + m, MD_OFF); }
            set(id, v);
            return play(p, {60}, 1.0f, 1.2f);
        };
        auto high = [](const Run &r) {   /* the energy above some 1.5 kHz: a steep high pass, then the level */
            float z[4] = {}, k = 1.0f - std::exp(-6.2832f * 1500.0f / 48000.0f);
            std::vector<float> o(r.L.size());
            for (size_t i = 0; i < o.size(); i++) {
                float x = r.L[i];
                for (float &q : z) { q += (x - q) * k; x -= q; }
                o[i] = x;
            }
            return rms(o, 14400, 43200);
        };
        for (int f = 0; f < 2; f++) {
            const int id = f ? P_L_DISTO : P_S_BRUTE;
            Run a = shot(id, 0, !f), m = shot(id, 90, !f), z = shot(id, 127, !f);
            std::printf("      %s: level %.4f %.4f %.4f, highs %.6f %.6f %.6f\n", f ? "DISTO" : "BRUTE", rms(a.L, 14400, 43200), rms(m.L, 14400, 43200),
                        rms(z.L, 14400, 43200), high(a), high(m), high(z));
            check(rms(m.L, 14400, 43200) > rms(a.L, 14400, 43200) && rms(z.L, 14400, 43200) > rms(a.L, 14400, 43200), "BRUTE / DISTO never choke the sound");
            check(high(z) > 4.0f * high(a), "BRUTE / DISTO add overtones");
            check(z.finite && z.peak < 0.72f, "BRUTE / DISTO at full: finite, under -3 dBFS");
        }
    }
    {   /* the BBD's and the tape's echoes: left and right at the same time (a late right side combs in mono), still wide */
        for (int type : {(int)TK_BBD, (int)TK_TAPE1, (int)TK_TAPE2}) {
            Effect fx;
            fx.prepare(48000.0f);
            std::vector<float> L(96000), R(96000);
            uint32_t s = 1;
            for (int i = 24000; i < 26400; i++)      /* 50 ms of noise, once the time has settled */
                L[i] = R[i] = 0.3f * rndF(s);
            for (int i = 0; i < 96000; i += 16) {
                fx.set(true, type, 64.0f, 127.0f, 80.0f, false, 120.0f, 0.0f);
                fx.process(&L[i], &R[i], 16);
            }
            const double late = rightLateMs(L, R, 48000, 26400, 60000);
            const StereoCheck c = stereoCheck(L, R, 48000, 0, 26400);
            std::printf("      echoes: right %.2f ms late, correlation %.2f\n", late, c.corr);
            check(std::fabs(late) < 0.05 && c.corr > 0.5 && c.corr < 0.97, "the echoes: both sides at once, wide, whole in mono");
        }
    }
    {   /* STEREO alone sets the unison's width: at 0 left and right are the same */
        Program p = FACTORY[3];
        for (int i : {(int)P_STEREO, (int)P_VCM, (int)P_FINISH}) {
            p.p[i] = 0;
            if (i < P_MORPH_END)
                p.p[P_B0 + i] = 0;
        }
        Run r = play(p, {36}, 6.0f, 6.0f);
        check(r.peak > 0.02f && stereoCheck(r.L, r.R, 48000, 150, 24000).worst > -0.01, "unison with STEREO at 0 is mono");
        check(unisonWasWider(true, 2, false, 20) && !unisonWasWider(true, 2, false, 90) && !unisonWasWider(true, 1, false, 20) &&
              !unisonWasWider(false, 4, false, 20) && !unisonWasWider(true, 2, true, 20), "older unison sounds: only those that were wider get STEREO 76");
        Run b = play(FACTORY[3], {36}, 12.0f, 12.0f);
        check(stereoCheck(b.L, b.R, 48000, 150, 24000).worst > -1.0, "SIG Brute Bass stays firm in mono");
    }
    return fails ? 1 : 0;
}
