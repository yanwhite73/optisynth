# Grain sampler — implementation contract (request 216)

Research: [SAMPLE_GRANULAR_ENGINE.md](../research/modules/SAMPLE_GRANULAR_ENGINE.md). Scope from request 215: one recording at a time. The scope covers the sampler, slices, grains, time and pitch, and live capture; multi-sample instruments belong to Optistate. Yan has not chosen a reference or a quality target. The first slice follows the research defaults: grains first, with time-stretching as a consequence of Scan.

The module is first-party and descriptively named **Grain sampler** (`sample.grain`). It is a source in the rack.

## Slice 1 (this delivery)

**Mechanism.**
- **Assets.** A stereo WAV, or a built-in recording, is decoded off the audio thread into the existing bounded sample bank. Stereo files now keep their left and right channels. The mono mix stays for the sample player and hand drums, and the bank limit counts every channel.
- **Grain scheduler.** Each voice runs its own scheduler with one of two schedules:
  - *Grains:* regular onsets every Size ÷ Density.
  - *Cloud:* random (Poisson) onsets with the same mean.
- **Latching.** A grain takes its parameters at onset and keeps them, so moving a knob never clicks. The latched values are:
  - start position: Position plus the Scan offset plus a random Spray offset;
  - length: Size;
  - pitch: the note relative to Root, plus Pitch, plus a random Pitch spray;
  - direction (Reverse probability), pan (Spread) and window (Shape).
- **Window.** Shape morphs from a sharp attack with an exponential decay, through a Hann bell, to an exponential swell with an abrupt end. It is drawn from three 512-point tables.
- **Reading.** Each grain reads both channels with 4-point cubic Hermite interpolation at its own rate and is equal-power panned.
- **Scan.** Scan moves the read point through the recording, as a multiple of real time from −2 to 2. At 0 the sound freezes; at 1 it plays at the original speed whatever the pitch, which is time-stretching. Positions wrap.
- **Envelope.** An attack–release envelope follows the voice's gate. Grains already sounding finish their windows after release.
- **Output gain.** It is normalised by √Density.

**Controls.** Mode, Position, Scan, Size (0.002 – 2 s), Density (0.5 – 16 overlapping grains), Shape, Spray (0 – 2 s), Pitch (±36 st), Pitch spray (0 – 12 st), Reverse, Spread, Root note, Attack, Release, Level.

**Sockets.** The notes input (as for every source), Position, Size and Density CV, and a Trigger input that restarts the scan and fires a grain. The outputs are stereo audio and a grain trigger.

**Real-time rules.** At most 32 grains per voice in a preallocated pool; when the pool is full, onsets are skipped. There is no allocation, file I/O or locking on the audio thread. Voices in a voice group are separate copies that share the immutable recording. Construction and decoding happen off the audio thread.

**Panel.** Load WAV, or drop a file. The waveform shows the recording, the scan point, the spray range, the grain size and the latest grain onsets. The meters are published through `Controls::meters`.

**Built-in recording.** "Built-in vowels" is generated deterministically at load, so the factory patches need no external files. It is about six seconds of a stereo, slowly moving vowel chord: harmonic partials shaped by formants that move from "ah" to "oo", with gentle breath noise.

**Factory patches** (appended, so existing indices stay stable):
- *Vowel cloud:* Cloud mode into reverb.
- *Frozen vowels:* Grains mode, Scan 0, with an LFO on Position.
- *Vowel stretch:* Scan 1, so it plays at the original speed at any pitch.

**Randomise.** Continuous controls roll like any source; Mode and Root note do not.

## Success criteria and checks

- **Modular tests.** The module renders finite stereo output within the master ceiling for both modes and both channels. It is silent without a recording and with the gate off after release. Scan 0 holds the read point and Scan 1 advances it by real time. The voice count and the grain cap hold at maximum Density and minimum Size. Rendering allocates nothing. Results are identical for the same seed. Decoding a stereo file keeps the left and right channels distinct. A CPU benchmark covers 8 voices at Density 16 and Size 2 ms.
- **Native checks.**
  - The panel at normal and minimum sizes, with captures.
  - Loading and dropping a WAV through the panel path.
  - The waveform display moving while playing.
  - Each new factory patch sounds through the master.
  - The patch saves and recalls its recording reference.
- **Roll audit.** The default and Yan's settings across every factory and library patch, including the new ones (lesson 187).

## Later slices (recorded so they are not implied)

- **Slices:** markers by hand, grid or transient detection, played across the keyboard or by trigger, with an end-of-slice trigger.
- **Sampler mode:** start, end and a crossfaded loop, with optional high-quality stretch through Signalsmith Stretch or Bungee, after a benchmark.
- **Live capture** of the module's audio input into the recording.
- **Generate** choosing the grain sampler as a voice.
- **Higher-quality interpolation** for large upward transpositions (windowed sinc), chosen by measurement.

## Slice 1 results (0.0.65)

- **Modular tests (26 new, 695 in all):**
  - Stereo decode, and the built-in vowels.
  - Silence without a recording, both modes finite and stereo, and silence after release.
  - Scan at 0, 1 and −1, the grain pool limit, the extremes, and identical renders.
  - No allocation, and the module in a voice group.
  - CPU: eight voices at Density 16 with 120 ms grains take 4.8% of one core.
- **Native checks:**
  - The three factory patches render near the other factory sounds: rms 0.0296, 0.0301 and 0.0288.
  - The card at normal and minimum sizes, the waveform following the voice, a dropped stereo WAV, and save and recall.
  - Captures are in `build/reviews/grain-216/`.
- **Roll audits** (`build/studies/roll-216/`):
  - Defaults: 45 patches, every mode sounding. The two refused module dice are the same as before.
  - Yan's settings: 148 patches including his library, 1 draw per mode. All modes sounded; four draws were refused, none of them on the grain patches.

