# Macro oscillator (after Braids) — the Braids port · 5 December 2026

Shown in the rack as **Macro oscillator** with the origin line "after Braids" (request 306; first delivered as "Skein").

Request 299. Yan: "do braids".

Skein is our name for a faithful port of the Mutable Instruments Braids firmware: [pichenettes/eurorack](https://github.com/pichenettes/eurorack) `braids/`, MIT, pinned at `f4cfa76` like the other Mutable ports. The rack id is `osc.skein`, and the description credits "the open Braids design".

## Sources read

- **Main loop:** `braids.cc`, the timer interrupt and `RenderBlock`.
- **Settings:** `settings.h` (enums, the conversion laws and calibration) and `settings.cc` (factory data and menu tables).
- **Oscillators:** `macro_oscillator.h`, and `analog_oscillator` and `digital_oscillator` (interfaces and state).
- **Helpers:** `quantizer.h`, `quantizer_scales.h`, `envelope.h`, `signature_waveshaper.h` and `vco_jitter_source.h`.
- **Drivers:** `drivers/adc.h` and `drivers/internal_adc.h`.
- **UI and tests:** `ui.h` and `ui.cc` (calibration), and the desktop test and makefile.
- **Manual:** the [official manual](https://pichenettes.github.io/mutable-instruments-documentation/modules/braids/manual/).

## Mechanism (firmware)

**Timer interrupt (96 kHz, one sample per call):**
- writes one DAC sample;
- records the TRIG rising edge into a per-sample sync buffer;
- advances the 4-channel SPI ADC scan, three ticks per channel, so a full scan takes 12 samples.

On each completed scan, a detected trigger arms a delay of `(1 << TDLY) + 1` scans (0 gives 1). When the delay expires, `trigger_flag` is set.

**`RenderBlock` (24 samples):**
1. Update the AD envelope: attack and decay settings × 8.
2. Set the shape: META adds `48 × (FM code − offset) >> 11` to the selected model, clamped to the models META can reach.
3. Set Timbre and Colour: `code × 32768 >> 12`, plus `envelope × setting >> 5`.
4. Quantise the pitch with the root at `(60 + ROOT) << 7`.
5. Add FM when META is off; with TSRC AUTO, a change of half a semitone or more raises a trigger.
6. Add drift jitter, the internal ADC and `envelope × FM setting >> 7`; clamp to 0..16383; apply FLAT through `lut_vco_detune`; add the octave transposition.
7. On a trigger: `osc.Strike()` and restart the envelope.
8. Clear the sync buffer if any envelope routing is on (TRIG then only strikes), and render.
9. Per sample: hold for the RATE decimation, mask to BITS, apply the VCA gain smoothed by 1/16 per sample, and mix in the signature waveshaper by `SIGN² × 4095`.

## Host (rack) rules

**Rates and levels:**
- **Rate:** the firmware renders at its own 96 kHz in 24-sample blocks. stmlib's 2× FIR converter (as in Twill) brings it to the 48 kHz rack.
- **Output level (assumption):** int16 full scale is rack 1.0 (±5 V). The manual gives no output level ("loudness varies by model").

**TRIG and keyboard:**
- **TRIG:** a rising edge, with a Schmitt threshold of about 1 V, is the gate input's `raised()`, placed on the first of the two 96 kHz samples of that rack sample.
- **Keyboard notes:** as on Weft, notes stand in for a MIDI interface's V/OCT and TRIG when those sockets are unpatched, or when the notes input is patched.

**ADC codes.** The firmware sees 12-bit codes in which each knob and its CV are already summed in analogue circuitry. The host builds those codes:

| Channel | Host law | Source |
| --- | --- | --- |
| Timbre | (knob + Modulation attenuverter × CV / 5 V) × 4095 | Manual: TIMBRE and COLOR CVs span the knob over 0 to +5 V |
| Colour | (knob + CV / 5 V) × 4095 | Same |
| Pitch | 1638 + 408.5 × (V/OCT + Coarse + Fine), in volts | See below |
| FM | 2048 + FM attenuverter × CV × 409.6 per volt | Assumption, see below |

**Pitch.** 408.5 codes per volt follows from the factory `pitch_cv_scale` 15401: 12 × 128 × 4096 / 15401 codes per octave. `settings.h`'s FREE range centres its Coarse knob on code 1638 (MIDI 60).
- **Coarse:** ±4 octaves (manual: EXT and FREE).
- **Fine:** ±1 semitone (assumption: the manual gives no range).
- **Rack calibration:** `pitch_cv_offset` is set so that 0 V with Coarse at noon plays MIDI 60 in EXT, as in FREE. This matches Weft and the rack's 0 V = C4 convention.
- **Difference from the hardware:** the hardware's own calibration (1 V and 3 V, read as Mutable's C2 and C4) would put 0 V two octaves lower.

**FM (assumption):** the FM input is taken to span ±5 V over the 12-bit range. At full attenuverter, FM is 6 semitones per volt, and META moves ±48 models over ±5 V.

**Hardware replaced:**
- **Internal ADC:** reads 0 (`InternalAdc` disabled).
- **Signature seed:** the hardware's unique chip id is replaced by a hash of the node id, so each module has its own fixed imperfections.
- **Settings:** the menu settings are rack parameters. The display, encoder, marquee, brightness and calibration are not ported.

## Success criteria

- **Unchanged DSP:** every one of the 47 models renders finite audio.
- **Pitch:** 0 V at Coarse noon plays 261.6 Hz in EXT on a pitched model; +1 V doubles it.
- **TRIG:** strikes the plucked model; with all envelope routings off, TRIG also resets the phase.
- **Bit and rate reduction:** follow BITS and RATE.
- **Quantiser:** with a scale selected, pitches land on the scale.
- **Envelope:** the AD envelope with VCA on gates the output.
- **Host behaviour:** the output is independent of callback length, and the module renders without allocating.
- **App:** factory patches sound at about 0.03 rms; the card shows every control; native captures are inspected.

## Results (5 December)

**Offline** (`tests/skein_checks.h`, in the 943-check modular suite):
- **Models:** all 47 render finite audio without allocating, and none is silent when struck.
- **Cost:** the heaviest models cost 0.4 to 1.2% of one core per voice, depending on the run.
- **Pitch:** 0 V at Coarse noon measures 261.63 Hz, and +1 V gives 523.72 Hz. The 3 cents per octave comes from the firmware's 12-bit pitch ADC and integer arithmetic: 1 V is 408.5 codes, rounded to 409.
- **Quantizer:** Ionian moves 0.13 V to D.
- **Sample rate:** the 4 kHz setting images a C4 sine at 3738 Hz, 70.5 dB above the clean render.
- **Envelope and TRIG:** the AD envelope on the VCA gates the output; TRIG re-plucks the string.
- **Host behaviour:** the output is identical at callback lengths of 24 and 7.

**Selecting a model strikes it** (`MacroOscillator::set_shape` calls `Strike()` on any change, as at power-on). A physical model therefore sounds once when chosen.

**The Signature setting adds a DC offset.** The waveshaper's per-unit transfer curve includes a quadratic "skew" term (`signature_waveshaper.h`), so a unit with enough skew outputs a constant offset at any non-zero SIGN, even in silence. With this module's seed, SIGN 2 gives −0.134 (−0.67 V). This is firmware behaviour and is kept. The factory patches leave Signature off, because a voice mixer sums that offset from every voice.

**Undefined behaviour, rewritten without changing a bit.** The sanitizer flagged 19 sites in the vendored Braids sources and in `stmlib/utils/dsp.h`:
- **17 left shifts of negative values:** each becomes an unsigned shift of the same bits.
- **Overflowing products** (`Mix` for `uint16`, the four `Crossfade` variants, the ZLPF filter window and the particle-noise decay): each becomes an unsigned multiply converted back to signed.

The ARM firmware gets two's-complement results at every one of these sites; C++17 leaves them undefined. The rewrites live in `tools/vendor_mutable.py` (`ADAPTATIONS`), with source and adapted hashes in `PROVENANCE.json`. `stmlib/utils/dsp.h` is shared with Weft, Cumulus and Mala. Output hashes before and after the rewrite were identical: all 47 Skein models with Signature, Drift and Flatten on, all 24 Weft models, Cumulus and Mala. The sanitizer now reports only the two known easiglib conversions in Murmur.

**App** (native suite):
- **Card:** shows all 26 controls.
- **Factory patches:**
  - **82 Skein / Sync bass:** a Memory loom line on saw sync, with the AD envelope on Timbre and VCA.
  - **83 Skein / Crushed bells:** four-voice struck bells at 24 kHz and 8 bits, into reverb.
- **Levels:** both measure 0.030 rms after trimming.
