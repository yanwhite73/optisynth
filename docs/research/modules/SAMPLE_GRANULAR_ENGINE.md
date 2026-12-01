# Advanced sample and granular engine — research (request 209)

Implementation began with request 216: [GRAIN_SAMPLER.md](../../architecture/GRAIN_SAMPLER.md) (slice 1 delivered in 0.0.65).

Yan, 30 November 2026: "I also need some research for an advanced sample / granular engine". This document is research only; nothing here is implemented yet. Claims carry a source link, or are marked as unverified.

## 1. What Optisynth has today

| Module | What it does | Limits that matter for an advanced engine |
|---|---|---|
| **Sample player** (`sample.player`, 0.0.5) | One WAV region with pitch, root, start/end, level and loop while held ([contract](../../architecture/SAMPLE_PLAYER.md)) | Mono (stereo is averaged and can cancel). Linear interpolation at 48 kHz. One region per module. No crossfade loops, slices, zones or grains. 32 MiB per file and 128 MiB per rack. |
| **Cumulus** (`fx.granular_texture`, open Clouds design) | Granular, time-stretch, looping-delay and spectral modes on a live input buffer | An effect: it records what it is fed (1–8 s depending on quality), not a sample file. |
| **Mala** (`fx.granular_tape`, open Beads design) | Grains, delay taps and reverb on a live buffer, with seed and freeze | Same: an effect on live input. See [MALA.md](MALA.md). |

So Optisynth can granulate what is playing, but it cannot play a recording as a granular or sliced instrument. It has no stereo sample source and no high-quality pitch or time handling for samples.

## 2. Reference instruments

