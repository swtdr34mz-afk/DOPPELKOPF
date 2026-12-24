# Changes

## Unreleased

## 1.9
- Turning a knob or automating it is smooth now: levels, effects and modulation amounts no longer move in small steps <!-- no-announce -->

## 1.8
- MPE: the slide (CC 74) no longer shuts the filter on controllers that start it at 0 (like the Osmose). New MPE SLIDE menu: UP ONLY (new default), AROUND KNOB (the old way, kept by older projects) or OFF, plus its depth. <!-- no-announce -->

## 1.7
- Windows: dragging the window's corner is smooth again. One picture is stretched, and drawn sharp the moment you stop. <!-- no-announce -->

## 1.6
- Windows: the open window needs less CPU while knobs move, by automation or MIDI. It looks the same as before. <!-- no-announce -->
- While you drag the window's corner the panel is only stretched, and drawn sharp again the moment you stop. <!-- no-announce -->
- A knob moved by automation is drawn the quick way while it turns, as under the mouse, and in full the moment it rests. <!-- no-announce -->

## 1.5
- MIDI Learn keeps the channel: the same CC on two channels can drive two controls (CH1 CC45 and CH2 CC45); CCs learned before still answer on every channel <!-- no-announce -->
- Fix: a knob turned with the mouse wheel just before the window closes no longer loses its automation in the DAW <!-- no-announce -->

## 1.4
- Fix: knobs and the mouse wheel send the DAW one clean automation move each (no stuck touch, no jagged curve); trackpad scrolling no longer races; the phone remote keeps the order of quick moves. <!-- no-announce -->

## 1.3
- Sound tuned against recordings of a real PERfourMER MKII, measured with C0PYC4T
- Oscillators: sine and triangle shaped like the hardware's, every wave at its measured level, a cleaner signal path
- CUTOFF follows the hardware's curve: the sweep sits between about 35 and 75 %, above that the filter is wide open
- RESONANCE as on the hardware: no self-oscillation, and more resonance costs level
- Envelope times as measured: ATTACK up to about 4 s, DECAY and RELEASE with long analog tails
- Steadier tuning: the drift is down to about a cent
- Saved sounds and projects keep their sound: older programs are converted on loading

## 1.2
- Fix: the window opens again at once - the drawn panel stays ready while the plugin is loaded instead of being drawn anew every time <!-- no-announce -->

## 1.1
- Windows: no longer needs the Visual C++ runtime installed – fixes the plugin not showing up in some DAWs (e.g. Ableton Live on Windows 10). <!-- no-announce -->

## 1.0.13
- Fix: the EDIT and MIDI CH buttons open the settings page again (it had no size until the window was resized).

## 1.0.12
- Look: the Ko-fi cup has a rim now. <!-- no-announce -->

## 1.0.11
- Sound: VCM key follow - each voice card now also has its own slight tuning scale, spot on at middle C and a few cents sharp or flat towards the ends of the keyboard, like the expo converters of real voice cards. <!-- no-announce -->

## 1.0.10
- New: a small Ko-fi button beside the ? (and "Support me on Ko-fi" in its menu). <!-- no-announce -->
- New: the Mac app has its own icon. <!-- no-announce -->
- Fix: built with JUCE 8.0.15 (window under Wine). <!-- no-announce -->

## 1.0.9
- Fix: a fast swipe on the phone remote could crash the DAW; a wrong key from one device no longer locks out your phone. <!-- no-announce -->
- Fix: program changes no longer click for a moment; MPE no longer switches itself on after a stuck note; MIDI Learn now writes clean automation; a project keeps its program by name. <!-- no-announce -->

## 1.0.8
- Fix: presets you moved or deleted (e.g. the Legacy folder) no longer come back on the next start or update. <!-- no-announce -->

## 1.0.7
- Sound: more analogue - the oscillators drift slowly like real VCOs (a gentle wander every few seconds instead of a fast wobble). <!-- no-announce -->

## 1.0.6
- MIDI Learn in the plugin itself: right click on a control, "MIDI Learn", move a knob on your controller - works in every DAW (Ableton too) and the Standalone; "Forget MIDI" removes it; saved with the project <!-- no-announce -->

## 1.0.5
- WAVE and OCTAVE: the printed positions now sit evenly and symmetrically round the knob

## 1.0.4
- Fixed: old hover-tip texts could stay on screen over the panel after the tip faded out (Windows, e.g. Studio One) until the window was resized. <!-- no-announce -->

## 1.0.3
- HiDPI screens (Cubase on Windows at 150 % or 200 %): the window fits the screen, resize corner included <!-- no-announce -->

## 1.0.2
- Smoother filter knobs (two smoothing stages, so DAW automation and the knob's steps glide without stairs) <!-- no-announce -->

## 1.0.1
- MPE now switches itself on as soon as an MPE controller plays (or sends its MPE message) - no setting needed. The MPE switch still forces it on. <!-- no-announce -->

## 1.0.0
- DOPPELKOPF: the first version - a quad analog synthesizer in the spirit of the Vermona PERfourMER MKII: four complete mono synths side by side.
- Each strip: VCO (sine, triangle, square, saw, noise, the audio input, HI/LO free-running), a 24 dB ladder filter that gets louder as it whistles, ADSR, LFO, VCA (EG, Gate, On).
- Strips 2-4: hard sync or LFO sync to the strip above, FM from the whole strip above into the pitch or the cutoff.
- Six playmodes: Mono 1 (unison), Mono 2 (one after another), Duo 1 and 2, Poly 1 and 2 - and a MIDI channel for each strip.
- TRIG keys with twelve built-in sequences, clock-synced LFOs (host or internal clock), the EDIT page with every setting at once.
- Each strip on its own output (Ch 1-4), VCM, MPE, the phone remote, a manual and tooltips built in.
- Windows VST3 and CLAP, Mac VST3, AU, CLAP and Standalone with installer, Linux VST3, LV2, CLAP and Standalone.
- Panel: more room, every scale clear of lines, tabs and names; columns spread evenly
- A little more life on the panel: dust, fine lint, dust settled at the knobs' feet

