# Weft: the Plaits macro oscillator in the rack

Programme item 2, request 167. Weft runs the complete Plaits firmware sound engine. That covers all 24 models of the final 1.2 firmware and the internal low-pass gate (LPG) and decay envelope. The engine is compiled unchanged. A host does the jobs of the firmware's main loop, panel and CV handling. The panel follows the original's arrangement under our own name.

Sources, all at the pinned Eurorack revision [`f4cfa76`](https://github.com/pichenettes/eurorack/tree/f4cfa7697095a28d292bff758beb51deb49b5a86/plaits):
- [plaits.cc](https://github.com/pichenettes/eurorack/blob/f4cfa7697095a28d292bff758beb51deb49b5a86/plaits/plaits.cc) is the main loop.
- [ui.cc](https://github.com/pichenettes/eurorack/blob/f4cfa7697095a28d292bff758beb51deb49b5a86/plaits/ui.cc) and [pot_controller.h](https://github.com/pichenettes/eurorack/blob/f4cfa7697095a28d292bff758beb51deb49b5a86/plaits/pot_controller.h) are the panel and CV handling.
- [settings.cc](https://github.com/pichenettes/eurorack/blob/f4cfa7697095a28d292bff758beb51deb49b5a86/plaits/settings.cc) holds the calibration defaults.
- [dsp/voice.cc](https://github.com/pichenettes/eurorack/blob/f4cfa7697095a28d292bff758beb51deb49b5a86/plaits/dsp/voice.cc) is the voice.
- [test/plaits_test.cc](https://github.com/pichenettes/eurorack/blob/f4cfa7697095a28d292bff758beb51deb49b5a86/plaits/test/plaits_test.cc) is the desktop test.

Documentation:
- the [manual](https://pichenettes.github.io/mutable-instruments-documentation/modules/plaits/manual/);
- the [firmware 1.2 notes](https://pichenettes.github.io/mutable-instruments-documentation/modules/plaits/firmware/), which cover the eight newer models, the octave mode and the LFO range;
- the [specifications](https://pichenettes.github.io/mutable-instruments-documentation/modules/plaits/), which give the input ranges.

Local copies are in the review cache (`docs/references/mutable_review`, filled by `tools/fetch_mutable.py`) and in `build/studies/plaits/`.

## What is compiled

The tool `tools/vendor_mutable.py plaits/dsp/**/*.cc plaits/resources.cc` adopted 102 new files: every engine, the chord bank, the FM and speech code, the physical models and the full resource tables. Their hashes are in `third_party/mutable/PROVENANCE.json`, which now has 225 records. Earlier, `plaits/resources_selected.cc` copied two tables out of resources.cc for the older Plaits-derived modules. It has been removed, because the full resources.cc defines the same tables. Those modules (VA oscillator, sine, modal voice, modal resonator, bass drum) are unchanged and still pass their checks.

The vendoring tool used to rewrite the manifest with only the Plaits records, which would have deleted every Beads, Rings and Clouds record. It now:
- merges records into the existing manifest;
- takes the files to adopt as arguments;
- leaves files alone that have a local adaptation (`source_sha256`) or that come from another revision (`revision`), after checking their hashes.

A run with the old Plaits roots changed nothing.

**One local adaptation.** `plaits/dsp/fm/dx_units.h`'s `Pow2Fast` adds a negative octave count to a float's exponent with `x_integral << 23`. Shifting a negative signed value left is undefined before C++20, and UBSan reported it while the six-operator models played. The adapted line shifts the same bits as an unsigned value, which gives the identical two's-complement result. `tools/vendor_mutable.py` applies the change. The manifest records the upstream hash as `source_sha256` beside the local one.

The voice compiles with `TEST` defined, as the desktop test does. With `TEST`, `UserData::ptr` returns no user data, so every model uses its built-in tables and the three built-in six-operator banks.

### Regression review

Firmware 1.2 entered the repository as one commit, [0232b40](https://github.com/pichenettes/eurorack/commit/0232b40) "Plaits with all the new models" (29 May 2023). Two commits touch `plaits/` after it, both harmless:
- [ebe6bbf](https://github.com/pichenettes/eurorack/commit/ebe6bbf) adds `const` to tables and pointer declarations only (chord_engine.cc, wavetable_oscillator.h, resources).
- [08460a6](https://github.com/pichenettes/eurorack/commit/08460a6) changes the Python resource generator only.

Neither Clouds regression commit (fbb53ba, 0e3756f) touches Plaits.

`analog_bass_drum.h` changed after 2019, which an earlier review had flagged without reviewing. The diff against 2a46873 is four constants written as float literals instead of double (`1.0e-3f * kSampleRate` and so on). At 48 kHz they give the same integer pulse lengths, 48 and 288 samples, so the change is harmless.

## Host

Each rule below cites the firmware source it reproduces.

| Firmware | Host |
| --- | --- |
| plaits.cc: the DAC interrupt calls `ui.Poll()` then `voice.Render()` for `kBlockSize` = 12 samples at 48 kHz; `shared_buffer[16384]` is shared by every engine | Same block size and order. The rack's 24-sample quantum and note-event slices pass through a 12-sample FIFO, so there is 0.25 ms of latency. One 16 KB block per instance. |
| voice.cc: output samples are written inverted (`gain * -32767`) for the inverting output stage | OUT and AUX are `-sample / 32768`, giving ±1 at full scale. |
| dsp.h: tuning is computed for the real codec frame clock, 47 872.34 Hz | The rack runs at exactly 48 kHz, which would play every model 4.6 cents sharp. The host lowers the root by 0.0461 semitones. |
| ui.cc / pot_controller.h: each pot gets one-pole smoothing per block (Frequency and Harmonics 0.005, Timbre and Morph 0.01, attenuverters 0.005); Frequency maps to −1..1 and attenuverters to −1..1 | Same coefficients, applied once per block. Pots start at their saved positions rather than sweeping up from zero as they do at power-on. |
| ui.cc: buttons held while turning knobs set the hidden parameters (LPG colour, LPG decay, frequency range, octave-mode root) | These are separate controls under Hidden functions: LPG response, LPG decay, Frequency range and Octave root. Their laws are unchanged. |
| ui.cc Poll: frequency ranges: 0 is the LFO range, 1–8 are C0..C7 ±7 semitones, 9 is octaves around a root, 10 is C0..C8 | Identical formulae, including the octave quantiser (`HysteresisQuantizer2(9, 0.01)`). The default is the full range, as in settings.cc. |
| ui.cc Navigate: by default each button cycles its bank, left for the pitched models (green) and right for the noise and percussion models (red); after a short press on both buttons, the buttons step back and forward through all 24 models, including the 1.2 bank (yellow) | Both behaviours. Pressing two buttons at once isn't possible with a mouse, so **Model buttons** chooses between them. |
| ui.cc DetectNormalization: FM, TIMBRE, MORPH, TRIG and LEVEL report whether they are patched | The rack's wiring sets the same five flags immediately. The firmware takes up to 32 blocks to detect a change. |
| voice.cc: TRIG is sampled once per block, delayed 5 blocks, with thresholds 0.3 and 0.1; MODEL is sampled and held on triggers | The firmware code is unchanged. Within each block the host passes the TRIG socket's peak, so a rack trigger shorter than a block is not lost. |

### CV scaling

`settings.cc` holds each channel's default scale. Calibration (ui.cc `CalibrateC1`) zeroes every channel except V/OCT at 0 V. The published input ranges give each ADC channel's volt span. Together they give:

| Socket | Rack 1.0 = 5 V gives | Basis |
| --- | --- | --- |
| V/OCT | +60 semitones (12 per volt) | V/OCT scale −60 over a 10 V span (ui.cc's calibration comment: 0.2 of full scale per volt) |
| FM | +37.5 semitones (7.5 per volt) | Scale −60 over the published ±8 V |
| HARMO | +1.0 | Scale −1 over ±5 V |
| TIMBRE, MORPH | +1.0 (0.2 per volt) | Scale −1.6 over ±8 V |
| MODEL | +1.03 × 23 models | Scale −1.03 over ±5 V |
| TRIG | 0.625 (fires above 2.4 V, releases below 0.8 V) | Offset 0.4, scale −0.6 over 0..8 V |
| LEVEL | 0.68 | Offset 0.49, scale −0.6 over 0..8 V |

**Uncertainty.** The spans assume each published range is the ADC's full scale. Only V/OCT is confirmed by the source, through the calibration comment. The schematic (`plaits_v50.sch`) is in binary Eagle format and has not been read. Measured against these assumptions, FM gave 7.480 semitones for 1 V with the attenuverter fully up, as designed (7.5 × 0.9975).

### Notes from sequencers and the keyboard

The rack's notes stand in for a MIDI interface's V/OCT and gate patched into V/OCT and TRIG:
- **Sources.** Notes come from a cable into **notes**, or from the keyboard when V/OCT and TRIG are unpatched.
- **Pitch.** A note plays at its written pitch with Frequency at 12 o'clock in the full range. The written pitch sums with V/OCT.
- **Retriggering.** A note played under a held note forces one block low before the new rising edge, so it strikes again. Without that block, voice.cc would see one continuous gate.
- **Notes setting.** **Pitch and trigger**, the default, makes notes strike the LPG and the models. **Pitch only** leaves TRIG unpatched, which is the hardware's drone behaviour.
- **Velocity.** Velocity is not used, because LEVEL is a separate socket. With LEVEL unpatched, the drum and physical models get the firmware's fixed accent of 0.8.

### Memory and cost

Measured on this 64-bit host (`build/studies/plaits/engine_ram.txt`):
- `sizeof(plaits::Voice)` is 10 968 bytes.
- The largest shared-RAM user, the particle engine's diffuser, uses all 16 384 bytes. The inharmonic string uses 15 520.
- Every engine fits in the firmware's 16 KB.

The optimised build costs 0.10–0.53% of one core per instance, depending on the model. The heaviest is two-operator FM, with 4× oversampling. No allocation happens on the audio thread.

## Panel

The original's arrangement:
- Two model buttons at the top.
- Frequency and Harmonics as large knobs, with the column of eight model lights between them. The lights use the bank colours yellow, green and red.
- Timbre and Morph as medium knobs.
- The Timbre, FM and Morph attenuverters.
- Sockets for MODEL, TIMBRE, FM, MORPH, HARMO, TRIG, LEVEL and V/OCT, with OUT and AUX.

The lit row is the active model after the MODEL CV. The row chosen with the buttons blinks when the CV moves away from it (ui.cc UpdateLEDs). The active model's name is written under the lights. Frequency reads as the note it sets in the chosen range, or in Hz in the LFO range. Attenuverters show voice.cc's gain law, including its dead band around 12 o'clock.

## Checks

The checks are in `tests/macro_oscillator_checks.h` and run in the optimised and sanitizer suites:
- **Same output as the firmware.** The host and a direct render of the firmware Voice match sample for sample (largest difference 0), one block apart. The settings are those of the upstream desktop test's `TestVoice`, triggered through TRIG.
- **Pitch.** A3 measured 219.987 Hz. One volt at V/OCT raises C4 by an octave. The C3 range centres on C3, and the LFO range reaches 16.01 Hz.
- **FM.** 1 V with the attenuverter fully up gives 7.480 semitones.
- **Every model.** All 24 models sound on OUT and AUX with TRIG unpatched, stay finite and within full scale, and differ from each other. Per-model levels are printed in the test log.
- **Waiting for a trigger.** With TRIG patched, 23 of 24 models stay silent until struck. The exception is Vowels and speech at the default Harmonics. Its word-bank mode reports its output as already enveloped and still sounds before the first trigger. That is firmware behaviour, observed and not changed.
- **LPG.** It decays after a strike, and LEVEL opens and closes it.
- **Normalled envelope.** The internal envelope sweeps TIMBRE through its attenuverter: the spectral centre falls from 612 to 336 Hz, against 326 to 336 Hz with the attenuverter at 12 o'clock.
- **MODEL input.** 1 V moves five models on. With TRIG patched, the change waits for the next trigger.
- **Retriggering and six-op.** A note under a held note strikes again, and the six-operator models play notes.
- **Rack.** An unpatched Weft waits for, then plays, the rack keyboard. A sequencer plays it.
- **Cost.** Every model runs without allocation and inside its real-time budget.

**Suites.**
- The optimised modular suite passes 583 checks.
- The ASan/UBSan suite passes 573 checks with `halt_on_error=1`. Its first run reported the six-operator shift described above.
- The native check of the app candidate passes. It covers:
  - the Weft face: every control placed inside the face without overlaps;
  - both factory patches, with their saved settings recalled and a render at the factory loudness.
- Captures are in `build/reviews/plaits/native-check/` (`osc.macro-faceplate.png`, `weft-struck-fm-panel.png`, `weft-model-walk-panel.png`).

## Factory patches

- **Weft / Struck FM** (factory 47, Sequence, 80 BPM).
  - A D-minor pentatonic line walks one step at a time (traversal 5) and strikes two-operator FM through the LPG. The ratio is 2:1. The timbre attenuverter opens the modulation index on every note.
  - A second Weft plays a slow harmonic-oscillator bass on D, A, F and C.
  - Two slow LFOs move the index and feedback.
  - Cumulus adds a few grains and its reverb.
- **Weft / Model walk** (factory 48, Sequence, 92 BPM).
  - A D minor ninth arpeggio plays up and down. The sequencer's second lane steps the MODEL input once a bar, by offsets of k / 23.69 of the rack's 5 V unit. Each note picks up the change: two-operator FM, waveshaping, harmonic oscillator, granular formants, chords, modal resonator, wave terrain (a 1.2 model, below the green bank) and the pair of classic waveforms.
  - Wavetable and inharmonic string are left out. With these settings they sit about 9 dB under the rest (`build/studies/plaits/model-walk-levels.txt`).

**Levels.** Each patch ends in a stereo mixer used as a make-up level, 1.4 and 1.5. A factory patch's output gain is set relative to the gain carried over from the previous patch, so raising it would compound from patch to patch. Raising Cumulus' input instead would clip its 16-bit codec.

**Measurements.** The native check renders 32 beats and a 6-second tail at the gain carried over from Halo into Cumulus:
- Struck FM: RMS 0.040, peak 0.246.
- Model walk: RMS 0.044, peak 0.320.

At the default output gain of 0.25, the offline renders measure RMS 0.031 and 0.034.

The listening files are `build/auditions/Weft - Struck FM.wav` and `build/auditions/Weft - Model walk.wav`. Neither patch has been judged by ear by Yan.

## Not reproduced

- **Custom data uploads through the TIMBRE input:** six-operator SysEx banks, the custom wave terrain and custom wavetables. These need the separate stm_audio_bootloader decoder and flash storage.
- **Firmware utilities and alternative displays:** the calibration procedure, factory test modes and colour-blind light mode.
- **Pot catch-up.** On the hardware, after a hidden-parameter edit, a knob catches up with its stored value gradually. Here the hidden parameters are separate controls, so the main knobs never lose their place.
- **Input timing.** The one-block ADC latency and the 32-block normalisation-probe detection time are not reproduced.
- **Hardware comparison.** No hardware A/B has been possible.
