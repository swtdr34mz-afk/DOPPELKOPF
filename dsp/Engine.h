/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DOPPELKOPF) */
/* DOPPELKOPF's engine: four complete monophonic analog-style synthesizers side by side (a channel each: VCO, 24 dB
 * ladder low pass, ADSR, LFO, VCA), as the manual of the quad synth it is modelled on describes them, and the ways
 * they play together.
 *
 *   VCO         sine, triangle, square, sawtooth, noise or the plugin's audio input (EXT), 32' to 4' or HI / LO (free
 *               running, a wide-range modulator), glide (auto: legato only), EG and LFO to pitch, LFO or the mod wheel
 *               to the pulse width (narrow enough to vanish)
 *   chain       channels 2-4: SYNC to the channel before (the VCO hard-synced, or the LFO locked to its LFO with a phase
 *               of 0-180), FM from the channel before - its whole output (filter, VCA, envelope) into the pitch (left)
 *               or the cutoff (right)
 *   VCF         four saturating poles in a loop, self-oscillating past three o'clock, louder as the resonance rises
 *               (no bass lost), the hot noise rising with it; EG +-, LFO, key track 0/50/100, aftertouch
 *   EG          ADSR, snappy; LEGATO: no retrigger on overlapping notes
 *   LFO         saw down (or square), sine, sample & hold, 0.05-250 Hz or clock-synced (eight divisions, the change at
 *               the end of a cycle); the host's tempo or the internal clock's
 *   VCA         EG, GATE (an organ's envelope, click-free) or ON; velocity; PAN, VOLUME
 *   play        channels on the same MIDI channel play together: Mono 1 (unison), Mono 2 (one after another),
 *               Duo 1 / Duo 2 (1+2 and 3+4 as two-oscillator voices, alternating / duophonic), Poly 1 (held notes
 *               remembered), Poly 2; TRIG: a note or one of the twelve sequences; MPE
 *   analog      VCM (each channel its own fixed character), a slow drift, the console FINISH, the output's guard
 *
 * The oscillators and filters run at twice the rate. All calls from the audio thread. */
#pragma once
#include "Dsp.h"
#include "Params.h"

namespace dk
{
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
    Engine();
    ~Engine();
    void prepare(double sampleRate);
    void setProgram(const Program &p);
    const Program &program() const { return prog; }
    void setParam(int p, float v);
    void setVcm(float amount);
    void setFinish(bool on) { finishOn = on; }
    void setMpe(bool on) { mpe = on; }
    /* MIDI: ch 1..16 */
    void noteOn(int ch, int note, float vel);
    void noteOff(int ch, int note);
    void bend(int ch, float v);                  /* -1..1 */
    void modWheel(int ch, float v);              /* 0..1 */
    void pressure(int ch, float v);              /* 0..1 */
    void cutoffCC(int ch, float v);              /* CC 74, 0..1: the cutoff around its knob */
    void sustain(int ch, bool on);
    void allOff();
    void panic();
    /* the panel's TRIG buttons (c 0..3) */
    void trig(int c, bool down);
    /* the host's transport: tempo (and playing, its position in quarters) */
    void host(bool playing, double ppq, double bpm);
    /* chOut: four mono lines (each channel's own output, as the OUT jacks) or null */
    void render(const float *inL, const float *inR, float *L, float *R, int n, float *const *chOut = nullptr);
    /* for the panel's lights */
    float envLed(int c) const { return c >= 0 && c < NCH ? envShow[c] : 0.0f; }
    float lfoLed(int c) const { return c >= 0 && c < NCH ? lfoShow[c] : 0.0f; }
    bool gateLed(int c) const { return c >= 0 && c < NCH && gateShow[c]; }
    bool seqRunning(int c) const { return c >= 0 && c < NCH && seqShow[c]; }
    bool clockLed() const { return clockShow; }
    float meter() const { return meterLvl; }
    int keysDown() const { return keysShow; }
    struct Impl;

private:
    Live prog;
    float sr = 44100.0f;
    bool finishOn = true, mpe = false;
    float envShow[NCH] = {}, lfoShow[NCH] = {}, meterLvl = 0.0f;
    bool gateShow[NCH] = {}, seqShow[NCH] = {}, clockShow = false;
    int keysShow = 0;
    Impl *d = nullptr;
};
} // namespace dk
