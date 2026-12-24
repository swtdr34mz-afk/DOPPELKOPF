/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DOPPELKOPF) */
#include "PluginEditor.h"
#include "SwtdGesture.h"
#include "SwtdMidiLearn.h"
#include <cstdlib>
#include "SwtdPresets.h"
#include "PanelDialog.h"
#include "PatchFolderIO.h"
#include "WindowSize.h"
#include "BinaryData.h"
#include "../common/SwtdPicture.h"

using namespace rvui;
using namespace dk;
using Panel = DoppelkopfPanel;

namespace
{
constexpr float PI = 3.14159265f;
constexpr float LG = 1.0f;                      /* (the legends' print factor: one place for all of them) */
/* the frame: the channel strips' left and right, their tops; the programming section's middle */
constexpr float FX0 = 34, FX1 = 1480, ROW0 = 108, ROWH = 282, PX = 1610;
constexpr float TY = 66, BY = 204, MID = 144;               /* (in a strip: the two lines of knobs) */
constexpr float DL = 86, DM = 70, DK = 76, DV = 84, DF = 58;   /* the knobs' sizes: large, middle, khaki, volume, FM */
/* the strip's columns */
constexpr float XL = 116, XD1 = 196, XV1 = 270, XV2 = 392, XV3 = 506, XD2 = 570, XF1 = 638, XF2 = 754, XTR = 857,
                XD3 = 892, XLL = 816, XLW = 852, XLS = 972, XD4 = 1058, XVM = 1093, XPAN = 1195, XVOL = 1308, XD5 = 1372,
                XJ = 1426;
/* the EG's four spread evenly over their section */
constexpr float XEG[4] = {XD3 + (XD5 - XD3) * 0.125f, XD3 + (XD5 - XD3) * 0.375f, XD3 + (XD5 - XD3) * 0.625f, XD3 + (XD5 - XD3) * 0.875f};
/* the programming column's heights: spread with the strips (they grew taller) */
inline float MY(float y) { return ROW0 + (y - ROW0) * (4.0f * ROWH) / 1032.0f; }
inline float rowY(int c) { return ROW0 + ROWH * (float)c; }
inline float deg(float d) { return d * PI / 180.0f; }

/* the positions printed round the switch-knobs (degrees, 0 up, clockwise) */
const std::vector<float> A_WAVE = {-85, -51, -17, 17, 51, 85}, A_OCT = {-85, -51, -17, 17, 51, 85},   /* even, symmetric round the top */
                         A_PLAY = {-92, -56, -18, 18, 56, 92};
std::vector<float> selectAngles()
{
    std::vector<float> a;
    for (int i = 0; i < 16; i++) a.push_back(180.0f + 20.0f * (float)i);
    return a;
}

/* NIGHT: the studio dark, one warm desk lamp up to the left of the synth. Its light falls on everything alike - steel,
 * print, knobs, switches, jacks - so they sit in one picture; what glows by itself (the LEDs, the program window) is
 * drawn after it, untouched. lum: how much of the lamp a point of the panel gets (0..1) */
bool nightLook = false;   /* (tried 11.12.2026, not wanted: the calm palette instead) */
inline float lampAt(float x, float y)
{
    const float cx = 600.0f, cy = 330.0f, R = 600.0f;                /* (the pool of light under the shade) */
    const float dx = (x - cx) / R, dy = (y - cy) / (R * 0.82f);
    return juce::jlimit(0.0f, 1.0f, 0.06f + 0.97f * std::exp(-(dx * dx + dy * dy)));
}
/* the bulb's colour (linear), what it does to everything it lights */
constexpr float BULB_R = 1.0f, BULB_G = 0.80f, BULB_B = 0.56f;
/* a part drawn under the bulb: painted, then each pixel multiplied by its warm light */
template <class F> void underBulb(juce::Component &c, juce::Graphics &g, F &&paintIt)
{
    if (!nightLook) { paintIt(g); return; }
    const float sc = juce::jmax(1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    juce::Image im = swtd::picture(juce::Image::ARGB, juce::jmax(1, (int)std::ceil((float)c.getWidth() * sc)), juce::jmax(1, (int)std::ceil((float)c.getHeight() * sc)), true);
    {
        juce::Graphics ig(im);
        ig.addTransform(juce::AffineTransform::scale(sc));
        paintIt(ig);
    }
    juce::Image::BitmapData bd(im, juce::Image::BitmapData::readWrite);
    const float kr = std::pow(BULB_R, 1.0f / 2.2f), kg = std::pow(BULB_G, 1.0f / 2.2f), kb = std::pow(BULB_B, 1.0f / 2.2f);
    for (int y = 0; y < bd.height; y++)
        for (int x = 0; x < bd.width; x++) {
            auto *p = (juce::PixelARGB *)bd.getPixelPointer(x, y);
            p->setARGB(p->getAlpha(), (juce::uint8)(p->getRed() * kr), (juce::uint8)(p->getGreen() * kg), (juce::uint8)(p->getBlue() * kb));
        }
    g.drawImage(im, c.getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
}

static bool hostMenu(juce::Component &c, const juce::MouseEvent &e, juce::RangedAudioParameter *p)
{
    if (!e.mods.isPopupMenu())
        return false;
    if (p != nullptr)
        swtd::MidiLearn::showMenuFor(c, p);   /* MIDI Learn / Forget MIDI, then the host's menu */
    return true;
}

/* ------------------------------------------------------------------------------- a knob --- */
/* a star knob on a parameter: turned as a whole (the rendered knob at its angle); a switch-knob (angles: its printed
 * positions) clicks from one to the next */
class Knob : public juce::Component, public Panel::Live
{
public:
    Knob(Panel &pn, int param, rvart::Tone t, float capD, std::vector<float> positions = {})
        : panel(pn), p(param), tone(t), d(capD), angles(std::move(positions))
    {
        bipolar = PARAMS[p].lo < 0;
    }
    static juce::Rectangle<float> boundsAt(float x, float y, float capD) { return juce::Rectangle<float>(capD * 1.62f, capD * 1.62f).withCentre({x, y}); }
    juce::Rectangle<float> cap() const { return getLocalBounds().toFloat().withSizeKeepingCentre(d, d); }
    float angleNow() const
    {
        const int v = panel.proc.value(p);
        if (!angles.empty()) return deg(angles[(size_t)juce::jlimit(0, (int)angles.size() - 1, v - PARAMS[p].lo)]);
        const float t = (float)(v - PARAMS[p].lo) / (float)(PARAMS[p].hi - PARAMS[p].lo);
        return deg(-150.0f + 300.0f * t);
    }
    void paint(juce::Graphics &g) override
    {
        if (moving) rvart::setFastRender(true);      /* turned by the host: drawn quickly, like under the mouse */
        rvart::starKnob(g, cap(), seed, tone, angleNow());
        if (moving && !held) rvart::setFastRender(false);
    }
    void poll() override
    {
        int v = panel.proc.value(p);
        const auto now = juce::Time::getMillisecondCounter();
        if (v != shown) {
            moving = shown != -99999;                /* (the first picture is the good one) */
            movedAt = now;
            shown = v;
            repaint();
        } else if (moving && now - movedAt > 250) {  /* at rest: the good picture again */
            moving = false;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        rightClick = e.mods.isPopupMenu();
        if (hostMenu(*this, e, panel.proc.param(p)))
            return;
        startY = e.position.y;
        startV = panel.proc.value(p);
        swtd::gestureBegin(panel.proc.param(p));
        panel.touch(p);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (rightClick || e.mods.isPopupMenu())
            return;
        float dy = startY - e.position.y;
        const int lo = PARAMS[p].lo, hi = PARAMS[p].hi, range = hi - lo;
        float px = juce::jlimit(0.22f, 22.0f, 240.0f / (float)juce::jmax(1, range)) * (e.mods.isShiftDown() ? 4.0f : 1.0f);
        held = true;
        rvart::setFastRender(true);
        set(juce::jlimit(lo, hi, startV + (int)std::lround(dy / px)));
        panel.touch(p);
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (rightClick) { rightClick = false; return; }
        swtd::gestureEnd(panel.proc.param(p));
        held = moving = false;
        rvart::setFastRender(false);
        repaint();
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        int dir = swtd::wheelSteps(this, w);
        if (!dir) return;
        const int range = PARAMS[p].hi - PARAMS[p].lo;
        auto *q = panel.proc.param(p);
        set(juce::jlimit(PARAMS[p].lo, PARAMS[p].hi, panel.proc.value(p) + dir * (range > 100 ? 10 : 1)));
        swtd::gestureTouch(this, q);
        panel.touch(p);
    }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) return;
        auto *q = panel.proc.param(p);
        swtd::gestureBegin(q);
        q->setValueNotifyingHost(q->getDefaultValue());
        swtd::gestureEnd(q);
    }
    swtd::Found tip() const { swtd::Found f; f.param = panel.proc.param(p); f.label = juce::String(tipName(p)); return f; }
    bool isBipolar() const { return bipolar; }
    bool isSwitch() const { return !angles.empty(); }
    int seed = 1;
    const int p;

private:
    Panel &panel;
    rvart::Tone tone;
    float d;
    std::vector<float> angles;
    bool bipolar = false, rightClick = false;
    int shown = -99999, startV = 0;
    bool moving = false, held = false;          /* turned by the host / by the mouse */
    juce::uint32 movedAt = 0;
    float startY = 0.0f;
    void set(int v)
    {
        auto *q = panel.proc.param(p);
        q->setValueNotifyingHost(q->convertTo0to1((float)v));
    }
};

/* --------------------------------------------------------------------------- a slide switch --- */
/* the chrome lever in its black slot (vertical: positions top to bottom; across: left to right), a value for each */
class Slide : public juce::Component, public Panel::Live
{
public:
    Slide(Panel &pn, int param, bool across, std::vector<int> values) : panel(pn), p(param), horiz(across), vals(std::move(values)) {}
    static constexpr float LEN = 62, WID = 22;
    static juce::Rectangle<float> boundsAt(float x, float y, bool across) { return across ? juce::Rectangle<float>(LEN + 34, WID + 44).withCentre({x, y}) : juce::Rectangle<float>(WID + 44, LEN + 34).withCentre({x, y}); }
    int index() const
    {
        int v = panel.proc.value(p);
        for (size_t i = 0; i < vals.size(); i++) if (vals[i] == v) return (int)i;
        return 0;
    }
    juce::Point<float> posOf(int i) const
    {
        auto c = getLocalBounds().toFloat().getCentre();
        float t = vals.size() < 2 ? 0.0f : ((float)i / (float)(vals.size() - 1) - 0.5f) * (LEN - WID);
        return horiz ? c.translated(t, 0.0f) : c.translated(0.0f, t);
    }
    void paint(juce::Graphics &g) override { underBulb(*this, g, [this](juce::Graphics &gg) { paintSlide(gg); }); }
    void paintSlide(juce::Graphics &g)
    {
        using namespace juce;
        auto c = getLocalBounds().toFloat().getCentre();
        auto slot = horiz ? Rectangle<float>(LEN, WID).withCentre(c) : Rectangle<float>(WID, LEN).withCentre(c);
        /* the slot: a black hole in the steel, its far edge catching a hair of light */
        g.setColour(Colour(0xff050506));
        g.fillRoundedRectangle(slot, WID * 0.5f);
        g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.8f), slot.getX(), slot.getY(), Colours::transparentBlack, slot.getX(), slot.getY() + 6.0f, false));
        g.fillRoundedRectangle(slot, WID * 0.5f);
        g.setColour(Colours::white.withAlpha(0.07f));
        g.drawRoundedRectangle(slot.expanded(0.6f), WID * 0.5f, 0.8f);
        /* the lever: rendered chrome, leaning to its position */
        auto tip = posOf(index());
        float off = horiz ? tip.x - c.x : tip.y - c.y;
        rvart::chromeLever(g, c, horiz, off, LEN, WID);
    }
    void poll() override
    {
        int i = index();
        if (i != shown) { shown = i; repaint(); }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (hostMenu(*this, e, panel.proc.param(p)))
            return;
        pick(e.position);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu()) pick(e.position);
    }
    swtd::Found tip() const { swtd::Found f; f.param = panel.proc.param(p); f.label = juce::String(tipName(p)); return f; }
    const int p;

