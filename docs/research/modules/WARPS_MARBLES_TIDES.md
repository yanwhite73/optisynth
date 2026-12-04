# Warps, Marbles and Tides 2 — research and port plan · 4 December 2026

Request 268. Yan: "I think I'd like to contonue with mutable instruments - the first 3 esp."

These are faithful ports of the MIT STM32 firmware in [pichenettes/eurorack](https://github.com/pichenettes/eurorack), pinned at `f4cfa76` like the other Mutable ports. The method is the one used for Weft, Halo, Aether and Mala:
- **Fetch:** `tools/fetch_mutable.py` caches the pinned sources for review in `docs/references/mutable_review`.
- **Vendor:** `tools/vendor_mutable.py` adopts each root file and its include closure into `third_party/mutable`, with checksums and documented local adaptations.
- **Host:** the rack host replaces only the hardware: ADCs, codec, LEDs and storage.

Work happens on branch `mutable-trio` (worktree `branches/mutable-trio`). Order: Warps, then Marbles, then Tides 2, each delivered on its own.

## Warps (meta-modulator)

**Read:** `warps.cc`, `dsp/parameters.h`, `dsp/modulator.h`, `cv_scaler.cc`.

**Engine:** `Modulator::Init(96000)`. The audio callback processes 60-frame blocks of 16-bit stereo:
1. `cv_scaler.DetectAudioNormalization(input)`
2. `cv_scaler.Read(parameters)`
3. `modulator.Process(input, output, 60)`

The line input gain is set to its maximum (16 Vpp). The rack runs at 48 kHz, so it needs the 2× bridge Carillon uses.

**Algorithms** (the Algorithm knob sweeps them, interpolating between neighbours):
1. Crossfade
2. Fold
3. Analog ring modulation
4. Digital ring modulation
5. XOR
6. Comparator
7. Spectral
8. Morph
9. Vocoder

**Easter egg:** a frequency shifter, `ProcessEasterEgg`, with `frequency_shift_pot`, `frequency_shift_cv` and `phase_shift`.

**Internal oscillator:** sine, triangle, saw, pulse or low-passed noise (`carrier_shape`; 0 means the external input). When the carrier input is unpatched, it is normalled in.

**CV laws** (`cv_scaler.cc`, the `BIND` macro). Pots are low-passed with coefficient 0.33×0.08 and CV with 0.08:
- **Level 1 and Level 2:** pot² × CV × 1.6. With the input unpatched, the drive is pot².
- **Algorithm:** the pot through `lut_pot_curve`, plus CV × 2, clamped to 0..1. Below 0.125 it is stretched: ×1.08 − 0.01.
- **Timbre:** pot plus CV × 2, clamped.
- **Frequency shift:** the shift CV is the inverted Algorithm CV × 2, clamped to ±1. The phase shift is the Algorithm pot plus that CV × 2.
- **Internal oscillator pitch:** 60 × Level 1 pot + 12. The Level 1 CV adds 1V/oct through calibration, slewed by 0.1 per block unless the jump exceeds 0.4. With the carrier unpatched, the note is the pot note + 24.

**Normalling.** The hardware finds unpatched inputs by writing a random probe bit and correlating the input with it (`normalization_detector_`). The rack knows which sockets are patched, so the host can set the normalised state directly. This is a documented host adaptation; the probe noise itself never reaches the audio.

**Still to read:** `dsp/modulator.cc` (the algorithms, the internal sample-rate conversion, the vocoder and the easter egg), `dsp/oscillator.cc`, `ui.cc` (oscillator shape button and easter-egg entry), `settings.cc` and `test/warps_test.cc`.

## Marbles (random sampler)

To read: `marbles.cc`, `cv_reader*`, `random/*` (t_generator for gates, x_y_generator for voltages, the quantizer, the lag processor), `ramp/*` (clock following), `ui.cc`, `settings.cc`, `test/marbles_test.cc`.

## Tides 2 (tidal modulator)

To read: `tides.cc`, `cv_reader*`, `poly_slope_generator.*`, `ramp_generator.h`, `ramp_shaper.h`, `ramp/*`, `ui.cc`, `settings.cc`, `test/tides_test.cc`.
