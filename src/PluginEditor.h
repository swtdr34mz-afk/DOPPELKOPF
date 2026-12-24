/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DOPPELKOPF) */
/* The editor: the quad synth's panel as it stands on a desk - four channel strips one under the other (VCO, VCF, EG,
 * LFO, VCA, the jacks), the programming section down the right (MASTER TUNE, SELECT/SEQ, EDIT and MIDI CH, PLAYMODE,
 * MASTER VOLUME). Black powder-coated steel, ivory and khaki star knobs that turn as a whole, chrome slide switches,
 * one amber light. Above the strips: the name, the program's window (the sound's name, or what was touched and its
 * value), the program keys, PHONE and the ?. EDIT and MIDI CH open the settings the original hides behind its TRIG
 * keys, all at once: eight switches and the MIDI channel for each strip, the clock, MPE, VCM. 1748 x 1276, scaled to
 * the window: drag the corner. */
#pragma once
#include "TipsText.h"
#include "ManualText.h"
#include "PluginProcessor.h"
#include "ui/Look.h"
#include "ui/Render.h"
#include "SectionZoom.h"
#include "SwtdWelcome.h"
#include "../common/SwtdPicture.h"

namespace swtdkeep { struct Face { juce::Image img; float scale = 0; }; }   /* the panel's picture, shared by the windows of this plugin */

class DoppelkopfPanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int W = 1748, H = 1276;
    explicit DoppelkopfPanel(DoppelkopfProcessor &);
    ~DoppelkopfPanel() override;
    void paint(juce::Graphics &) override;
    void paintOverChildren(juce::Graphics &) override;
    DoppelkopfProcessor &proc;
    szoom::Sharp sharp;
    std::vector<szoom::Section> zoomSections();

    int shownParam = -1;                        /* a parameter in hand (-1: none) */
    double shownAt = 0.0;
    juce::String message;
    double messageAt = 0.0;
    void touch(int p);
    void say(const juce::String &m);
    juce::String windowText() const;
    void programMenu(juce::Rectangle<int> screen);
    void writeDialog();
    void stepProgram(int d);
    void showEdit(bool on);
    struct Live {
        virtual ~Live() = default;
        virtual void poll() = 0;
    };
    void redrawPanel()
    {
        background = juce::Image();
        repaint();
    }
    std::function<void(bool)> onEdit;            /* (the EDIT page: shown or hidden by the editor) */
    juce::Rectangle<float> phoneArea() const { return phoneR; }

private:
    void timerCallback() override;
    void build();
    void paintBackground(juce::Graphics &, float sc);
    rvui::Look look;
    std::vector<std::unique_ptr<juce::Component>> parts;
    std::vector<Live *> live;
    juce::Image background;
    juce::SharedResourcePointer<swtdkeep::Face> keptFace;   /* (kept while the plugin is loaded) */
    bool keptTried = false;
    swtd::ParamWatch watch;
    float backgroundScale = 0.0f;
    juce::Component::SafePointer<juce::AlertWindow> dialog;
    juce::Rectangle<float> phoneR;
    juce::Image nightMap;                        /* (the desk lamp's light over everything: see paintOverChildren) */
    std::vector<juce::Component *> leds;
    juce::Component *window = nullptr;
public:
    void setNight(bool on);
    void applyLight();
    template <class T, class... A> T *add(A &&...a);
};

class DoppelkopfEditor : public juce::AudioProcessorEditor
{
public:
    explicit DoppelkopfEditor(DoppelkopfProcessor &);
    ~DoppelkopfEditor() override;
    void resized() override;
    void placeHelp();
    void showEdit(bool on);
    bool sized = false;

private:
    DoppelkopfProcessor &proc;
    juce::SharedResourcePointer<rvui::UiResources> resources;
    DoppelkopfPanel panel;
    szoom::Driver zoom{*this, panel, (float)DoppelkopfPanel::W, (float)DoppelkopfPanel::H, rvui::col::legend, rvui::col::legend, &panel.sharp};
    swtd::Tips tips{this, "doppelkopf", kTips};
    swtd::ValueEntry values{this, tips};
    swtd::HelpButton help{"doppelkopf"};
    std::unique_ptr<juce::Component> edit;       /* the EDIT page, over the panel */
    std::unique_ptr<welcome::Card> welcomeCard;
    swtd::SoftWindow softWindow{*this};          /* Windows: drawn in software (SwtdPicture.h) */
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DoppelkopfEditor)
};
