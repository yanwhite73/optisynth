# Items 7 and 8: a Mimeophon-style repeater and a deep delay / reverb · 4 December 2026

Request 265. Yan: "ok, lets have a look at 7 and 8". This is a research note and proposal; nothing is built yet.

None of the reference devices publishes its code, so anything modelled on them is labelled as built from the manual. Licences below were read from the repositories on 4 December.

## The reference devices

**Item 7 — Make Noise Mimeophon** ([manual](https://cdn.shopify.com/s/files/1/0234/8001/files/mimeophon-manual.pdf?98)), a multi-zone colour stereo repeater:
- **Zones:** colour-coded and nested, from about 1.3 ms (Karplus-Strong pitch) up to about 41 s (looping). Moving to a larger zone can bring back audio from seconds or minutes earlier.
- **Repeats:** feedback, reaching a hold-like state at high settings.
- **Halo:** a stereo smear of the repeats.
- **Color:** a filter in the feedback path, darkening or brightening each pass.
- **Flip:** plays the repeats reversed.
- **Hold:** freezes the buffer non-destructively; Repeats then sets the start point within the zone.
- **Skew:** offsets left and right rates; hold it for ping-pong.

**Item 8 — the depth targets:**

| Device | What makes it deep | Manual |
| --- | --- | --- |
| Strymon StarLab | "Time-warped" reverb: three reverb types; the pre-delay grows into a delay section; Shimmer up to ±1 octave; a four-octave Karplus string-synthesis mode | [MusicRadar overview](https://musicradar.com/news/strymon-starlab-reverb-eurorack) |
| Intellijel Sealegs | Tape, bucket-brigade and crossfading digital delay models, 3.125 ms to 6 s; saturating drive; low- and high-pass filters in the feedback path; crackle and hiss; wow and flutter; an LFO with 7 shapes and an envelope follower; FOG reverb placed before the delay, after it or post-mix; Freeze | [manual v1.3](https://intellijel.com/downloads/manuals/sealegs_manual_v1.3_2025.11.26.pdf) |
| WMD Cosmic Debris (with Infrasonic Audio) | 16 delay lines, each filtered, with several feedback routings. SPRAY turns delay taps into reverb; SCATTER reshapes the feedback paths. Modes Blur, Ratio and Warp; MOD moves all 16 times | [manual 1.0](https://wmdevices.com/cdn/shop/files/Cosmic_Debris_-_Manual_1.0.pdf), [docs](https://docs.wmdevices.com/cosmic-debris) |
| Make Noise Erbe-Verb | Size over an ultra-wide range, with pre-delay following it. Decay to 120 % (infinite). Absorb combines diffusion and damping. Tilt EQ in the loop. Modulation depth is cyclic one way and random ("ergodic") the other. Reverse; an energy CV output | [manual](https://www.analoguehaven.com/make-noise/erbe-verb/manual.pdf) |

## What Optisynth already has

- **Prism tank:** the Clouds Parasites "Miverb" tank with pitch feedback and a clocked echo ([SPACE_DEVICES.md](SPACE_DEVICES.md)).
- **Twin loops:** the DLD firmware.
- **Cumulus:** Clouds' modes.
- **An FDN reverb** inside Optidrummer's effects.

The space-device programme defines a flagship as one patch that can do three things:
1. Timed repeats keep a recognisable motif.
2. The repeats diffuse into a pitched stereo tail.
3. The player captures that field, plays over it, and releases it.

## Open sources to build on

| Source | Use | Licence (read) |
| --- | --- | --- |
| [4ms Tapographic Delay](https://github.com/4ms/tapographic-delay) (Matthias Puech, 2015) | A multi-tap rhythmic delay: taps placed by tapping, with per-tap velocity, filter and pan, morphing between rhythms. The open cousin of a repeater, and a faithful port like Carillon and Murmur | MIT, per-file headers (`multitap_delay.cc`, `tap_allocator.cc`, `tapo.cc`). No repository-level licence file. |
| [Cloud Seed core](https://github.com/GhostNoteAudio/CloudSeedCore) (Valdemar Erlingsson, Ghost Note Audio) | A deep algorithmic reverb: multitap early reflections, diffusion, and a bank of modulated late delay lines. Ported to Daisy hardware, so it is affordable | MIT (`LICENSE`). The Cloud Seed 2 plug-in itself is commercial; only the core is open. |
| [Airwindows](https://github.com/airwindows/airwindows) | Single-purpose reverbs and tape colour (Galactic and others) | MIT |
| Prism tank (in the rack) | A pitch-shifting tank for shimmer | MIT (Parasites) |
| Dattorro plate (paper) | A first-party plate tank | Published algorithm |
| Valley Plateau, Surge, Vital | Reference only | GPL — study only |

## Proposal

**Item 7, in two steps:**
1. **Tapographic Delay, a faithful port.** Open, MIT, and by Murmur's author, so it reuses the same port and comparison method, giving a real multi-tap rhythmic delay quickly.
2. **A Mimeophon-style zone repeater, our own model from the manual:**
   - one stereo buffer of about 41 s;
   - eight nested zones, from Karplus pitch to long loops;
   - Rate, Repeats (rising into hold), Color (filter and saturation in the loop), Halo (an all-pass smear), Flip, Hold with a start point, Skew and ping-pong;
   - the rack clock for Rate.

   It is labelled as built from the manual. Fidelity needs reference recordings ([REFERENCE_RECORDINGS.md](REFERENCE_RECORDINGS.md)).

**Item 8: one flagship "deep space" device**, built on open cores and aimed at the three passages above:
- **Core:** a Cloud Seed-derived network (MIT) for diffusion and the late field.
- **Repeats to field:** 16 taps from rhythmic delay to reverb, Spray-like, with Scatter-like feedback routing.
- **Size:** Erbe-Verb-like size with pre-delay that follows it, plus Absorb, Tilt, cyclic or random modulation, and reverse.
- **Colour and capture:** Sealegs-like tape colour (drive, wow and flutter, hiss, filters in the loop) and Freeze.
- **Pitch:** StarLab-like shimmer, reusing Prism tank's pitch shifter, and a Karplus string mode.

**Cost (estimates):**
- **Delays:** cheap. The memory is the cost: 41 s of stereo float audio is about 16 MB, allocated off the audio thread.
- **Cloud Seed-class reverb:** a few percent of one core, given it runs on a Daisy Seed microcontroller.
- **Flagship:** 16 modulated lines plus diffusion, perhaps 3–6 % of a core. All are measured when built.

**Suggested order:**
1. Tapographic port (item 7, step 1).
2. Flagship design note and build (item 8).
3. The Mimeophon-style repeater (item 7, step 2), reusing the flagship's colour and Halo stages.

## Questions for Yan

- **Character first:** in the flagship, which matters most? Mimeophon's zones, Erbe-Verb's size sweeps, Cosmic Debris' spray into reverb, Sealegs' tape and Fog, or StarLab's shimmer and strings?
- **Hardware:** do you own, or can you borrow, any of these devices? Reference recordings would let the manual-based models be checked against the real thing.

## Open source that remains (4 December)

Request 266. Yan has no access to any of the closed devices, so manual-based models could not be checked and might drift. The programme turns to open-source code, where the code is the specification and a faithful port can be compared word for word.

Licences below were read from each repository's licence file or README on 4 December.

**Already built from open code:** Beads (Mala), Plaits (Weft), Rings (Halo), Elements (Aether), Clouds (Cumulus, four modes), the Parasites reverb (Prism tank), DLD (Twin loops), SMR (Carillon) and Ensemble Oscillator (Murmur).

**Open and not yet built:**

| Source | What it is | Licence |
| --- | --- | --- |
| [4ms Tapographic Delay](https://github.com/4ms/tapographic-delay) | Multi-tap rhythmic delay: tapped rhythms, per-tap velocity, filter and pan, morphing | MIT, per-file headers |
| [Cloud Seed core](https://github.com/GhostNoteAudio/CloudSeedCore) | A deep algorithmic reverb: early multitap, diffusion, modulated late lines | MIT |
| [Airwindows](https://github.com/airwindows/airwindows) | Hundreds of single effects: tape saturation and delay, ambient reverbs (Galactic and others) | MIT |
| [4ms Stereo Triggered Sampler](https://github.com/4ms/STS) | Stereo sampler and recorder for long phrases and capture | MIT |
| [4ms Spherical Wavetable Navigator](https://github.com/4ms/SWN) | Six-voice wavetable synthesiser navigating a sphere of waves | MIT (software); hardware CC BY-NC-SA |
| [Mutable STM32 modules](https://github.com/pichenettes/eurorack) | **Warps** (cross-modulation, wavefolding, ring and XOR, vocoder, frequency shifter), **Marbles** (random voltages and gates), **Tides 2** (function generator and oscillator), **Stages** (segment generator), **Braids** (the earlier macro oscillator), **Frames** (keyframer), **Peaks** (drums, envelopes, LFOs), **Streams** (dynamics and envelope following) | MIT (STM32 projects, per the README) |
| [Parasites](https://github.com/mqtthiqs/parasites) | Alternative firmware for Clouds, Warps and Tides: the remaining Clouds modes and the Warps and Tides extensions | MIT (author's licence; repository has no licence file at its root) |

**Study only, or unclear:**
- **GPL-3, study only:** Mutable's AVR modules (Grids, Branches, Edges); Valley Plateau, Surge, Vital and the Befaco VCV code.
- **No licence found:** Ornaments & Crime (`mxmxmx/O_C`).

**Revised plan for items 7 and 8, with no manual-based models:**
1. **Tapographic Delay:** the repeater, ported faithfully.
2. **Cloud Seed:** the deep reverb, ported faithfully from its MIT core.
3. **Airwindows:** selected tape, delay and reverb processors for colour and character.
4. **Optionally, the STS:** for long capture and replay.

Together with Prism tank, Twin loops, Mala and Cumulus, these cover the flagship's three passages (motif repeats, diffuse tail, capture and play over) with code-backed parts. A later flagship patch or device can combine them without claiming any closed device.
