/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DOPPELKOPF) */
#include <cmath>
#include "Params.h"
#include <cstdio>
#include <cstring>

namespace dk
{
static const char *const ONOFF[] = {"Off", "On"};
const char *const WAVE_NAME[NWAVE] = {"Sine", "Triangle", "Square", "Sawtooth", "Noise", "Ext In"};
const char *const OCT_NAME[NOCT] = {"4'", "8'", "16'", "32'", "HI", "LO"};
static const char *const LWAVE_NAME[NLFOWAVE] = {"Saw / Square", "Sine", "S/H"};
static const char *const VMODE_NAME[NVCAMODE] = {"On", "Gate", "EG"};
static const char *const CHAIN_NAME[NCHAIN] = {"VCO Sync", "Off", "LFO Sync"};
static const char *const TRACK_NAME[3] = {"0 %", "50 %", "100 %"};
const char *const PLAYMODE_NAME[NPLAYMODE] = {"Mono 1", "Mono 2", "Duo 1", "Duo 2", "Poly 1", "Poly 2"};
static const char *const TRIGSW_NAME[3] = {"Trig Lock", "Trig", "440 Hz"};
const char *const EDIT_NAME[NEDIT] = {"Pitch Bender (VCO)", "Mod Wheel (PWM)", "Aftertouch (VCF)", "Velocity (VCA EG)",
                                      "Auto Glide", "Legato", "LFO Wave 1: Square", "LFO MIDI Clock Sync"};

#define KN(id, nm, def) {id, nm, 0, 1000, def, K_KNOB, nullptr}
#define BI(id, nm, def) {id, nm, -500, 500, def, K_BIPOLAR, nullptr}
#define CH(id, nm, n, def, list) {id, nm, 0, (n) - 1, def, K_CHOICE, list}
#define ED(n, e, nm, def) {"c" #n "_e" #e, "Ch " #n " " nm, 0, 1, def, K_ONOFF, ONOFF}
#define CHANNEL(n, pan)                                                                                                \
    CH("c" #n "_wave", "Ch " #n " Wave", NWAVE, W_SAW, WAVE_NAME), CH("c" #n "_oct", "Ch " #n " Octave", NOCT, O_8, OCT_NAME), \
        KN("c" #n "_glide", "Ch " #n " Glide", 0), BI("c" #n "_veg", "Ch " #n " VCO EG Int", 0),                      \
        BI("c" #n "_tune", "Ch " #n " Tune", 0), BI("c" #n "_vlfo", "Ch " #n " VCO LFO Int", 0),                      \
        KN("c" #n "_cut", "Ch " #n " Cutoff", 560), KN("c" #n "_res", "Ch " #n " Resonance", 120),                   \
        BI("c" #n "_feg", "Ch " #n " VCF EG Int", 180), KN("c" #n "_flfo", "Ch " #n " VCF LFO Int", 0),              \
        CH("c" #n "_track", "Ch " #n " Track", 3, TK_50, TRACK_NAME), KN("c" #n "_att", "Ch " #n " Attack", 0),        \
        KN("c" #n "_dec", "Ch " #n " Decay", 420), KN("c" #n "_sus", "Ch " #n " Sustain", 700),                      \
        KN("c" #n "_rel", "Ch " #n " Release", 300), CH("c" #n "_lwave", "Ch " #n " LFO Wave", NLFOWAVE, LW_SINE, LWAVE_NAME), \
        KN("c" #n "_lspeed", "Ch " #n " LFO Speed", 420), CH("c" #n "_vmode", "Ch " #n " VCA Mode", NVCAMODE, VM_EG, VMODE_NAME), \
        BI("c" #n "_pan", "Ch " #n " Pan", pan), KN("c" #n "_vol", "Ch " #n " Volume", 700),                          \
        CH("c" #n "_chain", "Ch " #n " Sync", NCHAIN, CM_OFF, CHAIN_NAME), BI("c" #n "_fm", "Ch " #n " FM", 0),       \
        {"c" #n "_midi", "Ch " #n " MIDI Channel", 1, 16, 1, K_MIDI, nullptr},                                        \
        ED(n, 1, "Pitch Bender", 1), ED(n, 2, "Mod Wheel PWM", 1), ED(n, 3, "Aftertouch VCF", 1),                     \
        ED(n, 4, "Velocity VCA", 1), ED(n, 5, "Auto Glide", 0), ED(n, 6, "Legato", 0), ED(n, 7, "LFO Square", 0),    \
        ED(n, 8, "LFO Clock Sync", 0)

const ParamDef PARAMS[NPARAM] = {
    CHANNEL(1, 0), CHANNEL(2, 0), CHANNEL(3, 0), CHANNEL(4, 0),
    CH("playmode", "Playmode", NPLAYMODE, PM_P1, PLAYMODE_NAME),
    {"select", "Select / Seq", 1, 16, 1, K_NUM, nullptr},
    BI("mtune", "Master Tune", 0),
    KN("mvol", "Master Volume", 760),
    CH("trigsw", "Trig Lock / 440Hz", 3, TS_NORMAL, TRIGSW_NAME),
    {"intclock", "Internal MIDI Clock", 0, 1, 0, K_ONOFF, ONOFF},
    {"tempo", "MIDI Clock Tempo", 40, 240, 120, K_NUM, nullptr},
    {"bendrange", "Bend Range", 1, 12, 2, K_NUM, nullptr},
    {"hotnoise", "Hot Noise", 0, 1, 1, K_ONOFF, ONOFF},
};

void paramText(int p, int v, char *out, int n)
{
    if (p < 0 || p >= NPARAM) { std::snprintf(out, (size_t)n, "%d", v); return; }
    const ParamDef &d = PARAMS[p];
    switch (d.kind) {
    case K_KNOB: std::snprintf(out, (size_t)n, "%.1f", v * 0.01); break;
    case K_BIPOLAR: std::snprintf(out, (size_t)n, v > 0 ? "+%.1f" : "%.1f", v * 0.01); break;
    case K_CHOICE:
    case K_ONOFF: std::snprintf(out, (size_t)n, "%s", d.choice[v < d.lo ? d.lo : v > d.hi ? d.hi : v]); break;
    case K_MIDI: std::snprintf(out, (size_t)n, "MIDI %d", v); break;
    default: std::snprintf(out, (size_t)n, "%d", v); break;
    }
    if (p < P_CH_END) {
        int f = (p - P_CH1) % C_N;
        if (f == C_TUNE) std::snprintf(out, (size_t)n, "%+.2f st", v * 7.0 / 500.0);
    } else if (p == P_MTUNE)
        std::snprintf(out, (size_t)n, "%+.0f ct", v * 100.0 / 500.0);
    else if (p == P_TEMPO)
        std::snprintf(out, (size_t)n, "%d BPM", v);
    else if (p == P_BENDRANGE)
        std::snprintf(out, (size_t)n, "+-%d st", v);
}

std::string tipName(int p)
{
    if (p < 0 || p >= NPARAM) return {};
    std::string nm = PARAMS[p].name;
    if (p < P_CH_END) {
        int f = (p - P_CH1) % C_N;
        nm = nm.substr(5);   /* ("Ch n ") */
        const char *sec = f <= C_VLFO ? "VCO" : f <= C_TRACK ? "VCF" : f <= C_REL ? "EG" : f <= C_LSPEED ? "LFO"
                         : f <= C_VOL ? "VCA" : f <= C_FM ? "CHAIN" : f == C_MIDI ? "MIDI CH" : "EDIT";
        return std::string(sec) + " " + nm;
    }
    return nm;
}

void programInit(Program &p)
{
    std::memset(&p, 0, sizeof p);
    std::snprintf(p.name, NAME_LEN, "Init Patch");
    for (int i = 0; i < NPARAM; i++) p.p[i] = (int16_t)PARAMS[i].def;
}
float cutoffSemi(float k) { return std::min(170.0f, -21.3f + k * (211.3f + k * (-270.9f + k * 386.6f))); }
float resoK(float r) { return 3.0f * std::pow(r, 1.27f); }
float egAttack(float k) { return 0.003f + 4.757f * std::pow(k, 1.58f); }
static float egLong(float k) { return std::exp(-3.31f + k * (10.86f - 3.97f * k)); }
float egDecay(float k) { return 1.12f * egLong(k); }
float egRelease(float k) { return 1.29f * egLong(k); }

/* version 1's curves, and the knob position that gives the same on the new curve */
static int16_t refit(int16_t v, float old, float (*f)(float))
{
    float lo = 0.0f, hi = 1.0f;
    if (old <= f(0.0f)) return 0;
    if (old >= f(1.0f)) return 1000;
    for (int i = 0; i < 30; i++) {
        float m = 0.5f * (lo + hi);
        (f(m) < old ? lo : hi) = m;
    }
    (void)v;
    return (int16_t)std::lround(500.0f * (lo + hi));
}
void upgradeProgram(Program &p, int fromVersion)
{
    if (fromVersion >= 2) return;
    for (int c = 0; c < NCH; c++) {
        auto k = [&](int f) { return (float)p.p[chP(c, f)] / 1000.0f; };
        p.p[chP(c, C_CUT)] = refit(p.p[chP(c, C_CUT)], 15.5f + 120.0f * k(C_CUT), cutoffSemi);
        const float kOld = 4.05f * std::pow(k(C_RES) / 0.8f, 1.25f);
        p.p[chP(c, C_RES)] = refit(p.p[chP(c, C_RES)], kOld, resoK);
        /* (version 1 made up the resonance's loss of level, the hardware does not: the VOLUME takes it over) */
        const float vk = std::sqrt(1.0f + 0.3f * std::min(kOld, 4.4f));
        p.p[chP(c, C_VOL)] = (int16_t)std::min(1000L, std::lround(p.p[chP(c, C_VOL)] * vk));
        p.p[chP(c, C_ATT)] = refit(p.p[chP(c, C_ATT)], 0.0006f * std::pow(16000.0f, k(C_ATT)), egAttack);
        p.p[chP(c, C_DEC)] = refit(p.p[chP(c, C_DEC)], 0.003f * std::pow(5000.0f, k(C_DEC)), egDecay);
        p.p[chP(c, C_REL)] = refit(p.p[chP(c, C_REL)], 0.003f * std::pow(5000.0f, k(C_REL)), egRelease);
    }
}
} // namespace dk
