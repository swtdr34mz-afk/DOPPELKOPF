/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DOPPELKOPF) */
/* DOPPELKOPF's engine alone (no JUCE): it plays in tune, hard sync locks to the channel before, the envelopes are as
 * long as they say, every program and any patch stays finite and under -3 dBFS (the ear's guard), no program sounds by
 * itself, no playmode leaves a note hanging, CC 74 never holds the cutoff, the channels' own outputs carry them, and
 * nothing costs anything when nothing plays. Run: build-tests/engine_tests (exit 1 on a failure). */
#include "Engine.h"
#include "Presets.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <random>
#include <vector>

using namespace dk;
static int fails = 0;
#define CHECK(c, ...)                                                                                                  \
    do {                                                                                                               \
        if (!(c)) {                                                                                                    \
            std::printf("FAIL: " __VA_ARGS__);                                                                         \
            std::printf("\n");                                                                                         \
            fails++;                                                                                                   \
        }                                                                                                              \
    } while (0)

static const float SR = 48000.0f;
struct Run {
    std::vector<float> L, R;
    float peak = 0.0f;
    bool finite = true;
};
static Run play(Engine &e, int samples, float *const *chOut = nullptr)
{
    Run r;
    r.L.resize((size_t)samples);
    r.R.resize((size_t)samples);
    for (int at = 0; at < samples; at += 256) {
        int n = std::min(256, samples - at);
        float *co[NCH] = {};
        if (chOut)
            for (int c = 0; c < NCH; c++) co[c] = chOut[c] ? chOut[c] + at : nullptr;
        e.render(nullptr, nullptr, r.L.data() + at, r.R.data() + at, n, chOut ? co : nullptr);
    }
    for (int i = 0; i < samples; i++) {
        if (!std::isfinite(r.L[(size_t)i]) || !std::isfinite(r.R[(size_t)i])) r.finite = false;
        r.peak = std::max(r.peak, std::max(std::fabs(r.L[(size_t)i]), std::fabs(r.R[(size_t)i])));
    }
    return r;
}
static float rms(const std::vector<float> &x, size_t a, size_t b)
{
    double s = 0.0;
    for (size_t i = a; i < b && i < x.size(); i++) s += (double)x[i] * x[i];
    return (float)std::sqrt(s / (double)std::max<size_t>(1, b - a));
}
static float pitchHz(const std::vector<float> &x, size_t a, size_t b)
{
    int n = 0;
    size_t first = 0, last = 0;
    for (size_t i = a + 1; i < b; i++)
        if (x[i - 1] <= 0.0f && x[i] > 0.0f) {
            if (!n) first = i;
            last = i;
            n++;
        }
    return n > 1 ? (float)(n - 1) * SR / (float)(last - first) : 0.0f;
}
static Program open()
{
    Program p = FACTORY[0];
    for (int c = 0; c < NCH; c++) {
        p.p[chP(c, C_CUT)] = 1000;
        p.p[chP(c, C_RES)] = 0;
        p.p[chP(c, C_FEG)] = 0;
        p.p[chP(c, C_SUS)] = 1000;
    }
    return p;
}

