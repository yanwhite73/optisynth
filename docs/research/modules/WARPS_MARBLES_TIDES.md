# Warps, Marbles and Tides 2 — research and port plan · 4 December 2026

Request 268. Yan: "I think I'd like to contonue with mutable instruments - the first 3 esp."

These are faithful ports of the MIT STM32 firmware in [pichenettes/eurorack](https://github.com/pichenettes/eurorack), pinned at `f4cfa76` like the other Mutable ports. The method is the one used for Weft, Halo, Aether and Mala:
- **Fetch:** `tools/fetch_mutable.py` caches the pinned sources for review in `docs/references/mutable_review`.
- **Vendor:** `tools/vendor_mutable.py` adopts each root file and its include closure into `third_party/mutable`, with checksums and documented local adaptations.
- **Host:** the rack host replaces only the hardware: ADCs, codec, LEDs and storage.

Work happens on branch `mutable-trio` (worktree `branches/mutable-trio`). Order: Warps, then Marbles, then Tides 2, each delivered on its own.

## Warps → Twill (meta-modulator)

Twill is our name for the port. Its rack id is `fx.meta_modulator`, and the description credits "the open Warps design".

**Sources read:**
- `warps.cc`, `dsp/parameters.h`, `dsp/modulator.h` and `dsp/modulator.cc` (`Process`, `ProcessEasterEgg`, every `Xmod` algorithm).
- `dsp/oscillator.cc`, `cv_scaler.cc` and `cv_scaler.h` (calibration), `settings.cc` (factory calibration), `ui.cc` (button), and the desktop test and makefile.
- The [official manual](https://pichenettes.github.io/mutable-instruments-documentation/modules/warps/manual/).

### Engine

`Modulator::Init(96000)`. The codec callback processes 60 frames of 16-bit stereo: normalisation detection, `CvScaler::Read`, then `Modulator::Process`. The line input gain is set for 16 Vpp (`codec.set_line_input_gain(24)`). The manual gives "typically 10Vpp, up to 20Vpp".

**Algorithm knob mapping:**
- Positions 0 to 0.625 select six cross-modulation algorithms (`algorithm × 8`). They run 6× oversampled, and the knob interpolates between neighbours.
- From 0.675 to 0.725 the output crossfades into the vocoder.
- Above that it is the vocoder.

| Algorithm | What it does (manual and code) | Timbre |
| --- | --- | --- |
| Crossfade | Constant-power crossfade | Position; equal at 12 o'clock |
| Fold | Sum plus a small cross product into a wavefolder | Fold amount |
| Diode ring modulator | `Diode()` model | Gain and diode clipping |
| Multiplier | AD633-style multiplication with soft clipping | Gain boost |
| XOR | Both signals converted to 16-bit, then XOR'ed | Blend into the XOR |
| Comparison | Comparison signals, some octave-pedal-like | Morph |
| Vocoder | 20-band analysis and synthesis filter bank | Formant shift. The Algorithm knob sets the release time; fully clockwise freezes the formants. |

**Internal oscillator** (the button, `carrier_shape` 0–3; `ui.cc` cycles `(shape + 1) & 3`):
- **What it replaces:** it replaces the carrier, and the carrier input then phase-modulates it (sine) or frequency-modulates it (polyBLEP).
- **Waveforms:** sine, triangle or saw for cross-modulation; saw, pulse or low-passed noise for the vocoder.
- **Pitch:** Level 1 sets it; the Level 1 CV is 1V/oct.
- **AUX output:** with the oscillator on, its raw waveform at half scale. With it off, the post-VCA sum of carrier and modulator.

**Frequency shifter** (the hardware's hidden mode, reached by a button handshake; `ProcessEasterEgg`):
- **Carrier:** with the oscillator on, a quadrature oscillator at a frequency set by the Algorithm knob (both directions around 12 o'clock) shifts the modulator. With it off, the external carrier is phase-shifted and multiplied as single sideband.
- **Timbre:** selects between the upper and lower sidebands.
- **Level 1:** feedback.
- **Level 2:** dry/wet.
- **Hardware difference:** entering the mode sets the sine. In the rack, the Mode and Internal oscillator selectors are independent.

### CV laws (`cv_scaler.cc`)

The `BIND` macro low-passes pots by 0.33 × 0.08 per block and CVs by 0.08.

| Control | Law |
| --- | --- |
| Level 1, Level 2 | pot² × CV × 1.6. With the CV unpatched, the drive is pot². |
| Algorithm | Pot through `lut_pot_curve`, plus CV × 2. Below 0.125 it is stretched by ×1.08 − 0.01. |
| Timbre | Pot plus CV × 2 |
| Oscillator note | 60 × Level 1 pot + 12, plus the CV at 12 semitones per volt, slewed 0.1 per block unless the jump exceeds 0.4. With the Level 1 CV unpatched, pot note + 24. |
| Frequency shifter | The Algorithm CV × 2, clamped to ±1. The phase shift is the Algorithm pot plus that. |

**CV scale.** The factory calibration in `settings.cc` (offset 0.909 at 0 V, C1 0.8 at 1 V, `pitch_scale` −110) gives 0.10909 per volt. The Algorithm and Timbre inputs have offsets near 0.5 and are assumed to share that scale; this is unverified without the schematic.

### Rack host (`src/modular/warps_module.h`)

**Adaptations:**
- **Rate:** 48 kHz in 30-frame blocks, bridged to the firmware's 96 kHz and 60 frames with stmlib's 2× sample-rate converters.
- **Levels:** int16 full scale is ±8 V; rack 1.0 is 5 V.
- **Normalisation:** the hardware's random-probe normalisation detector is replaced by the rack's knowledge of which sockets are patched. An unpatched audio input is zero, as `DetectAudioNormalization` makes it.
- **Calibration:** factory data, as above.

**Output level is an assumption:** the codec output stage is taken as symmetric with the input (±8 V full scale).

### Checks

`tests/warps_checks.h`:
- **Ring modulation:** 500 Hz × 120 Hz gives 380 and 620 Hz above the carrier.
- **Crossfade:** at Timbre 0 the carrier passes.
- **Internal oscillator:** it sounds with the carrier unpatched; AUX carries it at the note Level 1 sets (MIDI 66, 370 Hz).
- **Frequency shifter:** with the external carrier, the upper sideband dominates at Timbre fully up.
- **Vocoder:** stays finite.
- **Host behaviour:** the output does not depend on callback length, and the module renders without allocating.

**Cost:** 0.8% of one core per instance, measured.

## Marbles (random sampler)

Agate runs the pinned Marbles gate and voltage generators at their original 32 kHz, five frames at a time, from the 48 kHz rack. The host supplies clock edges, virtual ADC readings and random words. Every instance has its own clock, generator and random state. The rack represents 5 V as 1.0. [Host and port definitions](../../../src/modular/marbles_module.h) · [Vendored firmware](../../../third_party/mutable/marbles)

The two clock sockets can be driven independently. The three **t** outputs provide gates. The three **X** outputs can produce smooth movement, stepped voltages or scale pitches. The slower **Y** output has independent rate and distribution settings. Déjà vu can repeat gate choices and voltages independently. **X External → Spread CV** samples the signal patched to Spread. The six t modes match the two banks of three selectable in the pinned hardware UI. Hardware scale recording and calibration procedures are outside this port. No hardware recording comparison has been made.

To hear it, load **Agate / Generative bells**. X1 and X3 set the pitches of two Weft voices while t1 and t3 choose which voice strikes. Set t and X Déjà vu to Locked to repeat both rhythm and pitch. **Agate / Wandering chord** uses X1 to move Carillon’s Position and Y to move its Spread. Steps takes that movement from glides to jumps.

The offline checks exercise internal and external clocks, scale pitches, voltage bounds, repeat length, variable callback sizes, callback allocations and a patched voice. The native checks open the card, exercise its control layout and render both factory examples. [DSP checks](../../../tests/marbles_checks.h)

## Tides 2 (tidal modulator)

The 2018 module is a four-output generator. Each output can be used as a voltage or an audio waveform. In Cycling mode it runs freely; in Attack / Decay or Attack / Release mode a trigger or gate articulates it. The three ranges centre on 0.125 Hz, 2 Hz and 130.81 Hz. [Manual and panel](https://pichenettes.github.io/mutable-instruments-documentation/modules/tides_2018/manual/)

### Estuary host contract

The pinned STM32 implementation renders eight samples per block at 62,500 Hz. Phase and frequency output modes run the generator at half rate and repeat each DAC sample. The board reads gates every second sample. The host must preserve this cadence at the rack's 48 kHz, pass the clock extractor's generated ramp only when Trigger is empty, and expose the four voltages to both CV and audio destinations. The typed rack requires separate jacks for those destinations. FM doubles as a fine-tune control with its socket empty. [Firmware processing loop](https://github.com/pichenettes/eurorack/blob/f4cfa7697095a28d292bff758beb51deb49b5a86/tides2/tides.cc) · [2018 manual](https://pichenettes.github.io/mutable-instruments-documentation/modules/tides_2018/manual/) · [Firmware history](https://pichenettes.github.io/mutable-instruments-documentation/modules/tides_2018/firmware/)

Only the MIT DSP, control-channel smoother and constant tables are adopted. The host supplies arrays of rack samples, knob values and cable state. The compiled code writes only instance buffers and output samples. There are no device drivers, file writes, MIDI or network ports in the module. Its dependency is the already pinned stmlib. Adding a rack node prepares it and removing the node retires it. An incorrect rate or voltage conversion would alter tuning or clock ratios, so both need render checks. Source review covered ramp extraction/generation/shaping, calibration, IO timing, control laws, the hardware UI and upstream desktop test scenarios.

**Patching.** OUT1–4 feed audio destinations, and CV1–4 carry the same signals to modulation destinations. Set Outputs to Frequencies and turn Shift to select intervals. With Times selected, Shift spreads the waveforms in phase while cycling and changes their relative attack or release times in envelope mode. Shapes exposes the main wave, raw slope and end gates. Amplitudes distributes a single wave across the four outputs. The CLK ~ and FM ~ jacks accept mono oscillator outputs, taking precedence over their CV counterparts when patched. CLK tracks an incoming pulse or oscillator, without an automatic connection to transport.

The source runs at the board's sample rate in integer-ratio time (625 firmware ticks per 480 rack samples), with interpolation back to the rack rate. This is a digital reconstruction. The physical DAC, analogue bandwidth, clock acquisition threshold and ADC calibration have no hardware measurement here. The source dispatch table was made per-instance for concurrent construction and rendering. The clock bridge ignores a rising flag on the first sampled level after connection, where there is no elapsed period for the firmware PLL to divide by.

**Patches.** Four soundings uses two instances. One produces four related pitches, paired across the stereo field. The other applies slow, phase-shifted movement to shape and slope. Lantern steps uses a saved 79 BPM sequence, a Weft mallet voice and 379.75 / 569.62 ms stereo echoes. The four moving signals reach the mallet timbre and decay and the echo feedback and mix.

**Reference comparison.** The same trigger and clock fixtures were compiled separately against the cached, pristine firmware and the vendored source. Free and externally clocked intervals across three ramp modes, four output relationships and both DSP ranges gave identical values for 72,000 sampled floats. This comparison covers the DSP and its tables. Rack voltage scaling, trigger timing and the rate bridge are exercised separately. [Reproduce the comparison](../../../tools/compare_tides_firmware.py) · [Host regressions](../../../tests/tides_checks.h)