private:
    Panel &panel;
    bool horiz;
    std::vector<int> vals;
    int shown = -1;
    void pick(juce::Point<float> at)
    {
        int best = 0;
        float bd = 1e9f;
        for (size_t i = 0; i < vals.size(); i++) {
            float dd = posOf((int)i).getDistanceFrom(at);
            if (dd < bd) { bd = dd; best = (int)i; }
        }
        if (vals[(size_t)best] != panel.proc.value(p)) {
            panel.proc.setValue(p, vals[(size_t)best]);
            panel.touch(p);
        }
    }
};

/* ---------------------------------------------------------------------------- a round key --- */
class Cap : public juce::Component, public Panel::Live
{
public:
    Cap(std::function<void(bool)> press, std::function<bool()> lit = {}) : onPress(std::move(press)), isLit(std::move(lit)) {}
    static constexpr float D = 26;
    void paint(juce::Graphics &g) override
    {
        rvart::roundCap(g, getLocalBounds().toFloat().withSizeKeepingCentre(D, D), seed, down);
    }
    void poll() override {}
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu()) return;
        down = true;
        repaint();
        if (onPress) onPress(true);
    }
    void mouseUp(const juce::MouseEvent &e) override
    {
        if (!down) return;
        down = false;
        repaint();
        if (onPress && !e.mods.isPopupMenu()) onPress(false);
    }
    juce::String label;
    int seed = 3;
    swtd::Found tip() const { swtd::Found f; f.label = label; return f; }

private:
    std::function<void(bool)> onPress;
    std::function<bool()> isLit;
    bool down = false;
};

/* ------------------------------------------------------------------------------- an LED --- */
/* a round 3 mm lens: dark amber when off, lit from inside with its glow on the steel (inside its own square) */
class Led : public juce::Component, public Panel::Live
{
public:
    explicit Led(std::function<float()> lv) : level(std::move(lv)) { setInterceptsMouseClicks(false, false); }
    static juce::Rectangle<float> boundsAt(float x, float y) { return juce::Rectangle<float>(30, 30).withCentre({x, y}); }
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto c = getLocalBounds().toFloat().getCentre();
        const float r = 4.2f, v = nightLook ? 0.0f : jlimit(0.0f, 1.0f, shown);
        const Colour a = col::accent;
        if (v > 0.02f) {
            ColourGradient glow(a.withAlpha(0.42f * v), c.x, c.y, a.withAlpha(0.0f), c.x + 14.0f, c.y, true);
            g.setGradientFill(glow);
            g.fillEllipse(Rectangle<float>(28.0f, 28.0f).withCentre(c));
        }
        g.setColour(Colours::black.withAlpha(0.7f));
        g.fillEllipse(Rectangle<float>(r * 2.6f, r * 2.6f).withCentre(c.translated(0.5f, 0.8f)));
        Colour off = col::accentOff.brighter(0.25f), on = a.interpolatedWith(Colours::white, 0.55f);
        ColourGradient lens(off.interpolatedWith(on, v), c.x - r * 0.3f, c.y - r * 0.3f, off.interpolatedWith(col::accentDeep, v), c.x + r, c.y + r, true);
        g.setGradientFill(lens);
        g.fillEllipse(Rectangle<float>(r * 2.0f, r * 2.0f).withCentre(c));
        g.setColour(Colours::white.withAlpha(0.55f + 0.3f * v));
        g.fillEllipse(Rectangle<float>(r * 0.7f, r * 0.55f).withCentre(c.translated(-r * 0.35f, -r * 0.4f)));
    }
    void poll() override
    {
        float v = level ? level() : 0.0f;
        if (std::abs(v - shown) > 0.03f) { shown = v; repaint(); }
    }
    /* its light, over the lamp's (the panel calls it at night) */
    void paintGlow(juce::Graphics &g, juce::Point<float> c) const
    {
        using namespace juce;
        const float r = 4.2f, v = jlimit(0.0f, 1.0f, shown);
        if (v < 0.02f) return;
        const Colour a = col::accent;
        ColourGradient glow(a.withAlpha(0.55f * v), c.x, c.y, a.withAlpha(0.0f), c.x + 15.0f, c.y, true);
        g.setGradientFill(glow);
        g.fillEllipse(Rectangle<float>(30.0f, 30.0f).withCentre(c));
        ColourGradient lens(a.interpolatedWith(Colours::white, 0.6f).withAlpha(v), c.x - r * 0.3f, c.y - r * 0.3f, col::accentDeep.withAlpha(v), c.x + r, c.y + r, true);
        g.setGradientFill(lens);
        g.fillEllipse(Rectangle<float>(r * 2.0f, r * 2.0f).withCentre(c));
        g.setColour(Colours::white.withAlpha(0.6f * v));
        g.fillEllipse(Rectangle<float>(r * 0.7f, r * 0.55f).withCentre(c.translated(-r * 0.35f, -r * 0.4f)));
    }

private:
    std::function<float()> level;
    float shown = -1.0f;
};

/* ------------------------------------------------------------------------------- a jack --- */
/* a 6.3 mm socket: the chrome hex nut on its black washer, the dark hole (the jacks are the plugin's: EXT IN is its
 * audio input, OUT the channel's own output, HEADPHONES the main one) */
class Jack : public juce::Component
{
public:
    explicit Jack(juce::String l) : label(std::move(l)) {}
    static juce::Rectangle<float> boundsAt(float x, float y) { return juce::Rectangle<float>(52, 52).withCentre({x, y}); }
    void paint(juce::Graphics &g) override { underBulb(*this, g, [this](juce::Graphics &gg) { paintJack(gg); }); }
    void paintJack(juce::Graphics &g)
    {
        using namespace juce;
        auto c = getLocalBounds().toFloat().getCentre();
        g.setColour(Colours::black.withAlpha(0.5f));
        g.fillEllipse(Rectangle<float>(44.0f, 44.0f).withCentre(c.translated(1.5f, 2.5f)));
        ColourGradient ring(Colour(0xff2a2a2c), c.x - 10.0f, c.y - 16.0f, Colour(0xff050505), c.x + 10.0f, c.y + 18.0f, false);
        g.setGradientFill(ring);
        g.fillEllipse(Rectangle<float>(42.0f, 42.0f).withCentre(c));
        /* the nut: six facets, each its own light */
        const float R = 16.5f;
        for (int k = 0; k < 6; k++) {
            float a0 = deg(30.0f + 60.0f * (float)k), a1 = deg(90.0f + 60.0f * (float)k), am = 0.5f * (a0 + a1);
            Path f;
            f.startNewSubPath(c);
            f.lineTo(c.x + R * std::sin(a0), c.y - R * std::cos(a0));
            f.lineTo(c.x + R * std::sin(a1), c.y - R * std::cos(a1));
            f.closeSubPath();
            float lit = 0.5f + 0.5f * std::cos(am - deg(-40.0f));
            Colour fc = Colour(0xff2e3034).interpolatedWith(Colour(0xfff2f4f6), std::pow(lit, 1.6f));
            g.setGradientFill(ColourGradient(fc.brighter(0.15f), c.x + R * 0.9f * std::sin(am), c.y - R * 0.9f * std::cos(am), fc.darker(0.25f), c.x, c.y, false));
            g.fillPath(f);
        }
        /* the threaded bush and the hole */
        ColourGradient bush(Colour(0xffd8dce0), c.x - 6.0f, c.y - 8.0f, Colour(0xff4a4d52), c.x + 7.0f, c.y + 8.0f, false);
        g.setGradientFill(bush);
        g.fillEllipse(Rectangle<float>(19.0f, 19.0f).withCentre(c));
        g.setColour(Colour(0xff030303));
        g.fillEllipse(Rectangle<float>(12.5f, 12.5f).withCentre(c));
        g.setColour(Colours::white.withAlpha(0.10f));
        g.drawEllipse(Rectangle<float>(12.5f, 12.5f).withCentre(c.translated(0.3f, 0.6f)), 0.8f);
    }
    swtd::Found tip() const { swtd::Found f; f.label = label; return f; }
    juce::String label;
};

