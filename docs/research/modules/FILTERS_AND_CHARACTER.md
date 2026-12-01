# Open-source and modelled filters, and the harsh top end (request 217)

Yan, 1 December 2026: "also what can you find about open source / modelled filters. The overall character of the synth can be a bit harsh and sterile, especially upper frequencies".

This document records research and measurements. Nothing here has been implemented yet. Licence classes follow `docs/project/LICENSING.md`: MIT, BSD and similar code may be adopted after review; GPL and LGPL code is study only.

## 1. What the measurements show

The probe is `build/studies/character-217/probe.cpp`, and its output is `measurements.txt` in the same folder. It renders offline at 48 kHz and takes a 32768-point Hann FFT. Aliasing is the energy away from the harmonic series (each harmonic tracked from its measured peak), relative to the harmonic energy. An ideal additive saw measures about −50 dB with this method, which is the method's floor.

| Saw at MIDI | 48 (C3) | 72 (C5) | 84 (C6) | 96 (C7) | 103 (G7) |
|---|---|---|---|---|---|
| Ideal additive saw (floor) | −49.9 | −51.1 | −49.2 | −51.6 | −51.6 |
| Analog VCO | −40.3 | −34.4 | −31.0 | −28.4 | −25.8 |
| VA oscillator (Plaits) | −40.3 | −34.4 | −31.0 | −28.4 | −25.8 |

- **Oscillator aliasing is the clearest measurable cause.** Both saws use two-point polyBLEP correction. Their inharmonic energy is 10 dB above the floor at C3 and 25 dB above it at G7. Aliased partials fold back below the note and do not follow its harmonic series. This is the classic "harsh, digital" top. The pulse waveforms could not be measured reliably with this method; it needs a version that tracks only odd harmonics.
- **The filter's oversampling setting makes no difference here.** A saw at C6 into the OB filter at full drive measures −28.6, −28.4 and −28.4 dB at 1×, 2× and 4×, the same as the oscillator alone. The aliasing arrives with the input, before the filter.
- **Spectral balance varies widely between pads.** For the four analog pads (chord C3 E3 G3 C4), the energy above 4 kHz is −38, −24, −14 and −37 dB relative to the total, and the spectral centroids are 583, 529, 1994 and 299 Hz. Pad 2 is far brighter than the others. Brightness alone is not harshness, but it exposes the aliasing.
- **Not yet measured:**
  - the inherited reverb, chorus and delay (digital algorithms with no analog high-frequency losses);
  - the master limiter, whose gain changes sample by sample;
  - the sample player's linear interpolation;
  - Weft, Halo, Aether and Spectral.

## 2. Filter models available to study or adopt

**Literature (implement in our own words):**
- Vadim Zavalishin, [*The Art of VA Filter Design*](https://www.native-instruments.com/fileadmin/ni_media/downloads/pdf/VAFilterDesign_2.1.0.pdf). It is free to copy in full, and later revisions are discussed on [KVR](https://www.kvraudio.com/forum/viewtopic.php?p=4930548). It covers the topology-preserving transform (zero-delay feedback), ladder, SVF and diode structures, and nonlinear zero-delay feedback. The OB filter already uses this method.
- Parker, Zavalishin and Le Bivic, DAFx 2016, "Reducing the aliasing of nonlinear waveshaping using continuous-time convolution". This introduced antiderivative antialiasing (ADAA). It was extended to higher orders by Bilbao, Esqueda, Parker and Välimäki (IEEE SPL 2017), and to stateful systems by Holters (DAFx 2019). There is an accessible notebook by [J. Chowdhury](https://ccrma.stanford.edu/~jatin/Notebooks/adaa.html). ADAA reduces the aliasing of saturators without heavy oversampling, at the cost of a slight low-pass effect.
- Huovilainen (2004), and Stilson and Smith (1996), on nonlinear and digital Moog ladders. They are known references; the papers were not retrieved in this pass.

**Code that may be adopted after review:**
- [Faust `vaeffects.lib`](https://faustlibraries.grame.fr/libs/vaeffects/) (`ve.` prefix): Moog VCF variants, a four-pole ladder and others. The `moog_vcf` functions declare an "MIT-style STK-4.3" licence ([Debian copy](https://sources.debian.org/src/faust/2.30.5~ds0-2/libraries/vaeffects.lib)). Faust licenses each function separately, so every function has to be checked; the Korg 35, Oberheim and diode-ladder licences were not confirmed.
- [MoogLadders](https://awesome.ecosyste.ms/projects/github.com%2Fddiakopoulos%2Fmoogladders) (ddiakopoulos): a collection of ladder implementations, Unlicense at the repository level. Its README has a per-implementation licence table, not yet read; some implementations are copyright-only.
- [Airwindows](https://www.airwindows.com) (MIT, already listed as adoptable): console, tape and density processors aimed at exactly the "sterile digital" complaint. A first-party effect could adopt one after review.
- [chowdsp_utils](https://ccrma.stanford.edu/~jatin/chowdsp/chowdsp_utils/namespacechowdsp.html): a generalised SVF (Werner and McClellan) among other filters. Licensing is reported inconsistently (per-module BSD in one index, GPLv3 in a mirror), so it must be verified upstream first.
- An ADAA reference implementation is listed as BSD ([audiovention/ADAA](https://github.com/audiovention/ADAA)); this is unverified.
- The Mutable `stmlib` SVF is MIT and already in the tree.

**Study only (GPL-3):**
- Surge XT's filter collection (Oberheim-style 2 and 4 pole, K35, diode and vintage ladders, with cutoff and resonance warps).
- Vital, OB-Xf, Odin 2, and VCV Fundamental's VCF.

These are useful for listening comparisons and for understanding design choices. Their code must not be copied.

## 3. Proposed work, in order of evidence

1. **Oscillator anti-aliasing.** Replace the analog VCO's two-point polyBLEP with a higher-order band-limited method, or run the oscillator core at 2× with a good decimator. Target: inharmonic energy at or below −55 dB up to C7 on this probe, with the before and after kept as auditions. The Plaits-derived oscillators are vendored unchanged, so for them the options are host-side oversampling, or leaving them faithful and documenting the difference.
2. **ADAA on the saturators.** Apply it to the OB filter's input clipper and drive, and measure with a sine at high drive.
3. **A modelled filter family from the literature.** First-party transistor and diode ladders and an MS-20-style Korg 35, solved with zero-delay feedback. Faust's MIT-style `moog_vcf` can serve as a test reference.
4. **An optional analog output character per voice.** This would combine gentle ADAA saturation, a mild high-frequency roll-off in the 12–16 kHz region, and small component tolerances. It could be either a first-party "console" module or an adopted Airwindows processor.
5. **Listening.** Make before-and-after renders of the same factory and favourite patches in `build/auditions/`, and ask Yan which patches feel harshest, so the measurements target them.

**Question for Yan:** which patches or modules sound harshest to you? Measuring those first will show whether aliasing is the main cause or whether the effects and the output stage also contribute.
