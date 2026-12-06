# Optisynth status — 6 December 2026

[Listening files](../../build/auditions) · [UI reviews](../../build/reviews) · [Build and test logs](../../build/logs). Requests 153–155 record the repeated file-management issue and its correction in the [engineering log](ENGINEERING_LOG.md#27-november-2026--repeated-failure-to-manage-files-requests-153155).

**VST3 0.1.8 (323).** Matrix and the dedicated sequencer editors open inside the instrument. The Sequencer shortcut focuses the module for inline editors such as Memory loom. **Multi** enables four layers per track. **Browse → Multis** opens saved four-layer instruments. [VST3 guide](../architecture/MODULAR_VST3.md)

**VST3 0.1.7 (322).** Hosted knobs show their live LFO position whenever the host is processing audio. Verified on Sine ensemble Level with the song transport stopped. [Installed check](../../build/reviews/vst3-movement-322/installed.log)

**Reference Studies (316–317).** Eleven editable presets are installed in the preset library. Rain remembers now self-clocks and Cistern has a brighter, longer drip (319–320). Search for **Reference** in Browse. [Patch guide](../research/modules/PATCH_REFERENCES.md#playable-optisynth-editions) · [Listen to all eleven](../../build/auditions/Reference%20studies/Reference%20studies%20-%20eleven%20excerpts.wav)

**Open playback report (311).** Applying a Probability variation produced one audible note in Yan’s session. A four-loop test of the pictured variation produced 14 measured pitches. The affected rack has yet to be identified. [Investigation](ENGINEERING_LOG.md#5-december-2026--audible-pitches-after-probability-apply-311)

**Active voice work (request 331).** Oberheim first, then Prophet-5 Rev 3, Moog and Buchla wavefolding modules. The sampled keyboard and drum-voice plans are parked for now. The first Oberheim filter study is playable from Browse under **SEM filter study - Reed pair**. [Order, measurements and next comparison](../research/instruments/CLASSIC_PLAYABLE_PATCHES.md#component-work-in-playing-order-request-331)

**Reference listening (request 332).** Use Yan’s installed synth recreations for matched offline A/Bs. Supply both sounds and measured differences. Yan can judge musical preference without needing to recognise a vintage instrument from memory. [First SEM V2 A/B](../research/instruments/ARTURIA_REFERENCE_COMPARISON.md#sem-v2-listening-ab-request-332)

**SEM envelope comparison (request 333).** Reference Studies now contains two keyboard patches, **SEM contour - Short keys** and **SEM contour - Slow swell**, with timing calibrated to Arturia SEM V2. [Listen and compare](../research/instruments/ARTURIA_REFERENCE_COMPARISON.md#sem-amplitude-contour-request-333)

**SEM filter-envelope presets (334–335).** Copper tongue and Opening reed are installed with the earlier studies in `Reference Studies/Oberheim SEM`. The fast bass tracks the reference through repeated notes. The slow reed still differs when played twice in quick succession. [Measurements and A/B](../research/instruments/ARTURIA_REFERENCE_COMPARISON.md#sem-filter-envelope-and-repeated-notes-requests-334335)

**Standing programme:** faithful reproductions of sophisticated modules. See
[MODULE_PROGRAMME.md](MODULE_PROGRAMME.md) for the order, the criteria for done,
and the current status. It is not cancelled by later requests (request 136).

Requests 282–283 discuss a paid release. Yan values the patch already playing and is considering keeping arrangement-ready patches for his own music. Pricing, trial terms, the public patch selection and an Audio Unit for Logic remain open. The module programme retains its existing order.

**Modular VST3 preview, 4 December (requests 285, 287, 290–291 and 293).** Version 0.1.1 gives each instrument track the standalone Panel, Modular and Flow views. The track owns the sound and DAW state while the rack window is closed. Library scanning starts on browsing or preset stepping. Live reported 121 ms to create the previous processor. The later process sample captured a responsive event loop, so the reported beach ball remains undiagnosed. The signed update is installed at `~/Library/Audio/Plug-Ins/VST3/Optisynth.vst3`. The isolated host checked filter bypass, gain, resizing, open-window restore, fresh-instance audio recall and transport against that installed path. Yan verifies the next launch in Live. Multi-file recall and host automation remain on the port plan. [Port notes](../architecture/MODULAR_VST3.md)

**VST3 0.1.3 patch tempo (request 297).** Each rack can use its saved BPM for clocked delays and sequencers. The transport row’s **Use patch tempo** switch enables BPM editing and travels with the rack and host session. Earlier patches follow the host. Play, stop and seek remain host-controlled. [Installed timing and editor checks](../../build/reviews/vst3-patch-tempo-297/installed.txt)

**VST3 favourites (request 296).** The standalone held 118 ratings while the original VST3 preferences held none. All 118 star values were restored. In the earlier single-rack build, the Patches tab showed 117 favourites. The remaining favourite was a multi. The shared browser refreshes the standalone library ratings and folders on Browse. Individual hosted rating changes persist across plug-in instances. [Installed browser check](../../build/reviews/vst3-favourites-296/installed-check.txt)

**Halo delay cascade sympathetic (request 286).** Yan confirmed that Hold on a Dual looping delay caused the live drone. Channel A of delay two was held in the saved patch. A fresh recall has an empty loop, while engaging Hold during playback sustained a captured slice after Stop. [Offline comparison](../../build/studies/playing-tone-286/comparison.txt)

The [2 December drum review and queue](OPTIDRUMMER_REVIEW_20261202.md) records the drum work queue and the methods to adapt from the related projects.

## 0.0.102 — Prophet-5 playable patches

Request 324. Delivered from main (executable SHA-256 `0873abcf27ae24c2…`). Offline and native checks only; Yan has not yet played them.

In Browse, search **Prophet**. Six patches play from the keyboard with five voices, after the Prophet-5's factory programmes:
- **Brass**
- **Low strings**
- **Sync lead:** hard sync swept by the filter envelope.
- **Electric piano:** velocity-sensitive.
- **Clangerous bells:** poly-mod FM.
- **Unison glide lead:** five stacked voices with glide.

The mod wheel adds vibrato on all of them. Each was fitted to an offline render of the matching original programme in Arturia Prophet V3, and the deliberate departures are recorded. [Method, fits and departures](../research/instruments/CLASSIC_PLAYABLE_PATCHES.md). Oberheim and Moog patches follow; Moog needs a ladder filter first.

**Classic instrument architectures (request 328, design).** The proposed library adds source-named modules, playable hardware architectures and sounds within each architecture. Prophet-5 Rev 3 is the first case. The six shipped sounds are currently ordinary racks. [Design and recall criteria](../architecture/ARCHITECTURE.md#instrument-architectures-and-classic-synth-recreations-request-328)

## Vary with modulation of an LFO

Vary can reroll a generated LFO's output when a sequencer or another modulator controls that LFO. A declined wiring proposal keeps the existing routing and allows other edits to proceed.

## Favourite ranges in Randomise

On the main Randomise page, **Prefer ranges from favourites** biases knob rolls toward your saved starred sounds. It starts off. A control with no matching favourite uses its ordinary range. [How the ranges are learned](../architecture/ROLL_RANGES.md#prefer-ranges-from-favourites-request-308)

## Randomise control eligibility

Macro oscillator Bits, Sample rate, Signature and the active internal envelope controls can vary. Patching a modulation signal makes filter sweep depth and CV Polarizer input amounts eligible. OB and Carillon filter responses participate in Model change. [Control selection](../architecture/ROLL_RANGES.md#eligibility-of-sound-shaping-controls-request-307)

## 0.0.99 — Module names that say what they are, and example patches

Requests 305–306. Delivered from main (executable SHA-256 `9587d83681b8f97b…`). Offline and native checks only; Yan has not yet tried it in the app.

**Names.** Modules ported from open hardware are now named for what they do. A line naming the design each one follows appears on the card ("Macro oscillator · after Braids"), in Add module and in Browse's module list. Searching either name finds the module and the patches that use it. Saved patches load unchanged, because the internal ids are the same.

| Shown as | Origin line | Rack id | Was called |
| --- | --- | --- | --- |
| Macro oscillator | after Braids | `osc.skein` | Skein |
| Macro oscillator 2 | after Plaits | `osc.macro` | Weft |
| Meta modulator | after Warps | `fx.meta_modulator` | Twill |
| Random sampler | after Marbles | `mod.random_sampler` | Agate |
| Tidal modulator | after Tides 2 | `mod.poly_slope` | Estuary |
| Segment generator | after Stages | `mod.segments` | Spans |
| Physical resonator | after Rings | `resonator.physical` | Halo |
| Modal synthesizer | after Elements | `resonator.modal_synth` | Aether |
| Texture synthesizer | after Clouds | `fx.granular_texture` | Cumulus |
| Granular processor | after Beads | `fx.granular_tape` | Mala |
| Shimmer reverb | after Clouds Parasites | `fx.prism_tank` | Prism tank |
| Multiband resonator | after SMR | `resonator.carillon` | Carillon |
| Sine ensemble | after Ensemble Oscillator | `osc.murmur` | Murmur |
| Twin looping delay | after DLD | `fx.twin_loops` | Twin loops |

**Example patches** (Browse; all at about 0.03 rms):
- **Macro oscillator:** 808 machine, Meta morph, Vowel choir, Quantized plucks (with the random sampler), Wave map lead, Crushed FM bass, Paraphonic chords and Granular cloud. With Sync bass and Crushed bells there are now ten.
- **Modules that had none:**
  - Phaser / Swarm sweep;
  - SVF / Band-pass pluck and SVF / High-pass shimmer;
  - Spectral / Notch sweep (high-pass, notch and the AHDSFR envelope's hold and fade);
  - Spectral / Band-pass steps (band-pass and low-pass).

## 0.0.98 — Skein: the open Braids macro oscillator

Request 299. Delivered from main (executable SHA-256 `ab97074681078ee7…`). Offline and native checks only; Yan has not yet tried it in the app.

In Browse, search **Skein**:
- **Sync bass:** a Memory loom line on saw sync, with the AD envelope opening the slave oscillator.
- **Crushed bells:** four-voice struck bells at 24 kHz and 8 bits, into reverb.

Skein is also in Add module as a source; it plays from the keyboard and from voice mixers.

Skein runs the Braids firmware DSP unchanged at its own 96 kHz:
- all 47 models;
- the quantizer with 49 scales;
- the AD envelope, routed to FM, Timbre, Color and VCA;
- bit and sample-rate reduction, Flatten, Drift and Signature.

The menu settings are controls on the card. With Coarse at noon, 0 V plays C4, as on Weft. Each voice costs about 0.4–1.2% of one core.

The sanitizer found 19 undefined-behaviour sites in the Braids sources and in a header shared with Weft, Cumulus and Mala. They were rewritten so that every output stays bit-identical. Signature adds a DC offset, as on the hardware, so the factory patches leave it off. [Port, laws and checks](../research/modules/SKEIN.md)

## Module routing dice in standalone 0.0.97 and VST3 0.1.5

Use **Route** beside a module under **Randomise → Module & wiring**, or open its menu and choose **Roll this module's routing**. Dice settings can make routing the default for a single module. A sequencer can send notes or active control lanes to a new destination while keeping its score. [Routing dice](../architecture/ROLL_RANGES.md#routing-dice)

## Compact rack and patching utilities

Modular view stacks LFOs and other small devices at half and third rack heights in automatic rows. Browse **Utilities / Reed current** and press **Play seq** to hear an envelope bring a free-running LFO into the filter cutoff on each note. The same envelope opens the audio VCA. Search Add module for **CV Polarizer** (Modulation) and **Notch Morph VCF** (Filters). [Rack layout](../ui/SYNTH_PANEL_AND_PRESETS.md#compact-rack-cards-request-300) · [Utility design](../research/modules/MODULE_FIDELITY_REVIEW.md#patching-utilities-request-301)

## 0.0.95 — Randomise device coverage

Generate can select the source catalogue and create working modulation paths from Spans, Estuary and Agate. Module & wiring can patch an available device output into a compatible input, including gates and clocks. The existing family, count and LFO controls apply. [Wiring rules and verification](../architecture/ROLL_RANGES.md#device-coverage-and-wiring-0095)

## 0.0.94 — Editing Spans

In **Held and released**, the four faders under **Gate 3** control Attack, Decay, Sustain and Release. Click the mode name beside a segment number to choose Ramp, Step or Hold. Turn on Loop in idle column 2 to start a second free LFO. [Rack panel](../../build/reviews/spans-0.0.94/spans-held-card.png)

## 0.0.93 — Spans in the rack

Search Browse for **Spans**, choose **Held and released** or **Three-step lantern**, and press **Play seq**. Their panels expose the bow envelope and the clocked pitch loop. In Modular view each column has its own Gate, CV and Out. [Controls and preset walkthrough](../research/modules/STAGES.md#rack-module-in-0093)

## 0.0.92 — Estuary, the four-output Tides 2018 modulator

Search Browse for **Estuary**. **Four soundings** plays a stereo chord continuously. Turn Intervals to change its voicing. **Lantern steps** plays a mallet ostinato at 79 BPM when Play seq is on. Turn Phase spread to change how the tone, decay and echo move against one another. Add Estuary in the Modulation family to use it as an oscillator, LFO or triggered envelope. [Patching, hardware differences and checks](../research/modules/WARPS_MARBLES_TIDES.md#estuary-host-contract)

## 0.0.91 — Shared Restart for Multi sequencers

A late-loaded Probability grid or Orbit now returns to the same downbeat as the other layers when you press Restart. See [layer launch and restart behaviour](../architecture/LAYERS.md#restarting-a-multi-in-0091).

## 0.0.90 — Editing knobs in a scrolled rack

Turning a knob on a partially visible module selects that module while keeping the knob under the pointer. Choosing a module through navigation still scrolls it into view. [Knob drag regression](../../build/reviews/knob-scroll-0.0.90/knob-scroll.txt)

## 0.0.89 — Rack display after a roll

Generate and Vary reuse text measurements while fitting the knobs to the panel. The presentation check accepts each roll, observes when the new runtime is published and paints the rack with Randomise open. [Before](../../build/reviews/roll-presentation-276/before/roll-presentation.csv) · [After](../../build/reviews/roll-presentation-276/after/roll-presentation.csv)

## 0.0.88 — Preset ratings

Click the first, second or third star in Browse to rate a patch or multi. Click its current star to clear the rating. The star beside the loaded preset cycles through one, two, three and unrated. Favourites opens highest-rated first; clicking another column changes the sort for that collection. The main library keeps its own order. Existing favourites open with one star.

## 0.0.87 — Randomise responsiveness

Generate, Vary and module dice now audition their candidates on a background worker. The patch keeps playing and controls stay editable. Editing the patch while its roll is being checked takes precedence. The checked result and Undo appear when the new sound is installed. [Native latency check](../../build/reviews/randomise-0.0.87/randomise-latency.txt)

## 0.0.86 — Agate random sampler

In Browse, search **Agate**. **Generative bells** (Sequence) uses two sets of gates and pentatonic pitches to play a bell and a string. **Wandering chord** (Drone) moves a Carillon chord with two slow control signals. Agate is also available in Add module. [Port, controls and checks](../research/modules/WARPS_MARBLES_TIDES.md#marbles-random-sampler)

## 0.0.85 — Optidrummer preset loading

Optidrummer builds the song parts for all six factory kits in their final storage. The preset-browser regression opens **Hide and grain**, switches to **Wood into wire**, and returns to **Hide and grain** through the background sample loader. [Crash investigation](ENGINEERING_LOG.md#4-december-2026--optidrummer-worker-stack-overflow-request-269)

## 0.0.84 — Twill: the open Warps meta-modulator

Request 268. Delivered from main (executable SHA-256 `9f8168d4c84d…`). Offline and native checks only; Yan has not yet tried it in the app.

**Module.** **Twill** (`fx.meta_modulator`) runs the Warps firmware DSP unchanged (MIT, pinned `f4cfa76`) at its own 96 kHz, behind a 2× sample-rate bridge.
- **Algorithm:** crossfade, wavefolder, diode ring modulator, multiplier, XOR, comparison, then the 20-band vocoder.
- **Controls:** Timbre, Level 1 and Level 2, as on the hardware.
- **Internal oscillator:** sine, triangle or saw. It replaces the carrier, the carrier input then modulates it, and AUX carries it.
- **Mode:** switches to the hidden frequency shifter.
- **CV laws:** exactly as `cv_scaler.cc`, with the factory calibration.
- **Cost:** about 0.8% of one core.

**Factory patches:**
- **68 Twill / Ring-mod percussion:** drums ring-modulate the internal sine.
- **69 Twill / Vocoded chords:** the drums speak through a Carillon noise chord.

Notes: [WARPS_MARBLES_TIDES.md](../research/modules/WARPS_MARBLES_TIDES.md).

## 0.0.83 — Write Optidrummer responses and choose stroke recordings

Open **Drums → New variation…** to derive and loop a new part. **Stroke sounds…** assigns bundled or personal WAVs to the soft and strong strokes of the selected lane. Browse the Drums category for **Hide and grain** and **Wood into wire**. [Controls, pattern rules and sample recall](../architecture/DRUM_MACHINE.md#writing-a-drum-part)

## 0.0.82 — Even device odds

Randomise has an optional **Even device odds** switch for starting voices, chain processors and non-LFO devices in Vary. [Device selection and exclusions](../architecture/ROLL_RANGES.md#even-device-odds-0082)

## 0.0.81 — Solo states and device replacement

Solo and Mute share one button style across Output mix, Multi, and the performance and Euclidean ring sequencers. An active button shows an amber fill and a checkmark. Both device dropdowns keep compatible wiring and remove control assignments that the replacement cannot use. The status line reports the number removed.

## 0.0.80 — Murmur: the open Ensemble Oscillator as an FM voice

Requests 253–254. Delivered from main (executable SHA-256 `26e301f8d823…`). Offline checks only; not yet verified by Yan in the app.
- **Module:** **Murmur** (`osc.murmur`) runs the 4ms Ensemble Oscillator DSP unchanged (BSD-2, pinned `1f38755`).
  - **Oscillators:** 16 sine oscillators on 30 scales in three groups, with Cross FM (Up, All, Down), Twist (Ramp feedback, Pulsar, Crush), Warp (Fold, Chebyshev, Segment), Balance, Spread, Detune and Freeze.
  - **Knob laws:** exactly as the hardware's `control.hh`.
- **Voice section** (Optisynth's addition, for the organic FM bass Yan described):
  - **Playing:** notes or drone, an FM ratio step, Glide and Legato.
  - **Envelopes:** attack, decay, sustain and release, plus a knock envelope on Cross FM, Twist, Warp and Pitch, scaled by velocity.
  - **Extras:** a sub, and two tempo-synced LFOs on FM, fold, feedback and spread.
  - **Polyphony:** Murmur is a per-voice module, so `voice.mix` sets the voice count; one voice with glide gives the mono bass.
- **Factory patches:**
  - **64 Murmur / Hypnotic FM bass:** a Memory loom line through a dotted echo.
  - **65 Murmur / Ensemble drone:** a ten-oscillator Chebyshev cluster into reverb.
  - Both are trimmed to 0.030 rms.
- **Evidence:**
  - **Tests:** 789 modular checks, including Murmur's laws, the knock brightening the attack 2.9×, glide, drone and graph. The native suite has 24 receipts, including `murmur-check.txt`, `murmur-card.png` and `osc.murmur-faceplate.png`.
  - **Lint:** `make lint` is clean.
  - **Speed:** about 1.45 % of a core per voice.
- **Sanitizer run:** it passes with two reports inside the vendored fixed-point code. They are float-to-unsigned conversions of phase and modulation values that the firmware relies on wrapping. Apple Silicon converts them as the hardware's ARM processor does, so the code is left as upstream wrote it (see MURMUR.md).
- **Tables:** generated by our own `tools/generate_murmur_data.py`, because running the repository's `data.py` was refused by the session's safety policy.
- **Tooling:** `tools/lint.sh` (`make lint`), added after Yan's question about linting.

## 0.0.79 — Master output mixer

Open **Output mix** beside the patch volume. It controls final level across layers, trims the selected patch's output paths, and exposes connected inputs on its rack mixers. Use **Listen after** to hear where a tone enters an effect chain. [Routing and recall](../architecture/LAYERS.md#master-output-mixer-in-0079)

## 0.0.78 — Optidrummer rolls

Generate can draw a clocked drum kit under Sources. Vary and the module die change sounding lane controls and can vary a part when Sequencers is enabled. The [roll guide](../architecture/ROLL_RANGES.md#optidrummer-in-randomise-0078) covers the part selection, rhythm anchors and Undo.

## 0.0.77 — Multi mixer inserts and LFO movements

Each strip in **Multi → Mix** has a switchable low cut and compressor. Bypassed movements retain their depth through graph edits and patch recall. Randomise respects its LFO rate range when changing an existing movement, sharing a source or building a pad. The Multi downbeat issue tracked below remains open.

Installed at the canonical Release location on 3 December, executable SHA-256 `576d2e93dcc1…`. Native app checks, 766 optimized modular checks and 751 ASan/UBSan modular checks passed.

## 0.0.76 — Carillon: the open SMR resonator

Request 245, module programme item 6. Delivered from main (executable SHA-256 `cd37661db86f…`). Offline checks only; not yet verified by Yan in the app.
- **Module:** **Carillon** runs the 4ms Spectral Multiband Resonator firmware v5.1.1, unchanged in its DSP and motion logic. It has six resonant bands on a ring of 20 notes, in 20 scale banks of 11 scales.
  - **Movement:** rotation (queued, at the Morph speed), spread, scale, bank and scale rotation.
  - **Per channel:** locks, Q-locks, forbidden notes, transposition, and Freq Nudge with the 135|1 and 246|6 switches.
  - **Filters:** two-pass, one-pass and BpRe.
  - **Env Out:** fast, slow, trigger and 1V/oct outputs.
- **Inputs and outputs:**
  - **Inputs:** a stereo input plus odds and evens inputs. The odds input is normalled to the firmware's own noise source, and the evens input to the odds input.
  - **Outputs:** evens OUT is the mono output, carrying both sides when odds OUT is unpatched. There are six Env Outs.
  - **CV and triggers:** CV for Res, Rotate, Spread, Morph, Scale and both Freq sides; triggers for both Rotate directions and both Lock sides; six Level CVs.
- **Panel:** the ring shows each channel's colour on its note. Rotate, Scale, Lock, Q-lock and Forbid are lit buttons, replacing the hardware's button-and-knob gestures.
- **Factory patches:**
  - **62 Carillon / Struck chords:** Optidrummer strikes the chords.
  - **63 Carillon / Noise chord:** a drone from the noise normal.
- **Evidence:**
  - **Firmware comparison:** `tools/compare_smr_firmware.py` matches the pristine pinned firmware in all seven scenarios.
  - **Tests:** 760 modular checks (11 new) and 22 native receipts in `build/reviews/0.0.76/`, including `carillon-check.txt`, `carillon-card.png` and `resonator.carillon-faceplate.png`.
  - **Sanitizers:** the run is clean through Carillon.
  - **Speed:** about 1.1 % of real time.
- **Limits:**
  - The analogue stages are modelled from the schematic and data sheet, and none is compared with hardware recordings.
  - The custom-scale editor, colour schemes and settings slots are not ported; presets cover the slots.
  - The 4 GiB-swap episode is recorded in ENGINEERING_LOG, 2 December.

## 0.0.75 — Per-hit drum editing and Fourth-cycle rim

In **Browse → Patches → Drums**, load **Optidrummer / Fourth-cycle rim**, open **Drums**, then **Edit hits**. Click **Tak, step 15** to edit the two strikes that answer the fourth pass of part A. The preset saves that sound and arrangement together. Mute the step to compare the original groove, or turn **Delay throw** down to hear the direct strikes. The doum continues through both comparisons.

Delivered to the usual standalone path, executable SHA-256 `12a96f576b68…`. The native checks and all 129 drum checks passed, including the address and undefined-behaviour sanitizer run. The recorded double Tak begins at 9.6875 s and the extra delay first changes the stereo output at 10.2345 s.

The hit editor supports a fixed stroke or the lane's timbre sequence, probability, velocity, microtiming, ratchets, cycle conditions, fills and six sound offsets. A hits-only role roll preserves the lane's swing and evolution. [Editing notes](../architecture/DRUM_MACHINE.md#editing-one-hit-in-0075) · [Dry audition](../../build/auditions/Fourth-cycle%20rim/Fourth-cycle%20rim%20-%20dry.wav) · [Delay throw](../../build/auditions/Fourth-cycle%20rim/Fourth-cycle%20rim%20-%20throw.wav)

The default roll audit judged 192 factory and library patches and checked 64 generated racks. The extreme audit is pending after the host reached its disk reserve. [Audit and exact resumption point](ENGINEERING_LOG.md#2-december-2026--organic-drift-per-hit-editing-request-244)

## 0.0.74 — While editing a multi, the browser opens on Patches

Request 242. Delivered from main (executable SHA-256 `fed00642f227…`). Offline checks only; not yet verified by Yan in the app.
- **Opening the browser:** it always opens on the Patches tab. With Multi on, the tab reads "Patches > C", the button reads "Load into C", and the footer says which layer a patch loads into.
- **Multis:** loading another multi is one click away on the Multis tab.
- **Header arrows:** with Multi on, they still step through multis, without changing the tab the browser shows. Stepping keeps to one kind; it can no longer fall back to a list mixing patches and multis.
- **Details pane:** leftover tag-suggestion chips no longer float in the empty details pane. The empty state names what to choose and where it goes.
- **Evidence:** 21 native receipts in `build/reviews/0.0.74/`, including `multi-browse-patches.png`.

## 0.0.73 — Multi is an option, with its own save dialog and list

Request 241 replaces the 0.0.72 switch in the patch save form. Delivered from main (executable SHA-256 `071fcab2f3bb…`). Offline checks only; not yet verified by Yan in the app.
- **Multi option:** a Multi button in the header, remembered between launches. The app opens with Multi off.
  - Multi off: one patch plays, and layers A–D and Mix are hidden. Other layers are kept. They fade out, stop rendering and cost no DSP.
  - Multi on: A–D and Mix appear and every layer plays. The header names the multi, the arrows step through multis, and the star favourites the multi.
- **Saving:** patches save as patches. With Multi on, Save opens a separate **Save multi** dialog, which lists the layers and offers "Save layer X as a patch instead".
- **Browser:** Patches and Multis tabs, so the two lists never mix. The counts, categories and footer follow the tab. The browser opens on Multis when Multi is on. Loading a multi turns Multi on.
- **Evidence:** 749 modular checks (5 new: Multi off silences and pauses other layers, then follows the selected layer). 21 native receipts in `build/reviews/0.0.73/`, including `multis-check.txt`, `multi-save-dialog.png`, `multi-list.png` and `header-multi-*.png` at 1120–1392 px.
- **Roll audit:** still owed, as since 0.0.67.

## 0.0.72 — Multis in the preset library

Request 240.
- **Saving:** with more than one layer in use, the save form has "Save every layer as a multi". A multi keeps all four layers, the mixer and the tempo, with its own name, category, tags and description, and is saved to `Presets/Multis/`.
- **Browsing:** multis appear in the browser (the Multis collection, Source "Multis"), with their layers and modules listed in the details.
- **Loading:** loading a multi restores every layer; loading a patch fills only the layer being edited. The header names the loaded multi and the layer shown.
- **Details:** editing a multi's details keeps its layers.
- **Settings:** Save multi to a file and Open a multi file.

## 0.0.71 — Drums category; layers start empty

- **Drums** (request 238): a built-in category beside Percussion. It holds the six Optidrummer kits, Clay and water, Skin and vessel, Frame drum / Skin and rim, and Pakhawaj / Two hands.
  - Yan's stored copies of factories 26–28 in `Presets/Factory` were moved too.
  - All ten stored copies lost their module-name tags.
  - Frame drum now has descriptive tags (multisample, physical-model, hand-percussion), with its modules listed in the details.
  - The originals are in `Preset backups/Replaced`.
- **Empty layers** (request 239): B, C and D stay empty and silent until a preset is loaded into them.
  - Clear empties any layer, including the one being edited.
  - Save and the rolls explain when a layer is empty.
  - The first module added to an empty layer is routed to the output.

## 0.0.70 — Tags describe the sound; modules are listed in the details

Request 237:
- **Details:** the preset browser shows "Modules: …" after the description, generated from the patch, and searching a module name finds its presets.
- **Factory tags:** tags that only named a module or engine were removed from 35 presets (optidrummer, frame-drum, pakhawaj, elements, rings, clouds, macro-oscillator, twin-loops, memory, orbit, performance, pattern, stage, probability, spectral, low-pass-gate, resonator, poly-mod). Frame drum / Skin and rim now reads multisample, physical-model, hand-percussion.
- **Check:** a native check keeps factory tags from repeating one of their own modules' names. User presets keep the tags you gave them.

## 0.0.69 — Preset backups

Request 236: `~/Music/Optisynth/Preset backups/` sits beside the library.
- **Daily copy:** a dated copy of every preset and set is made once a day, the first time the app starts or saves. Later saves that day are added to it, and the 30 newest dated copies are kept.
- **Replaced versions:** whenever a save, a details edit or a set save replaces a file, the old version goes to `Replaced/`, stamped with the time, and is kept for 90 days.
- **Settings > Backups:** Back up presets now, and Show preset backups.
- **Safety:** backups never move or delete anything in the library.

## 0.0.68 — Layers A–D with a mixer; new categories and tag completion

- **Layers** (request 234): A B C D in the header choose which of four sounds you are editing. All four play together on one transport, so Optidrummer can run in B under a synth in A.
  - **Mix** gives each layer a fader, pan, mute, solo and Keys (play it from the keyboard while editing another), with meters and Clear.
  - Settings > Save set and Open set keep all four layers with the mixer and tempo. Design: `docs/architecture/LAYERS.md`.
- **Categories and tags** (request 235): the save form's category list includes every category in the library, plus "New category…". While you type tags, the form suggests ones already in use; Tab or a click completes.

## 0.0.67 — Optidrummer, header shortcuts to the sequencer and drum windows, and power switches that show On

- **Optidrummer** (requests 224, 227–231): a drum machine in the rack, with 12 lanes of sampled, synthesised and modelled drums. Its CC0 samples are inside the app.
  - **Playback:** it follows the transport, looping the song or one part. Keys or a patched sequencer play its lanes, one octave covering all 12.
  - **Editor:** kit, part tabs, a 12-lane grid with playheads, a lane inspector (Euclid, role patterns, live Euclid, rotation, density swells, the six sound controls) and a song strip.
  - **Presets:** six factory presets: Optidrummer / Organic drift, Psychedelic 126, Hypnotic 124, Dub 120, Organic 7-8 and Teentaal.
  - **Behaviour:** patterns save with the patch, and a kit change loads that kit's patterns. Keep current sequence leaves Optidrummer patches as saved. Design and record: `docs/architecture/DRUM_MACHINE.md`.
- **Header shortcuts** (request 232): Sequencer and Drums in row two open the first sequencer or Optidrummer window in the patch. They are disabled, with a tooltip, when there is none.
- **Power switches** (request 221, logged on its branch as 220): A module's power switch, on its card, in the Randomise module list and on synth-panel sections, used to light peach when the module was *bypassed*. It now lights peach with a dark icon while the module is on. While bypassed it is a mid grey, lighter than the black card furniture, with a light icon. Clicking still switches the module on or off; the tooltip names the action.
- **Set aside:** the unfinished request 220 work (sample folders, saved paths and tags) moved to branch `sample-browser-220-wip` (request 233). It is not in this build.

## 0.0.66 — Grain presets play their own sequences; a key starts audio

- **Grain presets** (request 219): Vowel cloud, Frozen vowels and Vowel stretch each have their own Memory loom sequence, so Play seq plays them, with or without Keep sequence. Frozen vowels builds slow chords from overlapping half notes across its eight voices.
- **Starting audio** (request 218): the first key played (computer keyboard or on-screen) switches audio on, as Play seq already did. The keyboard hint says when the open preset browser is blocking typing.

## 0.0.65 — Grain sampler

A new source module, **Grain sampler** (request 216), plays a stereo recording as grains.
- **Modes:** **Grains** (regular onsets) or **Cloud** (random onsets).
- **Controls:**
  - Position, and Scan, which moves the read point: 0 freezes it, and 1 plays at the recording's own speed at any pitch, which is time-stretching.
  - Size (0.002–2 s), Density (overlapping grains), and Shape (a percussive, bell or swell window).
  - Spray (random start up to 2 s), Pitch and Pitch spray, Reverse probability and stereo Spread.
  - Attack and Release.
- **Grain behaviour:** each grain fixes its settings when it starts, so turning knobs never clicks.
- **Card:** **Load WAV**, or drop a file. The waveform shows the scan point, the spray range, the grain window and the latest grain.
- **Sockets:** Position, Size and Density CV, Trigger in, and a grain trigger out. A mono output feeds the Voice mixer for chords.
- **Stereo:** stereo WAVs up to 87 s now keep both channels.

**Three factory sounds** use a built-in vowel recording, so they need no files:
- **Vowel cloud** (Texture);
- **Frozen vowels** (Pad, 8 voices);
- **Vowel stretch** (Keys).

**Not in this version:** slices, a crossfaded sampler mode, live capture, Generate using the grain sampler, and higher-quality interpolation for large upward transpositions (see `docs/architecture/GRAIN_SAMPLER.md`).

## 0.0.64 — Vary during playback

With **Vary patch rerolls routes too** enabled, the playing rack now takes the accepted knob values and sequencer score along with the new routing. Undo restores the previous values on the same running processors.

## 0.0.63 — Writable factory presets

Open a factory preset, edit it, then use **⌘S → Save to library → Replace** with the same name. Its sound, routing and panel save under the existing browser entry. Favourites and date sorting follow that entry. Use **Save details** to rename or retag the selected preset, or enter an unused name in the sound save form to keep a separate variation.

## 0.0.62 — Vary patch on layered sounds

Vary patch compares the stereo output of the original and rolled rack. On layered patches it gives extra weight to changes in tone across the phrase. An eligible source, resonator, filter or effect makes one more decisive knob move inside the selected Amount. Up to three level-safe candidates compete within the existing ranges. Generated LFOs no longer consume module slots when their routes are about to be rerolled.

[Original Analog desert pad 1](../../build/auditions/Vary%20-%20Analog%20desert%20pad/01%20-%20Original.wav) · [0.0.62 Vary](../../build/auditions/Vary%20-%20Analog%20desert%20pad/03%20-%200.0.62%20Vary.wav)

## 0.0.61 — Vary patch no longer looks like it disconnects the matrix

Request 215. The **Last roll** mini matrix drew every connection a roll left alone in a dim colour. A Vary patch leaves the routing alone, so afterwards the whole matrix went dim and looked disconnected. Every active connection is now drawn in full colour. New, depth-changed and removed connections carry a ring or cross, explained by a legend, and the summary says "routing unchanged" when nothing moved. The **Matrix** window also refreshes after every roll and undo; before, it could show the routes from before the last roll until it was reopened.

## 0.0.60 — Header redesign

The header has three rows that stay in the same place in every view (request 210):
- **Patch:** the preset arrows, favourite, preset field ("edited" when changed), Browse, Save and **Randomise**. Then one **Panel | Modular | Flow** switch (Signal flow is now Flow) and the settings gear.
- **Playing:**
  - Transport: Play, Restart, a tempo field (drag sideways or click to type) and Roll seq. The position reads bar.beat.sixteenth.
  - Audio: **Audio** shows on, off or stalled. It is on only while the device is actually delivering audio.
  - A **DSP** meter.
  - **Silence** stops the sequencers and releases every note, but now leaves audio on. Before, it closed the device like Stop audio.
- **View toolbar:** the rack tools in Modular (Add module, Remove, Cables, Output, Matrix, Focus) and the panel summary in Panel, with zoom always at the right end.

Messages moved from the header to the status bar under the rack or panel; errors are orange and the full text is in the tooltip. At narrow windows Browse, Save and Silence become icons. Design and checks: `docs/ui/HEADER_REDESIGN.md`.

**Routes** (requests 212–214), in Randomise → LFO movement:
- **Add routes** adds routes from the LFOs range.
- **Reroll routes** gives the routes made by rolls new targets, keeping their number. Routes onto locked controls, CV cables and the patch's own movements stay.
- **Reroll rates & depths** (formerly "Reroll generated LFOs") keeps the targets and changes the speed, shape and depth.
- **Vary patch rerolls routes too** is an option beside Variation range, off by default. With it off, Vary patch changes controls only. It never touches cables, routes or the LFOs that rolls added; before, it could turn those LFOs' depth down or slow them until the movement seemed gone (request 213).

## 0.0.59 — Clearer rolls, analog pads, Add module tiles

**Randomise** (requests 205–206):
- **Vary patch** replaces both "Vary whole patch" and "Roll N random modules". It rolls the **Modules** range of included modules, chosen by family Chance. Set Max to **All** to roll every included module.
- **Controls** is a share of each rolled module's controls, 10–30% by default, and always at least one. A large patch no longer changes dozens of knobs per roll. A module die with its own range still uses exact counts.
- **LFOs** is its own range. Generate adds that many LFO movements on top of the Modules size, and **Add modulation routes** uses the same range.
- **Sound / FX 60 / 40** replaces "Sound share". It is how new LFO routes split between sound modules and effects.
- **Last roll**, below the result line, is a mini matrix of the patch's active connections. New ones are ringed, depth changes ringed amber, removed ones crossed, unchanged ones dim. Below it is the list of controls each module changed. Undo clears it.
- **Generate new patch** now picks the analog polyphonic pad voice for half of its source choices. The voice is two VCOs, a filter, envelopes, a VCA, chorus or delay, and reverb, every module rolled within the ranges. Previously it never appeared. Generated pads also play their audition notes after Generate. The audition used to send only the mono note, which voice groups do not hear.

**Add module** (request 207): the next free slot in the Modular rack and on the synth panel is a **+** tile that opens the module browser. On a patch with its own panel layout, a new module adds its own section.

**Labels** (request 208): Aether's "Ominous voice" is now **FM drone voice**, with a tooltip that says what each control does in that mode. The "Hidden functions" card sections have descriptive titles: Voice mode, Seeds and input, Recording and mode, Low-pass gate and tuning.

## 0.0.58 — Patch matrix: cables as a grid

In the Modular view, **Matrix** now opens on **Cables**.
- **The grid:** every output runs down the side and every input across the top, grouped by module with the family colours. A filled pin is a cable: teal for audio, amber for control, pink for notes.
- **Patching:** a ring shows where a cable would fit; click it to patch. Click a pin to unplug.
- **Rack output:** the last column sets which output is heard.
- **Hover:** a highlight follows the row and column, and a tooltip names both ends.

**Movements** is the earlier list of routes that move knobs.

## 0.0.57 — Random CV cables, and rolls that are heard

Open **Randomise → Module & wiring**.
- **Patch a CV cable** plugs an LFO, envelope or sequencer lane into a free control socket and turns that socket's amount knob up in the same step. Examples are FM on Halo or Aether, the timbre sockets, structure, position and Mala's time. Pitch, gate, trigger and note sockets stay with the player.
- **Fix silent movements** moves any movement sitting on an amount knob with an empty socket onto the knob itself. Your library has 29 such movements in 17 presets, 12 of them favourites. Open a preset, fix it and save to keep the change. Four FM movements on Aether have no knob to move to, and the message says so.

Rolls, module dice and new movements no longer pick amount knobs that do nothing: an empty socket, or pulse-width modulation with no pulse wave. They skip bypassed modules, and a die on a bypassed module says so. Module dice, movement and CV-cable rolls now also listen for a real change. Each edit must change the sound clearly more than two takes of the original differ, or the roll draws again. A dice range starting at 0% no longer fails one roll in sixteen.

Audit across all 62 factory and library patches: with the old rule, 27% of CV cables, 11% of movements and 2% of dice at default settings produced no audible change. After the check, none did. [Audit](../../build/studies/cv-203/)

## 0.0.56 — Per-module dice settings

Right-click or Control-click a module die, or open **Dice settings…** from the rack card menu. **Use custom range for this module** enables minimum and maximum Amount and control count. A matching minimum and maximum fixes that setting. Save the patch to keep the range for this instance. Turning the checkbox off restores the inherited roll behaviour. A regular click rolls immediately.

## 0.0.55 — Targeted module dice

Click a die on a partially visible module to roll it in place. With an eligible knob displayed, a targeted roll with nonzero amount changes a knob on that section or page first. The status names the module and changed controls, and sequencer rolls identify the sequence.

## 0.0.54 — Module dice, locks, bypass and LFO ranges

Click the die beside a module’s model selector in the rack or focus view. In the synth panel, each section has a die in its heading; sections shared by several modules offer a choice of instance. The targeted roll uses your Randomise ranges, keeps the wiring and honours module and control locks. A sequencer die rolls its score in Keep mode. **Randomise → Undo last roll** restores the previous state.

**Randomise → Patch → LFO movement** shows min/max rate (Hz), min/max amount (percentage of the target range), route count and sound/effect share. Add modulation routes or reroll generated LFOs immediately below. Use **Roll … random modules** for a subset, or **Module & wiring** for a scrollable list of every module, each with Roll, a lock, Bypass and Protect controls. The padlock beside the die on each module changes the same saved lock. The audio wiring section below the list inserts processors in series or connects a free audio input.

The power button on a module, or **Bypass** in the list, switches it in and out. Effects and filters pass dry input. Generators, modulation and mixer buses mute. Sequencers release their notes and resume on the current clock. Audio switches with a 128-sample fade. The module continues to process so its timing and effect state survive an A/B. Bypass and roll protection save independently in the preset.

## 0.0.53 — Master compressor / limiter

The standalone master processes both stereo channels together after output gain and patch crossfades. Compression starts at −9 dBFS with a 2:1 ratio, 8 ms attack and 120 ms release. A fast peak limiter has an 80 ms release and a −1 dBFS sample-peak ceiling, also enforced at the device sample rate. Quiet signals receive unity gain. **Settings → Audio → Master compressor / limiter** is enabled by default. The app remembers the bypass setting across launches and preset changes.

## 0.0.52 — Hear a generated patch immediately

**Generate new patch** opens audio if necessary and auditions the installed rack. A keyboard patch plays three notes. A sequenced patch previews its own pattern for three seconds with the main transport stopped, or follows the existing transport during playback. Use **Play seq** to loop a sequenced patch. Playing a key takes over a keyboard audition, and **Undo last roll** cancels the preview when restoring the previous rack.

Installed at the usual Release location. CoreAudio output was verified at both default and saved roll settings.

## 0.0.51 — Generate a patch and browse modules

Open **Randomise → Generate new patch** to build a playable rack. The coloured family buttons choose what can join it. **Modules** sets the total size, including sequencing and modulation. The result says whether to play keys or start the sequencer. **Vary whole patch** works on the current sound, and **Undo last roll** restores the previous patch. **Family & LFO ranges** holds the family weights, warp and movement ranges. In Modular view, **Add module** opens a searchable catalogue with family filters and two sort orders.

Installed and verified in the usual Release location. The native UI suite, both modular test builds, 872 variation rolls and 128 freshly generated racks passed.

## 0.0.50 — Rolls keep the patch sounding

Rolls no longer leave a patch silent. Each roll now listens to 3 seconds of the patch as a player would: its own sequencer, or three held notes, including on polyphonic pads. It refuses any draw more than 20 dB quieter, below −54 dBFS, clipping or more than 12 dB louder, and tries up to ten draws. With a bold Amount, it eases the Amount after five refusals rather than leaving the patch silent, and the status line says so.

With your saved settings (Amount 83%, 12–16 controls, 3–8 modules, 46% model change), an audit of 1,242 rolls across all 62 factory and library patches found that the old check had passed 106 silent or nearly silent results. The new check delivered a sounding result every time, in 1.2 draws on average. [Audit and lesson](ENGINEERING_LOG.md)

The interface for requests 186, 188 and 189 is in 0.0.51.

## 0.0.49 — Cleaner header and a browser that closes itself

- **Header.** The buttons now carry icons: previous and next, Browse, Save, Randomise, Play seq and Restart, Roll seq, Signal flow, audio and Silence, and the zoom controls.
- **Browse.** It sits beside the preset name and opens the preset browser. Clicking anywhere else in the window closes the browser, as does Escape. A save form you're filling in stays open.
- **Settings.** The gear beside Panel and Modular holds the settings that were scattered:
  - which view opens when a patch loads;
  - the default LFO rate;
  - patch cables;
  - control size and Fit;
  - keeping the current sequence when loading;
  - the preset library folder;
  - an **Audio and MIDI devices** window.

## 0.0.48 — Slower movement and two softer performances

**Settings → Default LFO rate** sets the starting speed for new LFOs. Enter Hz or seconds per cycle. The initial setting is **0.0625 Hz / 16 s**.

**The Answering Room** uses a softer Aether mallet and less breath and bow, with the two-bar phrase and filtered stereo answers intact. **Memory loom / Passing thread** keeps its eight-step pattern and evolving pitches with a lighter strike and a less bright string. [The Answering Room](../../build/auditions/The%20Answering%20Room.wav) · [Passing thread](../../build/auditions/Passing%20thread.wav)

## 0.0.47 — Randomise with range controls

Click **Randomise**. The controls follow Optimystery's:
- **Amount** sets how far each rolled control can move from its saved value. 0 changes nothing; 100 can reach anywhere in its range.
- **Controls** and **Modules** min–max set how many controls per module change, and how many modules a selection or chain takes.
- **Families** gives Sources, Resonators, Filters, Envelopes, Modulation, Effects and Sequencers each a **Chance**. 0 leaves that family alone. With **Per-family warp** on, each family also gets its own depth.
- **Model change** lets a roll switch Weft's model, Aether's resonator, Halo's model, Cumulus' mode or an LFO's shape.
- **Movement** adds 1–16 routes at a time, within your **Rate** and **Depth** ranges. **Sound share** splits them between sound modules and effects. **Reroll movements** redraws the movements earlier rolls added.
- **Insert chain** can now add any module whose audio fits the path, including Halo, Aether, Mala and the delays. Modules inside a voice stay voice-capable.

**Locks…** (or **Lock from Randomise** in a card's menu) protects a whole module or single controls, and the locks save with the patch.

Every roll renders a moment of the patch first and refuses results that go silent, clip or jump more than 12 dB, trying up to six draws. The status line reports the level change. Feedback and resonance stop at 85% of their range. Tuning, output level and gain are never rolled. The settings are remembered between sessions. [Design and checks](../architecture/ROLL_RANGES.md)

## 0.0.46 — Memory loom and Twin loops

**Memory loom / Passing thread** plays an eight-step plucked figure. Press **Play seq**, listen for a pitch change as the loop turns and use **Catch pitch** to keep the pass you like. **Change one** revises one decision in either lane. **Roll seq → Keep mode** draws a different take within the current scale and length. **Total random** also changes the seed, division, scale and length. Memory loom is an original design inspired by the independent timing and pitch memories in Marbles. [Playing and capture guide](../architecture/MEMORY_LOOM.md)

**Twin loops / Shuttle glass** feeds a glassy plucked line into two clocked delays. Leave A answering the live phrase while you hold and reverse B. The module runs the 4ms DLD v5 looping engine in software. Presets recall its settings; recorded loop audio lives in the running instance. The earlier Dual looping delay remains available in patches made with it. [Firmware coverage and playing guide](../research/modules/TWIN_LOOPS.md)

Both factory scores were rendered from the 48 kHz stereo standalone. Passing thread peaks at −4.62 dBFS over 22 seconds. Shuttle glass peaks at −12.20 dBFS over 18 seconds. The combined build passed the native UI suite, 649 modular checks and 635 under ASan/UBSan. The DLD reference comparison matched 2,304,000 digital output bytes. [Passing thread WAV](../../build/auditions/Passing%20thread.wav) · [Shuttle glass WAV](../../build/auditions/Shuttle%20glass.wav) · [Native captures](../../build/reviews/dual-modules-0.0.46)

## 0.0.45 — Sequencer rolls, chord arp and mixer meters

**Roll seq** sits beside the transport in Panel and Modular views. In a patch with multiple sequencers, choose the one you want to change. **Keep mode** varies the played material within its current settings. Pattern and Performance draw from the pitches already in the phrase. **Total random** also draws a new clock division and model-specific choices such as traversal, scale or arp order. Both keep the module and its cables, respect protected steps and leave transport running. Performance rolls its populated banks, including later sections of a chain. **Undo last roll** restores the previous score, and **Save** keeps a roll as a regular patch.

The existing **Mixer** and **Stereo mixer** show output sample peaks in dBFS after the two input gains. Stereo shows L and R separately. Reaching full scale lights **CLIP** for that channel until **Clear clip**. This measures the output of that module, before any downstream effects or master gain.

Search **Chord arp / Held wire** in the factory browser. Press **Play seq**, then hold a chord. Try **Order**, **Advance** and **Latch**. **Save played steps as preset** on the Modular arp card writes the most recent 16 completed steps, including rests, to a new editable Performance preset. A note cable to **Chord** lets another module supply the held notes.

Search **clock-study** in the browser for three presets, each with its own score:

| Preset | What to try |
|---|---|
| Seven over Eight | An upper plucked line repeats after seven sixteenths against an eight-step bass. Turn down **Echo return**, then **Bass level**, to isolate each part. |
| The Answering Room | A late pickup and held accent leave gaps in a two-bar phrase. Mute **Echo return** to hear the phrasing, then raise it to bring the filtered answers back. |
| Turning Chords | Three Performance lanes change the held chord under a five-in-seven arp. Switch **Advance** to hear how the skipped triggers affect the melody. |

## 0.0.44 — Randomise

**Randomise** beside **Save** opens the controls in both Panel and Modular views. Choose a module, vary the whole patch, or vary a subset of its active modules. **Min** and **Max** set the number of modules for a selection and the length of a new chain, from one to eight. Set the same value in both fields for an exact count.

The routing buttons add a modulation assignment, connect a spare audio input, or insert processors into a sounding audio path. Stereo paths get stereo effects. Mono paths get filters or a modal resonator. Each roll reports what changed. **Undo last roll** restores the previous settings and wiring while the roll is still the latest edit. **Save** keeps a variation as a regular editable preset. Whole-patch and subset rolls preserve the sequencer patterns and tempo.

Search **Aether** in the user library for three eight-bar arrangements. **Latchwire** is a plucked tape ostinato, **Estuary Choir** a two-part pad, and **Last Light** an Ominous FM lead. Each opens with its own sequence and front panel. [Patches and audition notes](../research/modules/AETHER.md#musical-patches-request-171)

## 0.0.43 — Aether returns to the held note

When two sequencer tracks feed Aether, releasing the newer note returns the resonator to the pitch of the note still held. The bow continues through the change and the mallet strikes only on a new attack. Verified with a two-track render from the installed standalone. The factory browser contains **Aether / Bow and mallet** for keyboard and **Aether / Bowed resonance** for the sequencer.

## 0.0.42 — Weft, the complete Plaits voice

Open the preset browser and search for **Weft**:
- **Weft / Struck FM** (Sequence): press **Play seq**. A wandering pentatonic line strikes two-operator FM through the low-pass gate, over a slow bass from a second Weft.
- **Weft / Model walk** (Sequence): press **Play seq**. One arpeggio changes synthesis model every bar.

To play Weft from the keyboard, choose it on a Source card in the Modular view. It waits silently for a key, then strikes its low-pass gate.

Weft runs all 24 models of the final Plaits firmware with its own panel layout:
- **Model buttons.** The left button cycles the eight pitched models (green lights) and the right button the eight noise and percussion models (red). To reach the eight newer models (yellow), set **Model buttons** under Hidden functions to Previous / next.
- **Hidden functions.** LPG response, LPG decay, Frequency range (including the LFO and octave modes) and Octave root are knobs under Hidden functions. On the hardware they need a button held while turning a knob.
- **Notes.** Set **Notes** to Pitch only to make the module drone, as the hardware does with nothing in TRIG.

[How Weft follows the firmware, and what was checked](../research/modules/WEFT.md)

## 0.0.41 — Aether: the Elements synthesis voice

Search the preset browser for **Aether**.
- **Aether / Bow and mallet** (Keys): play from the keyboard. Each key strikes the body, then bows it while held.
- **Aether / Bowed resonance** (Texture): press **Play seq** for a slow, wandering bowed line with soft mallet onsets and three slow drifts.
- Add **Aether** in the Modular view for the whole panel:
  - exciter mixer and CONTOUR;
  - FLOW and MALLET, with the exciter light;
  - three timbres;
  - COARSE, FINE and FM;
  - GEOMETRY and BRIGHTNESS, with the resonator light;
  - DAMPING, POSITION and SPACE;
  - ten CV amounts above their sockets;
  - a lit PLAY button.
- **Hidden functions** holds the resonator choice (Modal, String, Sympathetic strings) and the Ominous voice.
- Pushing SPACE far past its end with its CV freezes the reverb.

Browsing factory presets no longer compounds their level trims. Bowed resonance followed by Halo into Cumulus had played Halo into Cumulus about 10 dB too loud. [Design, timing and checks](../research/modules/AETHER.md) · [Audition](../../build/auditions/Aether%20-%20Bowed%20resonance.wav)

## 0.0.40 — Optional gentler Cumulus feedback

In **Drifting repeats** or **Halo into Cumulus**, enable **Gentler feedback** beside Feedback on the synth panel. The switch is also on the Cumulus rack card. Off uses the original Clouds response, including in older saved patches. On brings up the middle repeats and gives more knob travel before regeneration. Both settings reach the original maximum. The switch is saved with the patch.

## 0.0.39 — Playable Halo and Cumulus presets

Open the preset browser and search for **Halo** or **Cumulus**. **Halo / Open strings** (Keys) plays a sympathetic-string resonator directly from the keyboard. **Cumulus / Drifting repeats** (Texture) sends short struck notes into a slowly modulated looping delay. **Halo into Cumulus** (Texture) runs a saved 72 BPM sequence through both modules with **Play seq**. All three have editable panels.

## 0.0.38 — Handpan drift replaces Grain circle

Grain circle sounded broken (request 149). The cause was its settings, not Mala: abrupt and very short grains, reversed grains, sixteenth-note seeds and random variation everywhere, all on dry percussion.

On pure tones, Mala's dry path is clean in Bright digital and Sunny tape, at −105 dB. Smooth grains stay 40 dB clean. Cold digital and Scorched cassette add the noise their media are meant to.

**Mala / Handpan drift** (Texture) takes the same slot (factory 41). Two instances of the general-purpose modal percussion voice play a D-minor random walk and a lower accent. Yan heard bells in this patch. Its sound has not been validated against handpan recordings. Mala turns it into long, smooth clouds, then an octave shimmer, then holds the harmony with Freeze while the melody carries on. [Settings, playing guide and measurements](../research/modules/MALA.md)

**Copper Undertow** is the 96 BPM variation on Yan’s Copper edit. Time moves the repeats across the clock grid. The first sequencer CV lane brings up the delay mix and feedback over four bars. Search **Undertow** in the preset browser.

Three earlier presets for Mala are installed in the **Mala Studies** collection. Search **Mala** for Copper Relay (clocked delay), Shards in Reverse (addressed grains) and Lantern Choir (no-input wavetable pad). See the [fidelity assessment, patch instructions and audio checks](../research/modules/MALA_FIDELITY.md).

## 0.0.37 — Grain circle, and movement you can hear

**Mala / Grain circle** (Percussion) is a frame drummer improvising, with Mala answering.
- **The drummer (track 1)** keeps a skeleton of bass and slaps. Ghost notes play by chance, rolls arrive on chosen passes, and each stroke has its own strike position. Consecutive groove passes differ in 5–9 of their 32 sixteenths.
- **Mala's tracks.** Track 3 sends Seed gates: off-beat grains, a held cloud, or sixteenths by chance. Track 4 holds Freeze and moves Pitch to exact notches, an octave or a fifth up.
- **The chain** runs 20 bars: groove, cloud, freeze, an octave cloud over the frozen groove, rolls, groove.
- **Movement:** four LFOs move Stiffness, Size, Shape and Reverb at depths you can hear.
- **Level:** the drum enters Mala with headroom. On its own, Mala's output is as loud as the dry drum, and nothing clips.

**Movement on the frame drum** (request 146). A new offline audit measured the seven LFOs on "Frame drum / Skin and rim lfo":
- **Two did nothing.** Sympathy and Contact area changed the sound by less than 0.6 dB across their whole range, even with the recorded skin off.
- **The recorded skin hid the rest.** At 0.78 it replaces most of the modelled strike, so the model's controls were partly masked.
- **The fix.**
  - Part of the strike now reaches the passive body, and that body sounds above the recording. Sympathy, Passive tune and Ring time are now audible.
  - Contact area now sets the contact time and tilts the recorded skin, neutral at its measured default.
  - On that patch every control now spans 4–16 dB across its range.
  - At the saved ±15% depths, five swing clearly (1.6–7.1 dB).
  - Sympathy (0.8 dB) and Pressure (1.0 dB) stay subtle at that depth. Pressure sits at 0, so its LFO is clipped for half of every cycle.
- **The measured default** drum strike changed by at most 0.24 dB. Against the reference recordings, the dominant peaks match as in 0.0.35.
- **The tool.** `Optisynth --movement-audit "<preset>" "<folder>"`, then `tools/movement_audit.py`, renders a patch with and without its movement and reports what each route changes.

## 0.0.36 — Mala, the first faithful port

**Mala** is in the rack under Effects, and the browser has a new texture preset, **Seed rain**. Mala is a granular texture processor, delay and reverb. It runs the open Beads DSP unchanged in all four qualities, plus the wavetable synth it plays when nothing is patched in. The card follows the original's arrangement:
- Freeze and Seed buttons, both lit;
- large Density, Time and Pitch knobs;
- the Quality light;
- the four attenurandomizers and the Assign lights.

Hidden button-hold settings appear as visible controls. **Seed rain** plays the Optical vapour reed chord through Mala. Design, host adaptations and checks are in [MALA.md](../research/modules/MALA.md).

Regular and ASan/UBSan runs passed:

| Suite | Checks |
| --- | --- |
| Core | 1,194 |
| Graph | 28 |
| Modular | 504 (501 under the sanitizers, which skip the three CPU budgets) |
| Timing | 47 |

All native interface checks passed, including Mala's controls, buttons, gestures and recall and the Seed rain render. Mala uses 0.5–0.9% of one core. The native captures and `Seed rain.wav` are in `build/ui-review-036/`.

## 0.0.35 — Frame drum and pakhawaj

The standalone browser includes **Frame drum / Skin and rim** and **Pakhawaj / Two hands**. Both presets contain their own two-track sequence. Play C, D, E, F and G for bass, open, slap, stopped and finger strokes. Velocity changes the contact and resonance. The wheel adds pressure. On the preset panel, **Stroke map** assigns local WAVs by stroke, inner/outer skin and force. **Recorded skin** blends them into the model. The frame preset resolves 30 local files when the Organic Loops library is present. Pakhawaj starts fully synthesized.

The [acoustic study](../research/modules/HAND_DRUM_ACOUSTICS.md) documents the recordings, mode fits, playing technique and remaining limitations. The current native captures and dry audition phrases are in `build/ui-review-135-qualified/`.

## 0.0.34 — Edit LFOs during a playing pattern

Opening or assigning movement during playback preserves the running sequencers, held notes, pending pattern launches and effect tails. The assigned LFO number sits beside the knob's modulation arc. Click the number to edit it. The white marker on the arc is the single live display on the knob.

The native playback test compares Prism afterimage with an untouched copy for 242,400 stereo frames. It opens an existing assignment and adds and removes zero-depth assignments mid-phrase, including two edits before the next audio callback. It compares all four track positions and queued patterns, and both audio channels to within 0.00001 per sample. A separate mono sequencer test requires sample-identical audio and zero audio-thread allocations during the handover.

## 0.0.33 — Independent movement on the Mallet panel

Assigned controls show the LFO number and its phase on the wave button. The large knob tracks the bounded destination. Open movement to see the running rate, current target, range, and signed depth in percent. LFOs 3 and 11 have distinct colours. New assignments start within the available travel when the knob has room on both sides.

The native test edited all five **Prism afterimage → Mallet** assignments and measured eight seconds of rendered audio. Hardness, Strike, Material and Colour Rate completed 2, 6, 8 and 10 cycles respectively. Colour Rate also modulated the Brightness source, which completed 4.026 cycles. Bypassing each route separately changed the waveform. At 50% depth Hardness reached zero for 102 of 240 display frames while its LFO continued. These measurements describe the test patch. The user's unsaved live settings were unavailable.

[Movement controls](../ui/PARAMETER_MOVEMENT.md) · [Engineering record](ENGINEERING_LOG.md)

## 0.0.32 — Edit movement beside a knob

Installed at the usual standalone Release location. In **Prism afterimage →
Mallet**, click the wave next to **Brightness** for its signed Depth, Rate,
Shape and reset controls. The editor identifies Strike as sharing the same
LFO. A new assignment starts with a four-second cycle. Rate displays frequency
and period together, for example **0.380 Hz / 2.6 s**.
[Movement editor and panel notes](../ui/PARAMETER_MOVEMENT.md)

Native editor checks, regular and sanitized core, graph, modular and timing
suites, and the importer and renderer tests passed.

## 0.0.31 — Free-running polyphonic LFOs

A cabled modular LFO keeps time through rests and voice allocation. **Reset
on note** starts the waveform on that voice’s note-on sample. Switching it
off returns the voice to the continuous phase. Click a destination’s existing
modulation badge and choose **Add another LFO** to layer independent sources.
The badge counts stacked routes and its menu opens each source. Presets use
the existing modulation matrix format.

## 0.0.30 — Module panels and shared modulation

**Modular** and **Focus module** show eight authored panels: Prism tank, VA and
sine oscillators, modal percussion, modal resonator, bass drum, dual looping delay and dual low-pass gate. Their main
controls are larger, related controls sit in named rows, and sockets sit
below the controls. A filled jack plate with a right-pointing arrow denotes
an output throughout the rack. The module review tracks the remaining ports.

**Prism afterimage → Mallet** shows the source number beside Strike and
Brightness. “Shared” identifies a source with multiple destinations. Click its
badge to open the LFO or give that destination an independent copy. Colour
rate edits the original LFO. A moving dot follows rendered LFO output during
playback. “+ LFO” adds a new source at an available modal CV input.

## 0.0.29 — Udu palm and shell

In **Factory → Percussion → Skin and vessel**, turn **Frame to udu** fully
right. Low strike positions give a short air thud with a pitch lift on release.
Higher positions give the upper clay ring. The preset’s alternating hand
positions use the CV on the same sequencer step as each note.

## 0.0.28 — Skin and vessel

**Factory → Percussion → Skin and vessel** is a dry, playable hand-drum
morph. Turn **Frame to udu** while the saved phrase plays. On the vessel
side, short notes uncover the opening while the bass still rings; a held
key keeps it mostly sealed. Hand damping shortens the ring and strike position
changes palm strokes into rim or shell taps. The comparison recording runs
one two-bar pass at each of three body settings. [Design and acoustic sources](../research/modules/ORGANIC_PERCUSSION.md)

## 0.0.27 — Preset chronology and the first organic drum kit

The browser opens newest first and remembers the chosen column and direction.
Updated uses the saved file’s modification time for user presets and a fixed
sound revision time for each factory patch. Header arrows follow the sorted
audition order.

**Factory → Percussion → Clay and water** is an editable 92 BPM two-bar kit.
Palm, wood rim, water and fingertip tracks have separate pitches, accents and
step chances. Drop a WAV on **contact** in Modular view to play it through the
shell resonator. The shipped kit uses a generated contact. Velocity-layered
recorded strokes and analysis of Yan’s own playing are the next development
steps. [Design and sample licence evidence](../research/modules/ORGANIC_PERCUSSION.md)

The 0.0.27 Sample player also shows a locally measured strike-role suggestion.
Hover over it for the acoustic description. The [percussion study](../research/modules/ORGANIC_PERCUSSION.md)
records the limits and the one-pack check, including kick/tom confusion.


## 0.0.26 — Factory playback matches the two listening examples

Select **Factory** in the browser. **Prism afterimage** plays a 17-note mallet
ostinato at 100 BPM. **Optical vapour** plays four overlapping reed lines at
80 BPM. Both loop after four bars. Use **Open Performance sequencer** on either
front panel to edit bank A. Each preset supplies its own sequence and tempo
with Keep current sequence enabled.

The native check started and stopped the panel transport, ran two loops for
each sound, edited the first pitch and recalled the edit through patch JSON.
A single pass from each recalled graph produced the exact earlier 12-second
WAV (full-file comparison against `build/ui-review-102`). The older User
library copy of Prism afterimage contains a Probability sequencer and a
different voice graph. The updated version is the Factory entry.

## 0.0.25 — Distinct factory ostinato and pad

Installed in the pinned Release bundle. Prism afterimage is under Ostinato and Optical vapour under Pad. Each has its own twelve-second stereo preview in `build/ui-review-102`. Native factory load, preset recall, panel geometry, single-repeat isolation and core regression checks passed. All 384 modular checks also passed under ASan/UBSan. Device qualification is complete; the voicing changes await Yan’s listening judgment.

## 0.0.24 — Prism tank

Installed at the pinned Release location. The preset browser includes **Prism afterimage** (tuned glass and clocked echoes) and **Optical vapour** (dual optical gate and descending pitched feedback). Add **Prism tank** as a stereo effect in another rack. The [space device programme](../research/modules/SPACE_DEVICES.md) records the Clouds Parasites adaptation, Make Noise references, Mutable and 4ms priorities, and the tests still needed for flagship parity. The next device study is Tapographic Delay for repeat placement, velocity and rhythm morphing.

## Current design study

[Parameter movement](../ui/PARAMETER_MOVEMENT.md) is at interaction-design stage. The next review compares a waveform button and an outer-ring gesture on Decay and Pulse Width at minimum rack size, using the [Rich and Roach listening studies](../research/instruments/RICH_ROACH_PATCH_STRATEGIES.md). The movement subcontrol is still at design stage.

## 0.0.23 — Analog VCO activity lamps

Installed on 23 November at 17:54 UTC at the pinned Release location. Filled
green lamps mark ready controls. Hollow lamps mark controls waiting for a
route or waveform level. Hover for the reason. The native UI checks passed;
the String afterglow capture is in `build/ui-review-90`. Verified executable
SHA-256 `171dbb0fd3eddbd3f558034d344b929effc69b735bb4f87951ba07e77788cf8e`.

## 0.0.22 — Cable editing and modal CV

Installed on 23 November at 10:29 UTC at the pinned Release location. Cable
lanes keep controls visible. Drag a connected input to a jack to reroute it, or
to empty rack space to unplug. The LFO button beside Decay, Material or
Brightness creates a patched LFO on Modal Percussion and Modal Resonator.
The CV button opens the assigned source.

Native gesture, layout and modal audio recall checks passed, along with 28
graph checks and 357 modular checks. Captures are in `build/ui-review-87`.
Installed executable SHA-256 `232cb806152d6bff6b25d4a8db5601e9e6d6f314a99a5857e6dfed69e27f796e`.

## 0.0.21 — Rack patch cables

Installed 22 November at 20:31 UTC at the pinned Release location. The installed executable matched the qualified candidate, SHA-256
`5e2ed3902d77b049d631755019163c3f7203b147d06ab7a80162cf3eb526555f`.

Open **Modular** to trace the patch or drag between compatible sockets in either direction. **Cables** toggles the overlay. The native application checks passed. Normal and minimum window captures are in `build/ui-review-85`.

## 0.0.20 signal flow, voice ADSR and OB filter FM

Installed 22 November at 20:18 UTC at the pinned Release path. The signed
executable matched the checked candidate (SHA-256
`77708336634cc1f545b7b95832d85e2018734dc289253ff546a7cb023c6e7f36`).

The **Signal flow** button beneath the instrument name opens an interactive
patch diagram from either editor view. Select a module to inspect its exact
socket and modulation connections. Reed squelch, Glass loops and String
afterglow all have a per-voice **Amp ADSR**.

The factory OB swell, Xpander, harmonic drone and String afterglow patches
route oscillator B to the filter FM jack. Reed squelch uses the sub oscillator.
The depth starts at zero on these patches. An unpatched OB filter in an older
saved rack displays **FM / NO INPUT**. The four-model audio comparison and
the other release modular checks passed (345 total).
[Interface guide](../ui/SYNTH_PANEL_AND_PRESETS.md#signal-flow-in-0020).

## 0.0.19 dual gate and looping delay

Installed at the pinned Release path on 22 November at 20:01 UTC. Quit and
reopen from the Dock. The factory browser includes **Reed squelch**, **Glass
loops** and **String afterglow**. In the Modular view both devices are also
available from the Add menu. The [device guide](../research/modules/GATE_AND_LOOP_DELAY.md)
lists routing, panel controls and hardware behaviours covered.

The 337 modular checks passed in release and ASan/UBSan builds. The native
suite checked the preset loads, saved controls, audible renders and panel
geometry. Three stereo WAVs are in `build/ui-review-81`. The installed
executable matched the candidate at SHA-256
`decee166447af14c24d4ebb73bdae7a1312c894aca396c6cfdb6f8f068ce7d8c`.
Hardware A/B listening remains open.

## 0.0.18 Mac keyboard and sizing controls

Installed at the pinned Release app on 22 November. Quit and reopen from the
Dock. The panel, modular rack and focused module now expose the size buttons.
Use **−** or **+** to adjust controls with fixed text sizes, or **Fit** to size
them to the available space. The panel remembers its own density.

Caps Lock note and octave presses are consumed by the instrument and the three
floating performance editors. The native suite checked the mapping and its
exceptions, control geometry and preset behaviour. Normal and minimum panel
captures were inspected. Audible confirmation on the user's Mac is outstanding.
The installed executable matched the candidate at SHA-256
`bb6a6dc6a323d4408903bd3bef2d2a93ef38d0dad8c3f06baeea3e333be6bf91`.

Proposed next sound-design milestone: three playable patches and tempo-linked
stereo delay controls. [Sound goals and listening tests](SOUND_GOALS.md#next-playable-patches-for-0018).

## 0.0.17 readable density layout, rows, preset/arrow/keyboard fixes — requests 72–73

**Installed 20 November at 10:30 UTC.** The signed 0.0.17 executable at the
pinned Release path matches the checked candidate (SHA-256
`a8a218152977ba5f21c0eb76dfa9573a5ab76d831c02ff3dc3cb645b9dd8b437`).
The Dock URL resolves to the same folder, whose filesystem ID stayed 176340452.

Future standalone deliveries install while the old session runs. Once an update is
reported ready, quit and reopen from the same Dock icon to use it (request 78).

**Changes:**
- The transform zoom is replaced by a JUCE Grid/FlexBox density layout. Text
  stays fixed; knob size and spacing change.
- Rows can be set by hand and are saved in the patch.
- User presets live in `~/Music/Optisynth/Presets/User`.
- Arrows fixed: header arrows, Left/Right keys, and browser list keys.
- The keyboard plays a sequencer-driven pad.

**Checks.**
- DSP: 1,194 core, 28 graph, 329 modular (normal and ASan) and 47 timing.
- Native: ui, sequencer, pad and panel/browser receipts.

Details: [SYNTH_PANEL_AND_PRESETS.md](../ui/SYNTH_PANEL_AND_PRESETS.md#request-72-rework-0017).
Framework survey: [JUCE_UI_OPTIONS.md](../research/platforms/JUCE_UI_OPTIONS.md).


## 0.0.16 interface: preset browser, synth-panel view, rack zoom — request 71

App: `app/Builds/MacOSX/build/Release/Optisynth.app` (receipt
`Optisynth-build.json`, native checks passed). Design and results:
[SYNTH_PANEL_AND_PRESETS.md](../ui/SYNTH_PANEL_AND_PRESETS.md).

- **Header.**
  - Preset bar: previous / next, a favourite star, the preset name with its
    category and tags, and Save.
  - Panel | Modular switch, with a menu for which view a patch opens in.
  - Transport and status on the second row; rack tools and zoom on the third
    row, in Modular only.
- **Preset browser,** replacing the Starter patches menu.
  - Collections: All, Favourites, Factory and User, plus categories with counts.
  - Search, tag chips (combined with AND) and a sortable table.
  - Details pane with metadata editing for user presets; Save to library.
  - Import / Export file, Add folder and Keep current sequence.
  - All 21 factory starters now have a category, tags and a description.
- **Synth-panel view.**
  - One front panel of the patch's playing controls, kept in sync with the
    rack cards and the audio thread.
  - The four pads carry curated layouts and open in this view. Other patches
    get an automatic panel, one section per module, with sequencers as editor
    buttons.
  - Original colour schemes: slate, walnut, ivory and graphite.
- **Rack zoom,** 50–200%.
  - Use −, + and Fit, Cmd − / = / 0, or pinch. The scroll wheel still only
    scrolls.
  - Zooming out adds rows rather than shrinking one row.
- **Storage.**
  - The patch format is now version 6, adding `info`, `view` and `panel`;
    versions 1–5 still load.
  - Favourites, zoom and the view preference are stored in
    `~/Library/Application Support/Optisynth/`.
  - The user library is `~/Music/Optisynth/Presets/`, created on first save.

Not yet: editing a panel layout by hand, or modulation depths as panel
controls. Pinch, keyboard browsing and dialogs still need hands-on use.


## 0.0.15 pad voice: 16 voices, glide, unison, tuning, Xpander modes — requests 64–65

- **Voice mixer:** up to 16 voices, unison 1–8 with detune, glide, a Steal
  switch, and tuning (Equal, Just 5-limit, Just 7-limit, Pythagorean,
  non-octave Harmonic series) with a root note.
- **OB filter:** Xpander's 15 pole-mixing modes, and quality at 1×, 2× or 4×
  oversampling.
- **Poly-mod:** a new Prophet-style module for per-voice FM, PWM and filter.
- **Voice handling:** released silent voices sleep, and stealing takes the
  quietest held voice.
- **DSP meter:** load is shown beside the transport position.
- **New starters:** Pad / Xpander mode, unison + glide; and Pad / Just-intonation
  harmonic drone. The Prophet pad now uses poly-mod.
- **Background:** the engineering choices draw on Arturia, Diva and Korg
  wavestate evidence; see
  [PERFORMANCE_QUALITY_LESSONS.md](../research/platforms/PERFORMANCE_QUALITY_LESSONS.md).
  Contract: [VOICE_GROUPS.md](../architecture/VOICE_GROUPS.md).

## 0.0.14 analog pad voice qualification — requests 57–58

Polyphonic voice groups, the analog VCO, OB filter, CEM-style envelope, OTA VCA,
Wheel / bend, stereo reverb, chorus, delay and phaser modules, and hardware MIDI
input. Contract: [VOICE_GROUPS.md](../architecture/VOICE_GROUPS.md). Starters:
**Pad / OB swell (8 voices)** and **Pad / Prophet 4-pole (8 voices)**. This build
fixes the OB filter, VCO and envelope panels, which earlier builds left
partly unplaced, and matches the Prophet starter's level to the OB swell's.

Qualified offline:
- **Checks:** 1,194 core, 28 graph, 307 modular (normal and ASan/UBSan) and 47
  timing checks, plus the importer and renderer tests.
- **Native:** UI checks plus pad starter load, display, recall and level checks.
- **CPU:** 8-voice pad with chorus and reverb at 6.5% of one core, with no
  render allocation.

Chord renders for listening: `build/sequencer-ui-review/pad-ob-swell.wav` and
`pad-prophet.wav`. No audio device was opened. Listening is Yan's.

## 0.0.13 sound selection — request 60

**Keep sequence** is on by default. Selecting an instrument starter carries the
sequencer, its saved edits and tempo into the new instrument graph. Orbit routes
its combined notes and Performance routes track one to the instrument. For a
polyphonic pad the notes go to its voice mixer. Sequencer starters and Open still
load a whole rack. A rack with multiple sequencers requires an explicit full
rack change. Rack rebuilds reopen expanded editors for surviving sequencer IDs
and models. Runtime playhead, editor undo and temporary snapshots can restart.

Yan heard the current sound starting to come together musically and called the sequencer
options a good start (feedback 61). The saved reference is `~/Music/Optisynth/Presets/User/lush ambient space.optisynth` (moved from `patches/` on 20 November, request 73),
with the Performance sequencer driving an analog pad at 118 BPM.

## Previous delivery — Probability and Orbit, request 59, 0.0.12

The single delivery app remains **`app/Builds/MacOSX/build/Release/Optisynth.app`**.
It opens **Probability / Glass branches** and its editor with audio off. Press
PLAY. Choose **Orbit / Four satellites** in Starter patches and click OPEN ORBIT
for the other device. The previous 0.0.11 app is archived by the delivery helper.

- **Probability:** 16 pitch rows ×32 steps; painted relative weights, separate
  gate chance, scale/root/octave, repeat/fresh decisions, seed, per-step velocity/
  gate/ratchets/conditions, row mute, protected preview/apply, scoped undo,
  snapshot/restore and capture of the actual played choices.
- **Orbit:** four Euclidean rings, independent clock/rhythm lengths, drag rotation,
  mute/solo, per-ring articulation, accents and signed rotation per cycle. Four
  separately routable note/gate/accent outputs plus a combined note bus.
- Two complete routed starters, with identical state and four-second stereo audio
  after JSON recall. Every Orbit ring is audible alone. No listening claim.
- **307 engine checks** pass normally and under ASan/UBSan. Actual native editor
  gestures and five normal/minimum captures pass; **863 sliders** preserve values
  and forward wheel navigation. Final source/binary hashes match the delivery.

[Controls and boundaries](../architecture/REFERENCE_SEQUENCERS.md),
[actual editor images and research mapping](../ui/REFERENCE_SEQUENCERS_REVIEW.md),
[qualification receipt](../verification/reference_sequencers_build_receipt.json).
The supplied Stochas/Bespoke/OXI references guide original implementations and
artwork; no new third-party code was adopted. There are now 39 module types and
19 starters, including the preserved pad-voice work from the concurrent session.
The pad's desktop MIDI/audio behaviour was not newly qualified here.

Desktop-window launch, audio-device interaction and listening remain user checks;
no Live action or plugin installation occurred. Existing Performance and the
other sequencers remain available. This delivery does not close Yan's earlier
musical-quality complaint by test count. Next product work: assess these distinct
interfaces in use, then implement remaining specialist models (dependency/memory
sequencing, independent parameter loops, held-note arp/chord modes) from their
specific research. Snapshot/undo history remains session-local; save the rack
for persistent patterns. No named upstream product is claimed fully implemented.

Git preflight: main had the other session's three committed pad-voice changes
(`ba09c85`, `dcb3673`, `2aea7a4`) ahead of verified remote `82d32f9`; no publication
hold was found. They are preserved and included in this build/check pass. This
request's implementation, presets, native evidence and records form one scoped
commit. The task handoff reports the verified remote commit and independent backup.

## Prior correction — request 55, 0.0.10

Scroll gestures no longer edit standalone faders/knobs: this covers module panels,
the three sequencer editors, modulation depth rows, tempo and output level.
Deliberate drag/numeric entry remains available. The stable delivery path is
unchanged. Native wheel-event checks cover value preservation and propagation to
the containing view; full desktop interaction is still a separate check.
All 758 tested sliders pass in four wheel directions; the existing native editor
interaction checks also pass. [0.0.10 delivery receipt](../verification/scroll_fix_build_receipt.json).

Yan's assessment of 0.0.9 is “Overall its not an exciting result.” The broader
sophisticated-sequencer request remains open; this fix does not resolve it.
The 0.0.9 implementation was already committed as f92326f and is now verified as
an ancestor of remote main 4126d4d. This correction is a separate bundled commit.

## Previous delivery — request 54, Performance sequencer, 0.0.9

The stable app is **`app/Builds/MacOSX/build/Release/Optisynth.app`**. It now
contains the signed 0.0.9 build and opens the Four currents performance rack and
editor with audio off. The previous 0.0.8 bundle is preserved under
`build/app-archive/20261119T145353.389402Z-0.0.8/Optisynth.app`.

Implemented from the PER|FORMER/Foundry workflow studies: four independent tracks,
eight 64-step patterns each, separate note/gate/bend/CV outputs, queued/cancellable
boundary launches, sixteen repeating chain rows, individual rates/lengths,
ties/slides/ratchets/conditions, mute/solo/reset/fill/transpose, protected variation
preview, clipboard and scoped undo/redo. The contextual editor keeps selection,
playing and queued states distinct. Four currents and Clockwork garden connect
four audible destinations and CV assignments. There are 27 module types and 15
starters. Rack v5 embeds all banks/chains and reads prior versions.

- **Engine checks:** 251 pass normally and under ASan/UBSan, including independent
  output buses, exact launch/chain timing, tied pitch motion, stop ownership,
  callback-size independence and no render allocations.
- **State/audio:** both starters reproduce identical twelve-second stereo audio
  after full JSON recall; every track produces audio when soloed. Twenty-four
  second chain WAVs are under `build/performance-*.wav`. No listening claim.
- **Interface:** real JUCE component interaction checks pass without a desktop
  window peer. Four screenshots were inspected at 1260×930 and 1120×800. The
  clipped final chain row and cramped settings in the first capture were fixed.
  [Visual evidence](../ui/PERFORMANCE_REVIEW.md).
- **Desktop/Live:** native application startup still aborts before application
  code in this execution environment. Component testing avoids NSApplication
  startup and does not establish desktop-window, audio-device or keyboard feel.
  No Live session was driven and no plugin was installed.

[Controls and source-to-feature mapping](../architecture/PERFORMANCE_SEQUENCER.md),
[build receipt](../verification/performance_build_receipt.json). The judgment of
musical usefulness remains Yan's; passing checks does not establish that judgment.

Next verification: open the stable app in the user's desktop, press PLAY and
exercise bank launching and the chain. No further rebuild is needed for this
check. Pending product work includes independent held-note arp, specialist
memory/stochastic/chord models and polyphonic destinations. The older modules
remain available; this implementation does not claim to cover those families.

Git: base `f003919` includes concurrent classic-synth research and the prior
delivery commits. The current work is bundled into one scoped commit. GitHub
lookup still fails (`Could not resolve host: github.com`) inside and outside the
sandbox. Keep the local source backup; retry the authorised push and verify the
remote branch head when DNS is restored. See ENGINEERING_LOG for the final receipt.

## Prior delivery — request 53, stable app delivery

Always open `app/Builds/MacOSX/build/Release/Optisynth.app`. It now contains the
**0.0.8 preview**, with the same signed binary as the Motion build receipt.
`Optisynth-build.json` beside it records version, hash and the pending native UI
qualification. The previous 0.0.7 app is preserved under
`build/app-archive/20261119T141532.763540Z-0.0.7/Optisynth.app`.

The normal build now compiles into `build/app-candidate`, then uses the shared
delivery helper. Fallback builds must use that helper too. It verifies the source
and copied signatures/hash, archives the previous app and preserves it on a
copy failure. No app was launched or stopped for this correction. See the request
53 failure/prevention entry in ENGINEERING_LOG and the enforced AGENTS guidance.

## Request 49 — Pattern / Motion, standalone 0.0.8

Implemented: a 64-step Pattern engine and large native performance editor with
independent pitch/velocity/CV loops, six traversals, conditions, chance, ratchets,
swing, scale/keyboard transposition, drawing, undo/redo, clipboard, protected
generation and temporary snapshots. Night current and Glass tide are original
Spectral delay/reverb starters with both CV lanes assigned. 26 modules, 13 starters.
[Feature contract](../architecture/PATTERN_MOTION.md),
[source decision](../research/sequencers/PATTERN_MOTION_SOURCE_STUDY.md).

Passed: 221 modular checks normally and under ASan/UBSan, including exact event
offsets, block-size independence, stop ownership, separate CV loops and coherent
parameter transactions. Both new presets render 12 seconds of finite stereo audio
and reproduce exactly after JSON save/reload. Presets are in `patches/motion-*`.

Native compilation succeeded through direct Clang using the existing Xcode
configuration and unchanged JUCE module objects. All project C++ sources were
rebuilt and the app was ad-hoc signed. Its internal build location was
`build/motion-native`; request 53 delivered it to the stable app location above.

**Outstanding:** native runtime/UI checks and visual inspection. The new app and
Projucer both abort during startup with no application log. Xcode also fails
before compilation, reporting file-event/cache service errors; the execution
context cannot resolve the macOS account name and cannot access logd. This is an
environment obstacle, not proof that the new interface is correct. No screenshots
or native editor PASS receipt were produced. Next: once desktop services are
available, run the new app's `--snapshot` checks, inspect all Motion captures,
correct any issues, then update the delivery's qualification record.
Launch Services also returned -10827 despite the executable being present,
0755, arm64 and signature-valid. No audio device or Live session was opened.

The full firmware adoption was declined after remaining hardware docs could not
be retrieved (DNS failure). Pattern / Motion is an independent implementation of
the researched behaviours, with no newly adopted upstream firmware code.


Delivery bookkeeping: implementation/tests/presets/docs are bundled into one
local commit. Push to `origin/main` failed because `github.com` could not resolve
from this execution context; retry the existing push when connectivity returns.
A verified local snapshot is `../backups/optisynth/optisynth-source-20261119-134854.tar.gz`
(215 files, 2,570,309 bytes; before JSON line-ending normalization). The normal
0.0.7 app is archived intact. Native qualification and remote push are still open.

Resume check (request 52, 19 November): `git ls-remote origin refs/heads/main`
still fails DNS, including outside the sandbox. `scutil --dns` reports no DNS
configuration; `launchctl print gui/501` fails with error 141, and account lookup
still returns numeric UID 501. The native snapshot command was queued through the
workload launcher for 60 seconds, then refused for host load above two tasks per
CPU; the app did not start. Do not attribute that refusal to the app or rebuild
unchanged code to address it. Next action remains native `--snapshot` qualification
of the stable delivery app, visual review, then the authorised push and
remote-head verification. Source commit `7c1f3c0` remains local-only as far as this
session could verify at that point. Resume notes are included with request 53's
delivery-workflow correction.

## Prior delivery — standalone 0.0.7 sequencers

User feedback, request 46: the first pass works but feels underwhelming. The
current technical slice is not yet the desired musical/editor experience. Next
product pass should prioritise richer evolving sequencing, more direct editing
and compelling ambient/Berlin School patches with time effects; see the verbatim
request record and `SOUND_GOALS.md`. No such enhancement is claimed complete.

Request 43 adds three playable first-party modules: Pattern (16 stored steps),
Euclidean (up to 32 steps, hits/rotation) and Stage (eight variable-duration
Repeat/Hold/Rest stages). Their contextual editors share transport and a selected
step inspector; the playing marker comes from audio-thread state. There are now
26 modules and 11 starters. Start audio, choose one of the three new starters,
then Play seq. Stop seq releases notes; Restart returns to beat zero.

Typed `notes` sockets route independent sequences, with fan-out to an oscillator
and its envelope. Receivers split processing at event offsets; unpatched notes
retain keyboard fallback. Preparation is still lazy/off-thread, and tested render
paths allocate nothing. Rack v4 saves tempo and all sequence settings; v1/v2/v3
remain readable. Play/stop and selection are transient. Contract:
[FIRST_SEQUENCERS.md](../architecture/FIRST_SEQUENCERS.md).

Qualified: 198 modular checks normally and under ASan/UBSan, 1,194 core, 28 graph,
47 timing/event, four importer and one renderer checks. Native app build and all
native checks pass, including contextual edits reaching DSP, rack/focus sync,
complete state/audio recall, stop indicators and minimum-window layouts. Final
captures: `../../build/sequencer-ui-review/`; audio fixtures: `../../build/sequencer-0.wav`
through `sequencer-2.wav`. No audio device was opened by UI checks; listening is
user-performed. The 123 BPM tests verify exact starts/releases inside a render
quantum with different callback sizes. [Build receipt](../verification/sequencer_build_receipt.json).

Limits/next: independent held-note arp; voice groups/polyphony; deeper Pattern
editing, probability, capture and arrangement. Note destinations are currently
monophonic. Spectral's internal arp retains its own tempo setting; shared beat
synchronisation is not implemented. This is the standalone, not a new modular
VST3 build. No Live action or installation occurred.

## Request 44 — project review and new sound goals (19 November)

New design targets: Robert Rich / Steve Roach ambient, psychedelic Berlin School
sequencing; organic, slowly evolving sounds; lush Oberheim / Prophet-style pad
swells. Sourced goals and requirements: [SOUND_GOALS.md](SOUND_GOALS.md). Review
and proposed order: [PROJECT_REVIEW_20261119.md](PROJECT_REVIEW_20261119.md).

Proposed next order (awaiting Yan's confirmation; it does not replace the list
above until confirmed):
1. Rack modules for the existing reverb, delay, chorus and phaser effects, plus
   Noise, Drift/Random and Slew modules and longer envelopes.
2. Hardware MIDI input.
3. Voice groups and polyphony.
4. Analog pad voice: cents detune, 4-pole and SEM-style filters, poly-mod.
5. Tuning tables.
6. Berlin School sequencer features.

Open questions: which recordings define the target; how many pad voices.

Request 47: [Oberheim and Prophet sources](../research/instruments/OBERHEIM_PROPHET_SOURCES.md)
surveys circuit documentation, plugins and open source for the pad voice.
Schematics exist for all the vintage targets. MAME has BSD-3-Clause CEM chip
models and a Prophet-5 Rev 3.0 driver. OB-Xf and Odin 2 are GPL-3, so treat
them as references only until Optisynth's licence is decided. Next: download and
hash the remaining manuals and datasheets, then analyse the Xpander voice card.
Research only.

Request 50: Optisynth is aimed at commercial release. [LICENSING.md](LICENSING.md)
lists the adopt and study-only licences, the installed Arturia and Valhalla
reference plugins, and three pre-release items: a JUCE commercial licence,
removing Mutable names from user-facing text, and a review of the Spectral name.
Documentation only: no code changed, nothing built or tested for this request.

Request 40: documentation is sorted into project, architecture, UI, research,
verification and legacy folders. [Documentation index](../README.md) provides the
entry points; [UI research](../ui/README.md) links the collected interface images.
Current agent/helper/link paths follow this structure. Historical evidence and
verbatim request text are preserved; no new synth build accompanies the move.

## Prior delivery — sequencer research and architecture proposal

Request 42 adds [OXI ONE MKII](../research/sequencers/OXI_ONE_REFERENCE.md), interpreting
the user's “ox sequencer” as OXI ONE. Fifteen official diagrams are saved, visually
inspected and [annotated](../ui/sequencers/oxi.md), with 13 manual chapter snapshots.
The combined atlas now has 54 images across nine source groups. OXI is a commercial
UX/model reference; reusable ONE engine source has not been established.
New design requirements cover typed chord progression editing, explicit trigger-
driven phrase advancement, stage duration, visible arp input/harmonic relationships
and persistent performance state. Include these scenarios in the next wireframes.
No runtime implementation or app build accompanies this research.

OXI backup: `../../../backups/optisynth/optisynth-oxi-references-20261117-220809.tar.gz`
(46 reference/analysis files verified); updated source/docs archive:
`optisynth-source-20261117-220809.tar.gz` in the same folder (189 files verified).
Checksums and validation details are in `ENGINEERING_LOG.md`.

Request 41 is addressed with an expanded [visual atlas](../ui/sequencers/README.md):
39 publisher images saved and visually inspected across eight source groups
(20 software screenshots/panel captures; 19 manual diagrams/screen examples).
Every image has an annotation, original source URL and hash. The
[workflow comparison](../ui/sequencers/WORKFLOWS.md) links them to concrete editing,
performance and arrangement tasks, with explicit observations versus inferences.
This corrects the insufficient three-image sample. No hands-on audit is claimed;
device implementation remains paused while the proposed UI/contract is refined.

Request 38 is fulfilled as research and documentation, with no further building.
[SEQUENCER_MODELS_RESEARCH.md](../research/sequencers/SEQUENCER_MODELS_RESEARCH.md) categorises 15 families
and separates representation, views, traversal, generation, live processes, note
transformation and arrangement. Fourteen pinned repository inventories, 86 selected
source/manual/image files (2,157,919 bytes), licences and inspection scope are in
`../research/sequencers/sequencer_research_sources_20261117.json`. All collected hashes verified. One
repository is a negative finding: the current Stellare listing is not verified
reusable open-source implementation. Selected inspection is not adoption clearance.

[SEQUENCER_UI_ARCHITECTURE.md](../ui/SEQUENCER_UI_ARCHITECTURE.md) proposes one configurable
Pattern module plus independent Arp, Stage, Euclidean, Memory, Rhythm Map, Counters
and Conductor families. It specifies shared widgets, contextual editors, native
state/capture, agent operations and performance implications. These are proposed
families, not implemented features or all part of the first release.

Requests 39 and 41 make visual/interface evidence a required part of this research.
The expanded comparison supports a stable workspace with specialised editors,
explicit editing scope, separate playing/selected/queued states, and visible
process state for Stage, Memory, Counters and Arp. Raw visuals remain local with
a separate backup; analysis and provenance are tracked in Git.

Historical research handoff before request 43: compare Pattern/Arp/Stage/Memory wireframes
against the documented tasks and empty/selected/playing/queued states; make the
Pattern lane/event/port contract concrete and complete the selected dependency
review. Existing timing code remains an isolated prototype to reassess against
that contract. The remaining implementation steps below are queued; the prior
standing instruction to continue did not override that research-first request.
Request 43 subsequently authorized implementation; the current delivery above
supersedes this pause for its first three modules. Other model proposals remain queued.

Research backup: `../../../backups/optisynth/optisynth-sequencer-references-20261117-212558.tar.gz`
and source/docs backup `optisynth-source-20261117-212559.tar.gz` in the same folder,
both with checksums and verified contents. The source archive also passed a fresh
directory restore. Source/raw reference copies were not run or installed.

Request 41 visual backup:
`../../../backups/optisynth/optisynth-sequencer-ui-references-20261117-215438.tar.gz`
contains all 39 images plus the illustrated analysis/catalogue (50 files verified).
Updated source/docs backup: `optisynth-source-20261117-215438.tar.gz` in the same
folder, 186 files verified. Checksums and details are in `ENGINEERING_LOG.md`.

## Prior delivery: complete Spectral and modulation matrix, standalone 0.0.6

23 module types and eight starters. New: complete `spectral.engine`, independent
LFO, Stereo to mono, Stereo pair and Stereo mixer. Full Spectral preset state,
internal synthesis/matrix/arp/effects and stereo output are retained. Existing
imported `.ptch` presets load on the preparation worker and become embedded rack
state. The contextual panel has paged live controls; structural spectrum, arp and
internal-routing editing is not yet a replacement for the old full plugin editor.

The Matrix window adds/removes control-output-to-parameter assignments and changes
depth live. Assignments keep base knob values separate and use the saved graph's
dependency/cycle validation. Spectral exports its actual five LFOs and twelve
envelopes from the newest active voice, including release. The independent LFO
offers sine, triangle, ramp and pulse, depth and optional note reset. Two new
starters demonstrate external LFO -> Spectral cutoff and Spectral audio/LFO ->
Mutable resonator. Stereo remains separate through device output; mono conversion
requires the explicit adapter. The shared rack keyboard is still monophonic.

Rack v3 adds embedded Spectral state and modulation routes, preserving older rack
and instrument imports. At most two whole engines may be active per plan; their
compatible tables can be shared. Only reachable engines prepare, always on the
worker. Scalar edits and matrix depth changes use atomics. Full contract and
remaining limits: `../architecture/SPECTRAL_ENGINE_INTEGRATION.md`.

Offline qualification: 151 modular checks pass normally and under ASan/UBSan;
1,194 core checks, 28 graph checks, four importer tests and one renderer test pass.
Wrapped/direct stereo renders match exactly, including a filtered/unison patch
with internal arp, delay and note release. Tested rendering allocates nothing.
Log: `../../build/spectral-qualification.log`. The simple unfiltered cold-load probe
took 1.61 ms; two seconds each of the filtered adapter and reference took 0.129 s
combined. These are limited fixtures, not dense-polyphony performance claims.

Native checks cover v1/v2/v3 and full stereo recall, live depth/knob synchronisation,
preset import, missing/invalid-state preservation and cancellation. Screenshots
and receipts are in `../../build/spectral-ui-review`; visual findings are in
`../../design-qa.md`. No audio device, Live session or new VST3 was used for checking.
Final source/binary/test/capture binding: `../verification/spectral_build_receipt.json`. All 83
parent source files and 23 pinned Mutable files remain unchanged.
Yan reports “all seems to work ok” after trying this delivery (request 37).
This is successful general standalone audition feedback; no exhaustive preset
or Live verification is inferred.

The next timing foundation is implemented offline in `src/modular/timing.h/.cpp`:
shared sample clock, independent grid divisions, ordered bounded note events and
source-specific held-note ownership. All 47 checks pass normally and under
ASan/UBSan with zero counted playback allocation. See `../research/sequencers/SEQUENCERS_AND_ARPEGGIATORS.md`
and `../../build/timing-qualification.log`. It is not yet connected to Runtime/Player;
no new app build or playable sequencer/arp module is claimed. Event integration
and panels are deferred until the research-derived design steps above are complete.

## Existing sample-player and contextual-rack features

The earlier 18-module rack remains available with multiple independent
instances, contextual controls, typed input connections and output selection.
Original Plaits VA/sine oscillators, modal percussion, bass drum and an externally
excited resonator are available, together with original stmlib digital LP/BP/HP
filters. These filters are the digital library algorithm, not a Ripples circuit
emulation. Spectral ADSR/AHDSFR, Spectral LP/HP/BP/notch, bypass, VCA and mixer remain.

Six starter patches: VA + digital filter, modal percussion, drum into resonator,
two differently tuned oscillators sharing a filter/envelope, sample into resonator,
and sample attack mixed alongside the resonator. Mixer inputs have
independent level controls. All loaded panels appear side by side, with blue
oscillators, green filters, dark envelopes/utilities and purple resonators. Module
type determines the knob/fader arrangement. Click sockets to patch; hover to see
connections. Focus module opens the enlarged panel and connection list.
Only reachable modules are constructed; dormant nodes keep editable parameter state.
The sample player has a gold panel, waveform, pitch/root note, start/end trim, level
and held looping. Load WAV or drop a file onto the panel. Both sample starters use
an original built-in click, so they work without external files.

App: `../../app/Builds/MacOSX/build/Release/Optisynth.app`, Apple Silicon,
version 0.0.6, bundle `com.yanwhite.optisynth.app`. Click Start audio, then play the
piano or Caps Lock typing keyboard (A/W/S/E/D/F..., Z/X octave). Silence stops the
output device. Pitch/octave labels are consistent across the piano and typing help.
No microphone, hardware MIDI or network listener is opened by this app.

Full `.optisynth` rack JSON preserves node IDs, separate instance parameters,
connections, outputs and gain. Rack v2 adds absolute sample paths/fingerprints;
WAV files remain external. v1 racks and old 0.0.2 instrument patches import with the same
active sound. Invalid connections, cycles, controls and malformed files are rejected
before replacing the graph. Required inputs may be incomplete only on dormant nodes;
reroute downstream destinations/output before removing an active dependency.

## Previous 0.0.5 verification

- 120 modular checks pass, including WAV decoding, sample pitch/rate/trim, looping,
  release/retrigger, independent playheads, deterministic sample/resonator starters,
  old DSP paths and no render allocation. All 120 also pass under ASan/UBSan.
  The 28 graph checks pass. Log: `../../build/sample-qualification.log`.
- Native 0.0.5 build and functional checks pass: all 18 panels fit without overlaps;
  controls remain independent; v1 rack/instrument and v2 sample recall preserve
  audio. Background loading, stale-result rejection, cancellation, dormant-file
  pruning and missing/changed-file preservation are exercised. Explicit reload
  cannot reuse a different instance's old cached audio.
- Nine native captures cover the six previous surfaces plus sample/resonator,
  parallel attack/mixer and the sample panel at 1120x800. Final text-only build,
  native recheck and visual review pass; see `../../design-qa.md`.
- No audio device is opened by automated verification. Finder-driven dragging and
  physical keyboard/audio audition remain user checks; handler paths are covered.
- At 0.0.3, 1,194 inherited core checks, four importer checks and one renderer timing
  check passed. Those unchanged compatibility-engine tests were not repeated here.
  Historical receipts: `../verification/rack_build_receipt.json`, `../verification/hardware_ui_build_receipt.json`.
- Existing converter coverage includes 44.1/48/96/192 kHz and plan crossfades. The
  benchmark in the modular log still measures the older two-source graph; it is
  not a sample/polyphony worst-case CPU claim. Load varied during this run.

Yan auditioned 0.0.2 and reported nice tones, then confirmed the Mutable examples
in 0.0.3 all seem to work (request 25). Yan approved the 0.0.4 UI direction with
“thats good” (request 26); this is visual feedback, not a separate audio test. No Live verification or new VST3
packaging/installation is claimed.

## Current direction and exact next work

Requests 17–19 (keep building; show available open-source Mutable modules) are
implemented in this rack milestone. Request 20's other-maker shortlist is recorded
in `../research/modules/OPEN_SOURCE_MODULE_MAKERS.md`, indexed by `../research/RESEARCH.md`: 4ms Ensemble Oscillator
and DaisySP are the recommended next sources to review. No code from those projects
has been adopted. All 42 user requests are retained verbatim in `USER_REQUESTS.md`.

Request 36 produced the 0.0.6 whole-Spectral stereo/state and shared-routing
increment above. It does not complete the subsequent sequencer/effect roadmap.

Requests 33–34 are expanded by request 38's sequencer research above. Shared Pattern
views/traversal options and separate process modules replace the earlier undetailed
shortlist. `../research/sequencers/SEQUENCERS_AND_ARPEGGIATORS.md` retains the local Optiseq lessons and
isolated clock/event prototype history. Playable sequencers/arps remain pending.

Request 35: `../research/modules/OPEN_SOURCE_DELAY_REVERB.md` records Clouds/Parasites, 4ms DLD,
Valley Plateau, CHOW Matrix, Airwindows and DaisySP candidates, published licences,
rate/stereo/feedback/tail requirements and outstanding adoption reviews. These
are research candidates, not new installed modules. Both research tracks inform
the whole-Spectral boundary and do not replace its implementation priority.

Request 30: sample player, immutable reachable assets, background loading,
contextual waveform panel and both sample/resonator starters are implemented.
Mechanism, format/resource bounds and acceptance are in `../architecture/SAMPLE_PLAYER.md`.
Build/source receipt: `../verification/sample_build_receipt.json`; user audition is pending.

Request 31: Pigments/Vital modulation assignment and a matrix overview are logged
as a UI option alongside module connections. The first shared matrix is now
implemented; source drag-to-knob assignment and knob depth indications remain
pending. User screenshot is retained locally; `../ui/CONTEXTUAL_UI.md` records both
the proposal and current behaviour. This did not cancel sample work.

Requests 28–29: VCV performance lessons and the right degree of modularity are
researched in `../research/platforms/VCV_ARCHITECTURE_LESSONS.md`. Current audio/control modules are
independent. In 0.0.6 parameters also accept shared matrix routes; note/gate context
remains shared, control modulation is block-rate, and event cables/polyphony/global scope/
feedback remain unimplemented. Recommend playable voice groups over an editable
modular graph. Define these interfaces before extending sample/polyphony ownership;
the sample slice retains the current shared Note context. The VCV research itself
introduced no runtime changes.

Request 27 asks whether to use direct module/cable manipulation, preset routing or
both. Recommendation: both on the same saved graph; prewired editable templates,
drag patching with optional cable visibility, and undoable edits. Proposed behaviour
and acceptance are in `../architecture/ARCHITECTURE.md`. No runtime change for this design question;
this interaction sequence remains queued alongside bounded polyphony/modulation work.

Request 25 is implemented: Matriarch-inspired native rack with familiar,
module-specific panels. References and behaviour are in `../ui/CONTEXTUAL_UI.md`.
The sample module extends that approved visual direction.

Requests 23–24: continue implementation across side-note requests. The current
Mutable rack was opened and auditioned successfully; this standing continuity
instruction remains in force after the UI milestone.

Request 22 adds a parallel Korg Wavestate repurposing project: a potential physical
controller or eventual hardware host for Optisynth. Both roles are recorded in
`../research/RESEARCH.md`; integration and hosting feasibility remain unverified. The current
module/sample/polyphony development order continues.

Request 32's complete engine, stereo/state boundary and first shared matrix are
implemented in 0.0.6. The older full Spectral editor's structural controls remain
to adapt. Sequencer next steps now follow request 38's research and UI architecture
above; preserve the effects review queue. Add broader
whole-engine editing and modulation indicators without splitting Spectral apart.
Use the Pigments/Vital suggestion for matrix/parameter assignment; keep one stable
routing representation. Broader bounded polyphony and voice/global boundaries,
more Mutable engines, granular playback, envelope/modulator options and undo/direct
cable editing remain queued. Further decomposition of Spectral is not the next step.
Hardware MIDI, audio-rate parameter modulation, event cables, agent API and a
modular VST3 wrapper are pending. This is a monophonic rack; all modules receive
the same note context. Hardware audio input is not implemented.

Source adapters target fixed 48 kHz / 24-sample blocks with device-rate conversion.
Sample decoding runs on one cancellable worker and only loads reachable assets.
Cached graph edits without full engines prepare on the UI thread; all reachable
Spectral graph preparation uses the worker. Scalar edits use resolved atomics.
Playback uses linear interpolation, with antialiasing refinement deferred. WAV
mono/stereo PCM/float is supported, stereo averaged to mono; 32 MiB per file/decoded
asset and 128 MiB of unique assets per plan. Crossfades keep more than one plan
alive, so this is not a process-wide memory cap. External sample files must remain
available for cold recall. Stereo WAV playback, portable collection and seamless
loops are pending; the new rack/Spectral output path already preserves stereo.

## Deferred sound-quality issue

Yan reported some perceived aliasing with both envelope routes enabled in 0.0.2,
then explicitly asked to log it and defer performance/sound-quality refinement.
Exact patch/settings are unknown. Source inspection found block-rate cutoff updates;
stepping, saturation and clipping are candidates, not confirmed diagnoses. No tuning
change was made for that report. On resumption, preserve a before render and compare
all four route combinations before choosing a fix.

## Foundation and boundaries

This separate project was copied from Optispectral (`../partials`), whose checkout
had no commits. The 83 copied source/doc/helper hashes are recorded in
`../verification/source_snapshot_20261117.json`. The inherited compatibility engine and its plugin
source remain separate from the new modular runtime. The Spectral table-reading
extraction previously produced byte-identical Filth Bass, fn HiHat and Tortured Lead
2 comparisons. Original software/demo-noise boundaries remain unchanged.

Graph compilation rejects cycles and malformed/oversized structures, prunes dormant
nodes and prepares only active dependencies. Maximum 128 nodes, 1,024 connections,
64 ports/outputs. Construction/destruction are off the audio callback; scalar edits
and the tested render paths allocate nothing. JUCE/OS callback synchronization is
separate from these core guarantees.

Original Mutable DSP and dependencies are pinned with notices and exact source hashes
in `third_party/mutable/PROVENANCE.json`; reviews are in `../research/modules/MUTABLE_FIRST_SLICE.md` and
`../architecture/RACK_ROUTING.md`. Five classic-synth manuals/schematic archives (~38 MB) are stored
under ignored `docs/references/`; detailed Xpander/JP-8080 analysis remains pending.

## Backups and Git

Yan explicitly authorized regular commits and pushes on 17 November (request 21),
superseding the inherited no-commit rule for this project. Origin is
https://github.com/yanwhite73/optisynth.git. Push checked milestones and verify remote
branch equality. No changes or commits to the parent Optispectral project.

Independent source archives remain enabled via `tools/backup_source.py`. They now
include all four app headers, sample source/tests and our `.optisynth` patch files. Previous verified
archives: `../../../backups/optisynth/optisynth-source-20261117-163238.tar.gz` (136 files)
and `optisynth-source-20261117-155932.tar.gz` (98 files). Each has a checksum and an
internal file manifest. The current delivery's archive and Git receipt are recorded
in `ENGINEERING_LOG.md` after verification.

0.0.5 backup: `../../../backups/optisynth/optisynth-source-20261117-182753.tar.gz`
plus `.sha256`, 157 source files verified by fresh-directory restore. The new app
is open on Sample into resonator with audio initially off; existing user instance
preserved. All 83 parent Optispectral source hashes and 23 vendored Mutable files
remain unchanged. Receipt: `../verification/sample_build_receipt.json`.

### Multi layer launches (request 246)

The confirmed Probability and Orbit Restart defect is addressed in 0.0.91. Loading a layer during playback still takes effect immediately. A selectable launch on the next bar remains a separate open design item. [Reproduction and current behaviour](../architecture/LAYERS.md#sequence-downbeats-in-0076)