/* ------------------------------------------------------------------------ the program window --- */
class Window : public juce::Component, public Panel::Live
{
public:
    explicit Window(Panel &pn) : panel(pn) {}
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat().reduced(4.0f);
        g.setColour(Colours::black.withAlpha(0.6f));
        g.fillRoundedRectangle(r.translated(1.0f, 2.0f), 5.0f);
        g.setColour(Colour(0xff070605));
        g.fillRoundedRectangle(r, 5.0f);
        if (!nightLook) paintText(g, r);
        drawGlass(g, r, 5.0f);
        g.setColour(Colours::white.withAlpha(0.08f));
        g.drawRoundedRectangle(r.expanded(1.0f), 6.0f, 1.0f);
    }
    /* the letters and their glow (at night drawn by the panel, after the lamp's light) */
    void paintText(juce::Graphics &g, juce::Rectangle<float> r) const
    {
        using namespace juce;
        auto t = panel.windowText();
        g.setFont(font(Face::mono, 22.0f));
        auto tr = r.reduced(14.0f, 4.0f);
        g.setColour(col::accent.withAlpha(0.18f));
        for (auto o : {Point<float>(-0.8f, 0.0f), Point<float>(0.8f, 0.0f), Point<float>(0.0f, -0.8f), Point<float>(0.0f, 0.8f)})
            g.drawFittedText(t, tr.translated(o.x, o.y).toNearestInt(), Justification::centredLeft, 1, 0.8f);
        g.setColour(col::accent.interpolatedWith(Colours::white, 0.12f));
        g.drawFittedText(t, tr.toNearestInt(), Justification::centredLeft, 1, 0.8f);
    }
    void poll() override
    {
        auto t = panel.windowText();
        if (t != shown) { shown = t; repaint(); }
    }
    void mouseDown(const juce::MouseEvent &e) override { if (!e.mods.isPopupMenu()) panel.programMenu(getScreenBounds()); }
    swtd::Found tip() const { swtd::Found f; f.label = "PROGRAM"; return f; }

private:
    Panel &panel;
    juce::String shown;
};

/* ------------------------------------------------------------------------- small printed keys --- */
class TextKey : public juce::Component
{
public:
    TextKey(juce::String t, std::function<void()> f) : text(std::move(t)), onClick(std::move(f)) { setRepaintsOnMouseActivity(true); }
    void paint(juce::Graphics &g) override { underBulb(*this, g, [this](juce::Graphics &gg) { paintKey(gg); }); }
    void paintKey(juce::Graphics &g)
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat().reduced(3.0f);
        g.setColour(Colours::black.withAlpha(0.5f));
        g.fillRoundedRectangle(r.translated(0.8f, 1.5f), 4.0f);
        g.setGradientFill(ColourGradient(Colour(0xff2c2c30), r.getX(), r.getY(), Colour(0xff151517), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle(r, 4.0f);
        g.setColour(col::line.withAlpha(isMouseOver() ? 0.9f : 0.5f));
        g.drawRoundedRectangle(r, 4.0f, 1.0f);
        g.setColour(col::legend);
        g.setFont(font(Face::label, 13.0f * LG));
        g.drawText(text, r, Justification::centred);
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (!e.mods.isPopupMenu() && onClick) onClick();
    }
    juce::String text, tipLabel;
    std::function<void()> onClick;
    swtd::Found tip() const { swtd::Found f; f.label = tipLabel.isNotEmpty() ? tipLabel : text; return f; }
};

/* ============================================================================ the EDIT page === */
/* what the original sets with EDIT and MIDI CH and its TRIG keys, here all at once: for each strip its eight switches
 * and its MIDI channel; the clock (internal or the host's, its tempo); the pitch bend's range, the hot noise, VCM,
 * FINISH, MPE */
class EditPage : public juce::Component, private juce::Timer
{
public:
    EditPage(DoppelkopfProcessor &p, std::function<void()> close) : proc(p), onClose(std::move(close))
    {
        setWantsKeyboardFocus(true);
        startTimerHz(15);
    }
    static constexpr int W = 900, H = 640;
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat();
        g.setColour(Colours::black.withAlpha(0.55f));
        g.fillRoundedRectangle(r.translated(4.0f, 8.0f), 14.0f);
        g.setGradientFill(ColourGradient(Colour(0xff1d1d20), 0, 0, Colour(0xff111113), 0, r.getHeight(), false));
        g.fillRoundedRectangle(r, 14.0f);
        g.setColour(col::line.withAlpha(0.8f));
        g.drawRoundedRectangle(r.reduced(1.0f), 14.0f, 1.6f);
        g.setColour(col::legend);
        g.setFont(font(Face::title, 26.0f));
        g.drawText("EDIT  /  MIDI CH", Rectangle<float>(30, 18, 500, 34), Justification::centredLeft);
        g.setFont(font(Face::label, 14.0f));
        g.setColour(col::legend.withAlpha(0.7f));
        g.drawText("Each strip its own. Click to switch.", Rectangle<float>(30, 50, 500, 20), Justification::centredLeft);
        g.setFont(font(Face::label, 15.0f));
        for (int c = 0; c < NCH; c++) {
            g.setColour(col::legend);
            g.drawText("CH " + String(c + 1), cell(0, c).withY(84.0f).withHeight(22.0f), Justification::centred);
        }
        for (int e = 0; e <= NEDIT; e++) {
            auto row = cell(e, 0);
            g.setColour(col::legend);
            g.setFont(font(Face::label, 15.0f));
            String nm = e < NEDIT ? String(e + 1) + "  " + String(EDIT_NAME[e]).toUpperCase() : String("MIDI CHANNEL");
            g.drawText(nm, Rectangle<float>(30.0f, row.getY(), 290.0f, row.getHeight()), Justification::centredLeft);
            g.setColour(col::line.withAlpha(0.18f));
            g.drawHorizontalLine((int)row.getBottom() + 2, 30.0f, (float)W - 30.0f);
            for (int c = 0; c < NCH; c++) {
                auto cr = cell(e, c);
                if (e < NEDIT) {
                    bool on = proc.value(editP(c, e)) != 0;
                    drawToggle(g, cr, on);
                } else {
                    g.setColour(Colour(0xff070605));
                    g.fillRoundedRectangle(cr.reduced(18.0f, 4.0f), 4.0f);
                    g.setColour(col::accent);
                    g.setFont(font(Face::mono, 18.0f));
                    g.drawText("- " + String(proc.value(chP(c, C_MIDI))).paddedLeft(' ', 2) + " +", cr, Justification::centred);
                }
            }
        }
        /* the global ones */
        float y = 470.0f;
        g.setColour(col::line.withAlpha(0.5f));
        g.drawHorizontalLine((int)y - 12, 30.0f, (float)W - 30.0f);
        struct G { const char *name; juce::String value; bool toggle; bool on; } gl[] = {
            {"INTERNAL CLOCK", {}, true, proc.value(P_INTCLOCK) != 0},
            {"CLOCK TEMPO", String(proc.value(P_TEMPO)) + " BPM", false, false},
            {"BEND RANGE", "+- " + String(proc.value(P_BENDRANGE)), false, false},
            {"HOT NOISE", {}, true, proc.value(P_HOTNOISE) != 0},
            {"VCM", String((int)proc.apvts.getRawParameterValue("vcm")->load()) + " %", false, false},
            {"FINISH", {}, true, proc.apvts.getRawParameterValue("finish")->load() > 0.5f},
            {"MPE", {}, true, proc.mpeOn.load()},
        };
        for (int i = 0; i < 7; i++) {
            auto gr = global(i);
            g.setColour(col::legend);
            g.setFont(font(Face::label, 14.0f));
            g.drawText(gl[i].name, gr.withHeight(20.0f), Justification::centred);
            auto vr = gr.withTrimmedTop(24.0f).withHeight(34.0f);
            if (gl[i].toggle)
                drawToggle(g, vr, gl[i].on);
            else {
                g.setColour(Colour(0xff070605));
                g.fillRoundedRectangle(vr.reduced(6.0f, 2.0f), 4.0f);
                g.setColour(col::accent);
                g.setFont(font(Face::mono, 17.0f));
                g.drawText("- " + gl[i].value + " +", vr, Justification::centred);
            }
        }
        g.setColour(col::legend.withAlpha(0.6f));
        g.setFont(font(Face::label, 13.0f));
        g.drawText("CLOCK: the LFOs' sync (EDIT 8) follows the host's tempo, or the internal clock's.  VCM: each strip its own small, fixed character.  FINISH: the console at the end.",
                   Rectangle<float>(30.0f, (float)H - 46.0f, (float)W - 60.0f, 30.0f), Justification::centredLeft, true);
        /* close */
        g.setColour(col::legend.withAlpha(0.8f));
        auto x = closeR();
        g.drawLine(x.getX() + 8, x.getY() + 8, x.getRight() - 8, x.getBottom() - 8, 2.0f);
        g.drawLine(x.getRight() - 8, x.getY() + 8, x.getX() + 8, x.getBottom() - 8, 2.0f);
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        auto pt = e.position;
        if (closeR().contains(pt)) { if (onClose) onClose(); return; }
        for (int ed = 0; ed <= NEDIT; ed++)
            for (int c = 0; c < NCH; c++)
                if (cell(ed, c).contains(pt)) {
                    if (ed < NEDIT)
                        proc.setValue(editP(c, ed), proc.value(editP(c, ed)) ? 0 : 1);
                    else
                        proc.setValue(chP(c, C_MIDI), juce::jlimit(1, 16, proc.value(chP(c, C_MIDI)) + (pt.x > cell(ed, c).getCentreX() ? 1 : -1)));
                    repaint();
                    return;
                }
        for (int i = 0; i < 7; i++) {
            auto vr = global(i).withTrimmedTop(24.0f).withHeight(34.0f);
            if (!vr.contains(pt)) continue;
            const int dir = pt.x > vr.getCentreX() ? 1 : -1;
            if (i == 6 && e.mods.isPopupMenu()) {   /* right click on MPE: how the slide moves the cutoff */
                juce::PopupMenu m;
                proc.mpeSlide.addTo(m, 900200, proc.mpeOn.load());
                auto *pp = &proc;
                m.showMenuAsync(juce::PopupMenu::Options().withMousePosition(), [pp](int r) { pp->mpeSlide.handle(r, 900200); });
                return;
            }
            auto *vcm = proc.apvts.getParameter("vcm");
            auto *fin = proc.apvts.getParameter("finish");
            switch (i) {
            case 0: proc.setValue(P_INTCLOCK, proc.value(P_INTCLOCK) ? 0 : 1); break;
            case 1: proc.setValue(P_TEMPO, proc.value(P_TEMPO) + dir * (e.mods.isShiftDown() ? 1 : 5)); break;
            case 2: proc.setValue(P_BENDRANGE, proc.value(P_BENDRANGE) + dir); break;
            case 3: proc.setValue(P_HOTNOISE, proc.value(P_HOTNOISE) ? 0 : 1); break;
            case 4: vcm->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, vcm->getValue() + 0.1f * (float)dir)); break;
            case 5: fin->setValueNotifyingHost(fin->getValue() > 0.5f ? 0.0f : 1.0f); break;
            case 6: proc.mpeOn = !proc.mpeOn.load(); break;
            default: break;
            }
            repaint();
            return;
        }
    }
    bool keyPressed(const juce::KeyPress &k) override
    {
        if (k == juce::KeyPress::escapeKey) { if (onClose) onClose(); return true; }
        return false;
    }

