/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DOPPELKOPF) */
#include "Engine.h"
#include "Finish.h"
#include "swtd_vcm.h"
#include <algorithm>
#include <cstring>
#include <vector>

namespace dk
{
namespace
{
constexpr int OS = 2, BLOCK = 16;
inline float knob(const Program &p, int i) { return (float)p.p[i] * 0.001f; }          /* 0..1 */
inline float bip(const Program &p, int i) { return (float)p.p[i] * 0.002f; }           /* -1..1 */
inline float curve(float a) { return a * std::fabs(a); }                                /* fine near the middle */
inline float fastHz(float semi) { return 440.0f * fexp2((semi - 69.0f) * (1.0f / 12.0f)); }

/* the twelve sequences of SELECT 5-16: sixteen steps of sixteenths, semitones over C3, R a rest */
constexpr int REST = -100;
const int SEQ[12][16] = {
    {0, 0, 12, 0, 0, 12, 0, 12, 0, 0, 12, 0, 10, 12, 7, 12},
    {0, 3, 7, 12, 15, 12, 7, 3, 0, 3, 7, 12, 15, 12, 7, 3},
    {0, REST, 0, REST, 0, REST, 0, 7, 0, REST, 0, REST, 0, REST, 10, 12},
    {0, 7, 12, 7, 0, 7, 12, 19, 0, 7, 12, 7, 5, 7, 10, 12},
    {12, REST, 10, REST, 7, REST, 5, REST, 3, REST, 5, REST, 7, REST, 10, REST},
    {0, 12, 24, 12, 0, 12, 24, 12, -2, 10, 22, 10, -2, 10, 22, 10},
    {0, 0, 0, 3, 0, 0, 5, 0, 0, 0, 0, 3, 0, 7, 5, 3},
    {0, REST, REST, 0, REST, REST, 0, REST, 3, REST, REST, 3, REST, REST, 5, REST},
    {24, 19, 15, 12, 7, 3, 0, 3, 7, 12, 15, 19, 24, 19, 15, 12},
    {0, 5, 7, 0, 5, 7, 10, 12, 0, 5, 7, 0, 5, 7, 3, 2},
    {0, REST, 12, REST, 0, 12, REST, 0, REST, 12, 0, REST, 12, REST, 0, 12},
    {0, 7, 3, 10, 7, 15, 12, 19, 15, 22, 19, 24, 19, 15, 12, 7},
};
/* LFO clock divisions: cycles a quarter note (whole, 1/2, 1/4, 1/4T, 1/8, 1/8T, 1/16, 1/32) */
const float DIV[8] = {0.25f, 0.5f, 1.0f, 1.5f, 2.0f, 3.0f, 4.0f, 8.0f};

/* ------------------------------------------------------------------ the VCO --- */
/* A naive waveform made band-limited at its corners (a two-sample BLEP for the jumps, BLAMP for the triangle's
 * kinks); the output a sample late, so the correction before a corner can still land. Hard sync at a fraction of the
 * sample from the channel before. */
struct Vco {
    float ph = 0.0f, held = 0.0f;
    void clear() { ph = 0.0f; held = 0.0f; }
    static inline float val(int w, float p, float pw)
    {
        switch (w) {
        case W_SINE: return sinTurn(p);
        case W_TRI: return p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p;
        case W_SQUARE: return p < pw ? 1.0f : -1.0f;
        default: return 1.0f - 2.0f * p;                                   /* the sawtooth, falling */
        }
    }
    static inline float slope(int w, float p, float inc)
    {
        if (w == W_TRI) return p < 0.5f ? 4.0f * inc : -4.0f * inc;
        if (w == W_SAW) return -2.0f * inc;
        return 0.0f;
    }
    float cur = 0.0f;
    inline void step(float J, float f) { held += J * (1.0f - f) * (1.0f - f) * 0.5f; cur -= J * f * f * 0.5f; }
    inline void kink(float K, float f) { held += K * (1.0f - f) * (1.0f - f) * (1.0f - f) * (1.0f / 6.0f); cur += K * f * f * f * (1.0f / 6.0f); }
    /* the corners inside a stretch of phase a..b (no wrap), starting at time t0 of the sample */
    inline void edges(int w, float a, float b, float t0, float inc, float pw)
    {
        if (w == W_SQUARE) {
            if (pw > 0.0f && pw < 1.0f && a < pw && b >= pw) step(-2.0f, t0 + (pw - a) / inc);
        } else if (w == W_TRI) {
            if (a < 0.5f && b >= 0.5f) kink(-8.0f * inc, t0 + (0.5f - a) / inc);
        }
    }
    /* sync: the master wrapped at this fraction (-1: not). wrapped / wrapF: this one's own wrap (for the next) */
    inline float tick(int w, float inc, float pw, float syncF, bool &wrapped, float &wrapF)
    {
        cur = 0.0f;
        wrapped = false;
        float p = ph, t = 0.0f;
        const float tEnd = syncF >= 0.0f ? syncF : 1.0f;
        for (int guard = 0; guard < 4; guard++) {
            float pn = p + inc * (tEnd - t);
            if (pn >= 1.0f) {
                float tw = t + (1.0f - p) / inc;
                edges(w, p, 1.0f, t, inc, pw);
                if (w == W_SAW) step(2.0f, tw);
                else if (w == W_SQUARE) { float J = val(w, 0.0f, pw) - val(w, 0.99999f, pw); if (J != 0.0f) step(J, tw); }
                else if (w == W_TRI) kink(8.0f * inc, tw);
                wrapped = true;
                wrapF = tw;
                p = 0.0f;
                t = tw;
                continue;
            }
            edges(w, p, pn, t, inc, pw);
            p = pn;
            t = tEnd;
            break;
        }
        if (syncF >= 0.0f) {
            float J = val(w, 0.0f, pw) - val(w, p, pw);
            if (J != 0.0f) step(J, syncF);
            float K = slope(w, 0.0f, inc) - slope(w, p, inc);
            if (K != 0.0f) kink(K, syncF);
            wrapped = true;
            wrapF = syncF;
            float pn = inc * (1.0f - syncF);
            edges(w, 0.0f, pn, syncF, inc, pw);
            p = pn;
        }
        ph = p;
        float out = held;
        held = val(w, p, pw) + cur;
        return out;
    }
};

/* ------------------------------------------------------------------ the VCF --- */
/* four one-poles (trapezoidal) in a loop with a saturating input: the 24 dB ladder. The resonance's feedback from the
 * last stage, one sample late at twice the rate */
static const float LADDER_DRIVE = 0.4f, VCA_DRIVE = 0.45f;
struct Ladder {
    float s[4] = {}, y = 0.0f;
    void clear() { std::memset(s, 0, sizeof s); y = 0.0f; }
    inline float run(float x, float G, float k)
    {
        float in = softT(x - k * y);
        for (int i = 0; i < 4; i++) {
            float v = (in - s[i]) * G;
            float o = v + s[i];
            s[i] = flushDn(o + v);
            in = i < 3 ? softT(o * 1.05f) * (1.0f / 1.05f) : o;
        }
        y = in;
        return y;
    }
};

struct Chan {
    /* the note */
    bool gate = false, glideNow = false;
    int note = 60, noteCh = 1;
    float vel = 1.0f, pitch = 60.0f;          /* (the gliding pitch, semitones) */
    /* the envelopes */
    float env = 0.0f, genv = 0.0f;
    int stage = 0;                             /* 0 idle, 1 attack, 2 decay/sustain, 3 release */
    float aK = 0.01f, dK = 0.001f, rK = 0.001f, sus = 0.7f, glK = 1.0f;
    /* the LFO */
    float lph = 0.0f, lval = 0.0f, lsh = 0.0f, lhz = 1.0f;
    int ldiv = 2;
    /* the sound */
    Vco vco;
    Ladder lp;
    HalfBand hb;
    float nlp = 0.0f, out = 0.0f;              /* (the noise's softening; the last output: FM for the next) */
    bool wrapped = false;
    float wrapF = 0.0f;
    float dcX = 0.0f, dcY = 0.0f;
    /* smoothed controls */
    float cutSm = 80.0f, resSm = 0.0f, volSm = 0.0f, panSm = 0.0f;
    float kc[2] = {-1.0f, 0.0f}, kr1 = 0.0f;   /* CUTOFF (two stages) and RESONANCE's first stage: no stairs */
    /* analog: the drift (cents), where it heads */
    float drift = 0.0f, driftT = 0.0f;
    int driftN = 0;
    uint32_t rng = 1;
    bool active = false;
};

/* the state of the channels that share a MIDI channel */
struct Group {
    int stack[16] = {}, n = 0;                 /* the held keys, oldest first */
    bool susp[128] = {};                       /* (released under the sustain pedal) */
    bool sus = false;
    int rot = 0;
    int unitNote[NCH] = {-1, -1, -1, -1};
    uint32_t unitAge[NCH] = {};
    uint32_t clock = 0;
};
struct MidiState {
    float bend = 0.0f, mod = 0.0f, at = 0.0f, cc74 = 0.5f;
};
struct Seq {
    bool on = false;
    int sel = 5, step = 0, playing = -1;
    double pos = 0.0;                          /* (in sixteenths) */
};
} // namespace

struct Engine::Impl {
    Chan ch[NCH];
    Group grp[17];
    MidiState mid[17];
    Seq seq[NCH];
    int trigNote[NCH] = {-1, -1, -1, -1};
    swtd_vcm_card_t vcm[NCH];
    Finish finish;
    double hostPpq = 0.0, hostBpm = 120.0;
    bool hostPlaying = false;
    float clockPh = 0.0f;
    float refPh = 0.0f;                        /* (the 440 Hz reference) */
    float srOS = 88200.0f;
    int quiet = 0;
    uint32_t rng = 12345u;
    /* the output's guard */
    float dcX[2] = {}, dcY[2] = {}, lim = 1.0f, hfLp[2] = {}, hfEnv = 0.0f, meter = 0.0f;
    std::vector<float> chBuf[NCH];
};

Engine::Engine()
{
    programInit(prog);
    d = new Impl();
    for (int c = 0; c < NCH; c++) d->ch[c].rng = 0x9E3779B9u * (uint32_t)(c + 1);
    setVcm(0.5f);
}
Engine::~Engine() { delete d; }

void Engine::prepare(double s)
{
    sr = (float)s;
    d->srOS = sr * (float)OS;
    d->finish.prepare(s);
    for (auto &b : d->chBuf) b.assign(4096, 0.0f);
    panic();
}

void Engine::setVcm(float amount)
{
    swtd_vcm_make(d->vcm, NCH, 1, swtd_vcm_seed("doppelkopf"), amount);
}

void Engine::setProgram(const Program &p)
{
    bool regroup = false;
    for (int i = 0; i < NPARAM; i++)
        if (p.p[i] != prog.p[i] && (i == P_PLAYMODE || (i < P_CH_END && (i - P_CH1) % C_N == C_MIDI))) regroup = true;
    prog = p;
    if (regroup) allOff();
}

void Engine::setParam(int p, int v)
{
    if (p < 0 || p >= NPARAM || prog.p[p] == v) return;
    prog.p[p] = (int16_t)v;
    if (p == P_PLAYMODE || (p < P_CH_END && (p - P_CH1) % C_N == C_MIDI)) allOff();
    if (p == P_SELECT)
        for (int c = 0; c < NCH; c++)
            if (d->seq[c].on) trig(c, true);       /* (a sequence stops when SELECT moves) */
}

/* =============================================================== playing the channels === */
namespace
{
struct Units {
    int n = 0;
    int mask[NCH] = {};
};
} // namespace

/* the first channel in a unit's set (portable: no compiler built-ins, MSVC has none of GCC's) */
static int firstCh(int mask)
{
    for (int c = 0; c < NCH; c++)
        if (mask & (1 << c)) return c;
    return 0;
}
static int midiOf(const Program &p, int c) { return p.p[chP(c, C_MIDI)]; }
static bool duo(const Program &p) { return p.p[P_PLAYMODE] == PM_D1 || p.p[P_PLAYMODE] == PM_D2; }

/* the units a MIDI channel plays: what one note sounds on (one channel, a pair, all of them) */
static Units unitsOf(const Program &p, int m, bool &rotate, bool &poly, bool &mono)
{
    Units u;
    rotate = poly = mono = false;
    const int pm = p.p[P_PLAYMODE];
    if (duo(p)) {
        if (m != midiOf(p, 0)) return u;
        u.n = 2;
        u.mask[0] = 3;
        u.mask[1] = 12;
        rotate = pm == PM_D1;
        poly = pm == PM_D2;
        return u;
    }
    int all = 0, cnt = 0;
    for (int c = 0; c < NCH; c++)
        if (midiOf(p, c) == m) { all |= 1 << c; cnt++; }
    if (!cnt) return u;
    if (cnt == 1 || pm == PM_M1) {
        u.n = 1;
        u.mask[0] = all;
        mono = true;
        return u;
    }
    for (int c = 0; c < NCH; c++)
        if (all & (1 << c)) u.mask[u.n++] = 1 << c;
    rotate = pm == PM_M2;
    poly = pm == PM_P1 || pm == PM_P2;
    return u;
}

static void play(Engine::Impl &D, const Program &P, int c, int note, float vel, int noteCh)
{
    Chan &h = D.ch[c];
    const bool was = h.gate;
    h.gate = true;
    h.note = note;
    h.vel = vel;
    h.noteCh = noteCh;
    h.glideNow = P.p[editP(c, E_AUTOGLIDE)] ? was : true;
    if (!was && !h.active) h.pitch = (float)note;                       /* (from silence: no glide from long ago) */
    if (!was || !P.p[editP(c, E_LEGATO)]) h.stage = 1;
}
static void release(Engine::Impl &D, int c)
{
    Chan &h = D.ch[c];
    h.gate = false;
    if (h.stage) h.stage = 3;
}
static void playUnit(Engine::Impl &D, const Program &P, int mask, int note, float vel, int noteCh)
{
    for (int c = 0; c < NCH; c++)
        if (mask & (1 << c)) play(D, P, c, note, vel, noteCh);
}
static void releaseUnit(Engine::Impl &D, int mask)
{
    for (int c = 0; c < NCH; c++)
        if (mask & (1 << c)) release(D, c);
}

static void routeOn(Engine::Impl &D, const Program &P, int m, int note, float vel, int noteCh)
{
    bool rotate, poly, mono;
    Units u = unitsOf(P, m, rotate, poly, mono);
    if (!u.n) return;
    Group &g = D.grp[m];
    g.susp[note & 127] = false;
    /* the key on the stack (once) */
    for (int i = 0; i < g.n; i++)
        if (g.stack[i] == note) { std::memmove(g.stack + i, g.stack + i + 1, sizeof(int) * (size_t)(g.n - 1 - i)); g.n--; break; }
    if (g.n == 16) { std::memmove(g.stack, g.stack + 1, sizeof(int) * 15); g.n--; }
    g.stack[g.n++] = note;
    g.clock++;
    if (mono) {
        g.unitNote[0] = note;
        playUnit(D, P, u.mask[0], note, vel, noteCh);
        return;
    }
    if (rotate) {
        int k = g.rot % u.n;
        g.rot = (g.rot + 1) % u.n;
        g.unitNote[k] = note;
        g.unitAge[k] = g.clock;
        playUnit(D, P, u.mask[k], note, vel, noteCh);
        return;
    }
    /* poly: the next free unit, else the one playing longest */
    int k = -1;
    for (int i = 0; i < u.n; i++) {
        int j = (g.rot + i) % u.n;
        int c0 = firstCh(u.mask[j]);
        if (g.unitNote[j] < 0 && !D.ch[c0].gate) { k = j; break; }
    }
    if (k < 0) {
        uint32_t best = 0xffffffffu;
        for (int j = 0; j < u.n; j++)
            if (g.unitAge[j] < best) { best = g.unitAge[j]; k = j; }
    }
    g.rot = (k + 1) % u.n;
    g.unitNote[k] = note;
    g.unitAge[k] = g.clock;
    playUnit(D, P, u.mask[k], note, vel, noteCh);
}

static void routeOff(Engine::Impl &D, const Program &P, int m, int note, bool force)
{
    bool rotate, poly, mono;
    Units u = unitsOf(P, m, rotate, poly, mono);
    Group &g = D.grp[m];
    if (g.sus && !force) { g.susp[note & 127] = true; return; }
    for (int i = 0; i < g.n; i++)
        if (g.stack[i] == note) { std::memmove(g.stack + i, g.stack + i + 1, sizeof(int) * (size_t)(g.n - 1 - i)); g.n--; break; }
    if (!u.n) return;
    if (mono) {
        if (g.unitNote[0] != note) return;
        if (g.n > 0) {                                                    /* back to the key still held */
            int back = g.stack[g.n - 1];
            g.unitNote[0] = back;
            int c0 = firstCh(u.mask[0]);
            playUnit(D, P, u.mask[0], back, D.ch[c0].vel, D.ch[c0].noteCh);
        } else {
            g.unitNote[0] = -1;
            releaseUnit(D, u.mask[0]);
        }
        return;
    }
    for (int j = 0; j < u.n; j++) {
        if (g.unitNote[j] != note) continue;
        g.unitNote[j] = -1;
        /* POLY 1: a held key that lost its voice gets it back */
        if (poly && P.p[P_PLAYMODE] == PM_P1) {
            for (int i = g.n - 1; i >= 0; i--) {
                bool sounding = false;
                for (int q = 0; q < u.n; q++) sounding |= g.unitNote[q] == g.stack[i];
                if (!sounding) {
                    int c0 = firstCh(u.mask[j]);
                    g.unitNote[j] = g.stack[i];
                    g.unitAge[j] = ++g.clock;
                    playUnit(D, P, u.mask[j], g.stack[i], D.ch[c0].vel, D.ch[c0].noteCh);
                    break;
                }
            }
            if (g.unitNote[j] >= 0) continue;
        }
        releaseUnit(D, u.mask[j]);
    }
}

static int groupKey(const Program &P, int midiCh, bool mpe)
{
    if (mpe) return midiOf(P, 0);              /* (MPE: the lower zone; every note to channel 1's group) */
    return midiCh;
}

void Engine::noteOn(int c, int note, float vel)
{
    if (c < 1 || c > 16) c = 1;
    if (vel <= 0.0f) { noteOff(c, note); return; }
    routeOn(*d, prog, groupKey(prog, c, mpe), note, vel, c);
}
void Engine::noteOff(int c, int note)
{
    if (c < 1 || c > 16) c = 1;
    routeOff(*d, prog, groupKey(prog, c, mpe), note, false);
}
void Engine::bend(int c, float v) { if (c >= 1 && c <= 16) d->mid[c].bend = v; }
void Engine::modWheel(int c, float v) { if (c >= 1 && c <= 16) d->mid[c].mod = v; }
void Engine::pressure(int c, float v) { if (c >= 1 && c <= 16) d->mid[c].at = v; }
void Engine::cutoffCC(int c, float v) { if (c >= 1 && c <= 16) d->mid[c].cc74 = v; }
void Engine::sustain(int c, bool on)
{
    if (c < 1 || c > 16) return;
    int k = groupKey(prog, c, mpe);
    Group &g = d->grp[k];
    g.sus = on;
    if (!on)
        for (int n = 0; n < 128; n++)
            if (g.susp[n]) { g.susp[n] = false; routeOff(*d, prog, k, n, true); }
}
void Engine::allOff()
{
    for (auto &g : d->grp) { g.n = 0; std::memset(g.susp, 0, sizeof g.susp); for (auto &u : g.unitNote) u = -1; }
    for (int c = 0; c < NCH; c++) release(*d, c);
    for (auto &q : d->seq) { q.on = false; q.playing = -1; }
    for (auto &t : d->trigNote) t = -1;
}
void Engine::panic()
{
    allOff();
    for (auto &h : d->ch) {
        h.env = h.genv = 0.0f;
        h.stage = 0;
        h.lp.clear();
        h.vco.clear();
        h.hb = HalfBand();
        h.out = 0.0f;
        h.active = false;
    }
    for (auto &m : d->mid) m = MidiState();
    d->lim = 1.0f;
    d->hfEnv = 0.0f;
    d->finish.clear();
    for (int c = 0; c < 2; c++) d->dcX[c] = d->dcY[c] = d->hfLp[c] = 0.0f;
}

void Engine::host(bool playing, double ppq, double bpm)
{
    d->hostPlaying = playing;
    d->hostPpq = ppq;
    if (bpm > 20.0 && bpm < 999.0) d->hostBpm = bpm;
}

/* TRIG: SELECT 1-4 a note while held (C2, C3, C4, C5), 5-16 a sequence started and stopped */
void Engine::trig(int c, bool down)
{
    if (c < 0 || c >= NCH) return;
    if (prog.p[P_TRIGSW] == TS_LOCK) return;
    const int sel = prog.p[P_SELECT];
    const int m = duo(prog) ? midiOf(prog, 0) : midiOf(prog, c);
    if (sel <= 4) {
        if (down) {
            d->trigNote[c] = 24 + 12 * sel;
            routeOn(*d, prog, m, d->trigNote[c], 0.85f, m);
        } else if (d->trigNote[c] >= 0) {
            routeOff(*d, prog, m, d->trigNote[c], true);
            d->trigNote[c] = -1;
        }
        return;
    }
    if (!down) return;
    Seq &q = d->seq[c];
    if (q.on) {
        q.on = false;
        if (q.playing >= 0) routeOff(*d, prog, m, q.playing, true);
        q.playing = -1;
    } else {
        q.on = true;
        q.sel = sel;
        q.step = 0;
        q.pos = 0.0;
        q.playing = -1;
    }
}

/* ======================================================================= the sound === */
void Engine::render(const float *inL, const float *inR, float *L, float *R, int n, float *const *chOut)
{
    Impl &D = *d;
    const Program &P = prog;
    const float srOS = D.srOS;
    const bool ref440 = P.p[P_TRIGSW] == TS_440;
    const double bpm = P.p[P_INTCLOCK] ? (double)P.p[P_TEMPO] : D.hostBpm;
    const float mtune = bip(P, P_MTUNE);                              /* +-1 semitone */
    const bool hot = P.p[P_HOTNOISE] != 0;
    const float bendRange = (float)P.p[P_BENDRANGE];
    if ((int)D.chBuf[0].size() < n)
        for (auto &b : D.chBuf) b.assign((size_t)n, 0.0f);

    /* the sequences: their steps over this block */
    for (int c = 0; c < NCH; c++) {
        Seq &q = D.seq[c];
        seqShow[c] = q.on;
        if (!q.on) continue;
        const int m = duo(P) ? midiOf(P, 0) : midiOf(P, c);
        const double sixteenths = bpm / 60.0 * 4.0 * (double)n / (double)sr;
        double before = q.pos;
        q.pos += sixteenths;
        /* the gate: just over half a step */
        if (q.playing >= 0 && std::fmod(q.pos, 1.0) >= 0.55 && std::fmod(before, 1.0) < 0.55) {
            routeOff(D, P, m, q.playing, true);
            q.playing = -1;
        }
        if (std::floor(q.pos) > std::floor(before) || before == 0.0) {
            if (q.playing >= 0) { routeOff(D, P, m, q.playing, true); q.playing = -1; }
            int s = q.step % 16, v = SEQ[(q.sel - 5) % 12][s];
            q.step = (q.step + 1) % 16;
            if (v != REST) {
                q.playing = 48 + v;
                routeOn(D, P, m, q.playing, s % 4 == 0 ? 0.95f : 0.75f, m);
            }
        }
    }

    /* the clock's light: a quarter note */
    {
        bool any = false;
        for (int c = 0; c < NCH; c++) any |= P.p[editP(c, E_LFOSYNC)] != 0;
        D.clockPh += (float)(bpm / 60.0 * (double)n / (double)sr);
        D.clockPh -= std::floor(D.clockPh);
        clockShow = any && D.clockPh < 0.2f;
    }

    bool anyActive = false;
    int keys = 0, lowest = 128;
    for (int c = 0; c < NCH; c++) {
        Chan &h = D.ch[c];
        h.active = h.gate || h.stage != 0 || h.genv > 1e-5f || P.p[chP(c, C_VMODE)] == VM_ON;
        anyActive |= h.active;
        if (h.gate) { keys++; lowest = std::min(lowest, h.note); }
    }
    keysShow = keys;
    if (!anyActive && !ref440 && D.quiet > (int)sr) {
        std::fill(L, L + n, 0.0f);
        std::fill(R, R + n, 0.0f);
        if (chOut)
            for (int c = 0; c < NCH; c++)
                if (chOut[c]) std::fill(chOut[c], chOut[c] + n, 0.0f);
        /* the LFOs keep their pace (the lights) */
        for (int c = 0; c < NCH; c++) { envShow[c] = 0.0f; gateShow[c] = false; }
        meterLvl = D.meter *= 0.5f;
        return;
    }
    D.quiet = anyActive || ref440 ? 0 : D.quiet + n;

    std::fill(L, L + n, 0.0f);
    std::fill(R, R + n, 0.0f);

    for (int at = 0; at < n; at += BLOCK) {
        const int m = std::min(BLOCK, n - at);
        /* ---- the control rate: coefficients, the LFOs' pace */
        float lfoInc[NCH], panL[NCH], panR[NCH];
        const float sk = 1.0f - std::exp(-1.0f / (0.008f * sr)), sk2 = 1.0f - std::exp(-1.0f / (0.012f * sr));
        for (int c = 0; c < NCH; c++) {
            Chan &h = D.ch[c];
            const auto &cd = D.vcm[c];
            auto tk = [&](int f) { return knob(P, chP(c, f)); };
            /* the EG's times as measured on the hardware (attack at half about 1.3 s, full about 3.8 s; decay and release
             * at half about 3 s, full far beyond 30 s - an analog EG's long tail) */
            const float kA = tk(C_ATT);
            const float tA = egAttack(kA) * cd.env;
            const float tD = egDecay(tk(C_DEC)) * cd.env;
            const float tR = egRelease(tk(C_REL)) * cd.env;
            h.aK = 1.0f - std::exp(-1.466f / (tA * sr));
            h.dK = 1.0f - std::exp(-3.0f / (tD * sr));
            h.rK = 1.0f - std::exp(-3.0f / (tR * sr));
            h.sus = tk(C_SUS);
            const float gl = tk(C_GLIDE);
            h.glK = gl <= 0.001f ? 1.0f : 1.0f - std::exp(-1.0f / (0.0012f * std::pow(3000.0f, gl) * sr));
            /* the LFO's rate: free (0.05-250 Hz) or the clock's division (the change at the end of a cycle) */
            if (P.p[editP(c, E_LFOSYNC)]) {
                int dv = std::min(7, (int)(tk(C_LSPEED) * 8.0f));
                if (h.lph < 0.02f) h.ldiv = dv;
                h.lhz = (float)(bpm / 60.0) * DIV[h.ldiv];
            } else
                h.lhz = 0.05f * std::pow(5000.0f, tk(C_LSPEED));
            lfoInc[c] = h.lhz / sr;
            const float th = (h.panSm + 1.0f) * 0.25f * PI;
            panL[c] = std::cos(th);
            panR[c] = std::sin(th);
        }

        for (int i = 0; i < m; i++) {
            const int si = at + i;
            const float ext = inL && inR ? 0.5f * (inL[si] + inR[si]) : inL ? inL[si] : 0.0f;
            float sumL = 0.0f, sumR = 0.0f;
            float prevOS[OS] = {0.0f, 0.0f};                          /* (the channel before: its output, for FM) */
            bool prevWrap[OS] = {false, false};
            float prevWrapF[OS] = {0.0f, 0.0f};
            float prevLph = 0.0f, prevLhz = 1.0f;
            for (int c = 0; c < NCH; c++) {
                Chan &h = D.ch[c];
                const auto &cd = D.vcm[c];
                auto tk = [&](int f) { return knob(P, chP(c, f)); };
                auto tb = [&](int f) { return bip(P, chP(c, f)); };
                const int chain = c > 0 ? (int)P.p[chP(c, C_CHAIN)] : (int)CM_OFF;
                /* -- the LFO (synced to the one before: its pace, a phase 0-180 behind) */
                float lph;
                if (chain == CM_LFO) {
                    h.lhz = prevLhz;
                    float np = prevLph + tk(C_LSPEED) * 0.5f;
                    np -= std::floor(np);
                    if (np < h.lph && P.p[chP(c, C_LWAVE)] == LW_SH) h.lsh = rndF(h.rng);
                    h.lph = np;
                    lph = np;
                } else {
                    float inc = lfoInc[c];
                    if (P.p[editP(c, E_LFOSYNC)] && D.hostPlaying) {     /* (locked to the host's bar) */
                        double cyc = D.hostPpq * (double)DIV[h.ldiv] + (double)si / (double)sr * (double)h.lhz;
                        float np = (float)(cyc - std::floor(cyc));
                        if (np < h.lph && P.p[chP(c, C_LWAVE)] == LW_SH) h.lsh = rndF(h.rng);
                        h.lph = np;
                    } else {
                        h.lph += inc;
                        if (h.lph >= 1.0f) {
                            h.lph -= 1.0f;
                            if (P.p[chP(c, C_LWAVE)] == LW_SH) h.lsh = rndF(h.rng);
                        }
                    }
                    lph = h.lph;
                }
                prevLph = lph;
                prevLhz = h.lhz;
                {
                    int lw = P.p[chP(c, C_LWAVE)];
                    if (lw == LW_SINE) h.lval = sinTurn(lph);
                    else if (lw == LW_SH) h.lval = h.lsh;
                    else if (P.p[editP(c, E_LFOSQ)]) h.lval = lph < 0.5f ? 1.0f : -1.0f;
                    else h.lval = 1.0f - 2.0f * lph;
                }
                /* -- the envelopes */
                switch (h.stage) {
                case 1:
                    h.env += (1.3f - h.env) * h.aK;
                    if (h.env >= 1.0f) { h.env = 1.0f; h.stage = 2; }
                    break;
                case 2: h.env += (h.sus - h.env) * h.dK; break;
                case 3:
                    h.env += (0.0f - h.env) * h.rK;
                    if (h.env < 1e-5f) { h.env = 0.0f; h.stage = 0; }
                    break;
                default: break;
                }
                h.genv += ((h.gate ? 1.0f : 0.0f) - h.genv) * (h.gate ? 0.03f : 0.012f) * (44100.0f / sr);
                if (h.genv < 1e-6f) h.genv = 0.0f;
                const int vmode = P.p[chP(c, C_VMODE)];
                const float velK = P.p[editP(c, E_VELVCA)] ? 0.25f + 0.75f * h.vel : 1.0f;
                float amp = vmode == VM_ON ? 1.0f : vmode == VM_GATE ? h.genv * velK : h.env * velK;
                /* the smoothed controls */
                h.volSm += (tk(C_VOL) - h.volSm) * sk;
                h.panSm += (tb(C_PAN) - h.panSm) * sk;
                h.kr1 += (tk(C_RES) - h.kr1) * sk2;
                h.resSm += (h.kr1 - h.resSm) * sk2;
                {   /* CUTOFF eased in two stages of 12 ms: a host's block-rate automation and the knob's steps glide */
                    float t = tk(C_CUT);
                    if (h.kc[0] < 0.0f) h.kc[0] = h.kc[1] = t;
                    h.kc[0] += (t - h.kc[0]) * sk2;
                    h.kc[1] += (h.kc[0] - h.kc[1]) * sk2;
                }
                /* the drift: a new aim now and then, a few cents, approached slowly */
                if (--h.driftN <= 0) { h.driftN = (int)(sr * (1.5f + 2.5f * (0.5f + 0.5f * rndF(h.rng)))); h.driftT = rndF(h.rng) * 1.0f; }   /* (measured: a cent at most) */
                h.drift += (h.driftT - h.drift) * (1.0f / (1.2f * sr));   /* (as OBERBUERGERMEISTER: slow, never a jitter) */

                if (!h.active || amp <= 0.0f) {
                    for (int k = 0; k < OS; k++) { prevOS[k] = 0.0f; prevWrap[k] = false; }
                    h.out = 0.0f;
                    D.chBuf[c][(size_t)si] = 0.0f;
                    if (h.active) h.hb.down(0.0f, 0.0f);
                    continue;
                }
                /* -- the pitch */
                const MidiState &ms = D.mid[duo(P) || mpe ? midiOf(P, 0) : midiOf(P, c)];
                const MidiState &mn = D.mid[h.noteCh];
                h.pitch += ((float)h.note - h.pitch) * (h.glideNow ? h.glK : 1.0f);
                const int oct = P.p[chP(c, C_OCT)];
                const float veg = curve(tb(C_VEG)) * 48.0f * h.env;
                const float vlfo = tb(C_VLFO);
                const float vib = vlfo < 0.0f ? curve(vlfo) * -24.0f * h.lval : 0.0f;
                const float pwmL = vlfo > 0.0f ? vlfo * 0.75f * h.lval : 0.0f;
                float bendS = P.p[editP(c, E_BEND)] ? ms.bend * bendRange : 0.0f;
                if (mpe && h.noteCh != midiOf(P, 0)) bendS += mn.bend * 48.0f;
                const float modW = P.p[editP(c, E_MODPWM)] ? ms.mod : 0.0f;
                float pw = 0.494f - modW * 0.42f + pwmL;   /* (a hair off the middle, as measured: its 2nd harmonic -35 dB) */
                pw = clampf(pw, 0.0f, 1.0f);
                float baseSemi;
                bool freeRun = oct == O_HI || oct == O_LO;
                if (freeRun)
                    baseSemi = (oct == O_HI ? 55.3f : -24.4f) + tb(C_TUNE) * 36.0f;   /* (about 200 Hz / 2 Hz, +-3 octaves) */
                else
                    baseSemi = h.pitch + (oct == O_4 ? 12.0f : oct == O_8 ? 0.0f : oct == O_16 ? -12.0f : -24.0f) + tb(C_TUNE) * 7.0f + bendS;
                baseSemi += mtune + swtd_vcm_cents(&cd, baseSemi) * 0.01f + h.drift * 0.01f + veg + vib;
                /* -- the cutoff */
                const float at = P.p[editP(c, E_ATVCF)] ? (mpe && h.noteCh != midiOf(P, 0) ? mn.at : ms.at) : 0.0f;
                const float slide = mpe && h.noteCh != midiOf(P, 0) ? mn.cc74 : ms.cc74;
                const float track = P.p[chP(c, C_TRACK)] * 0.5f;
                /* the CUTOFF knob's curve, measured on the hardware: closed up to about 30 %, the sweep between 35 and
                 * 75 %, wide open above (semitones at C4) */
                const float kq = h.kc[1];
                float cutT = cutoffSemi(kq) + cd.cutoff * 12.0f;
                cutT += ((float)h.note - 60.0f) * track + at * 36.0f + (slide - 0.5f) * 72.0f;
                cutT += tb(C_FEG) * (0.35f + 0.65f * std::fabs(tb(C_FEG))) * 84.0f * h.env;
                cutT += h.lval * tk(C_FLFO) * tk(C_FLFO) * 48.0f;
                h.cutSm += (cutT - h.cutSm) * 0.25f;                     /* (a hair of smoothing: no zipper) */
                const float r0 = clampf(h.resSm + cd.reso, 0.0f, 1.0f);
                /* the resonance as measured: no self-oscillation, and it costs level (-7 dB at half, about -12 dB full) */
                const float kRes = resoK(r0);
                const float comp = 1.0f;
                const float hotLv = hot ? 0.0022f * r0 * r0 : 0.0f;
                const float fm = c > 0 ? tb(C_FM) : 0.0f;
                const float fmV = fm < 0.0f ? fm * fm * 48.0f : 0.0f, fmF = fm > 0.0f ? fm * fm * 60.0f : 0.0f;
                const int wave = P.p[chP(c, C_WAVE)];
                float os[OS];
                for (int k = 0; k < OS; k++) {
                    float semi = baseSemi + fmV * prevOS[k];
                    float hz = freeRun ? clampf(fastHz(semi), 0.05f, srOS * 0.45f) : clampf(fastHz(semi), 2.0f, srOS * 0.45f);
                    float inc = hz / srOS;
                    float x;
                    if (wave == W_NOISE) {
                        h.nlp += (rndF(h.rng) - h.nlp) * 0.55f;
                        x = h.nlp * 1.1f;
                        h.wrapped = false;
                    } else if (wave == W_EXT) {
                        x = ext * 1.4f;
                        h.wrapped = false;
                    } else {
                        float syncF = chain == CM_VCO && prevWrap[k] ? prevWrapF[k] : -1.0f;
                        x = h.vco.tick(wave, inc, pw, syncF, h.wrapped, h.wrapF);
                        x *= wave == W_SQUARE ? 0.78f : wave == W_SAW ? 0.9f : 0.81f;
                        /* the hardware's sine and triangle are shaped, not pure: a trace of the 2nd harmonic
                         * (measured: sine -34 dB, triangle -30 dB under the fundamental) */
                        if (wave == W_SINE) x += 0.052f * (x * x - 0.33f) - 0.11f * x * x * x;
                        else if (wave == W_TRI) x += 0.075f * (x * x - 0.22f);
                    }
                    prevWrap[k] = h.wrapped;
                    prevWrapF[k] = h.wrapF;
                    /* the ladder */
                    float cs = h.cutSm + fmF * prevOS[k];
                    float fc = clampf(fastHz(cs), 10.0f, srOS * 0.36f);
                    float g = tanW(PI * fc / srOS), G = g / (1.0f + g);
                    /* (the ladder is driven gently: measured, the hardware's open filter stays clean, its saw near ideal) */
                    float in = x * 0.95f * LADDER_DRIVE + (hotLv > 0.0f ? rndF(D.rng) * hotLv : 0.0f);
                    /* near the top the loop's one-sample delay would ring by itself: less feedback there, the level kept */
                    const float top = clampf((fc / srOS - 0.10f) * 4.0f, 0.0f, 1.0f);
                    const float kE = kRes * (1.0f - 0.8f * top);
                    float y = h.lp.run(in, G, kE) * comp * ((1.0f + kE) / (1.0f + kRes)) * (1.0f / LADDER_DRIVE);
                    /* the VCA: soft at its top */
                    float o = amp * cd.level * y;
                    o = softT(o * VCA_DRIVE) * (1.0f / VCA_DRIVE);
                    os[k] = o;
                }
                for (int k = 0; k < OS; k++) prevOS[k] = os[k];
                float y = h.hb.down(os[0], os[1]);
                h.out = y;
                /* the channel's own output (no DC: a square's offset) */
                float yd = y - h.dcX + 0.9995f * h.dcY;
                h.dcX = y;
                h.dcY = flushDn(yd);
                const float vol = h.volSm * h.volSm * 1.3f;
                D.chBuf[c][(size_t)si] = yd * vol;
                /* PAN (the main outputs only) */
                sumL += yd * vol * panL[c];
                sumR += yd * vol * panR[c];
            }
            const float mv = knob(P, P_MVOL);
            const float mg = mv * mv * 1.3f;
            L[si] = sumL * mg;
            R[si] = sumR * mg;
            if (ref440) {                                                  /* the tuning reference: a digital 440 Hz */
                D.refPh += 440.0f / sr;
                D.refPh -= std::floor(D.refPh);
                float s = sinTurn(D.refPh) * 0.22f;
                L[si] += s;
                R[si] += s;
            }
        }
    }
    for (int c = 0; c < NCH; c++) {
        envShow[c] = P.p[chP(c, C_VMODE)] == VM_GATE ? D.ch[c].genv : D.ch[c].env;
        lfoShow[c] = 0.5f + 0.5f * D.ch[c].lval;
        gateShow[c] = D.ch[c].gate;
    }
    if (chOut)
        for (int c = 0; c < NCH; c++)
            if (chOut[c]) std::memcpy(chOut[c], D.chBuf[c].data(), sizeof(float) * (size_t)n);

    if (finishOn) {
        D.finish.setContext(keys, lowest);
        D.finish.process(L, R, n);
    }
    /* ---- the output's guard (no NaN, no DC, a limit at -3 dBFS, the shrill highs tamed) */
    for (int i = 0; i < n; i++) {
        float x[2] = {L[i], R[i]};
        if (!std::isfinite(x[0]) || !std::isfinite(x[1])) {
            panic();
            x[0] = x[1] = 0.0f;
        }
        for (int c = 0; c < 2; c++) {
            float y = x[c] - D.dcX[c] + 0.9995f * D.dcY[c];
            D.dcX[c] = x[c];
            D.dcY[c] = flushDn(y);
            x[c] = y;
        }
        const float a5 = 1.0f - std::exp(-2.0f * PI * 5000.0f / sr);
        float hiPk = 0.0f, lo[2], hi[2];
        for (int c = 0; c < 2; c++) {
            D.hfLp[c] += (x[c] - D.hfLp[c]) * a5;
            lo[c] = D.hfLp[c];
            hi[c] = x[c] - lo[c];
            hiPk = maxf(hiPk, std::fabs(hi[c]));
        }
        D.hfEnv = hiPk > D.hfEnv ? D.hfEnv + (hiPk - D.hfEnv) * 0.05f : D.hfEnv * 0.9997f;
        float hiG = D.hfEnv > 0.35f ? 0.35f / D.hfEnv : 1.0f;
        for (int c = 0; c < 2; c++) x[c] = lo[c] + hi[c] * hiG;
        const float ceil = 0.7079f;
        float pk = maxf(std::fabs(x[0]), std::fabs(x[1]));
        float want = pk * D.lim > ceil ? ceil / pk : 1.0f;
        D.lim = want < D.lim ? want : D.lim + (1.0f - D.lim) * 0.0004f;
        L[i] = clampf(x[0] * D.lim, -ceil, ceil);
        R[i] = clampf(x[1] * D.lim, -ceil, ceil);
        D.meter = maxf(D.meter * 0.9995f, pk);
    }
    meterLvl = D.meter;
}
} // namespace dk
