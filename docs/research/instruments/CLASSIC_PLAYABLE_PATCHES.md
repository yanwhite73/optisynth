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

Listening is Yan's. The measurements only show whether a patch is moving towards the reference.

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
