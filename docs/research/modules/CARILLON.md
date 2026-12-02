# Carillon

Carillon is module programme item 6 (request 245). It runs the firmware of the 4ms Spectral Multiband Resonator, version 5.1.1, in the rack. The module has its own name and a panel drawn by us; the 4ms name does not appear in the app.

Sources:
- [Firmware at commit `79bc953`](https://github.com/4ms/SMR/tree/79bc953bb4b9cf47614d317b4ba9fc9f615c43ea) (v5.1.1). Software MIT; hardware CC BY-NC-SA 4.0, not used.
- [User manual 1.1.1](https://4mscompany.com/SMR/manual/SMR-manual-1.1.1.pdf) (firmware v5, February 2017) and [v5 update notes](https://4mscompany.com/SMR/manual/SMR-v5-updates.pdf).
- Schematic `hardware/smrf-v1.0.1b.sch` in the same repository.

The study copies are in `build/studies/smr-245/` of the main checkout.

## What the module is

Six resonant band-pass channels. Each channel's frequency is a note on a ring of 20 positions. A scale is a set of 20 notes, and a bank holds 11 scales. Notes move as follows:
- **Rotation:** the channels step around the ring. Steps are queued, and each step crossfades at the Morph rate.
- **Spread:** sets the gap between channels, anchored on channel 3.
- **Morph:** sets the crossfade time for rotation, spread and scale changes.

The other controls:
- **Locks:** a locked channel holds its note, scale, bank and nudge.
- **Q-lock:** holds that channel's resonance.
- **Forbidden notes:** blocked ring positions.
- **Res (Q):** in the default two-pass mode it runs from band-pass to resonator by about halfway, then crossfades in a second resonator in series.

Audio routing:
- **Inputs:** the odds input feeds channels 1/3/5, and the evens input feeds 2/4/6. The evens input is normalled to the odds input, and the odds input to an internal noise source.
- **Outputs:** each output jack carries one group of three channels. With one jack unpatched, the other carries all six.
- **Mix:** each channel's slider attenuates its Level CV jack, and an unpatched jack is read at full level.

Six Env Out jacks carry one of:
- fast or slow envelope followers;
- a trigger, when a channel crosses a threshold;
- 1 V/oct pitch (v5), with optional glide.

## Mechanism

**Audio core.** The firmware runs at 96 kHz in 16-sample blocks (`filter.c`: `process_audio_block`).
- **One-pass filter:** a resonator from Max Mathews and Julius O. Smith. `c0` sets decay from the Q value, `c1 = 2πf/96000` comes from the scale table, and `c2` is an amplitude correction.
- **Two-pass:** two of these resonators in series. The first reaches full Q at noon on Res. The second fades in from Q 3900/4095, gain-matched by `twopass_calibration[]`.
- **BpRe:** a third type that interpolates stored low-Q and high-Q biquads.

The arithmetic works on the codec's integers held in floats. A channel's output during a morph blends its source and destination filters.

**Control rates.** Each firmware routine runs at its own hardware rate:

| Routine | Firmware source | Rate in the port |
| --- | --- | --- |
| Morph position | `update_morph()` | every sample |
| Q reading | `param_read_q()` | every audio block |
| Frequency and motion | `param_read_freq()`, `update_motion()` | TIM10: 168 MHz / 8196 = 20 498 Hz |
| Envelope outputs | `update_ENVOUT_PWM()` | TIM9: 168 MHz / 30 001 = 5 600 Hz |
| Switches, spread, lock jacks, Rotate CV, Scale CV | main loop | once per audio block |

The main loop's rate is not fixed on the hardware. The port fixes it so that renders repeat exactly.

**Analogue stages**, from the schematic and the WM8731 data sheet. The rack convention is 1.0 = 5 V.
- **Input:**
  - A buffer feeds an inverting amplifier with a gain of −0.1, AC-coupled into the codec.
  - The codec's line input is set to −6 dB, giving a full scale of 2 V rms at the codec, which is 28.3 V peak at the jack.
  - The buffer clips at about ±10.5 V.
  - The codec's ADC high-pass filter is enabled.
- **Output:**
  - The DAC's full scale is 1 V rms, and an inverting ×10 amplifier on ±12 V follows it. The output clips at about ±10.5 V, before digital full scale.
  - The output is AC-coupled.
  - The codec's 48 kHz de-emphasis is enabled. Because the codec runs at 96 kHz, the shelf sits an octave higher. It is modelled as the standard 50/15 µs shelf designed for 48 kHz and run at 96 kHz.
- **Normalling:**
  - The evens OUT jack sums both amplifiers through 1 kΩ when the odds OUT jack is unpatched, so it carries their average.
  - The odds IN jack is normalled to the STM32 DAC's noise generator. That is a 12-bit LFSR (X¹² + X⁶ + X⁴ + X + 1, seed 0xAAA), stepped by TIM6 at 84 MHz / 16 385 = 5 126.6 Hz, giving 0 to 3.3 V.
- **Mixing:** the firmware sums the channels into an `int32` buffer. The ARM float-to-integer conversion saturates, so the port saturates as well.
- **Channel order:** the code and schematic route channels 2/4/6 to the evens OUT jack, which is the mono output. The manual's routing paragraph says channels 1/3/5. The port follows the code; this rests on the codec's left I²S slot coming first.

**Rate bridge.** The rack runs at 48 kHz. It upsamples by 2 into the 96 kHz core and downsamples back, using the stmlib converters already in the project. One firmware block of 16 samples is 8 rack samples.

## Controls in the rack

**Panel.** It follows the hardware's arrangement:
- **Top:** two Freq Nudge knobs at the corners, the Rotate knob in the centre, and Spread, Morph and Res (Q) around it.
- **Middle:** six level sliders with Lock buttons.
- **Bottom:** the sockets.

**Turning gestures into controls.** The hardware reaches several features by holding buttons while turning knobs. The rack gives them controls of their own, and the firmware state behind them is unchanged:

| Hardware gesture | Rack control | State it writes |
| --- | --- | --- |
| ROTATE knob clicks | Rotate ◀ ▶ buttons, plus the trigger jacks | `rotate_up()` / `rotate_down()` |
| Push and turn (scale mode) | Scale − / + | `change_scale_up()` / `change_scale_down()` |
| Hold and turn (bank) | Bank menu (20 banks) | `scale_bank[i]` for unlocked channels |
| Lock and Freq Nudge (transpose) | Transpose −6 to +6, per channel | `coarse_adj[i]` |
| Lock and turn Res | Q-lock switch and Q value, per channel | `q_locked[i]`, `qval_goal[i]` |
| Lock and tap ROTATE (forbid) | Forbid button per channel (the channel's current note), Clear forbidden | `freqblock`, at most 14 |
| ROTATE while flipping to Fast | Env mode menu: Fast, Trigger, Slow, 1V/oct | `env_track_mode` |
| System-mode filter toggle | Filter menu: Two-pass, One-pass, BpRe | `filter_mode`, `filter_type` |

The knob gestures are replaced by these direct controls. The hardware's pickup behaviour (a shared knob waits until it passes a channel's stored value) exists because one knob serves several channels, so it is not reproduced. Freq Nudge applies to the unlocked channels its 135|1 or 246|6 switch selects, as the firmware does once a knob is picked up.

**Not ported:** the LED ring (the panel draws the same ring from the channel state), colour schemes, settings slots and flash (presets store this), the custom scale editor (the user bank keeps the firmware defaults), tracking calibration (factory values), the audio bootloader, and the slider clip lights.

## Success criteria and what failure means

1. **Port against firmware.** `tools/compare_smr_firmware.py` compiles the pinned C sources:
   - **Sources:** `filter.c`, `rotation.c`, `params.c`, `envout_pwm.c`, `lpf.c` and `audio_util.c`, with hardware registers replaced by plain variables.
   - **Compiler:** GCC 15 with `-fsingle-precision-constant -ffp-contract=off`.
   - **Scenarios:** noise; impulses; rotation queues; spread; morph; Rotate CV and Scale CV; scale rotation; locks and lock jacks; Q-lock; transposition; Freq jacks; forbidden notes; one-pass; BpRe; and every Env Out mode.
   - **Pass:** the codec output bytes and Env Out values are identical to the port's. **Failure** means the port differs from the firmware and must be fixed.
2. **No allocation** on the audio thread, under the allocation guard and the sanitizers.
3. **CPU** measured for six channels morphing, in two-pass mode.
4. **Host levels.**
   - A 5 V, 440 Hz sine on the odds input, through a channel tuned to 440 Hz at Q 0, gives a stable output.
   - That output is compared with the gain the schematic predicts.
   - The noise normal is audible with nothing patched.
   - Latency is reported.
5. **Panel.** Native captures at the standard knob sizes, with every control placed apart and every socket visible.
6. **Demonstration.**
   - A factory patch plays Optidrummer triggers into the inputs and strikes chords, as in the manual's percussion patch, with Morph-paced rotation.
   - A second patch shows the noise drone chord.
   - Both are rendered for listening.

**Limits.**
- **Lowest bits.** The firmware is built with `-Ofast`, which lets GCC fuse multiply-adds and reorder floating-point work on the Cortex-M4. The comparison proves the port matches the C source under strict single-precision rules, not the hardware's lowest bits.
- **Analogue stages.** They are modelled from the schematic and data sheet, not measured.
- **Hardware recordings.** None are available to compare against ([REFERENCE_RECORDINGS.md](REFERENCE_RECORDINGS.md)).

## Uncertainties

- **Input full scale.** The −6 dB line-input setting gives 28.3 V peak at the jack. The manual's clip figure (±9.6 V) instead fits a 0 dB setting. The port follows the code. This changes absolute thresholds (Trigger mode, envelope levels) by 6 dB if wrong.
- **Output channel order** depends on the I²S slot order (see above).
- **Op-amp clip level** is a typical TL082 swing on ±12 V, not measured.

## Progress (2 December 2026)

**Done on branch `smr-resonator`:**
- **Importer.** `tools/import_smr_firmware.py` copies the tables and licence unchanged into `third_party/4ms/smr/`, with SHA-256 checksums in `PROVENANCE.json`. It also generates the adapted fragments `smr_*.inc` under the six rules written in the tool.
- **Tables check.** All 60 tables read identically under GCC with `-fsingle-precision-constant` and under clang's double-then-float rounding.
- **Port.** `src/modular/carillon_firmware.h` hosts the fragments as members of `optisynth::smr::Core`, with the block schedule and the gesture replacements. `src/modular/carillon_tables.cpp` holds the tables. The port compiles without warnings and runs: six channels on notes 5–10 and envelopes following.
- **Comparator.** `tools/compare_smr_firmware.py` builds the pristine upstream files with GCC 15 and stub hardware headers. It runs seven scenarios through both programs and compares every output word and Env Out value. The scenarios are a noise drone, struck chords, CV sequencing, locks and tuning, filter types, Env Out modes, and clipping.

**Correction.** The full disk was caused by this work, not by macOS.
- **What happened:** the comparator's scripts ended with `end 3600`, without a block number, so neither driver ever stopped. The launcher ended the Python script, but the reference program kept running and wrote about 48 GB of `noise-drone.reference` output into four temporary folders. One reached 37 GB.
- **How it was found:** Yan traced it. The folders were removed, and the disk went from 2.3 to 51 GiB free.
- **Cost:** the earlier deletion of 5.5 GB of review renders was approved on the wrong diagnosis.
- **Prevention:** the tool now checks every script ends properly and caps each driver at 4000 blocks (0.6 MB). It also kills the driver's whole process group if output passes that cap or 60 seconds elapse. See ENGINEERING_LOG, 2 December.

**Comparison passed.** All seven scenarios are identical between the port and the pristine firmware, about 4 MB of output in 5 seconds:
- **Scenarios:** noise drone, struck chords, CV sequencing, locks and tuning, filter types, Env Out modes and clipping.
- **Coverage:** 21 000 blocks, with every codec output word and every Env Out value compared.
- **Combined SHA-256:** `8d4075b6c8f76ab92fc33ea1a03fd842d11dd5516d1feaf4f60c50d0430e9081`.

**One firmware defect handled by the host.** BpRe has no tables for the custom bank. The firmware's fallback covers only an empty bank slot (0xFF), so with bank 20 selected it reads past the 231-entry custom table, which is undefined behaviour. Carillon switches to the Max-Q filter in that case, the firmware's own fallback for banks without BpRe tables. The comparison scenario moves to a normal bank before choosing BpRe.

**Delivered in 0.0.76** (executable `cd37661db86f…`). The delivery includes:
- **The rack module:** `src/modular/carillon.h`.
- **The panel:** `app/Panel.h`, with `CarillonRing` and lit buttons.
- **Factory patches 62 and 63:** each trimmed to 0.030 rms.
- **Roll exclusions:** the forbidden mask, stored Q values and side switches are left out of rolls.
- **Checks:** `tests/carillon_checks.h`, and `carillonChecks` in the native suite.

Two more notes:
- **Socket names:** the Freq and Lock sockets are `freq135`, `freq246`, `lock135` and `lock246`, after the hardware's side switches.
- **Rule 7:** a seventh import rule replaces a negative left shift in the codec conversion, which the sanitizers flagged. The comparison hash is unchanged.

**Open:**
- Listening and use by Yan.
- Any comparison with hardware recordings.
- The custom-scale editor and colour schemes.
