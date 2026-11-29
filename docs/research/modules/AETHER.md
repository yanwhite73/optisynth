# Aether: the open Elements design in the rack

Programme item 3, requests 165 and 167. Aether runs the Elements synthesis code by Émilie Gillet (MIT)
unchanged, at the pinned Eurorack revision
[`f4cfa76`](https://github.com/pichenettes/eurorack/tree/f4cfa7697095a28d292bff758beb51deb49b5a86/elements).
One line is adapted, described below. The panel follows the original's arrangement under our own name.
Sources read before the port: the [manual](https://pichenettes.github.io/mutable-instruments-documentation/modules/elements/manual/),
the DSP, the main loop (`elements.cc`), CV scaling (`cv_scaler.cc`), buttons and lights (`ui.cc`), the
ADC drivers, the resource generator (`resources/lookup_tables.py`) and the desktop test
(`test/elements_test.cc`).

## Upstream changes since the shipped firmware

Elements gained its string models in March 2016
([ff9dd11](https://github.com/pichenettes/eurorack/commit/ff9dd11)). Since then upstream has only
updated names in comments (2019) and initialised the resonator's `previous_position_` (2020,
[43b9c9f](https://github.com/pichenettes/eurorack/commit/43b9c9f)), which Rings also received. There is
nothing like the Clouds time-stretch regression, so the pinned files are used as they are.

## What the host does

| Firmware behaviour | Source | Host |
| --- | --- | --- |
| 32 kHz, 16-sample blocks | `dsp/dsp.h`, `drivers/codec.h` | The Cumulus converter turns 24 rack samples into 16 and back |
| CV in: 0 V reads 0.505, 1 V reads 0.1 | default offset `10·20/120/3.3`; STRENGTH's 3 dB/V over the 30 dB accent table | Rack control 1.0 is 5 V, so 0.5 in Elements units |
| Pots: linear, quadratic ±3.3 (FINE and attenuverters), quartic (FM); one-pole 0.01 per block | `cv_scaler.cc` | Same laws and smoothing, plus each destination's own one-pole |
| COARSE: 60 semitones, rounded with ±0.3 hysteresis; note = V/OCT + COARSE + 19 + FINE | `cv_scaler.cc` | MIDI note 49 (C#3) at 0 V with COARSE at 12 o'clock |
| GATE read one block after the CVs and used one block later | `cv_scaler.cc` | Same two-block pipeline |
| PLAY adds to the gate | `elements.cc` | Lit PLAY button; never saved as held |
| Input noise gates; IN L strike, IN R blow | `elements.cc` | STRK IN and BLOW IN |
| OUT L aux, OUT R main, through SoftConvert | `elements.cc` | Stereo OUT plus both jacks; the halving inside SoftConvert is restored, as for Cumulus |
| Resonator model and easter egg kept in flash, chosen by holding PLAY with particular knob settings | `ui.cc` | Switches under Hidden functions |

Notes from a sequencer or the rack keyboard drive V/OCT and GATE, as a MIDI-to-CV interface would. The
keyboard plays Aether when V/OCT and GATE are unpatched. A new note while one is held drops the gate
for one block so the exciter strikes again. Velocity is not mapped, because the hardware has no
velocity; patch a CV into STRENGTH for accents.

The hardware scrambles its serial number into five voicing details: the resonator's LFO rate, the stereo
pickup offset, reverb diffusion and low-pass, and the exciter signature. Aether keeps `Part::Init`'s
values, which fall inside every range the serial can produce. So it sounds like one particular unit.

## One local change

Under UBSan the easter egg's FM oscillator converted a negative float to an unsigned phase, which C++
leaves undefined. The firmware runs on a Cortex-M4, whose `VCVT.U32` saturates, so a negative offset
becomes 0. `elements/dsp/ominous_voice.h` now saturates explicitly. The original and adapted hashes
are in `third_party/mutable/PROVENANCE.json`.

## Checks

`tests/modal_synth_checks.h` adds 31 checks to the modular suite: 590 pass in the optimised build, and
576 under ASan and UBSan, which skip the four CPU budgets.

- **Upstream comparison.** The desktop test's own patch and note sequence run directly on `Part` at
  32 kHz and through Aether's sockets. Over 480 frames of 20 ms the level difference has a median of
  −0.01 dB and a 10–90% spread of 0.33 dB.
  - The direct render must follow the firmware's timing for this to hold. The desktop test strikes in
    its first block while strength and position are still ramping up, and changes note and gate in
    the same block. In the firmware the note arrives two blocks before the gate.
  - Without that timing the two differed by up to 1.6 dB after each note change: the still-ringing
    body is retuned before the next strike.
- **Pitch.** A3 plays at 220.6 Hz on the string model and 220.0 Hz on the modal resonator's harmonic
  notch. GATE alone at COARSE 12 o'clock gives 139.1 Hz against C#3's 138.6. One volt on V/OCT gives
  277.8 against 277.2. FM at full amount moves 16.3 semitones per volt.
- **STRENGTH.** +15.0 dB at +5 V and −15.1 dB at −5 V (manual: 3 dB/V, ±15 dB).
- **Outputs.** With SPACE at minimum, the strike leaves OUT L and the ringing body OUT R. Raising SPACE
  turns them into a decorrelated stereo pair.
- **Exciters and inputs.**
  - Bow and blow sustain while the gate is held and fade with CONTOUR's release.
  - STRIKE IN rings the body without a gate.
  - BLOW IN follows the envelope.
- **Reverb.** Past 12 o'clock SPACE adds a tail. Driving SPACE far past its end freezes it: 96% of the
  tail's level remains after 2.5 s, against 20% without the freeze.
- **Models.** All three resonator models and the easter egg sound and differ. An extremes sweep (every
  knob and CV at both ends, all four voices) stays finite.
- **Cost.** No allocation while rendering. 0.6–2.0% of one core, depending on the model.
- **Native checks.** The card has its lit PLAY button, both lights and labelled attenuverters. Both
  examples load, recall and play, and the sequenced one renders at the factory loudness.

Not verified: comparison with a hardware unit, and the analogue output level. The rack level follows
the firmware's floats, the same assumption Cumulus makes.

## Examples

**Aether / Bow and mallet** (Keys, factory 45): each key strikes the body with a soft sampled mallet,
then bows it while held.
- CONTOUR 0.72 gives a swell of about 0.1 s and a release of about 1.2 s.
- GEOMETRY sits on the harmonic notch (0.275), so notes read as pitched.
- SPACE 0.75 gives width and a short room.
- Try Bow against Strike, Contour, Geometry away from the notch, and Space.

**Aether / Bowed resonance** (Texture, factory 46): a 66 BPM quarter-note line in D dorian with
per-step chances and long gates, bowed with a soft mallet at each onset.
- Three slow movements: bow grain, the exact point on the GEOMETRY notch, and pickup position.
- SPACE 0.82 for a wider room.
- Press **Play seq**. The audition is
  [`build/auditions/Aether - Bowed resonance.wav`](../../../build/auditions/Aether%20-%20Bowed%20resonance.wav).

Both are starting points measured for level and recall, not yet judged by ear.

## Independent review of installed 0.0.41 (request 169)

The signed Release executable matched its delivery receipt. Its native check loaded both Aether factory presets, exercised the keyboard and the rack PLAY button, and rendered the sequenced patch. The new 37.09-second stereo render matched the existing audition byte for byte. Enumerating the factory graphs found exactly two containing `resonator.modal_synth`, numbers 45 and 46. Both use the modal resonator with bow and mallet excitation. String, Sympathetic strings, the Ominous voice and an example led by the blow exciter are opportunities for a wider demonstration.

**Overlapping sequencer notes can leave the wrong pitch sounding.** The rack sends the newest remaining held note when another note ends. On that release the trigger flag is false, and Aether only updates its stored MIDI pitch on a trigger. With the Performance sequencer’s combined Notes output feeding the module, a two-second A3 was held under an E4 starting at 0.25 s. Moving the E4 release from 0.30 to 0.4875 s produced the same output with A3 held. Repeating the comparison with A3 absent gave a stereo difference of 0.00736 RMS. The shipped sequence uses one track and long, non-overlapping notes. A regression check should require a return to the held A3 while its gate stays high, without another mallet strike. See [the rack’s held-note selection](../../../src/modular/runtime.cpp) and [Aether’s note handling](../../../src/modular/modal_synth.cpp).

**Keyboard dynamics.** The same A3 in factory 45 at velocities 0.1 and 1.0 gave zero measured stereo difference with identical DSP initialisation. This is the documented choice to derive strength from the STRENGTH socket. It limits how expressively a velocity-sensitive keyboard can play the factory patch.

**Fidelity evidence.** Of the 24 files under `third_party/mutable/elements`, 23 matched the Git blobs at the pinned revision. The remaining file is the documented Ominous oscillator adaptation. The upstream comparison measures short-window RMS on the right output of one reference patch, excluding the first 40 ms after each strike. The reported −0.01 dB median supports agreement in level for that setup. A hardware comparison, including attack timbre, remains open. [Upstream Elements source](https://github.com/pichenettes/eurorack/tree/f4cfa7697095a28d292bff758beb51deb49b5a86/elements)

Local receipts are in `build/reviews/aether-169`, `build/logs/aether-review-169-native.log` and `build/studies/aether-review-169/results.txt`.

### Overlapping notes fixed in 0.0.43

Aether now follows the rack’s selected pitch while the gate is high. The regression measured 331.5 Hz on the upper E4, then 220.6 Hz on the held A3 after releasing E4. In the two-track reproduction above, 0.0.42 still rendered the two release times identically. The installed 0.0.43 renders first differed at sample 14,432 (0.3007 s at 48 kHz), immediately after the earlier release. The pitch change preserves the existing gate and exciter attack.

## Musical patches (request 171)

Each patch contains four two-bar patterns in a playing chain. Open the preset browser and choose **User library**, search **Aether**, then press **Play seq**. The [saved patches](../../../patches/aether) also carry the settings used for the following stereo renders.

| Patch | What to listen for and change | Full cycle |
|---|---|---|
| Latchwire | A single struck string picks out D minor over D, B-flat, C and D. Step CV drives STRENGTH. A separate quarter-note gate clocks Mala. Bring Echo mix down to hear where the player leaves rests, then bring the repeats back. | [104 BPM audition](../../../build/auditions/Aether%20-%20Latchwire.wav) |
| Estuary Choir | The lower player blows sympathetic strings tuned around fifths. An independently bowed upper voice rises to C and resolves to F. Only the upper player feeds the grains. The Balance section solos either part by turning the other down. | [58 BPM audition](../../../build/auditions/Aether%20-%20Estuary%20Choir.wav) |
| Last Light | A single Ominous FM voice plays a four-phrase melody. The pitch-bend output feeds calibrated FM, so ties can slide without another attack. The accent CV opens the filter on the peaks. Adjust FM index and Accent sweep independently. | [78 BPM audition](../../../build/auditions/Aether%20-%20Last%20Light.wav) |

Rendered directly from the saved files with the installed 0.0.43. Peaks were −6.9, −7.0 and −9.6 dBFS respectively. Bypassing the tape mix, muting the lower strings and removing the lead’s accent sweep each produced a measurable change. The WAVs use the saved output levels.