private:
    DoppelkopfProcessor &proc;
    std::function<void()> onClose;
    void timerCallback() override { repaint(); }
    juce::Rectangle<float> cell(int e, int c) const { return {330.0f + 130.0f * (float)c, 112.0f + 36.0f * (float)e, 120.0f, 32.0f}; }
    juce::Rectangle<float> global(int i) const { return {30.0f + 120.0f * (float)i, 470.0f, 112.0f, 64.0f}; }
    juce::Rectangle<float> closeR() const { return {(float)W - 56.0f, 16.0f, 36.0f, 36.0f}; }
    static void drawToggle(juce::Graphics &g, juce::Rectangle<float> r, bool on)
    {
        using namespace juce;
        auto c = r.getCentre();
        if (on) {
            g.setGradientFill(ColourGradient(col::accent.withAlpha(0.35f), c.x, c.y, col::accent.withAlpha(0.0f), c.x + 16.0f, c.y, true));
            g.fillEllipse(Rectangle<float>(32.0f, 32.0f).withCentre(c));
        }
        g.setColour(on ? col::accent.interpolatedWith(Colours::white, 0.4f) : col::accentOff.brighter(0.3f));
        g.fillEllipse(Rectangle<float>(12.0f, 12.0f).withCentre(c));
        g.setColour(Colours::white.withAlpha(0.5f));
        g.fillEllipse(Rectangle<float>(4.0f, 3.0f).withCentre(c.translated(-2.0f, -2.5f)));
    }
};
} // namespace

/* ================================================================================= the panel === */
template <class T, class... A> T *Panel::add(A &&...a)
{
    auto c = std::make_unique<T>(std::forward<A>(a)...);
    T *raw = c.get();
    addAndMakeVisible(raw);
    if (auto *l = dynamic_cast<Live *>(raw))
        live.push_back(l);
    parts.push_back(std::move(c));
    return raw;
}

Panel::DoppelkopfPanel(DoppelkopfProcessor &p) : proc(p)
{
    setOpaque(true);
    rvart::setHQ(winsize::setting("DOPPELKOPF", "hq", 1.0) > 0.5);
    applyLight();
    setLookAndFeel(&look);
    build();
    startTimerHz(30);
}
Panel::~DoppelkopfPanel()
{
    stopTimer();
    if (dialog)
        dialog->exitModalState(0);
    delete dialog.getComponent();
    setLookAndFeel(nullptr);
}

void Panel::touch(int p)
{
    shownParam = p;
    shownAt = juce::Time::getMillisecondCounterHiRes();
}
void Panel::say(const juce::String &m)
{
    message = m;
    messageAt = juce::Time::getMillisecondCounterHiRes();
}
void Panel::showEdit(bool on)
{
    if (onEdit) onEdit(on);
}

juce::String Panel::windowText() const
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    if (message.isNotEmpty() && now - messageAt < 2500.0)
        return message;
    if (shownParam >= 0 && now - shownAt < 2500.0) {
        char t[40];
        paramText(shownParam, proc.value(shownParam), t, sizeof t);
        return juce::String(PARAMS[shownParam].name).toUpperCase() + "  " + juce::String(t);
    }
    int pr = proc.getCurrentProgram();
    juce::String num = pr < NFACTORY ? juce::String(pr + 1).paddedLeft('0', 2) : "U" + juce::String(pr - NFACTORY + 1);
    return num + "  " + proc.programName() + (proc.edited() ? "  *" : "");
}

void Panel::stepProgram(int d)
{
    const int n = proc.programCount();
    if (n <= 0) return;
    proc.setCurrentProgram((juce::jlimit(0, n - 1, proc.getCurrentProgram()) + d + n) % n);
    shownParam = -1;
}

void Panel::programMenu(juce::Rectangle<int> screen)
{
    juce::PopupMenu m;
    m.addSectionHeader("DOPPELKOPF");
    for (int i = 0; i < NFACTORY; i++)
        m.addItem(i + 1, juce::String(i + 1).paddedLeft('0', 2) + "   " + proc.getProgramName(i), true, i == proc.getCurrentProgram());
    m.addSectionHeader("YOUR PROGRAMS");
    swtd::presets::addGrouped(m, proc.userCategories, proc.getCurrentProgram() - NFACTORY, [this](juce::PopupMenu &t, int u) {
        int i = NFACTORY + u;
        t.addItem(i + 1, "U" + juce::String(u + 1).paddedLeft('0', 2) + "   " + proc.getProgramName(i), true, i == proc.getCurrentProgram());
    });
    if (proc.userPrograms.empty())
        m.addItem(-1, "(SAVE keeps the sound as a program of your own)", false, false);
    m.addSeparator();
    m.addItem(-2, "Save the sound...");
    m.addItem(-3, "Graphics: " + juce::String(rvart::isHQ() ? "HQ (switch to SQ, lighter)" : "SQ (switch to HQ)"));
    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(screen).withMinimumWidth(300), [self](int r) {
        if (!self) return;
        if (r > 0) { self->proc.setCurrentProgram(r - 1); self->shownParam = -1; }
        else if (r == -2) self->writeDialog();
        else if (r == -4 || r == -5) self->setNight(r == -4);
        else if (r == -3) {
            rvart::setHQ(!rvart::isHQ());
            winsize::remember("DOPPELKOPF", {{"hq", rvart::isHQ() ? 1.0 : 0.0}});
            rvart::releaseRendered();
            for (auto *c : self->getChildren()) c->repaint();
            self->redrawPanel();
        }
    });
}

