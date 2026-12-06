# Playable patches that approach classic synths · 6 December 2026

Request 324. Yan: "we will need some much better playable patches that approach classic synths like oberheim, prophet, moog etc"

This note sets the targets, the references, the method and the module gaps before any patch is built. Earlier circuit research is in [CLASSIC_PAD_ARCHITECTURE.md](CLASSIC_PAD_ARCHITECTURE.md) and [OBERHEIM_PROPHET_SOURCES.md](OBERHEIM_PROPHET_SOURCES.md). The first comparison with Arturia's instruments is in [ARTURIA_REFERENCE_COMPARISON.md](ARTURIA_REFERENCE_COMPARISON.md).

## What "playable" means here

Each patch is played from the keyboard, with no sequencer needed, and responds the way the original did:
- **Voices:** the original's voice count (Prophet-5: 5; OB-Xa: up to 8; Minimoog: 1 with glide).
- **Velocity:** where the instrument family offers it, velocity reaches the amp and filter. The Prophet-5 and Minimoog had none, so velocity is light there.
- **Mod wheel:** vibrato, or the filter, as on the original.
- **Pitch bend:** ±2 semitones.
- **Mono patches:** glide and legato.
- **Leads:** unison where the original used it (Prophet "UniGlide", OB unison).

## References

The originals are not available, so the references are Arturia's recreations of the original factory programmes. All are installed, and request 66 approved offline renders. They serve as listening and measurement references; the aim is to approach them, not to claim identity.

| Instrument | Reference bank | Candidate targets |
| --- | --- | --- |
| Prophet-5 | Prophet V3, "Pro5" presets: the 56 original factory programmes | 11-Brass, 12-LowStrings, 17-Sync1, 32-SyncII, 33-ElectricPiano, 34-HighStrings, 21-UniGlideWithRes, 48-ClangerousBells, 56-ResonantBells |
| Oberheim | Matrix-12 V2 "Vintage Factory" (88 original Matrix-12 patches) and SEM V2 | Brass-1, Ensbrass, Strings1, Big Strg, Env Bass; SEM bass and sync patches |
| Moog | Mini V3 factory and Synthopedia banks | Classic bass, a gliding lead and brass. The original Minimoog patch charts are a second source for knob settings. |
| Roland | Jup-8 V3 | Strings, brass sweep, pads |

The first wave covers Prophet, Oberheim and Moog. Roland and the CS-80 follow if wanted.

## Method

For each target:
1. **Render the reference:** the same notes, velocities and lengths through the Arturia preset, loaded whole, offline (`tools/reference_render`).
2. **Render the rack patch** with the same notes.
3. **Compare measurements:**
   - amplitude envelope: attack, decay and release times;
   - brightness over time: spectral centroid and band energies, which show the filter envelope;
   - the harmonic spectrum at sustain;
   - stereo width and level.
4. **Adjust and repeat.** Record the remaining differences rather than hide them.