**Granulator III (Robert Henke, Ableton)**. All figures are from [Henke's page](https://roberthenke.com/technology/granulator3.html):
- **Three modes:**
  - *Classic*: two overlapping grains per stereo channel, with a morphing grain envelope.
  - *Loop*: a crossfaded sampler with random position movement.
  - *Cloud*: up to 20 unsynchronised grains per channel per note, set by Density.
- **Grain size and shape:** size runs from 2 ms to 2 s. Shape morphs from a sharp attack with exponential decay, through smooth crossfades, to an exponential attack with an abrupt end. Shape and size are latched at each grain's start, so changes never click.
- **Position, Scan and Variation:** Position is a percentage of the sample. Scan is a ramp from note-on that stops at a relative Distance or loops. Variation adds per-grain random position (0–2 s), size, amplitude and, in Cloud mode, pitch. Reverse is a per-grain probability.
- **Shaping and modulation:** two SVFs in series with nine modes, two envelopes, and an LFO that reaches audio rate and can be quantised. MPE Slide, Press and per-note bend map onto Position, Size, Shape, Variation, Spread and the filter.
- **Voices and capture:** eight voices or mono. Capture records a rolling input buffer and turns it into the sample.

**Morphagene (Make Noise)**, from the [Sound On Sound review](https://www.soundonsound.com/reviews/make-noise-morphagene); the full manual PDF was too large to fetch:
- **Storage:** reels of up to 87 s, stereo 48 kHz 32-bit, kept in RAM. Each reel holds up to 100 *splices*, each a discrete loop.
- **Genes and Slide:** a *gene* is a looping grain within a splice. Gene-Size runs from the whole splice down to microsound, and Slide sets where it starts.
- **Morph:** it moves from one gene with a gap, to overlapping stutters, to four overlapping genes. At the top, each gene gets a random pitch and pan.
- **Vari-Speed:** speed and direction, stopped at the centre. The review gives 12 semitones up and 26 down.
- **Clock:** a clock input switches Morph to gene shift or time stretch, and Vari-Speed then becomes pure pitch.
- **Recording and outputs:** S.O.S. sets the balance between overdubbing and the existing splice. Outputs include an end-of-gene/splice trigger and an envelope follower.

**Arturia Pigments sample engine.** This is unverified in this pass. Secondary sources say it has a granular mode with density, envelope, size and randomisation ([MusicRadar guide](https://musicradar.com/news/guide-arturia-pigments-4)). The [Pigments 6.0.0 manual](https://www.arturia.com/pigments/resources) is the primary source and has not been read yet. It matters because the randomiser's corpus mining already reads Pigments presets.

**Clouds and Beads** are already studied and running as Cumulus and Mala ([CLOUDS_RINGS_REVIEW.md](CLOUDS_RINGS_REVIEW.md), [MALA.md](MALA.md)). Their grain schedulers and window shapes are the in-house starting point.

## 3. Techniques and open code

- **Grain scheduling.** The two families are synchronous grains (a regular rate: pitch-synchronous, Classic, Morphagene genes) and asynchronous ones (random onsets: Cloud, Clouds' density). Bencina's chapter "Implementing Real-Time Granular Synthesis" (*Audio Anecdotes III*, 2006, [cited here](https://en.wikipedia.org/wiki/Granular_synthesis)) covers scheduling, envelopes and mixing costs; its PDF host refused the connection, so it is still to read. Henke's rule of latching each grain's parameters at onset is the practical consequence for clicks.
- **Time and pitch for samples.** Grain playback stretches time by overlap-add for free, at granular quality. For clean stretching of loops and slices there are two libraries:

  | Library | Licence | What it offers | Caveats |
  |---|---|---|---|
  | [Signalsmith Stretch](https://github.com/Signalsmith-Audio/signalsmith-stretch) | MIT | Header-only C++11, best between 0.75× and 1.5× stretch, pitch shifts over several octaves, formant shift, reported input and output latency, an option to spread the computation | CPU-heavy; the README does not discuss real-time allocation |
  | [Bungee](https://github.com/kupix/bungee) | MPL-2.0 | A grain-based API of about 100 grains per second, each with its own position, speed and pitch; reverse, infinite stretch and scrubbing | The grain API fits a granular engine directly |

- **Interpolation.** The sample player's linear interpolation aliases when pitched up and dulls the sound. Per-grain variable-rate reads need a fractional-delay interpolator, such as a cubic Hermite or a short windowed-sinc table, chosen by benchmark. [r8brain-free-src](https://github.com/avaneev/r8brain-free-src) (MIT, header-only) is high quality but suits fixed-ratio streams, such as converting a 44.1 kHz file once at load. Its per-block allocation behaviour is not documented, so it must be checked before any audio-thread use.
- **Multi-sample instruments.** SFZ is the open mapping format, with regions, groups, key and velocity ranges, round robins and loop crossfades. [sfizz](https://github.com/sfztools/sfizz) is BSD-2-Clause and embeddable through C and C++ APIs, but the repository is now archived and read-only. Its dependencies include Abseil (Apache-2.0) and the Faust libraries (STK-4.3 or a permissive LGPL variant). It would need a licence review against `docs/project/LICENSING.md` before any use.

## 4. Proposed module (for discussion)

The proposal is a new **source** module; its name will be original and not taken from any product. It would combine three ways of playing one stereo recording, sharing the same sample pool and modulation inputs.

1. **Sampler.** Start, end, loop with crossfade, one-shot or held, and key tracking. Optionally, high-quality stretch and pitch through Signalsmith Stretch or Bungee, after a CPU benchmark.
2. **Slices.** Markers or splices (by hand, by grid, or later by detected transients). They can be played across the keyboard, or by a sequencer or trigger input, with an end-of-slice trigger out.
3. **Grains.** Size from 2 ms to 2 s, Density or overlap with a synchronous and a cloud schedule, and a Shape morph. Position with Scan (rate, distance, loop). Spray: per-grain position, size, pitch (optionally quantised), pan, level and a reverse probability. Parameters are latched at each grain onset.

Shared parts:
- **Voices:** a voice group for polyphony, with per-voice position and size, so MPE-style control is possible later.
- **Capture:** a rolling buffer of the module's audio input, as in Granulator III and Morphagene, kept with the patch on request.
- **Outputs:** stereo audio, an end-of-grain or end-of-slice trigger, and an envelope follower.
- **Shaping:** filters, envelopes and LFOs remain rack modules rather than built-ins, as elsewhere in Optisynth.
- **Real-time constraints:** stereo assets in the existing bounded sample bank; a preallocated grain pool (for example 64 per voice); no allocation, file I/O or locking on the audio thread; a benchmark of the dense-cloud case before calling it real-time ready.
- **Randomisation:** roll ranges for position, size, density, spray and scan, and a roll audit across every factory and library patch (lesson 187).

## 5. Scope and open questions for Yan

**Answered (request 215):** multi-sample, zone-mapped instruments belong to Optistate. This engine covers everything else: the sampler, slices, grains, time and pitch, and live capture. SFZ and sfizz are out of scope here.

1. Which reference is closest to what you want: Pigments' sample engine, Granulator III, Morphagene, or a mix?
2. Should the sound quality target be clean time-stretching for loops, or textures first?

## 6. Next research steps

- Read the Pigments 6 manual's sample and granular chapters, and map them against the corpus mining.
- Read the full Morphagene manual (download it locally; it exceeded the fetch limit) and Bencina's chapter.
- Benchmark Signalsmith Stretch and Bungee in the offline harness: CPU, latency, and allocation on the render path.
- Prototype the grain scheduler offline (synchronous, then cloud) with latched parameters, and measure dense-cloud CPU per voice.
