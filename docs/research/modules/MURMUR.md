# Murmur — the open Ensemble Oscillator, with an FM bass voice · design, 3 December 2026

Requests 253–254. Yan: "the kind of sound Im thinking of appears in minimal psychedelic hypnotic techno and is more of an fm organic bass sound with movement. Ideally ensemble osc + extra fm features."

**Name.** Optisynth's name for the port is **Murmur** (a murmuration of 16 oscillators). The 4ms and Ensemble Oscillator names stay out of the app, as with Carillon.

## Sources (read so far)

- **Firmware:** [4ms/enosc](https://github.com/4ms/enosc), pinned at `1f38755`. Licence BSD-2-Clause (Matthias Puech and Dan Green, 2020), read from `LICENSE`. Study copy: `build/studies/enosc-254/upstream`.
- **Manual:** [User manual 1.1f](https://4mscompany.com/media/ENOSC/manual/Ensemble-Osc-manual-v1.1f.pdf), 31 October 2025. Study copy: `build/studies/enosc-254/manual`.
- **Read so far:** the overview, Basic Concepts and Controls and Jacks. Still to read before implementation: Scale Groups, Learn Mode, Shift features, Crossfading, # Oscillators, Freeze and Stereo modes, calibration, and the full `src/` closure including `easiglib` and the generated data.

## What the firmware does

**Engine:** 16 sine oscillators at 48 kHz, processed in 8-sample blocks. That is the rack's own rate, so no rate converter is needed. Fixed-point arithmetic uses `easiglib`.

**Pitch:**
- Root and Spread place each oscillator before it is quantised to the current scale. Between two scale notes, the oscillator crossfades both.
- Pitch and Detune move them after quantisation.
- 30 scales in three groups: 12TET, Octave and Free. Scales can be learned.

**Per oscillator** (`oscillator.hh`), in order:
1. A phasor.
2. Phase modulation from a neighbour (Cross FM).
3. **Twist**: Ramp, which is self-feedback through a one-pole low-pass and pushes the sine towards a steep saw; Pulsar, phase compression; or Crush, phase bit-crushing.
4. A sine lookup.
5. **Warp**: Fold (up to six folds), Chebyshev (up to 16th order) or Segment (eight triangle shapes).

**Aliasing control** (`distortion.hh`, `Antialias::`): the Twist, Warp and Cross FM amounts are scaled down as pitch rises, with no oversampling. This is why the engine is cheap.

**Cross FM routing:**
- **Up:** the lowest oscillator modulates all the others.
- **All:** each oscillator modulates the next one up.
- **Down:** the highest oscillator modulates all the others.

**Mix and outputs:** Balance tilts the mix from the lowest oscillator to the highest. # Oscillators runs from 1 to 16. Freeze holds selected oscillators. The stereo split is selectable.

## The sound Yan means: his own patches

The minimal hypnotic techno sets were read offline and read-only (`~/Music/Ableton/Sets/electronic/minimal hypnotic techno/`).

**What the sets contain:**
- **Operator** appears in every set, but as drums, percussion and bells.
- **The FM basses** are Wavetable patches on tracks "5-+ FM Bass" (set 3) and "6-FM Knock Bass" (set 5).
- Set 7 has a Drift "bass", and sets 8 and 9 hold wavestate "random bass move" recordings.

**What the two FM basses share:**

| Element | Setting |
| --- | --- |
| Oscillators | Two in FM mode, FM amount 0.45–0.50, an octave down, slightly detuned and panned apart |
| Sub and unison | A sub oscillator; unison about 0.17 |
| Filtering | A driven, resonant low-pass: 180 Hz in "FM Bass" (resonance 0.47, a second filter at 2.3 kHz), 1.27 kHz in "Knock" |
| Envelopes | Amplitude: fast attack, about 1 s decay. A second, short envelope (8 ms to 0.8 s) for the knock |
| Movement | Two tempo-synced, retriggered LFOs |
| Glide | A little glide |
| Body | "FM Bass" sends about 20 % wet into Corpus, a resonator (decay 0.28), then saturation and compression |

The Wavetable modulation-matrix targets were not extracted. That the second envelope drives FM amount or filter is an inference.

## Proposed design

### 1. Murmur: the faithful port

- **Code:** the firmware DSP, per instance, under the method used for Carillon: a pinned import, mechanical adaptation rules, and an independent reference build compared output word for word.
- **Panel:** the hardware's control set.

### 2. Murmur's FM voice: the "extra FM features"

These are Optisynth additions, clearly labelled, that leave the port's arithmetic untouched. They turn Murmur into a playable bass voice:
- **Notes:** a note input (keys or sequencer) drives Pitch after quantisation, as the hardware's Pitch 1V/oct jack does, with Glide. The default is mono and legato.
- **Ratios:** # Oscillators of 2 to 4 with Spread on the 12TET grid gives FM ratios (12 = 2:1, 19 ≈ 3:1, 24 = 4:1); the Free group gives inharmonic ratios. Cross FM "Up" makes the lowest oscillator the modulator.
- **Knock envelope:** a fast decay with its own amounts to Cross FM, Twist (feedback), Warp (fold) and a short pitch drop.
- **Amplitude envelope and VCA:** attack, decay, sustain and release, or a low-pass-gate response.
- **Sub:** a sine one octave below the root.
- **Movement:** two tempo-synced, retriggerable LFOs on Cross FM, Warp, Twist, Detune and Spread, plus velocity to the knock amount.
- **Body and finish:** these stay modules in the rack. Carillon or Halo stands in for Corpus, and a drive and resonant low-pass follow. The demonstration patches show this chain.

## Cost (estimates until measured)

The firmware runs 16 oscillators on a 216 MHz microcontroller with table lookups and no oversampling. A bass setting uses 2 to 4 oscillators. Expect well under 1 % of one core per instance, the same order as Weft (0.10–0.53 %) and Carillon (1.1 %). The voice additions, two envelopes, two LFOs and a sub, are negligible.

## Success criteria

1. **Fidelity:** the port's output is identical to an independent build of the pinned firmware across scenarios covering every Twist, Warp and Cross FM mode, the three scale groups, Freeze and the stereo modes.
2. **Real-time safety:** no allocation on the audio thread, a clean sanitizer run, and measured CPU.
3. **Bass voice:** the knock envelope audibly opens the FM and fold on every note. Glide and the LFOs move the timbre. Levels are checked.
4. **Demonstrations:** factory patches with a hypnotic sequenced bass in Yan's style (a sequencer into Murmur's voice, then a resonator body and drive), plus a pure Murmur chord or drone patch. All are rendered for listening.
5. **Panel:** native captures at the usual sizes.

## Yan's decisions (3 December)

- **Voices: polyphonic as well.** Murmur is a per-voice module, like Weft, so the rack's voice system plays chords. A mono, legato, glide mode serves basses like his.
- **Extras: inside Murmur.** The voice section lives in the module, so one module plays a complete bass from the sequencer. The faithful oscillator core stays untouched underneath.

## Progress (3 December)

**Read:**
- The engine's DSP, the tables generator `data/data.py`, its writer `data_compiler.py` and the desktop test `test/test.cc`.
- The control mapping in `src/control.hh`. Detune is quartic and scaled by 10/16. Balance is cubic, through `fast_exp2` to 1/16..16. Each control has its own pot or CV smoothing.

**Findings:**
- **A desktop build already exists.** The firmware has a desktop test target: `PolypticOscillator` driven by a `Parameters` struct, rendering to WAV. The DSP is class-based, so each rack voice can own an instance.
- **Hardware flags.** The firmware is built with `-ffast-math`. As with Carillon, the comparison reference will be the same source under the app's strict flags.
- **The tables are generated.** `data.cc` and `data.hh` come from `data/data.py` (numpy) at build time.

**Blocked step.** Running the repository's own `data.py` was refused by the session's safety policy, which does not execute downloaded code. Next: a first-party `tools/generate_murmur_data.py` will recompute the same tables. These are the sine, `exp2` in u0.23, the normalisation factors, the 12 Chebyshev curves, the six-fold curve, the 8 triangle shapes and the harmonic table, written in `data_compiler.py`'s number formats.

**Next steps:**
1. Write the generator and vendor the pinned sources with a provenance file.
2. Build a per-instance core.
3. Compare its renders with an independent build.
4. Add the voice section, panel, factory patches and checks.