Use Yan’s installed recreations as the practical reference. Render the same notes on both instruments, explain the level match and compare the results before asking for a musical preference. Where they differ, identify the setting and sound in question. Label measurements from hardware separately if any become available. [SEM V2 listening A/B](ARTURIA_REFERENCE_COMPARISON.md#sem-v2-listening-ab-request-332)

## Module gaps

| Need | Present | Gap |
| --- | --- | --- |
| Prophet-5: 2 VCOs, sync, poly-mod, 4-pole OTA filter, two ADSRs | Analog VCO (with sync and FM inputs), Poly-mod, OB filter 4-pole, Analog envelope, OTA VCA | Wheel-mod routing, and VCO B in low-frequency mode as a modulator, to check |
| Oberheim: 2-pole SVF with diode-limited resonance, unison | OB filter 2-pole, voice mixer unison and detune | None known |
| Moog: transistor ladder filter, three VCOs, mixer overdrive, legato envelopes with glide | — | **A Moog-style ladder filter.** The OB filter's 4-pole mode is the Curtis OTA cascade, which differs in how resonance takes the bass away and how it saturates. To be built first-party from published models (Huovilainen, DAFx 2004; Zavalishin, *The Art of VA Filter Design*), not from GPL code. Also to check: legato retriggering in the voice mixer. |

## Success criteria

- Every patch plays from the keyboard on loading, with no sequencer.
- Each Prophet and Oberheim target has a reference render and a measured comparison.
- The ladder filter self-oscillates, loses bass as resonance rises, saturates smoothly, and tracks the keyboard.
- Levels are at the house level (about 0.03 rms) in the native suite.
- Yan judges the sound.

## First batch: Prophet-5 (6 December)

**Tools.** `tools/reference_render/`:
- `patch_render`: renders a text patch with a note list.
- `fit_patch.py`: a bounded coordinate search over a template's slots.
- `analyse.py compare`: compares two renders.

The fit measures distance on three things:
- the level curve;
- brightness (log centroid), counted only where the reference is within 45 dB of its peak;
- octave-band balance where the reference is within 6 dB of its peak.

Earlier versions of the fitter compared brightness during silence and took the balance after a decaying sound had ended. Both are fixed.

**References.** Offline renders of the original programmes in Arturia Prophet V3: a held C4, and a held C3–E3–G3–C4 chord. No sockets opened. Each programme's pitch was read from its spectrum first. Brass, Sync 1 and UniGlide sound an octave below the key; Clangerous Bells is inharmonic (partials at 100, 262 and 362 Hz).

| Factory patch | Programme | Fit distance (level, brightness, balance) | Departures from the fit |
| --- | --- | --- | --- |
| 97 Prophet / Brass | 11-Brass | 16.0 (10.8, 3.4, 1.8) | Release 0.12 s instead of the original's instant cut |
| 98 Prophet / Low strings | 12-LowStrings | 22.0 (4.0, 10.3, 7.7) | — |
| 99 Prophet / Sync lead | 17-Sync1 | 7.3 (0.4, 5.6, 1.3) | — |
| 100 Prophet / Electric piano | 33-ElectricPiano | 45.3 (25.6, 0.4, 19.3) | Amp attack 4 ms: the fit chose 0.23 s, against the reference's 0.02 s |
| 101 Prophet / Clangerous bells | 48-ClangerousBells | 11.3 (1.0, 7.4, 2.9) | Amp attack 2 ms |
| 102 Prophet / Unison glide lead | 21-UniGlideWithRes | Not fitted | The reference's held note glides up from about 25 Hz for a second, so it measures the glide. Set by design: five-voice unison, glide 0.25 s, resonant filter. |

**Playing.**
- **Keyboard and voices:** every patch plays from the keyboard with five voices.
- **Mod wheel:** vibrato, from an LFO scaled by the wheel through the CV Polarizer, onto both oscillators' fine tuning.
- **Velocity:** light, except on the electric piano.
- **Effects:** a little reverb.
- **Level:** 0.030 rms in the native suite.

**Next:** Oberheim (Matrix-12 Vintage Factory and SEM V2 references), then Moog, which needs a ladder filter first.

The [independent review of the shipped Prophet patches](PROPHET_PATCH_REVIEW.md) compares these template distances with the final dry and wet graphs and identifies two timbre mismatches.

## Component work in playing order (request 331)

1. **Oberheim.** Start with the SEM-1A two-pole multimode filter. Compare oscillator waveform mixing and the discrete envelopes with release following decay as the voice takes shape. Keep the Xpander/Matrix-12 work distinct. Its CEM3372 filter with selectable pole combinations and its digital envelopes are a different architecture. [Circuit studies by instrument](CLASSIC_PAD_ARCHITECTURE.md)
2. **Prophet-5 Rev 3.** Resolve the oscillator B audio and Poly-Mod mixes and cutoff-CV response. Verify oscillator, mixer, filter and envelopes individually before calibrating additional sound presets. [Component review](PROPHET_PATCH_REVIEW.md)
3. **Moog.** Use the Minimoog Model D signal path for the first voice. Establish the mixer input levels and transistor ladder response, resonance and overload before fitting bass or lead programmes. The ladder remains a separate patchable module.
4. **Buchla.** Start with the 259 timbre circuit as a patchable wavefolder, then use it in a complex oscillator voice. Compare the input/output curve, fold thresholds, harmonic growth and aliasing as the input level increases. The paper models five parallel folding stages and a direct path. [Esqueda et al., Virtual Analog Buchla 259 Wavefolder](https://dafx.de/paper-archive/2017/papers/DAFx17_paper_82.pdf)

### First Oberheim filter check

The standalone’s **SEM filter study - Reed pair** uses a dry, monophonic saw and pulse to audition the rack’s existing SEM-style filter. The panel puts the mode sweep, band-pass switch, cutoff, resonance and filter envelope together. The rack oscillators supply an audition signal. The patch does not establish a discrete SEM oscillator or envelope recreation. The installed standalone parsed the saved rack offline. Three keyboard pitches produced audio through all four settings, with peaks of 0.059–0.145 after patch gain. [Playable rack](../../../patches/classic-voices/SEM%20filter%20study%20-%20Reed%20pair.optisynth)

The separate [filter probe](../../../tools/reference_render/sem_filter_probe.py) compares steady sine fundamentals with and without the filter at 48 kHz. It measures 48 filtered cases, covering four modes, three pitches, two input levels and two resonance settings. Cutoff is 880 Hz, quality is 2×, drive is zero and tracking and modulation are disabled. At resonance zero and input 0.01, low-pass gain at 110/880/7040 Hz was −0.13/−6.02/−36.56 dB; high-pass was −36.26/−6.02/−0.13 dB. The centre notch at 880 Hz was −108.31 dB on this coherent sine. With resonance at 0.8 it was −32.61 dB at input 0.01, then −8.29 dB at input 0.5. These figures measure the fundamental; harmonics from nonlinear operation are outside that bin.

Reproduce with `make build/reference/patch_render` followed by `python3 tools/reference_render/sem_filter_probe.py` under the workload launcher. Receipts are in `build/reviews/classic-voices-331/`. Next compare the response and harmonics at matched levels on a known SEM, or on an explicitly identified software reference. The measurements here characterise Optisynth alone.