int main()
{
    Engine e;
    e.prepare(SR);
    e.setVcm(0.0f);

    /* in tune: every wave at A4 */
    for (int w : {W_SINE, W_TRI, W_SQUARE, W_SAW}) {
        Program p = open();
        for (int c = 0; c < NCH; c++) p.p[chP(c, C_WAVE)] = w;
        e.setProgram(p);
        e.panic();
        e.noteOn(1, 69, 1.0f);
        Run r = play(e, 48000);
        float hz = pitchHz(r.L, 9600, 48000);
        CHECK(std::fabs(hz - 440.0f) < 1.5f, "wave %d plays %.2f Hz, not 440", w, hz);
    }
    /* the octave switch and TUNE */
    {
        Program p = open();
        for (int c = 0; c < NCH; c++) { p.p[chP(c, C_WAVE)] = W_SINE; p.p[chP(c, C_OCT)] = O_16; }
        e.setProgram(p);
        e.panic();
        e.noteOn(1, 69, 1.0f);
        Run r = play(e, 48000);
        float hz = pitchHz(r.L, 9600, 48000);
        CHECK(std::fabs(hz - 220.0f) < 1.0f, "16' plays %.2f Hz, not 220", hz);
    }
    /* hard sync: channel 2 synced to channel 1 repeats at channel 1's period */
    {
        Program p = open();
        p.p[P_PLAYMODE] = PM_M1;
        for (int c = 0; c < NCH; c++) p.p[chP(c, C_VOL)] = 0;
        p.p[chP(1, C_VOL)] = 800;
        p.p[chP(1, C_CHAIN)] = CM_VCO;
        p.p[chP(1, C_OCT)] = O_4;
        p.p[chP(1, C_TUNE)] = 330;   /* (not +7: 3x the master would repeat at 220 without sync too) */
        e.setProgram(p);
        e.panic();
        e.noteOn(1, 57, 1.0f);
        Run r = play(e, 48000);
        int best = 0;
        double bv = -1e9;
        for (int lag = 100; lag < 600; lag++) {
            double a = 0.0;
            for (int i = 10000; i < 30000; i++) a += (double)r.L[(size_t)i] * r.L[(size_t)(i + lag)];
            if (a > bv) { bv = a; best = lag; }
        }
        CHECK(std::fabs(SR / (float)best - 220.0f) < 3.0f, "sync repeats at %.1f Hz, not the master's 220", SR / (float)best);
    }
    /* the release: at its maximum a note still sounds a second after the key is let go */
    {
        Program p = FACTORY[0];
        for (int c = 0; c < NCH; c++) p.p[chP(c, C_REL)] = 1000;
        e.setProgram(p);
        e.panic();
        e.noteOn(1, 60, 1.0f);
        play(e, 24000);
        e.noteOff(1, 60);
        Run r = play(e, 72000);
        CHECK(rms(r.L, 48000, 52800) > 0.005f, "release at max: silent a second after the key (%.5f)", rms(r.L, 48000, 52800));
    }
    /* every program: finite, under -3 dBFS, silent until played, silent after its release */
    for (int i = 0; i < NFACTORY; i++) {
        e.setProgram(FACTORY[i]);
        e.panic();
        Run q = play(e, 24000);
        CHECK(q.peak < 1e-6f, "%s sounds by itself (%.5f)", FACTORY[i].name, q.peak);
        for (int n : {48, 55, 60, 64}) e.noteOn(1, n, 0.9f);
        Run r = play(e, 48000);
        CHECK(r.finite && r.peak <= 0.7080f, "%s: peak %.3f", FACTORY[i].name, r.peak);
        CHECK(rms(r.L, 24000, 48000) > 0.02f, "%s: too quiet (%.4f)", FACTORY[i].name, rms(r.L, 24000, 48000));
        for (int n : {48, 55, 60, 64}) e.noteOff(1, n);
        Run t = play(e, 48000 * 8);
        CHECK(rms(t.L, t.L.size() - 4800, t.L.size()) < 1e-4f, "%s: still sounding 8 s after release", FACTORY[i].name);
    }
    /* any patch (random knobs, switches, FM and sync chains, self-oscillation): finite and under -3 dBFS */
    {
        std::mt19937 rng(7);
        for (int k = 0; k < 60; k++) {
            Program p = FACTORY[0];
            for (int i = 0; i < NPARAM; i++) {
                if (i == P_TRIGSW) continue;
                std::uniform_int_distribution<int> u(PARAMS[i].lo, PARAMS[i].hi);
                p.p[i] = (int16_t)u(rng);
            }
            for (int c = 0; c < NCH; c++) p.p[chP(c, C_MIDI)] = 1;
            p.p[P_MVOL] = 1000;
            e.setProgram(p);
            e.panic();
            for (int n : {36, 60, 84}) e.noteOn(1, n, 1.0f);
            e.modWheel(1, 1.0f);
            e.pressure(1, 1.0f);
            Run r = play(e, 24000);
            CHECK(r.finite && r.peak <= 0.7080f, "random patch %d: peak %.3f finite %d", k, r.peak, (int)r.finite);
            e.modWheel(1, 0.0f);
            e.pressure(1, 0.0f);
        }
    }
    /* no playmode leaves a note hanging (fast trills, overlapping keys, the sustain pedal) */
    for (int pm = 0; pm < NPLAYMODE; pm++) {
        Program p = FACTORY[0];
        p.p[P_PLAYMODE] = pm;
        e.setProgram(p);
        e.panic();
        for (int k = 0; k < 60; k++) {
            e.noteOn(1, 48 + (k * 7) % 25, 0.8f);
            if (k == 20) e.sustain(1, true);
            if (k == 40) e.sustain(1, false);
            play(e, 128);
            if (k > 1) e.noteOff(1, 48 + ((k - 2) * 7) % 25);
        }
        e.noteOff(1, 48 + (58 * 7) % 25);
        e.noteOff(1, 48 + (59 * 7) % 25);
        Run r = play(e, 48000 * 4);
        bool lit = false;
        for (int c = 0; c < NCH; c++) lit |= e.gateLed(c);
        CHECK(!lit && rms(r.L, r.L.size() - 4800, r.L.size()) < 1e-4f, "playmode %s leaves a note hanging", PLAYMODE_NAME[pm]);
    }
    /* POLY 1: the fifth key takes the oldest voice, and gets it back to the held one when a key goes up */
    {
        Program p = FACTORY[0];
        p.p[P_PLAYMODE] = PM_P1;
        e.setProgram(p);
        e.panic();
        for (int n : {48, 52, 55, 59, 62}) e.noteOn(1, n, 1.0f);
        play(e, 256);
        int lit = 0;
        for (int c = 0; c < NCH; c++) lit += e.gateLed(c);
        CHECK(lit == 4, "poly 1: %d channels on, not 4", lit);
        e.noteOff(1, 62);
        play(e, 256);
        lit = 0;
        for (int c = 0; c < NCH; c++) lit += e.gateLed(c);
        CHECK(lit == 4, "poly 1: the held key (48) did not get its voice back (%d on)", lit);
    }
    /* CC 74: the cutoff knob still moves the sound with the controller set */
    {
        Program p = FACTORY[0];
        for (int c = 0; c < NCH; c++) { p.p[chP(c, C_FEG)] = 0; p.p[chP(c, C_SUS)] = 1000; }
        float lv[2];
        for (int k = 0; k < 2; k++) {
            for (int c = 0; c < NCH; c++) p.p[chP(c, C_CUT)] = k ? 700 : 250;
            e.setProgram(p);
            e.panic();
            e.cutoffCC(1, 0.2f);
            e.noteOn(1, 48, 1.0f);
            Run r = play(e, 24000);
            lv[k] = rms(r.L, 12000, 24000);
        }
        CHECK(lv[1] > lv[0] * 1.3f, "CC 74 holds the cutoff (%.4f vs %.4f)", lv[0], lv[1]);
        e.cutoffCC(1, 0.5f);
    }
    /* the channels' own outputs: each carries its channel */
    {
        Program p = FACTORY[0];
        p.p[P_PLAYMODE] = PM_M1;
        p.p[chP(2, C_VOL)] = 0;
        e.setProgram(p);
        e.panic();
        e.noteOn(1, 60, 1.0f);
        std::vector<float> b[NCH];
        float *co[NCH];
        for (int c = 0; c < NCH; c++) { b[c].assign(24000, 0.0f); co[c] = b[c].data(); }
        play(e, 24000, co);
        CHECK(rms(b[0], 12000, 24000) > 0.01f && rms(b[2], 12000, 24000) < 1e-5f, "channel outputs: ch1 %.4f ch3 %.6f",
              rms(b[0], 12000, 24000), rms(b[2], 12000, 24000));
    }
    /* TRIG: a sequence runs and stops */
    {
        Program p = FACTORY[0];
        p.p[P_SELECT] = 6;
        e.setProgram(p);
        e.panic();
        e.trig(0, true);
        e.trig(0, false);
        Run r = play(e, 48000);
        CHECK(e.seqRunning(0) && rms(r.L, 0, 48000) > 0.01f, "TRIG: the sequence does not play");
        e.trig(0, true);
        play(e, 48000 * 4);
        CHECK(!e.seqRunning(0), "TRIG: the sequence does not stop");
    }
    /* the cost: four voices playing, and nothing when nothing plays */
    {
        e.setProgram(FACTORY[1]);
        e.panic();
        for (int n : {48, 55, 60, 64}) e.noteOn(1, n, 1.0f);
        std::vector<float> a(256), b(256);
        auto t0 = std::chrono::steady_clock::now();
        for (int k = 0; k < 48000 * 10 / 256; k++) e.render(nullptr, nullptr, a.data(), b.data(), 256);
        double busy = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        e.allOff();
        for (int k = 0; k < 48000 * 10 / 256; k++) e.render(nullptr, nullptr, a.data(), b.data(), 256);
        t0 = std::chrono::steady_clock::now();
        for (int k = 0; k < 48000 * 10 / 256; k++) e.render(nullptr, nullptr, a.data(), b.data(), 256);
        double idle = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        std::printf("cost: 4 voices %.1f %% of a core, idle %.3f %%\n", busy * 10.0, idle * 10.0);
        CHECK(idle * 10.0 < 0.05, "idle costs %.3f %% of a core", idle * 10.0);
    }
    /* the measured knob curves (C0PYC4T, 12/2026): an older program keeps its sound */
    {
        Program p = FACTORY[0];
        for (int v : {0, 120, 360, 520, 800, 1000}) {
            p.p[chP(0, C_CUT)] = (int16_t)v;
            p.p[chP(0, C_REL)] = (int16_t)v;
            Program q = p;
            upgradeProgram(q, 1);
            float want = 15.5f + 0.12f * (float)v, got = cutoffSemi(q.p[chP(0, C_CUT)] / 1000.0f);
            CHECK(std::fabs(want - got) < 0.6f || (want > 165.0f && got > 160.0f), "an old CUTOFF %d lands at %.1f, not %.1f semitones", v, got, want);
            float wr = 0.003f * std::pow(5000.0f, v / 1000.0f), gr = egRelease(q.p[chP(0, C_REL)] / 1000.0f);
            CHECK(std::fabs(std::log(gr / wr)) < 0.08f || (wr < egRelease(0.0f) && q.p[chP(0, C_REL)] == 0), "an old RELEASE %d: %.3f s, not %.3f", v, gr, wr);
        }
    }
    /* as on the hardware: full resonance does not sing by itself (a closed filter stays quiet) */
    {
        Program p = open();
        p.p[P_PLAYMODE] = PM_M1;
        for (int c = 0; c < NCH; c++) { p.p[chP(c, C_CUT)] = 0; p.p[chP(c, C_RES)] = 1000; }
        e.setProgram(p);
        e.panic();
        e.noteOn(1, 60, 1.0f);
        Run r = play(e, 24000);
        float lv = 20.0f * std::log10(rms(r.L, 12000, 24000) + 1e-9f);
        CHECK(lv < -40.0f, "full resonance with the filter closed sounds at %.1f dB", lv);   /* (singing would be about -10) */
    }
    std::printf(fails ? "%d FAILED\n" : "all good\n", fails);
    return fails ? 1 : 0;
}
