/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DOPPELKOPF) */
/* DOPPELKOPF's parameters: four synthesizer channels (VCO, VCF, EG, LFO, VCA each, the chain's SYNC and FM switch on
 * channels 2-4), their EDIT settings (eight a channel) and MIDI channels, and the programming section (PLAYMODE,
 * SELECT/SEQ, MASTER TUNE, MASTER VOLUME, the internal clock). Every value an integer: the knobs 0..1000 (bipolar
 * -500..500, the middle 0), the switches their positions, so a host automates them and a program keeps them. */
#pragma once
#include <cstdint>
#include <string>

namespace dk
{
constexpr int NCH = 4;

enum WaveForm { W_SINE, W_TRI, W_SQUARE, W_SAW, W_NOISE, W_EXT, NWAVE };
enum Octave { O_4, O_8, O_16, O_32, O_HI, O_LO, NOCT };
enum LfoWave { LW_SAWSQ, LW_SINE, LW_SH, NLFOWAVE };       /* the switch, top to bottom */
enum VcaMode { VM_ON, VM_GATE, VM_EG, NVCAMODE };          /* the switch, top to bottom */
enum ChainMode { CM_VCO, CM_OFF, CM_LFO, NCHAIN };         /* SYNC: VCO sync, off, LFO sync */
enum Track { TK_0, TK_50, TK_100 };
enum PlayMode { PM_M1, PM_M2, PM_D1, PM_D2, PM_P1, PM_P2, NPLAYMODE };
enum TrigSw { TS_LOCK, TS_NORMAL, TS_440 };                /* channel 1's TRIG LOCK / 440Hz switch */

/* the EDIT parameters 1-8, a channel each */
enum Edit { E_BEND, E_MODPWM, E_ATVCF, E_VELVCA, E_AUTOGLIDE, E_LEGATO, E_LFOSQ, E_LFOSYNC, NEDIT };

enum Param {
    /* a channel: CH_N of them */
    P_CH1, C_WAVE = 0, C_OCT, C_GLIDE, C_VEG, C_TUNE, C_VLFO, C_CUT, C_RES, C_FEG, C_FLFO, C_TRACK, C_ATT, C_DEC, C_SUS,
    C_REL, C_LWAVE, C_LSPEED, C_VMODE, C_PAN, C_VOL, C_CHAIN, C_FM, C_MIDI, C_EDIT1, C_N = C_EDIT1 + NEDIT,
    P_CH_END = P_CH1 + NCH * C_N,
    /* the programming section */
    P_PLAYMODE = P_CH_END, P_SELECT, P_MTUNE, P_MVOL, P_TRIGSW, P_INTCLOCK, P_TEMPO,
    /* DOPPELKOPF's own: how far the pitch bends, the hot noise (the filter's faint hiss at high resonance) */
    P_BENDRANGE, P_HOTNOISE,
    NPARAM
};
inline int chP(int ch, int f) { return P_CH1 + ch * C_N + f; }
inline int editP(int ch, int e) { return P_CH1 + ch * C_N + C_EDIT1 + e; }

enum Kind : uint8_t { K_KNOB, K_BIPOLAR, K_CHOICE, K_ONOFF, K_MIDI, K_NUM };

struct ParamDef {
    const char *id;            /* the host's id (stable: saved projects) */
    const char *name;          /* the host's and the display's name */
    int lo, hi, def;
    Kind kind;
    const char *const *choice;
};

extern const ParamDef PARAMS[NPARAM];
extern const char *const WAVE_NAME[NWAVE];
extern const char *const OCT_NAME[NOCT];
extern const char *const PLAYMODE_NAME[NPLAYMODE];
extern const char *const EDIT_NAME[NEDIT];

void paramText(int p, int v, char *out, int n);
std::string tipName(int p);

constexpr int NAME_LEN = 20;
struct Program {
    char name[NAME_LEN];
    int16_t p[NPARAM];
};
void programInit(Program &p);

/* the knobs' curves (measured on the hardware with C0PYC4T, 12/2026) - programs before PROGRAM_VERSION 2 used older
 * curves and are converted on loading, so they sound as they did */
constexpr int PROGRAM_VERSION = 2;
float cutoffSemi(float k);   /* CUTOFF 0..1 -> semitones at C4 */
float resoK(float r);        /* RESONANCE 0..1 -> the ladder's feedback */
float egAttack(float k);     /* seconds */
float egDecay(float k);
float egRelease(float k);
void upgradeProgram(Program &p, int fromVersion);
} // namespace dk
