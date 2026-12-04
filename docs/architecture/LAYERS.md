# Layers A–D and the layer mixer (request 234)

Yan: "we need layers ABCD where drums can play alongside other elements / or an intuitive mixer". Delivered in 0.0.68.

**Model.** Up to four layers, each a complete patch with its own runtime, play together on the shared transport.
- **Player:** `src/modular/player.h`. Every layer has its own crossfade, patch gain and mixer strip:
  - level (0–1.5), pan, mute and solo;
  - Keys: play from the keyboard while another layer is selected;
  - a post-fader meter.

  The layers are summed before the master compressor and limiter. `publish()` and `gain` address the selected layer, so single-patch code and tests are unchanged.
- **Editor:** `app/RackEditor.h`. The selected layer lives in the usual `document`, `handles` and `routeHandles`. Selecting another layer stores those and restores the other's; runtimes are not touched, so every layer keeps playing.
  - An empty layer stays empty and silent until a preset is loaded into it (request 239). The first module added to an empty layer is routed to the output.
  - Rolls, undo, views, the Sequencer and Drums shortcuts and the windows all follow the edited layer.
  - Windows of the layer being left close.
- **Keys** reach the selected layer, and any layer with Keys on.
- **Tempo** is shared. A preset brings its tempo only when no other layer is in use.

**Interface.** In row two of the header, A B C D select the layer being edited: the edited one is lit, and empty ones are dimmed. Their tooltips name what each plays. **Mix** opens the mixer. Each strip has its name, Edit, a fader with meter, pan, M, S, Keys and Clear. Clear stops any layer, including the one being edited, and leaves it empty.

**Multi option (request 241).** The header's **Multi** button switches between a single-patch instrument and a multi. The preference `multiMode` stores it, and it defaults to off.
- **Off:** only the selected layer sounds (`Player::selectedOnly`). A–D and Mix are hidden.
  - Other layers do not receive keys. They fade (about 60 ms) and then stop rendering: `LayerMix::running` turns false, and a pending crossfade is retired.
  - Layer contents are kept for when Multi is on again.
- **On:** A–D, Mix and every layer play.

**Saving.** Save stores the edited layer as a patch. With Multi on, Save opens the separate Save multi dialog (`app/MultiSaveDialog.h`): layers, name, category, tags with completion, and description. It also offers "Save layer X as a patch instead". A multi is saved to `Presets/Multis/`.

**Browsing.** The browser has **Patches** and **Multis** tabs (`PresetFilter::multis`), so the two lists never mix.
- **Opening:** it always opens on Patches (request 242), because filling layers is the common task while editing a multi.
- **Multi on:** the Patches tab and Load button name the edited layer ("Patches > C", "Load into C").
- **Header:** in Multi mode it shows the multi's name, and the arrows and star act on multis. The arrows step through multis without changing the browser's tab (`PresetBrowser::step(from, delta, multis)`). The 0.0.72 save-form switch and Multis collection (request 240) are replaced. Loading a patch fills the edited layer; loading a multi restores every layer. Settings > Layers A to D has Save multi to a file and Open a multi file (`*.optisynthset`). A set holds every layer's patch, its preset key, the mixer, the shared tempo and the edited layer. Opening one prepares every layer before anything changes, so a bad file leaves the current set playing.

**Checks.** Ten Player checks in the modular suite:
- A and B sound together;
- mute and solo;
- keys reach only the selected layer unless Keys is on;
- pan;
- clearing a layer;
- four layers render without allocation.

The native suite's `layers-check.txt` covers selecting, tempo, the shortcuts, the mixer, set save and open, and Clear. A mixer capture is in `build/reviews/0.0.68/layer-mixer.png`.

**Not yet.** Per-layer effects sends, MIDI channel routing, and layers saved as part of an ordinary preset.

### Sequence downbeats in 0.0.76

All layers receive the same sample-by-sample transport position and BPM. The first patch in an otherwise empty rack supplies the initial BPM. Further patches keep the header BPM while another layer is populated. Opening a saved multi restores its own tempo. Stop/Play pauses and resumes the shared beat counter. Restart seeks it to zero and preserves the play/stop state.

Layer loads are immediate. Optidrummer schedules against the shared beat position. Probability and Orbit set a local origin when they first render, and Performance resets its tracks to the current beat on first render and on transport start. A layer added during playback can therefore begin its own first step between beats. The Performance pattern-launch quantisation setting governs launches within that sequencer.

In an offline test using the release objects, two identical sixteenth-note Probability patches ran at 120 BPM. Layer B joined at 1.375 quarter notes from the start. A showed step 6 and B showed step 1. On the next shared sixteenth A showed step 7 and B still showed step 1. Restart returned the transport to zero, but B retained its local origin and reached step 12 an eighth of a quarter note later while A remained on step 1. The shared Restart tooltip promises a common beat one, so retaining this offset is a defect. A fresh load of both layers with the transport stopped at zero avoids the offset. [Measured playheads](../../build/reviews/multi-sync-246/transport.txt)

### Restarting a Multi in 0.0.91

Press **Restart** to return Probability and all four Orbit rings to the shared downbeat, including a layer loaded between steps. Restart while stopped sets up the same downbeat for Play. A layer suspended in single-patch mode also follows the restarted grid when Multi resumes.

Loading either sequencer during playback still starts it immediately. Its own reset button can deliberately offset it against another layer. Use the header Restart to bring them back together. Stop then Play alone pauses and resumes the transport. A next-bar launch option for loading a layer remains open.

### Quick inserts in 0.0.77

In **Multi → Mix**, each loaded A–D strip has two independent switches. **Low cut** is a stereo 12 dB/octave high-pass filter with a 20–2,000 Hz cutoff, initially 80 Hz. **Compressor** is stereo-linked at 3:1, with a 10 ms attack, 120 ms release and unity makeup. Lower the threshold from its initial −18 dB to compress more. The reduction readout shows how much gain the compressor takes off.

The layer signal passes through low cut, then compression, before patch gain, strip fader, pan and the master stage. Lowering the strip fader preserves the compressor's action. The strip controls the sum from that layer. For independent balances inside a patch, route its sources to the rack Mixer or Stereo mixer. Inserts start bypassed, save in the multi and bypass when Multi is off. Older multis open with dry strips.

### Master output mixer in 0.0.79

**Output mix** beside the keyboard is available in single and Multi modes. **Master output** controls all layers after master dynamics. Its level is an app preference. The peak readout follows the resulting signal.

To bring a second audio path to the master, click its output jack and choose **Add to output mix (start muted)**. Raise its fader in Output mix. **Remove from output mix** removes only that parallel feed. Per-voice sounds reach the output through their voice mixer.

**Patch outputs** trims the actual finished outputs of the selected patch before they are summed. **Rack mixer inputs** names the upstream module and socket feeding each connected A/B channel of an audible rack mixer. These trims multiply the rack's existing gain and modulation. The label shows the rack gain so a muted source can be traced. The same endpoint wired to both inputs is identified. A solo isolates one input of that mixer, or one output in the final sum. Trims save with the patch. Solo is temporary and restores the levels when the mixer closes.

**Listen after** auditions the signal immediately after a selected processing stage. Downstream processing continues running and resuming Finished patch restores its output. The list exposes connected audio outputs running once per rack. Polyphonic signals become available at their voice mixer. A solo upstream of a shared delay or reverb lets its existing tail decay. Listening after a stage compares consecutive signals and does not extract a wet-only stem from a shared effect.
