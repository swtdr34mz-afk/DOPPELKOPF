/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DOPPELKOPF) */
#include "Presets.h"
#include <cstdio>
#include <initializer_list>
#include <vector>

namespace dk
{
namespace
{
struct Set {
    int p, v;
};
Program make(const char *name, std::initializer_list<Set> sets)
{
    Program p;
    programInit(p);
    std::snprintf(p.name, NAME_LEN, "%s", name);
    for (auto &s : sets) p.p[s.p] = (int16_t)s.v;
    return p;
}
std::vector<Program> build()
{
    std::vector<Program> v;
    v.push_back(make("Init Patch", {}));
    /* SIGNATURE 1, the poly: POLY 1, every voice a different channel and so a different instrument - two saws and two
       pulses, each its own place in the stereo, the pulses' width breathing with their LFOs, the filter bitten by the
       envelope and opened by velocity's loudness. A chord sounds like four players, not one machine */
    v.push_back(make("SIG Round Table", {
        {chP(0, C_WAVE), W_SAW}, {chP(0, C_PAN), -320}, {chP(0, C_TUNE), -3},
        {chP(1, C_WAVE), W_SQUARE}, {chP(1, C_PAN), 320}, {chP(1, C_VLFO), 170}, {chP(1, C_LSPEED), 330},
        {chP(2, C_WAVE), W_SAW}, {chP(2, C_PAN), -140}, {chP(2, C_TUNE), 4},
        {chP(3, C_WAVE), W_SQUARE}, {chP(3, C_PAN), 140}, {chP(3, C_VLFO), 150}, {chP(3, C_LSPEED), 380},
        {chP(0, C_CUT), 500}, {chP(1, C_CUT), 470}, {chP(2, C_CUT), 520}, {chP(3, C_CUT), 480},
        {chP(0, C_RES), 230}, {chP(1, C_RES), 200}, {chP(2, C_RES), 240}, {chP(3, C_RES), 210},
        {chP(0, C_FEG), 250}, {chP(1, C_FEG), 230}, {chP(2, C_FEG), 260}, {chP(3, C_FEG), 240},
        {chP(0, C_ATT), 60}, {chP(1, C_ATT), 70}, {chP(2, C_ATT), 60}, {chP(3, C_ATT), 70},
        {chP(0, C_DEC), 560}, {chP(1, C_DEC), 540}, {chP(2, C_DEC), 580}, {chP(3, C_DEC), 550},
        {chP(0, C_SUS), 560}, {chP(1, C_SUS), 580}, {chP(2, C_SUS), 560}, {chP(3, C_SUS), 580},
        {chP(0, C_REL), 470}, {chP(1, C_REL), 480}, {chP(2, C_REL), 470}, {chP(3, C_REL), 490},
        {chP(0, C_VOL), 720}, {chP(1, C_VOL), 690}, {chP(2, C_VOL), 720}, {chP(3, C_VOL), 690}}));
    /* SIGNATURE 2, the pad: slow, the four LFOs locked together and a quarter cycle apart (LFO SYNC with its phase),
       so the brightness wanders from voice to voice and across the stereo; saws and a triangle, a few cents apart */
    v.push_back(make("SIG Four Winds", {
        {chP(0, C_WAVE), W_SAW}, {chP(1, C_WAVE), W_SAW}, {chP(2, C_WAVE), W_TRI}, {chP(3, C_WAVE), W_SAW},
        {chP(0, C_TUNE), -4}, {chP(1, C_TUNE), 3}, {chP(2, C_TUNE), 0}, {chP(3, C_TUNE), 5},
        {chP(0, C_PAN), -420}, {chP(1, C_PAN), 420}, {chP(2, C_PAN), -150}, {chP(3, C_PAN), 150},
        {chP(0, C_LSPEED), 230}, {chP(1, C_CHAIN), CM_LFO}, {chP(1, C_LSPEED), 330}, {chP(2, C_CHAIN), CM_LFO},
        {chP(2, C_LSPEED), 660}, {chP(3, C_CHAIN), CM_LFO}, {chP(3, C_LSPEED), 1000},
        {chP(0, C_FLFO), 380}, {chP(1, C_FLFO), 380}, {chP(2, C_FLFO), 300}, {chP(3, C_FLFO), 380},
        {chP(0, C_CUT), 420}, {chP(1, C_CUT), 430}, {chP(2, C_CUT), 520}, {chP(3, C_CUT), 410},
        {chP(0, C_RES), 300}, {chP(1, C_RES), 280}, {chP(2, C_RES), 200}, {chP(3, C_RES), 310},
        {chP(0, C_FEG), 120}, {chP(1, C_FEG), 120}, {chP(2, C_FEG), 90}, {chP(3, C_FEG), 120},
        {chP(0, C_ATT), 660}, {chP(1, C_ATT), 640}, {chP(2, C_ATT), 680}, {chP(3, C_ATT), 650},
        {chP(0, C_DEC), 700}, {chP(1, C_DEC), 700}, {chP(2, C_DEC), 700}, {chP(3, C_DEC), 700},
        {chP(0, C_SUS), 820}, {chP(1, C_SUS), 820}, {chP(2, C_SUS), 820}, {chP(3, C_SUS), 820},
        {chP(0, C_REL), 690}, {chP(1, C_REL), 700}, {chP(2, C_REL), 680}, {chP(3, C_REL), 710},
        {chP(0, C_VOL), 760}, {chP(1, C_VOL), 760}, {chP(2, C_VOL), 780}, {chP(3, C_VOL), 760}}));
    /* SIGNATURE 3, the bass: MONO 1, the four channels stacked as the manual suggests - a deep filtered saw for the
       floor, a pulse a few cents off with a resonant edge, a hard-synced voice with a short envelope for the bite, a
       sine under it all an octave down; legato with a touch of glide */
    v.push_back(make("SIG Stammtisch Bass", {
        {P_PLAYMODE, PM_M1},
        {chP(0, C_WAVE), W_SAW}, {chP(0, C_OCT), O_16}, {chP(0, C_CUT), 360}, {chP(0, C_RES), 220}, {chP(0, C_FEG), 300},
        {chP(0, C_DEC), 380}, {chP(0, C_SUS), 520}, {chP(0, C_REL), 220}, {chP(0, C_VOL), 820}, {chP(0, C_PAN), -60},
        {chP(1, C_WAVE), W_SQUARE}, {chP(1, C_OCT), O_16}, {chP(1, C_TUNE), 5}, {chP(1, C_CUT), 400}, {chP(1, C_RES), 420},
        {chP(1, C_FEG), 270}, {chP(1, C_DEC), 330}, {chP(1, C_SUS), 420}, {chP(1, C_REL), 220}, {chP(1, C_VOL), 640}, {chP(1, C_PAN), 60},
        {chP(2, C_WAVE), W_SAW}, {chP(2, C_OCT), O_8}, {chP(2, C_CHAIN), CM_VCO}, {chP(2, C_TUNE), 300}, {chP(2, C_VEG), 160},
        {chP(2, C_CUT), 520}, {chP(2, C_RES), 150}, {chP(2, C_FEG), 220}, {chP(2, C_ATT), 0}, {chP(2, C_DEC), 300},
        {chP(2, C_SUS), 0}, {chP(2, C_REL), 180}, {chP(2, C_VOL), 520},
        {chP(3, C_WAVE), W_SINE}, {chP(3, C_OCT), O_32}, {chP(3, C_CUT), 820}, {chP(3, C_RES), 0}, {chP(3, C_FEG), 0},
        {chP(3, C_DEC), 500}, {chP(3, C_SUS), 900}, {chP(3, C_REL), 220}, {chP(3, C_VOL), 560},
        {editP(0, E_LEGATO), 1}, {editP(1, E_LEGATO), 1}, {editP(3, E_LEGATO), 1},
        {chP(0, C_GLIDE), 160}, {chP(1, C_GLIDE), 160}, {chP(3, C_GLIDE), 160},
        {editP(0, E_AUTOGLIDE), 1}, {editP(1, E_AUTOGLIDE), 1}, {editP(3, E_AUTOGLIDE), 1}}));
    for (auto &p : v) upgradeProgram(p, 1);   /* (made with the first knob curves: the same sound on the measured ones) */
    return v;
}
const std::vector<Program> &all()
{
    static const std::vector<Program> v = build();
    return v;
}
} // namespace
const int NFACTORY = (int)all().size();
const Program *const FACTORY = all().data();
} // namespace dk