void Panel::writeDialog()
{
    auto *w = new juce::AlertWindow("SAVE", "Keep the sound as a program of your own:", juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel(&look);
    w->addTextEditor("name", proc.programName(), "Name");
    w->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    pfio::addButtons(*w);
    juce::Component::SafePointer<Panel> self(this);
    dialog = w;
    pdlg::showInside(*this, w);
    w->enterModalState(true, juce::ModalCallbackFunction::create([self, w](int r) {
                           if (self && pfio::handle(r, *self, DoppelkopfProcessor::programFolder(), ".doppelkopf", "program", [self] { if (self) { self->proc.rescanUser(); self->repaint(); } }))
                               return;
                           if (self && r == 1)
                               if (pdlg::checked(self->proc.writeProgram(w->getTextEditorContents("name")), *self) >= 0)
                                   self->say("Saved");
                       }),
                       true);
}

void Panel::build()
{
    int seed = 1;
    auto knob = [&](int p, float x, float y, rvart::Tone t, float d, std::vector<float> ang = {}) {
        auto *k = add<Knob>(*this, p, t, d, std::move(ang));
        k->setBounds(Knob::boundsAt(x, y, d).toNearestInt());
        k->seed = seed++ * 7919 + (int)x * 3 + (int)y;
        return k;
    };
    auto slide = [&](int p, float x, float y, bool across, std::vector<int> vals) {
        auto *s = add<Slide>(*this, p, across, std::move(vals));
        s->setBounds(Slide::boundsAt(x, y, across).toNearestInt());
        return s;
    };
    auto led = [&](float x, float y, std::function<float()> f) {
        auto *l = add<Led>(std::move(f));
        l->setBounds(Led::boundsAt(x, y).toNearestInt());
        leds.push_back(l);
    };
    auto jack = [&](float x, float y, const char *l) { add<Jack>(l)->setBounds(Jack::boundsAt(x, y).toNearestInt()); };

    for (int c = 0; c < NCH; c++) {
        const float y0 = rowY(c), ty = y0 + TY, by = y0 + BY;
        /* the left: channel 1's TRIG LOCK / 440 Hz, the others' SYNC and FM from the one before; TRIG */
        if (c == 0)
            slide(P_TRIGSW, XL, y0 + 50, true, {TS_LOCK, TS_NORMAL, TS_440});
        else {
            slide(chP(c, C_CHAIN), XL, y0 + 44, true, {CM_VCO, CM_OFF, CM_LFO});
            knob(chP(c, C_FM), XL, y0 + 128, rvart::IVORY, DF);
        }
        auto *t = add<Cap>([this, c](bool down) { proc.command(down ? DoppelkopfProcessor::C_TRIG_DOWN : DoppelkopfProcessor::C_TRIG_UP, c); });
        t->setBounds(juce::Rectangle<float>(40, 40).withCentre({XL - 18, y0 + 230}).toNearestInt());
        t->label = "TRIG";
        t->seed = 400 + c;
        led(XL + 20, y0 + 222, [this, c] { return proc.gateLed[c].load() || proc.seqOn[c].load() ? 1.0f : 0.0f; });
        /* VCO */
        knob(chP(c, C_WAVE), XV1, ty, rvart::IVORY, DL, A_WAVE);
        knob(chP(c, C_OCT), XV1, by, rvart::IVORY, DL, A_OCT);
        knob(chP(c, C_GLIDE), XV2, ty, rvart::IVORY, DM);
        knob(chP(c, C_TUNE), XV2, by, rvart::KHAKI, DK);
        knob(chP(c, C_VEG), XV3, ty, rvart::IVORY, DM);
        knob(chP(c, C_VLFO), XV3, by, rvart::IVORY, DM);
        /* VCF */
        knob(chP(c, C_CUT), XF1, ty, rvart::IVORY, DL);
        knob(chP(c, C_RES), XF1, by, rvart::IVORY, DM);
        knob(chP(c, C_FEG), XF2, ty, rvart::IVORY, DM);
        knob(chP(c, C_FLFO), XF2, by, rvart::IVORY, DM);
        slide(chP(c, C_TRACK), XTR, ty - 4, false, {TK_100, TK_50, TK_0});
        /* EG */
        const int eg[4] = {C_ATT, C_DEC, C_SUS, C_REL};
        for (int i = 0; i < 4; i++) knob(chP(c, eg[i]), XEG[i], ty, rvart::IVORY, DM);
        led((XD3 + XD5) * 0.5f + 23.0f + 16.0f, y0 + 14, [this, c] { return proc.envLed[c].load(); });
        /* LFO */
        slide(chP(c, C_LWAVE), XLW, by - 8, false, {LW_SAWSQ, LW_SINE, LW_SH});
        knob(chP(c, C_LSPEED), XLS, by - 1, rvart::KHAKI, DK);
        led(XLS + 56, by - 36, [this, c] { return proc.lfoLed[c].load(); });
        /* VCA */
        slide(chP(c, C_VMODE), XVM, by - 8, false, {VM_ON, VM_GATE, VM_EG});
        knob(chP(c, C_PAN), XPAN, by, rvart::IVORY, DM);
        knob(chP(c, C_VOL), XVOL, by, rvart::KHAKI, DK);
        /* the jacks */
        jack(XJ, ty - 8, "EXT IN / VCO OUT");
        jack(XJ, by - 8, "OUT / INSERT");
    }
    /* the programming section */
    led(PX + 44, MY(136), [] { return 1.0f; });
    knob(P_MTUNE, PX, MY(190), rvart::KHAKI, DV);
    knob(P_SELECT, PX, MY(516), rvart::IVORY, 78, selectAngles());
    auto *ed = add<Cap>([this](bool down) { if (!down) showEdit(true); });
    ed->setBounds(juce::Rectangle<float>(40, 40).withCentre({PX - 34, MY(648)}).toNearestInt());
    ed->label = "EDIT";
    ed->seed = 501;
    auto *mc = add<Cap>([this](bool down) { if (!down) showEdit(true); });
    mc->setBounds(juce::Rectangle<float>(40, 40).withCentre({PX + 34, MY(648)}).toNearestInt());
    mc->label = "MIDI CH";
    mc->seed = 502;
    led(PX - 34, MY(620), [this] { return proc.clockLed.load() ? 1.0f : 0.0f; });
    led(PX + 34, MY(620), [this] { return proc.keysHeld.load() > 0 ? 0.8f : 0.0f; });
    knob(P_PLAYMODE, PX, MY(784), rvart::IVORY, DV, A_PLAY);
    knob(P_MVOL, PX, MY(940), rvart::KHAKI, 90);
    jack(PX, MY(1066), "HEADPHONES");
    /* the header: the program's window and keys, PHONE */
    auto *win = add<Window>(*this);
    win->setBounds(968, 26, 400, 56);
    window = win;
    auto *pv = add<TextKey>(juce::String::fromUTF8("\xe2\x97\x80"), [this] { stepProgram(-1); });
    pv->setBounds(924, 34, 40, 40);
    pv->tipLabel = "PROGRAM DOWN";
    auto *nx = add<TextKey>(juce::String::fromUTF8("\xe2\x96\xb6"), [this] { stepProgram(1); });
    nx->setBounds(1372, 34, 40, 40);
    nx->tipLabel = "PROGRAM UP";
    auto *sv = add<TextKey>("SAVE", [this] { writeDialog(); });
    sv->setBounds(1418, 34, 66, 40);
    auto *ph = add<TextKey>("PHONE", [] {});
    ph->setBounds(1544, 34, 80, 40);
    ph->onClick = [this, ph] { proc.remote.showPanel(*this, ph->getBounds()); };
    phoneR = ph->getBounds().toFloat();
}

/* ----------------------------------------------------------------------------- the picture --- */
namespace
{
/* the layout's own check (DOPPELKOPF_LAYCHECK): every scale ring, legend, tab and line of the panel noted as it is
 * drawn, then measured against each other, so that nothing touches (a tick on a line, a tab on a scale) */
namespace lay {
struct Ring { juce::Point<float> c; float r, span; };
struct Box { juce::Rectangle<float> r; juce::String name; bool tab; };
struct Rec { std::vector<Ring> rings; std::vector<Box> boxes; std::vector<juce::Line<float>> lines; };
Rec *rec = nullptr;
void line(juce::Graphics &g, float x1, float y1, float x2, float y2, float lw)
{
    g.drawLine(x1, y1, x2, y2, lw);
    if (rec) rec->lines.push_back({x1, y1, x2, y2});
}
float distTo(juce::Rectangle<float> r, juce::Point<float> p, juce::Point<float> *near = nullptr)
{
    juce::Point<float> q(juce::jlimit(r.getX(), r.getRight(), p.x), juce::jlimit(r.getY(), r.getBottom(), p.y));
    if (near) *near = q;
    return p.getDistanceFrom(q);
}
bool hits(juce::Line<float> l, juce::Rectangle<float> r)
{
    for (int i = 0; i <= 40; i++)
        if (r.contains(l.getPointAlongLineProportionally((float)i / 40.0f))) return true;
    return false;
}
int report(const Rec &R)
{
    int bad = 0;
    auto say = [&](const juce::String &m) { std::fprintf(stderr, "LAYOUT: %s\n", m.toRawUTF8()); bad++; };
    auto where = [](juce::Point<float> c) { return "(" + juce::String((int)c.x) + "," + juce::String((int)c.y) + ")"; };
    for (auto &k : R.rings) {
        for (auto &l : R.lines) {
            juce::Point<float> q;
            float d = l.getDistanceFromPoint(k.c, q);
            if (d < k.r + 1.0f + 8.0f) say("scale " + where(k.c) + " r" + juce::String(k.r, 0) + " is " + juce::String(d - k.r - 1.0f, 1) + " from a line");
        }
        for (auto &b : R.boxes) {
            juce::Point<float> q;
            float d = distTo(b.r, k.c, &q);
            float ang = std::atan2(q.x - k.c.x, -(q.y - k.c.y)) * 180.0f / 3.14159f;
            if (std::fabs(ang) > k.span + 8.0f && !b.tab) continue;    /* (in the scale's open bottom: its own name) */
            if (d < k.r + (b.tab ? 8.0f : 3.0f)) say("scale " + where(k.c) + " touches '" + b.name + "' (" + juce::String(d - k.r, 1) + ")");
        }
        for (auto &o : R.rings)
            if (&o < &k && o.r > 4.0f && k.r > 4.0f && o.c.getDistanceFrom(k.c) < o.r + k.r + 6.0f)
                say("scales " + where(k.c) + " and " + where(o.c) + " too close");
    }
    for (auto &b : R.boxes) {
        if (!b.tab)
            for (auto &l : R.lines)
                if (hits(l, b.r.expanded(4.0f))) say("'" + b.name + "' " + where(b.r.getCentre()) + " on a line");
        for (auto &o : R.boxes)
            if (&o < &b && o.r.expanded(1.0f).intersects(b.r)) say("'" + b.name + "' and '" + o.name + "' overlap");
    }
    return bad;
}
} // namespace lay
void legend(juce::Graphics &g, const juce::String &t, float cx, float y, float size = 13.0f, float w = 120.0f,
            juce::Justification j = juce::Justification::centred)
{
    g.setColour(col::legend);
    g.setFont(font(Face::label, size * LG));
    g.drawFittedText(t, juce::Rectangle<float>(cx - w * 0.5f, y, w, size * 1.4f).toNearestInt(), j, 1, 0.82f);
    if (lay::rec) {
        float tw = juce::jmin(w, textWidth(font(Face::label, size * LG), t)), x = cx - w * 0.5f;
        if (j.testFlags(juce::Justification::horizontallyCentred)) x = cx - tw * 0.5f;
        else if (j.testFlags(juce::Justification::right)) x = cx + w * 0.5f - tw;
        lay::rec->boxes.push_back({{x, y + size * 0.2f, tw, size * 1.0f}, t, false});
    }
}
/* the scale round a knob: fine ticks over its sweep, a dot at its start (at the top for the ones with a middle) */
void scale(juce::Graphics &g, float x, float y, float capD, bool bipolar, float span = 150.0f, int n = 31)
{
    const float r0 = capD * 0.5f + 3.0f, r1 = capD * 0.5f + 9.0f;
    g.setColour(col::legend.withAlpha(0.86f));
    for (int i = 0; i < n; i++) {
        float a = deg(-span + 2.0f * span * (float)i / (float)(n - 1));
        bool lng = i == 0 || i == n - 1 || (bipolar && i == n / 2);
        float rr = lng ? r1 + 3.0f : r1;
        g.drawLine(x + r0 * std::sin(a), y - r0 * std::cos(a), x + rr * std::sin(a), y - rr * std::cos(a), 1.15f);
    }
    if (lay::rec && n > 2) lay::rec->rings.push_back({{x, y}, r1 + 3.6f, span});
}
/* two small names by a scale's open ends (left and right, outside the ticks) */
void endNames(juce::Graphics &g, float x, float y, float capD, const juce::String &l, const juce::String &r, float size)
{
    const float rr = capD * 0.5f + 12.6f + 15.0f, cx = 0.707f * rr, cy = 0.707f * rr;
    legend(g, l, x - cx, y + cy - 0.7f * size, size, 34);
    legend(g, r, x + cx, y + cy - 0.7f * size, size, 34);
}
/* the small waveform pictures */
void glyph(juce::Graphics &g, int kind, juce::Point<float> c, float s)
{
    juce::Path p;
    const float w = s, h = s * 0.62f, x0 = c.x - w * 0.5f, y0 = c.y - h * 0.5f;
    if (lay::rec) lay::rec->boxes.push_back({{x0, y0, w, h}, "glyph " + juce::String(kind), false});
    switch (kind) {
    case 0:   /* sine */
        for (int i = 0; i <= 20; i++) {
            float t = (float)i / 20.0f;
            juce::Point<float> q(x0 + w * t, c.y - h * 0.5f * std::sin(t * 2.0f * PI));
            if (i == 0) p.startNewSubPath(q); else p.lineTo(q);
        }
        break;
    case 1: p.startNewSubPath(x0, y0 + h); p.lineTo(c.x, y0); p.lineTo(x0 + w, y0 + h); break;   /* triangle */
    case 2: p.startNewSubPath(x0, y0 + h); p.lineTo(x0 + w * 0.2f, y0 + h); p.lineTo(x0 + w * 0.2f, y0); p.lineTo(x0 + w * 0.6f, y0);
            p.lineTo(x0 + w * 0.6f, y0 + h); p.lineTo(x0 + w, y0 + h); p.lineTo(x0 + w, y0); break;    /* square */
    case 3: p.startNewSubPath(x0, y0 + h); p.lineTo(x0 + w, y0); p.lineTo(x0 + w, y0 + h); break;     /* saw */
    case 4: {   /* noise */
        juce::Random r(5);
        for (int i = 0; i < 9; i++) {
            float hh = h * (0.3f + 0.7f * r.nextFloat());
            p.startNewSubPath(x0 + w * (float)i / 8.0f, c.y - hh * 0.5f);
            p.lineTo(x0 + w * (float)i / 8.0f, c.y + hh * 0.5f);
        }
        break;
    }
    case 5: p.startNewSubPath(x0, y0); p.lineTo(x0 + w * 0.5f, y0 + h); p.lineTo(x0 + w, y0); p.lineTo(x0 + w, y0 + h); break;   /* saw down */
    default: break;
    }
    g.setColour(col::legend);
    g.strokePath(p, juce::PathStrokeType(1.5f, juce::PathStrokeType::mitered, juce::PathStrokeType::butt));
}
/* a section's tab on a frame line: a pale pill with the name in dark italic */
void tab(juce::Graphics &g, const juce::String &t, float cx, float y, float w = 50.0f)
{
    auto r = juce::Rectangle<float>(w, 20.0f).withCentre({cx, y});
    g.setColour(col::line);
    g.fillRoundedRectangle(r, 6.0f);
    if (lay::rec) lay::rec->boxes.push_back({r, "tab " + t, true});
    g.setColour(col::ink);
    g.setFont(font(Face::label, 14.0f * LG).italicised());
    g.drawText(t, r, juce::Justification::centred);
}
void pill(juce::Graphics &g, const juce::String &t, juce::Rectangle<float> r)
{
    g.setColour(col::line);
    g.fillRoundedRectangle(r, r.getHeight() * 0.5f);
    if (lay::rec) lay::rec->boxes.push_back({r, "pill " + t, false});
    g.setColour(col::ink);
    g.setFont(font(Face::label, 12.5f * LG));
    g.drawText(t, r, juce::Justification::centred);
}
} // namespace

void Panel::paintBackground(juce::Graphics &g, float sc)
{
    using namespace juce;
    auto face = Rectangle<float>(0, 0, (float)W, (float)H);
    drawPanelFace(g, face, sc);
    lay::Rec rec;
    static const bool check = std::getenv("DOPPELKOPF_LAYCHECK") != nullptr;
    if (check) lay::rec = &rec;
    /* the name: DOPPEL in the print's white, KOPF in the light's amber; what it is beside it */
    {
        g.setFont(font(Face::title, 46.0f));
        float x = 60.0f;
        g.setColour(col::legend);
        g.drawText("DOPPEL", Rectangle<float>(x, 26, 220, 54), Justification::centredLeft);
        float w1 = textWidth(font(Face::title, 46.0f), "DOPPEL");
        g.setColour(col::accent.withMultipliedSaturation(0.95f));
        g.drawText("KOPF", Rectangle<float>(x + w1 + 2.0f, 26, 200, 54), Justification::centredLeft);
        float w2 = textWidth(font(Face::title, 46.0f), "KOPF");
        g.setColour(col::legend.withAlpha(0.92f));
        g.setFont(font(Face::label, 24.0f));
        g.drawText("quad analog synthesizer", Rectangle<float>(x + w1 + w2 + 22.0f, 40, 320, 36), Justification::centredLeft);
    }
    /* the strips */
    g.setColour(col::line);
    const float lw = 2.0f;
    for (int c = 0; c < NCH; c++) {
        const float y0 = rowY(c), y1 = y0 + ROWH, mid = y0 + MID, ty = y0 + TY, by = y0 + BY;
        auto frame = Rectangle<float>(FX0, y0, FX1 - FX0, ROWH);
        g.setColour(col::line);
        g.drawRoundedRectangle(frame.reduced(lw * 0.5f), 14.0f, lw);
        if (lay::rec)
            for (auto e : {Line<float>(FX0, y0 + 1, FX1, y0 + 1), Line<float>(FX0, y1 - 1, FX1, y1 - 1), Line<float>(FX0 + 1, y0, FX0 + 1, y1), Line<float>(FX1 - 1, y0, FX1 - 1, y1)})
                lay::rec->lines.push_back(e);
        /* the number's tab in the top left corner */
        auto nt = Rectangle<float>(FX0, y0, 34, 34);
        Path tp;
        tp.addRoundedRectangle(nt.getX(), nt.getY(), nt.getWidth(), nt.getHeight(), 14.0f, 14.0f, true, false, false, true);
        g.fillPath(tp);
        g.setColour(col::ink);
        g.setFont(font(Face::title, 22.0f));
        g.drawText(String(c + 1), nt.translated(0, 1), Justification::centred);
        szoom::record(frame, nt);
        g.setColour(col::line);
        /* the dividers */
        lay::line(g, XD1, y0 + 8, XD1, y1 - 8, lw);
        lay::line(g, XD2, y0 + 8, XD2, y1 - 8, lw);
        lay::line(g, XD3, y0 + 8, XD3, mid, lw);
        lay::line(g, XLL, mid, XD5, mid, lw);
        lay::line(g, XLL, mid, XLL, y1 - 8, lw);
        lay::line(g, XD4, mid, XD4, y1 - 8, lw);
        lay::line(g, XD5, y0 + 8, XD5, y1 - 8, lw);
        tab(g, "VCO", (XD1 + XD2) * 0.5f, y0, 54);
        tab(g, "VCF", (XD2 + XD3) * 0.5f, y0, 54);
        tab(g, "EG", (XD3 + XD5) * 0.5f, y0, 46);
        tab(g, "LFO", XLW + 8, mid, 54);
        tab(g, "VCA", XVM + 8, mid, 54);
        /* the left */
        if (c == 0) {
            legend(g, "TRIG LOCK", XL - 28, y0 + 70, 11.5f, 80);
            legend(g, "440Hz", XL + 32, y0 + 70, 11.5f, 60);
        } else {
            legend(g, "VCO", XL - 32, y0 + 10, 11.5f, 40);
            legend(g, "OFF", XL, y0 + 10, 11.5f, 40);
            pill(g, "LFO", Rectangle<float>(36, 16).withCentre({XL + 34, y0 + 18}));
            pill(g, String(c) + " SYNC", Rectangle<float>(64, 17).withCentre({XL - 10, y0 + 72}));
            legend(g, juce::String::fromUTF8("\xe2\x96\xb6 ") + String(c + 1), XL + 38, y0 + 64, 12.0f, 40);
            scale(g, XL, y0 + 128, DF, true);
            endNames(g, XL, y0 + 128, DF, "VCO", "VCF", 11.5f);
            pill(g, String(c) + " FM", Rectangle<float>(54, 17).withCentre({XL - 10, y0 + 190}));
            legend(g, juce::String::fromUTF8("\xe2\x96\xb6 ") + String(c + 1), XL + 32, y0 + 182, 12.0f, 40);
        }
        legend(g, "TRIG", XL - 18, y0 + 250, 12.0f, 60);
        /* VCO */
        for (int i = 0; i < 6; i++) {
            float a = deg(A_WAVE[(size_t)i]), rr = DL * 0.5f + 14.0f;
            Point<float> q(XV1 + rr * std::sin(a), ty - rr * std::cos(a));
            if (i < 5) glyph(g, i, q, 14.0f);
            else legend(g, "EXT", q.x + 4, q.y - 8, 11.0f, 40);
        }
        legend(g, "WAVE", XV1, ty + 41, 13.0f);
        const char *oct[6] = {"4'", "8'", "16'", "32'", "HI", "LO"};
        for (int i = 0; i < 6; i++) {
            float a = deg(A_OCT[(size_t)i]), rr = DL * 0.5f + 12.0f;
            legend(g, oct[i], XV1 + rr * std::sin(a) + 0.0f, by - rr * std::cos(a) - 7.0f, 11.0f, 30);   /* (LO a hair up and out, clear of OCTAVE) */
        }
        legend(g, "OCTAVE", XV1, by + 46, 13.0f);
        scale(g, XV2, ty, DM, false);
        legend(g, "GLIDE", XV2, ty + 44, 13.0f);
        scale(g, XV2, by, DK, true);
        legend(g, "TUNE", XV2, by + 44, 13.0f);
        scale(g, XV3, ty, DM, true);
        legend(g, "EG INT", XV3, ty + 44, 13.0f);
        scale(g, XV3, by, DM, true);
        endNames(g, XV3, by, DM, "FRQ", "PWM", 10.5f);
        legend(g, "LFO INT", XV3, by + 44, 13.0f);
        /* VCF */
        scale(g, XF1, ty, DL, false);
        legend(g, "CUTOFF", XF1, ty + 48, 13.0f);
        scale(g, XF1, by, DM, false);
        legend(g, "RESONANCE", XF1, by + 44, 13.0f);
        scale(g, XF2, ty, DM, true);
        legend(g, "EG INT", XF2, ty + 44, 13.0f);
        scale(g, XF2, by, DM, false);
        legend(g, "LFO INT", XF2, by + 44, 13.0f);
        legend(g, "100", XTR - 30, ty - 37, 11.5f, 30);
        legend(g, "50", XTR - 30, ty - 12, 11.5f, 30);
        legend(g, "0", XTR - 30, ty + 12, 11.5f, 30);
        legend(g, "TRACK", XTR - 6, ty + 44, 13.0f, 70);
        /* EG */
        const char *egn[4] = {"ATTACK", "DECAY", "SUSTAIN", "RELEASE"};
        for (int i = 0; i < 4; i++) {
            scale(g, XEG[i], ty, DM, false);
            legend(g, egn[i], XEG[i], ty + 44, 13.0f);
        }
        /* LFO */
        glyph(g, 5, {XLW + 26, by - 34}, 12.0f);
        legend(g, "/", XLW + 38, by - 42, 11.0f, 10);
        glyph(g, 2, {XLW + 50, by - 34}, 12.0f);
        glyph(g, 0, {XLW + 28, by - 8}, 12.0f);
        legend(g, "S/H", XLW + 32, by + 12, 11.0f, 30);
        legend(g, "WAVE", XLW, by + 44, 13.0f, 60);
        {
            /* the SPEED / PHASE ring */
            const float rr = DK * 0.5f + 8.0f;
            g.setColour(col::line);
            Path arc;
            arc.addCentredArc(XLS, by - 1, rr, rr, 0.0f, deg(-140.0f), deg(140.0f), true);
            g.strokePath(arc, PathStrokeType(4.0f));
            if (lay::rec) lay::rec->rings.push_back({{XLS, by - 1}, rr + 2.0f, 140.0f});
            g.setColour(col::ink);
            for (int i = 1; i < 8; i++) {
                float a = deg(-140.0f + 280.0f * (float)i / 8.0f);
                g.drawLine(XLS + (rr - 3) * std::sin(a), by - 1 - (rr - 3) * std::cos(a), XLS + (rr + 3) * std::sin(a), by - 1 - (rr + 3) * std::cos(a), 1.2f);
            }
            scale(g, XLS, by - 1, DK + 18.0f, false, 140.0f, 2);
            if (c > 0) {
                pill(g, "0", Rectangle<float>(22, 14).withCentre({XLS - 56, by + 34}));
                pill(g, "180", Rectangle<float>(30, 14).withCentre({XLS + 58, by + 34}));
                legend(g, "PHASE / SPEED", XLS, by + 44, 13.0f, 110);
            } else
                legend(g, "SPEED", XLS, by + 44, 13.0f, 70);
        }
        /* VCA */
        legend(g, "ON", XVM + 30, by - 44, 11.5f, 30);
        glyph(g, 2, {XVM + 30, by - 8}, 12.0f);
        legend(g, "EG", XVM + 30, by + 12, 11.5f, 30);
        legend(g, "MODE", XVM, by + 44, 13.0f, 60);
        scale(g, XPAN, by, DM, true);
        legend(g, "PAN", XPAN, by + 44, 13.0f);
        scale(g, XVOL, by, DK, false);
        legend(g, "VOLUME", XVOL, by + 44, 13.0f);
        /* the jacks */
        legend(g, "EXT IN / VCO OUT", XJ, ty + 24, 11.5f, 110);
        legend(g, "OUT / INSERT", XJ, by + 24, 11.5f, 110);
    }
    /* the programming section (its zoom: a click on MASTER TUNE) */
    szoom::record(Rectangle<float>(PX - 118, 110, 240, (float)H - 140), Rectangle<float>(PX - 70, MY(244), 140, 20));
    scale(g, PX, MY(190), DV, true);
    legend(g, "MASTER TUNE", PX, MY(244), 13.0f, 140);
    {
        const char *ed[10] = {"PITCH BENDER (VCO)", "MODULATION WHEEL (PWM)", "AFTER TOUCH (VCF)", "VELOCITY (VCA EG)", "AUTO GLIDE",
                              "LEGATO", "LFO WAVE 1: SQUARE", "LFO MIDI CLOCK SYNC", "INTERNAL MIDI CLOCK", "MIDI CLOCK TEMPO (TAP)"};
        float y = MY(268.0f);
        for (int i = 0; i < 10; i++) {
            if (i == 8) y += 8.0f;
            pill(g, String(i + 1), Rectangle<float>(18, 13).withCentre({PX - 96, y + 7}));
            g.setColour(col::legend);
            g.setFont(font(Face::label, 10.5f * LG));
            g.drawText(ed[i], Rectangle<float>(PX - 84, y, 200, 14), Justification::centredLeft);
            y += 14.5f;
        }
        /* the dashed line from the list down to EDIT */
        g.setColour(col::line);
        float dash[] = {5.0f, 4.0f};
        g.drawDashedLine(Line<float>(PX - 108, MY(278), PX - 108, MY(682)), dash, 2, 1.2f);
        g.drawDashedLine(Line<float>(PX - 108, MY(682), PX - 58, MY(682)), dash, 2, 1.2f);
    }
    {
        auto an = selectAngles();
        for (int i = 0; i < 16; i++) {
            float a = deg(an[(size_t)i]), rr = 39.0f + 18.0f;
            legend(g, String(i + 1), PX + rr * std::sin(a), MY(516) - rr * std::cos(a) - 8.0f, 11.5f, 26);
        }
        legend(g, "SELECT / SEQ", PX, MY(584), 13.0f, 140);
    }
    pill(g, "EDIT", Rectangle<float>(46, 16).withCentre({PX - 34, MY(682)}));
    legend(g, "MIDI CH", PX + 34, MY(673), 12.5f, 70);
    {
        const char *pm[6] = {"M1", "M2", "D1", "D2", "P1", "P2"};
        for (int i = 0; i < 6; i++) {
            float a = deg(A_PLAY[(size_t)i]), rr = DV * 0.5f + 22.0f;
            legend(g, pm[i], PX + rr * std::sin(a), MY(784) - rr * std::cos(a) - 8.0f, 11.5f, 30);
        }
        legend(g, "PLAYMODE", PX, MY(836), 13.0f, 140);
    }
    scale(g, PX, MY(940), 90, false);
    legend(g, "MASTER VOLUME", PX, MY(994), 13.0f, 150);
    legend(g, "HEADPHONES", PX, MY(1092), 12.0f, 150);
    /* the maker's tag: a worn sticker bottom right */
    {
        Graphics::ScopedSaveState ss(g);
        g.addTransform(AffineTransform::rotation(-0.018f, PX + 28, (float)H - 34));
        drawTag(g, Rectangle<float>(PX - 56, (float)H - 54, 166, 38), col::legend.withAlpha(0.92f), RectanglePlacement::centred);
    }
    for (Point<float> s : {Point<float>(16, 16), Point<float>((float)W - 16, 16), Point<float>(16, (float)H - 16), Point<float>((float)W - 16, (float)H - 16),
                           Point<float>(16, (float)H * 0.5f), Point<float>((float)W - 16, (float)H * 0.5f)})
        drawScrew(g, s, 5.0f);
    drawPanelEdge(g, face);
    /* a few years on stage: dust and smudges between the controls, never on them */
    std::vector<Rectangle<float>> keepOut, knobs;
    for (auto *c : getChildren())
        if (c->isVisible()) {
            if (auto *k = dynamic_cast<Knob *>(c)) knobs.push_back(k->cap() + k->getPosition().toFloat());   /* (round: dust may lie at its foot) */
            else keepOut.push_back(c->getBounds().toFloat());
        }
    if (check) {
        lay::rec = nullptr;
        std::fprintf(stderr, "LAYOUT: %d problems\n", lay::report(rec));
    }
    rvart::wear(g, face, 1.0f / sc, {{XF1, rowY(0) + TY}, {XF1, rowY(1) + TY}, {XVOL, rowY(0) + BY}, {PX, MY(940)}, {XEG[3], rowY(0) + TY}}, keepOut, knobs);
}

void Panel::paint(juce::Graphics &g)
{
    float sc = g.getInternalContext().getPhysicalPixelScaleFactor();
    float full = sharp.full(sc);
    if (!keptTried) {   /* (a window opened again: the picture the last one drew, if it fits) */
        keptTried = true;
        if (keptFace->img.isValid() && std::abs(keptFace->scale - full) < 0.01f) { background = keptFace->img; backgroundScale = full; }
    }
    if (sharp.remake(background, backgroundScale, full)) {
        backgroundScale = full;
        background = swtd::picture(juce::Image::RGB, juce::jmax(1, (int)std::ceil(W * full)), juce::jmax(1, (int)std::ceil(H * full)), true);
        juce::Graphics bg(background);
        bg.addTransform(juce::AffineTransform::scale(full));
        paintBackground(bg, full);
        keptFace->img = background; keptFace->scale = full;
    }
    g.drawImage(background, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    sharp.draw(g, sc, backgroundScale, [this](juce::Graphics &zg, float d) { paintBackground(zg, d); });
}

/* the palette under the light: at night the print, the frames and the steel take the bulb's warmth */
void Panel::applyLight()
{
    rvui::setTheme(7);
    if (nightLook) {
        auto warm = [](juce::Colour c) {
            auto f = [](juce::uint8 v, float k) { float x = std::pow((float)v / 255.0f, 2.2f) * k; return (juce::uint8)juce::jlimit(0, 255, (int)std::lround(std::pow(x, 1.0f / 2.2f) * 255.0f)); };
            return juce::Colour(f(c.getRed(), BULB_R), f(c.getGreen(), BULB_G), f(c.getBlue(), BULB_B));
        };
        col::legend = warm(col::legend);
        col::line = warm(col::line);
        col::chassis = warm(col::chassis);
        rvart::setTint(BULB_R, BULB_G, BULB_B);
    } else
        rvart::setTint(1.0f, 1.0f, 1.0f);
    rvart::releaseRendered();
    nightMap = juce::Image();
}

void Panel::setNight(bool on)
{
    nightLook = on;
    winsize::remember("DOPPELKOPF", {{"night", on ? 1.0 : 0.0}});
    applyLight();
    for (auto *c : getChildren()) c->repaint();
    redrawPanel();
}

/* the desk lamp's light over the whole picture: a quarter-size map, stretched smooth - each pixel the colour that,
 * laid over the panel, leaves of it what the lamp lights (lum) and warms it a little (the shade's warm bulb) */
void Panel::paintOverChildren(juce::Graphics &g)
{
    using namespace juce;
    if (!nightLook) return;
    if (!nightMap.isValid()) {
        const int w = W / 4, h = H / 4;
        nightMap = swtd::picture(Image::ARGB, w, h, false);
        Image::BitmapData bd(nightMap, Image::BitmapData::writeOnly);
        const float wr = 1.0f, wg = 0.62f, wb = 0.30f, warm = 0.0f;     /* (the bulb's colour is in the parts themselves) */
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                const float lum = lampAt(((float)x + 0.5f) * 4.0f, ((float)y + 0.5f) * 4.0f);
                const float A = 1.0f - lum * (1.0f - warm);              /* (the colour left: c * lum * (1 - warm) + bulb * warm * lum) */
                const float k = warm * lum;
                auto *p = (PixelARGB *)bd.getPixelPointer(x, y);
                p->setARGB((uint8)jlimit(0, 255, (int)std::lround(A * 255.0f)), (uint8)jlimit(0, 255, (int)std::lround(k * wr * 255.0f)),
                           (uint8)jlimit(0, 255, (int)std::lround(k * wg * 255.0f)), (uint8)jlimit(0, 255, (int)std::lround(k * wb * 255.0f)));
            }
    }
    g.setImageResamplingQuality(Graphics::highResamplingQuality);
    g.drawImage(nightMap, getLocalBounds().toFloat(), RectanglePlacement::stretchToFit);
    /* what glows by itself: the LEDs, the program window's letters */
    for (auto *c : leds)
        if (auto *l = dynamic_cast<Led *>(c))
            l->paintGlow(g, c->getBounds().toFloat().getCentre());
    if (auto *w = dynamic_cast<Window *>(window)) {
        Graphics::ScopedSaveState ss(g);
        g.setOrigin(w->getPosition());
        w->paintText(g, w->getLocalBounds().toFloat().reduced(4.0f));
    }
}

void Panel::timerCallback()
{
    for (auto *l : live)
        l->poll();
    if (int i = watch.poll(proc); i >= 0 && isShowing()) {
        auto *moved = proc.getParameters()[i];
        for (int p = 0; p < NPARAM; p++)
            if (proc.param(p) == moved) { touch(p); break; }
    }
}

std::vector<szoom::Section> Panel::zoomSections()
{
    return szoom::collect([this](juce::Graphics &g) { paintBackground(g, 1.0f); });
}

/* ============================================================================== the editor === */
DoppelkopfEditor::DoppelkopfEditor(DoppelkopfProcessor &p) : AudioProcessorEditor(&p), proc(p), panel(p)
{
    addAndMakeVisible(panel);
    panel.setBounds(0, 0, DoppelkopfPanel::W, DoppelkopfPanel::H);
    zoom.setSections(swtd::HelpSettings::zoom() ? panel.zoomSections() : std::vector<szoom::Section>());
    const double W = DoppelkopfPanel::W, H = DoppelkopfPanel::H;
    auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        area = d->userArea;
    double fit = juce::jmin((area.getWidth() - 40) / W, (area.getHeight() - 90) / H);
    fit = juce::jlimit(0.3, 1.6, fit);
    /* the first time: at most 100 % and about 70 % of the screen (a host's own frame round it); after that as it was
       left, never larger than the screen */
    double first = juce::jmin(1.0, 0.70 * area.getWidth() / W, 0.70 * area.getHeight() / H);
    const double keptScale = (double)proc.uiScale.load();
    const bool keptSet = proc.uiScaleSet;
    setResizable(true, true);
    setResizeLimits((int)(W * 0.3), (int)(H * 0.3), (int)(W * juce::jmax(0.5, fit)), (int)(H * juce::jmax(0.5, fit)));
    getConstrainer()->setFixedAspectRatio(W / H);
    double s = keptSet ? keptScale : winsize::last("DOPPELKOPF", first);
    s = juce::jlimit(0.3, fit, s);
    sized = true;
    setSize((int)std::lround(W * s), (int)std::lround(H * s));
    edit = std::make_unique<EditPage>(proc, [this] { showEdit(false); });
    addChildComponent(*edit);
    panel.onEdit = [this](bool on) { showEdit(on); };
    help.withManual(kManual, juce::String::fromUTF8("DOPPELKOPF"));
    help.withZoom();
    help.onChange = [this] { zoom.setSections(swtd::HelpSettings::zoom() ? panel.zoomSections() : std::vector<szoom::Section>()); };
    addAndMakeVisible(help);
    placeHelp();
    swtd::fitToScreen(*this);
    tips.setFinder([](juce::Component &c, juce::Point<int>) -> swtd::Found {
        if (auto *k = dynamic_cast<Knob *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Slide *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Cap *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Jack *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<Window *>(&c)) return k->tip();
        if (auto *k = dynamic_cast<TextKey *>(&c)) return k->tip();
        return {};
    });
    if (std::getenv("DOPPELKOPF_EDIT") != nullptr)   /* (the picture tool: the page open) */
        showEdit(true);
    if (welcome::pending("DOPPELKOPF")) {
        welcome::Card::Info wi;
        wi.plugin = "DOPPELKOPF";
        wi.title = "DOPPELKOPF";
        wi.glow = rvui::col::accent;
        for (int i = 1; i < dk::NFACTORY && i <= 3; i++) {
            juce::String n(dk::FACTORY[i].name);
            wi.signature.add(n.startsWith("SIG ") ? n.substring(4) : n);
        }
        welcomeCard = std::make_unique<welcome::Card>(wi);
        welcomeCard->onClose = [sp = juce::Component::SafePointer<DoppelkopfEditor>(this)] {
            if (sp != nullptr) sp->welcomeCard.reset();
        };
        addAndMakeVisible(*welcomeCard);
        welcomeCard->setBounds(getLocalBounds());
    }
}

DoppelkopfEditor::~DoppelkopfEditor()
{
    if (sized && getWidth() > 0) {
        double s = (double)getWidth() / (double)DoppelkopfPanel::W;
        proc.uiScale = (float)s;
        proc.uiScaleSet = true;
        winsize::remember("DOPPELKOPF", s);
    }
}

void DoppelkopfEditor::placeHelp()
{
    /* (in the header, right of PHONE) */
    help.place(0.952f, 0.047f, 0.022f);
}

void DoppelkopfEditor::showEdit(bool on)
{
    if (on && edit->getBounds().isEmpty())
        resized();   /* (the page is made after setSize(): without this it had no size until the window was resized) */
    edit->setVisible(on);
    if (on) {
        edit->toFront(true);
        edit->grabKeyboardFocus();
    }
    help.toFront(false);
}

void DoppelkopfEditor::resized()
{
    const float s = (float)getWidth() / (float)DoppelkopfPanel::W;
    if (edit != nullptr) {
        edit->setTransform(juce::AffineTransform::scale(s));
        edit->setBounds((DoppelkopfPanel::W - EditPage::W) / 2, 230, EditPage::W, EditPage::H);
    }
    if (welcomeCard != nullptr)
        welcomeCard->setBounds(getLocalBounds());
    placeHelp();
    zoom.resized();
    if (!sized)
        return;
    proc.uiScale = s;
    proc.uiScaleSet = true;
    winsize::remember("DOPPELKOPF", (double)s);
}
