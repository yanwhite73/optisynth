# Sequencer references and code boundary

Pattern / Motion is a first-party implementation. The PER|FORMER manual and
MIT-licensed source study informed condition semantics and performance workflows;
no upstream firmware file or helper is compiled or linked. Its attribution and
licence remain in the research archive. See the source study for the incomplete
hardware-document retrieval and resulting decision not to adopt firmware code.

Existing Mutable DSP retains its per-file MIT notices and LICENSE-stmlib.
JUCE remains subject to its applicable licence; see LICENSING.md.

Prism tank adapts the MIT-licensed Clouds Parasites Oliverb and FX engine by
Emilie Gillet and the random oscillator by Matthias Puech. Source notices
are retained in third_party/mutable/clouds/dsp. The pinned revision, original
manual and desktop adaptations are recorded in [Space devices](../research/modules/SPACE_DEVICES.md).

Mala runs the MIT-licensed Beads DSP by Emilie Gillet, unchanged, with the stmlib
converters, filters and utilities it needs. Source notices are retained in
third_party/mutable/beads and third_party/mutable/stmlib. The input gain control
is a float port of Beads' gain_control.cc, credited in src/modular/granular_tape.cpp.
The pinned revision and host adaptations are recorded in [Mala](../research/modules/MALA.md).

Halo incorporates the MIT-licensed Rings firmware, and Cumulus incorporates the four original Clouds processing modes by Emilie Gillet. Source notices remain in `third_party/mutable/rings` and `third_party/mutable/clouds`. The pinned Eurorack revision is `f4cfa7697095a28d292bff758beb51deb49b5a86`. Optisynth's stmlib linear interpolation returns an exact table entry directly, including the final entry. The host also uses defined integer arithmetic for sample fractions and correlation, and pointer subtraction for reverse FFT indices. The original and local hashes for these adaptations are in `third_party/mutable/PROVENANCE.json`.

Aether incorporates the MIT-licensed Elements firmware by Emilie Gillet, at the same pinned revision. Source notices remain in `third_party/mutable/elements`. One adaptation saturates the easter egg FM oscillator's float-to-unsigned phase conversion, as the Cortex-M4 does in hardware; its original and local hashes are in `third_party/mutable/PROVENANCE.json`.

Weft runs the complete MIT-licensed Plaits firmware voice by Emilie Gillet (all 24 models of firmware 1.2), unchanged except for one defined-arithmetic adaptation: the six-operator FM's fast power-of-two helper shifts the same bits as an unsigned value instead of shifting a negative signed integer. Source notices remain in `third_party/mutable/plaits`. The original and local hashes are in `third_party/mutable/PROVENANCE.json`, and the host is described in [Weft](../research/modules/WEFT.md).

Twin loops incorporates the DLD v5 looping engine, compressor and equal-power table by Dan Green, with desktop adaptations. The licence is in `third_party/4ms/dld/LICENSE`. The firmware revision, hardware boundary and comparison procedure are documented in [Twin loops](../research/modules/TWIN_LOOPS.md).

Estuary incorporates Emilie Gillet’s MIT-licensed 2018 Tides slope generator, clock extractor, control smoother and tables at Eurorack revision `f4cfa7697095a28d292bff758beb51deb49b5a86`. Original notices remain in `third_party/mutable/tides2`. The generator dispatch table belongs to each rack instance so preparing a module cannot write a table another audio callback is reading. The original and adapted hashes are in `third_party/mutable/PROVENANCE.json`. [Host and comparison](../research/modules/WARPS_MARBLES_TIDES.md#estuary-host-contract)
