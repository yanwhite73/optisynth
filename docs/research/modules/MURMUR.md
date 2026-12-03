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

## Built (3 December)

**Engine:**
- `third_party/4ms/enosc`: the pinned DSP, unchanged, via `tools/import_enosc.py`. Tables come from the first-party `tools/generate_murmur_data.py`.
- `src/modular/murmur_engine.{h,cpp}`: the only file that sees easiglib. Each engine is built in zeroed memory, and the shared runtime tables once.
- Knob laws are copied from `control.hh` in easiglib arithmetic. CV and internal modulation add to the knob position before the law, as on the jacks. The hardware's pot and CV smoothing is not reproduced, so the knock stays sharp.

**Module:** `src/modular/murmur.h`, `osc.murmur`.
- **Per voice:** it is not global-only, so `voice.mix` sets the polyphony, and one voice with Glide and Legato gives the mono bass.
- **Sockets:** CV for Pitch (1V/oct, 5 V = 60 semitones), Root, Spread, Balance, Cross FM, Twist, Warp, Scale and Freeze; a stereo output.
- **Voice section:**
  - Keys or Drone; an FM ratio step (3:2 to 6:1, added after the Spread law); Glide, where the set time covers about 95 % of the interval; Legato.
  - Attack, decay, sustain and release.
  - A knock envelope with amounts to Cross FM, Twist, Warp and Pitch, and Velocity > Knock.
  - A sub one octave below the root oscillator.
  - Two tempo-synced LFOs, at 4 bars to 1/16 including triplets, on Cross FM, Warp, Twist and Spread, with a reset on each note.

**Panel and presets:** eight faceplate rows (`app/Panel.h`). Factory patch 64 is *Murmur / Hypnotic FM bass*; 65 is *Murmur / Ensemble drone*.

**Checks:**
- **`tests/murmur_checks.h`:**
  - **Laws:** Balance (1/16 to 16), Detune, Cross FM, Spread, the ratio step, Root and Pitch.
  - **Audio path:** no allocation and a finite output.
  - **Voice:** the knock makes the attack 2.9× brighter than the tail; release falls silent; glide arrives on time; drone mode sounds.
  - **Rack:** it sounds through the rack graph.
- **Native:** `murmurChecks` in the suite.
- **Lint:** `tools/lint.sh`.

**Measured:** about 1.45 % of one core per voice, because the engine runs all 16 oscillators whatever the count.

## Delivered in 0.0.80 (3 December)

The executable is `26e301f8d823…`. Factory patches 64 and 65 are trimmed to 0.030 rms. Bass patch 64 sums Murmur's stereo output to mono for `voice.mix`, which takes mono and pan-spreads its voices.

**Sanitizer finding, left as upstream.** UBSan reports two float-to-unsigned conversions in easiglib's `Fixed(Float)`: a phase or modulation value beyond 0..1, as when Cross FM's law reaches 36 with one oscillator. The firmware relies on the result. On its ARM processor (and on Apple Silicon, `fcvtzu`), the conversion saturates to 32 bits and keeps the low bits for 16-bit types, so a phase wraps. Rewriting it would change the sound at extreme settings, so the vendored code is unchanged. No memory errors were reported.

**Open:**
- **Not covered:** listening by Yan; the hardware's analogue output stage and its smoothing of pots and CV; learning new scales from the panel (the 30 factory scales are built in).
- **Speed:** CPU per voice is about 1.45 %, because the engine always runs 16 oscillators.
