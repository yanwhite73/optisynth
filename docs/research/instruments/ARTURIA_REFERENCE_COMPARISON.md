# Arturia reference comparison

Request 66, 19 November 2026. Yan approved loading his installed Arturia
instruments in a test tool, to compare them with Optisynth's analog modules.

## Pre-use record (written before the first load)

| Item | Finding | Evidence |
| --- | --- | --- |
| What they are | Audio Unit instruments (`aumu`, manufacturer `Artu`): SEM V2 `OBS2` 2.13.2, Matrix-12 V2 `Mat2` 2.13.4, Prophet V3 `PRO3` 3.9.1 | Bundle `Info.plist` AudioComponents |
| Plug-in behaviour | "Its interface and settings work the same way as in standalone mode." MIDI is supplied by the host. MIDI-controller support is import/export of mapping files | [Prophet V manual](https://r2.gear4music.com/media/94/944540/download_944540.pdf) §2.2.3, §3.2.11 (older edition; the current V3 manual was not obtained) |
| Licensing | Activated through Yan's Arturia account and Software Center. Unactivated behaviour is not documented in the manual read | Manual §2.1; [SEM V resources](https://www.arturia.com/products/software-instruments/sem-v/resources) |
| Writes | Presets and settings under `/Library/Arturia` and the user Library. Logging is off by default (`OutputFile` commented out in `resources/log.conf`). The plug-in may update its own preferences | Installed files |
| Network | Not documented. Bundles include Boost, JUCE and Poco, and Poco has networking libraries. Mitigation: record the test process's sockets with `lsof -i` during each run | `Documentation/license.txt` |
| MIDI ports | CoreMIDI is linked (standalone mode and controller integration). The test tool sends notes directly through the AU API and opens no MIDI endpoints | `otool -L` |
| Audio | Offline manual rendering in `AVAudioEngine`; no audio device is opened | Tool design |
| Removal | No installation step. The tool only instantiates already-installed components; deleting the tool removes it | — |
| Risk if wrong | A licence prompt could block (the run has a hard time limit), the plugin could reach the network (observed with `lsof`), or plugin preferences could change (only Arturia's own files) | — |

Documentation gap: Arturia's own manual server
(`downloads.arturia.com`) presented an expired TLS certificate. Certificate
checks were not bypassed, so the current SEM V and Matrix-12 V manuals were not
read.

Useful detail from the manual: Prophet V's DETUNE "gives a bit of instability
to tuning of the oscillators" when unison is off. That is the same per-voice
slop idea as Optisynth's VCO drift.

## Plan

Offline renders at 48 kHz. Neither side is assumed to be right.
1. Parameter dump: names, ranges and defaults.
2. CPU cost of an 8-note chord.
3. Reported latency.
4. Aliasing of a bright sawtooth at high pitches.
5. Pitch spread across voices: drift and slop.
6. Filter slope where noise allows it.

Run the same measurements on Optisynth's modules.

## Results (19 November 2026, final: whole init presets, requests 67–70)

**What went wrong first, and the correction.**
- An Arturia Audio Unit does not start neutral. Its saved state
  (`fullState["Controller State"]`) holds a full preset archive, and on load
  SEM V2 contained the factory **"Acid Binge"** (an arpeggiated sequence patch)
  and Prophet V3 **"Fascination"** (a pad). The name "Untitled" hid this.
- The first two passes layered guessed overrides on top of those patches, and
  probed the overrides by trial, so the SEM results were meaningless.
- Each instrument now loads an init preset **whole**: `render_au` puts
  Arturia's own preset file into the AU state in memory, then reads the preset
  name back. There are no parameter overrides, so routing, voice count, play
  mode and MIDI channel are the preset's own:
  - SEM V2: "Init Voice 1 (Sawtooth Wave)", 8 voices.
  - Prophet V3: "Default", 5 voices like the original. An 8-note chord sounds
    only the newest 5.
- Reproduce with `tools/reference_render/run_comparison.sh` inside a workload
  job.

**Aliasing.** Init sawtooth patches as saved. Inharmonic energy from 20 Hz to
16 kHz relative to harmonic energy, with energy below the fundamental in
brackets; lower is cleaner.

| Note | SEM V2 init | Prophet V3 Default | Optisynth (Normal 2×) |
| --- | --- | --- | --- |
| C4 | −46.3 (−69.3) | −38.5 (−61.2) | −46.0 (−74.2) |
| C6 | −44.3 (−75.8) | −43.6 (−61.8) | −43.5 (−62.1) |
| C7 | −41.2 (−71.1) | **−48.3** (−65.9) | −40.7 (**−59.5**) |

What this shows:
- Optisynth is level with SEM V2 on overall inharmonic energy.
- At C7, Optisynth leaves the most folded energy below the fundamental: SEM is
  about 12 dB cleaner there, Prophet about 6 dB.
- Optisynth's Draft and High quality levels differ from Normal by under 1 dB,
  so the cause is the oscillator's PolyBLEP, not the filter.

**CPU.** 10 s chords at each instrument's own voice count, effects as saved:

| | Voices | Share of one core | Per voice |
| --- | --- | --- | --- |
| SEM V2 init | 8 | 3.6% | 0.45% |
| Prophet V3 Default | 5 | 4.0% | 0.81% |
| Optisynth OB voice (2 VCOs, filter at 2×, 2 envelopes, VCA) | 8 / 5 | 6.0% / 4.2% | 0.75% / 0.84% |

Optisynth costs about the same per voice as Prophet V3, and about 1.7× SEM V2.
The init voices differ in content, so this is a guide, not like-for-like.

**Pitch spread.** Both init presets measure 0.17 cents range, which is the
analysis resolution: no per-voice variation by default. Optisynth at drift
0.45 spans 3.98 cents.

**Latency.** All three report 32 samples (0.67 ms). Optisynth's filter adds 0,
15 or 22 samples at Draft, Normal or High.

**Side effects.**
- `lsof` showed no sockets at mid-run or at the end of each render.
- No audio or MIDI device was opened.
- Preset loading changes only the in-memory plugin state. Arturia's own
  preference and database files were updated today, either by its standalone
  app or by plugin loads; no preset files changed.

## Next actions

1. Oscillator band-limiting. Target: energy below the fundamental at C7 down
   from −59.5 dB to SEM's ≈ −71 dB, and inharmonic energy at C7 at or below
   −48 dB.
2. Profile the Optisynth voice. SEM shows about 0.45% per voice is achievable.

## Pre-use record for three more instruments (6 December 2026, request 324)

Recorded before their first load. They are used the same way as the three above: offline rendering in `AVAudioEngine` through `render_au`, with whole factory presets loaded into the in-memory state, no audio or MIDI device, and `lsof` checks for sockets.

| Instrument | Component | Bundle version | Same profile as above |
| --- | --- | --- | --- |
| Mini V3 | `aumu` `MIN3` `Artu` | 199680 | Yes: Arturia AU instrument, presets under `/Library/Arturia/Presets/Mini V3` |
| Jup-8 V3 | `aumu` `JUP3` `Artu` | 198147 | Yes |
| CS-80 V3 | `aumu` `CSV3` `Artu` | 199169 | Yes |

Read only from the bundles: the `Info.plist` component entries. The writes, network and MIDI behaviour are assumed to match the three instruments documented above (same vendor, same framework), and the `lsof` and file checks will confirm it on the first render. Risk if that assumption is wrong: the same as above.

## SEM V2 listening A/B (request 332)

Yan has the software recreations and wants the comparison to be part of development. His feedback can address which sounds he would use. Supply both sides when judging fidelity. SEM V2, Matrix-12 V2, Prophet V3, Mini V3, Modular V3 and Buchla Easel V were present as VST3 bundles. This study ran SEM V2 through its installed Audio Unit with the existing offline host. Easel V is a reference for the Music Easel. The planned 259 wavefolder has its own circuit reference.

[Play the five A/B pairs](../../../build/auditions/sem-ab-332/SEM%20V2%20and%20Optisynth.wav). Arturia plays first and Optisynth second in every pair. Pair starts are 0.00 s (open saw), 5.63 s (low-pass), 11.26 s (notch region), 16.90 s (high-pass) and 22.53 s (band-pass). Each side plays C3, E3, G3 and held B3 at velocity 100. The recording is stereo, 48 kHz, 24-bit. Gain was matched once using the open saw’s held B3 and retained through all modes. Files are local listening material.

The offline host loaded the whole Arturia factory programme *Init Voice 1 (Sawtooth Wave)*, verified the returned name and set filter controls in memory. Its own parameter display maps 0.55 cutoff to 992 Hz. Optisynth used a single saw, the rack’s two-pole filter, an amp envelope and a VCA. Resonance was zero and filter modulation neutral. A single oscillator keeps the source and filter differences easier to hear than in the two-oscillator Reed pair preset. The source and amp still belong to each instrument. These are complete voice outputs.

On held B3, the twelfth harmonic (about 2.96 kHz) in low-pass fell 24 dB in SEM V2 and 20 dB in Optisynth relative to each instrument’s open setting. In the notch-region pair the fourth harmonic (about 988 Hz) fell about 22 dB in SEM V2 and 39 dB in Optisynth. Effective knob alignment matters. A 21-setting SEM V2 sweep found about 34 dB of attenuation at this same harmonic. [Play the closer notch comparison](../../../build/auditions/sem-ab-332/Notch%20comparison.wav). This second clip chooses the tested reference setting closest on that one partial. It does not optimise the rest of the phrase or establish deepest possible notch.

Reproduce with the [SEM A/B script](../../../tools/reference_render/sem_ab.py) using `--sweep` under the workload launcher. Per-condition recordings, parameter-display probes, host receipts and the latest comparison values live in `build/studies/sem-ab-332/`. The approved host opens no audio device. Its socket checks at mid-render and at completion observed no sockets. [Arturia SEM V main panel and filter controls](https://downloads.arturia.net/products/sem-v/manual/SEM_V_Manual_3_0_0_EN.pdf#page=39)

Yan’s listening impression on 6 December was “pretty close to my ears”. Use this comparison as the baseline for the tested saw and filter settings. The next component comparison is envelope response on short notes and key release.

## SEM amplitude contour (request 333)

Two playable keyboard patches are installed in Reference Studies. Search **SEM contour** for **Short keys** and **Slow swell**. Each uses one saw with an open filter, a rack envelope and a VCA. The panel exposes the amplitude envelope. The original SEM uses the same decay control for decay and release; the two rack controls remain separately editable. These presets store the measured settings in an ordinary rack.

[Play the matched envelopes](../../../build/auditions/sem-env-333/Matched%20keyboard%20envelopes.wav) or [hear the nominal timing comparison](../../../build/auditions/sem-env-333/Nominal%20keyboard%20envelopes.wav). Arturia SEM V2 plays first in every pair. Pairs start at 0.0 s (short pluck), 3.47 s (held pluck), 9.25 s (held swell), 15.02 s (release during attack) and 18.50 s (independent control setting). Each instrument's gain was fixed using a separate held A4 at full sustain. The same open-saw reference and zero filter modulation were used throughout.

At Arturia’s displayed 242 ms decay, entering 0.242 s on both rack controls brought the held pluck down halfway in 38 ms and through 20 dB of release in 122 ms. Arturia measured 125 and 360 ms respectively. Adjusting the rack decay and release independently to 0.83 and 0.72 seconds gave 125 and 361 ms. For the held swell the measured 10–90% attack was 268 ms on SEM V2 and 271 ms on the matched patch. On the short key tap, the level at key-up was within 0.1 dB.

A single time multiplier failed at a second setting. The comparison tool now measures decay halfway to sustain and the time for a 20 dB drop at release. It uses three reference control positions (0.35, 0.55, 0.65) to interpolate timings within that range. Four additional positions exercised the interpolation. Across the seven tested positions, the largest observed differences were 5 ms for decay and 8 ms for release in the final run. This characterises the amplitude contour of the software voices at A4 and velocity 100. Envelope 2 driving filter cutoff, retrigger behaviour, and the ends of the time-control range remain open.

Run [the envelope comparison](../../../tools/reference_render/sem_envelope_ab.py) with `--sweep` to reproduce the listening files, raw levels and timing checks. The native standalone parsed both saved racks, and both installed files matched their checked source bytes. Receipts are in `build/studies/sem-env-333/`.

## SEM filter envelope and repeated notes (requests 334–335)

**Copper tongue** is a keyboard bass. A quick filter sweep gives the note a bright edge that falls back into the fundamental. **Opening reed** has a steady amp envelope so holding a key brings out the slower change in brightness. Each rack exposes cutoff, resonance, sweep depth, filter ADSR and amplitude ADSR. The installed files are in `Reference Studies/Oberheim SEM` alongside the three earlier studies.

[Listen to the four A/B pairs](../../../build/auditions/sem-filter-env-334/SEM%20filter%20contours.wav). Each pair plays SEM V2 followed by the saved Optisynth rack. Copper tongue plays a held A3 then a short repeated D3 phrase ending on A3. Opening reed plays the same two gestures. One gain per instrument, fixed at Copper tongue's held level, preserves the level difference across presets and gestures.

The SEM V2 parameter display confirmed ENV2 as the modulation source. Starting from the factory single saw, the render selected low-pass, zero resonance, forward allocation and board 1 enabled with boards 2–8 switched off. Copper tongue used the displayed 208 Hz resting cutoff, +60% modulation and normalised ENV2 attack/decay/sustain of 0.12/0.50/0.18. Opening reed used 287 Hz, +52% and 0.50/0.55/0.30. A separate neutral-depth render confirmed that the moving filter accounted for changes of up to 28 and 26 dB respectively in harmonic balance.

The fit keeps the resting cutoff fixed and adjusts sweep depth, attack, decay and sustain on the sounding Optisynth graph. Release is fitted separately by letting go 160 ms into a note. The comparison measures the fourth and eighth harmonics relative to the fundamental in 40 ms windows. The repeated-note phrase uses D3, a pitch excluded from the fit, and gaps of 32 ms and 256 ms.

| Mean absolute difference in harmonic balance | Held A3 | Release during sweep | Repeated phrase |
|---|---:|---:|---:|
| Copper tongue | 0.57 dB | 0.45 dB | 0.47 dB |
| Opening reed | 0.60 dB | 0.51 dB | 3.17 dB |

On Opening reed, the first 16–48 ms of the second D3 was 2.63 dB quieter than the first in SEM V2 and 1.61 dB louder in the rack. An open-filter control reduced the discrepancy (−1.15 and −0.24 dB respectively). The rack envelope starts its next attack from the level it reached during release. The recordings measure the combined voice and cannot establish the reference's internal reset law. The next useful component check is to isolate voice reassignment from residual envelope level with separated and overlapping notes before changing shared DSP.

The [comparison tool](../../../tools/reference_render/sem_filter_envelope_ab.py) renders the actual saved graphs and checks the harmonic differences. Its optional `--fit` prints candidate settings. Render receipts, results and native patch-load checks are under `build/studies/sem-filter-env-334/`. These are offline comparisons with Arturia's software instrument.

## Sampling and modelling voltage behaviour (request 336)

Arturia describes using original hardware waveforms and spectra to assess its TAE oscillators and filters. Its examples include capacitor-discharge curvature, cycle variation and the harmonic spectrum of a self-oscillating Prophet filter. u-he published an unusually specific Pro-One experiment comparing five numerical implementations of a Curtis filter. Differences became audible with fast modulation and high resonance. Neither source quantifies how much circuitry was probed, how many measurements went into a production instrument, or how many lookup tables it contains. [Arturia TAE](https://www.arturia.com/technology/tae) · [u-he, RePro Filters Unveiled](https://www.u-he.com/downloads/UrsBlog/RePro_Filters_Unveiled.pdf)

**Optisynth method.** Use schematics to choose the signal path and the quantities that retain state. Use controlled renders of the installed emulations to fit and challenge observable behaviour. A curve or table can describe the gain of a memoryless stage. An envelope also needs its present charge, gate state and switching rule. A resonant filter needs its integrator states and the feedback path around them. Several internal models can give the same output for one gesture. Keep separate tests for unseen pitches, levels, modulation speeds and note histories, then benchmark patches at playable polyphony.

The first SEM experiment should vary the gap between notes across release, with the same and different pitches, a fixed voice assignment where available, and an open-filter amplitude control. Compare both full attack trajectories and the fundamental-relative harmonics. Use the result to distinguish candidate retrigger and allocation behaviours. Subsequent component probes should vary Prophet oscillator B's rate and Poly-Mod depth, then Minimoog mixer input against ladder resonance. For Buchla 259, the published five parallel folding cells plus dry path give a worked example of voltage mappings and antialiasing validated against circuit simulation. The authors provide listening examples. [Virtual Analog Buchla 259 Wavefolder](https://research.spa.aalto.fi/publications/papers/dafx17-wavefolder/)
