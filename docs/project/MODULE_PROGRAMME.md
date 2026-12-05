# Module programme: faithful reproductions of sophisticated modules

**This is a standing request.** Later requests add to it; they do not cancel it.
Every agent checks this list before choosing the next piece of work and records
progress here.

Yan has asked for this repeatedly:
- **17 November,** requests 8, 12 and 18: start with the Mutable modules, with
  interfaces like the originals.
- **22 November,** request 81: "just build clones of the make noise and 4ms or
  mutable devices".
- **23 November,** request 87: "we need much better clones or versions of modules".
- **24 November,** requests 96–98: "all of the important mutable and 4ms open source
  modules should get built, and especially complex delays and reverbs, we need at
  least one device as deep as starlab, sealegs, cosmic debris etc", and Make Noise
  too.
- **24 November,** request 115: deep modules like Mimeophon and Vhikk X, original
  layouts, and inputs and outputs that can be seen.
- **26 November,** request 136: "I have asked several times and it seems to get
  ignored".

Background:
- the evidence and licences are in
  [MODULE_FIDELITY_REVIEW.md](../research/modules/MODULE_FIDELITY_REVIEW.md);
- the prevention record is in [ENGINEERING_LOG.md](ENGINEERING_LOG.md), request 136;
- the available reference recordings, and what a hardware comparison needs, are in
  [REFERENCE_RECORDINGS.md](../research/modules/REFERENCE_RECORDINGS.md).

## What counts as done

- **DSP.** Use the original open-source DSP at a pinned revision, not a lookalike.
  For closed designs, build a model from the manual and label it that way.
- **Controls and patching.** Reproduce the original's whole control set: modes,
  inputs, outputs and the normalling between sockets.
- **Panel.** Follow the original's arrangement (large / medium / attenuverter, and
  sockets at the bottom), drawn by us and under our own name.
- **Checks.**
  - The module's DSP is compared offline with the upstream code's behaviour.
  - No allocation on the audio thread.
  - CPU is measured.
- **Demonstration.** At least one factory patch shows what the module is for.

## Order and status

| # | Module | Basis | Status |
| --- | --- | --- | --- |
| 1 | **Mala**: Beads granular / delay / reverb, with its panel | Mutable Beads source, MIT, unchanged | **Delivered in 0.0.36** (27 November). DSP, controls and panel done; offline, sanitizer and native checks pass; factory 40 "Seed rain" demonstrates it. Not compared with hardware recordings. [Design and checks](../research/modules/MALA.md) |
| 2 | Complete Plaits-derived macro oscillator, all models | Mutable Plaits source, MIT | **Weft** hosts the complete Plaits 1.2 voice: all 24 models, LPG, decay envelope, original panel, normalling and CV laws (request 167). Offline, sanitizer and native checks; factory 47 "Struck FM" and 48 "Model walk". Not compared with hardware; custom data uploads absent. [Design and checks](../research/modules/WEFT.md) |
| 3 | Rings-derived resonator, then Elements | Mutable source, MIT | **Delivered.** Halo hosts the Rings firmware (0.0.39). Aether hosts the Elements firmware in 0.0.41 (request 165): DSP, controls, panel, upstream comparison, sanitizer and native checks; factories 45–46 demonstrate it. Not compared with hardware recordings. [Design and checks](../research/modules/AETHER.md) |
| 4 | Clouds, all modes, including the Parasites modes | Mutable source / Parasites, MIT | Cumulus hosts all four original Clouds modes in 0.0.39. Prism tank uses the Parasites reverb. Full Parasites modes and frozen-buffer storage remain open. |
| 5 | Looping delay on the real 4ms DLD firmware | 4ms DLD source, MIT | Twin loops ports the v5 firmware audio core in 16-bit mode, with a separate module ID and factory 50 **Shuttle glass**. Board calibration, 24-bit mode and the complete system-settings menu remain open. [Controls and checks](../research/modules/TWIN_LOOPS.md) |
| 6 | 4ms Spectral Multiband Resonator; Ensemble Oscillator | 4ms source, MIT / BSD-2 | **Resonator delivered in 0.0.76 as Carillon** (request 245). It runs SMR v5.1.1 (`79bc953`), with per-instance state and a 96 kHz bridge. It matches the pristine firmware in all seven comparison scenarios. The panel has the ring, rotation, locks, Q-locks and forbidden notes; factory patches 62 and 63 demonstrate it. Analogue stages are modelled from the schematic, not measured. [Design and checks](../research/modules/CARILLON.md). **Ensemble Oscillator delivered in 0.0.80 as Murmur, with an FM voice section** (requests 253–254): the DSP unchanged, Control's laws, and factory patches 64–65; analogue output stage not modelled. [Design and checks](../research/modules/MURMUR.md). Item 6 is complete. |
| 7 | Repeater (was Mimeophon-style) | Open source only (request 267) | Yan has no access to the closed devices, so the manual-based model is dropped. A faithful port of the 4ms Tapographic Delay (MIT per file) takes its place. [Plan](../research/modules/REPEATER_AND_DEEP_SPACE.md#open-source-that-remains-4-december) |
| 8 | Deep delay / reverb (was StarLab / Sealegs / Erbe-Verb class) | Open source only (request 267) | A faithful Cloud Seed core port (MIT), plus selected Airwindows processors (MIT). The closed devices stay as listening references only. [Plan](../research/modules/REPEATER_AND_DEEP_SPACE.md#open-source-that-remains-4-december) |
| 9 | Vhikk X-inspired voice | Needs the manual or recordings | Waiting |
| 10 | **Optidrummer**, the drum machine (requests 224, 230): a separate voice for techno, ambient, downtempo, organic and tala drums, mixing samples, synthesis and modal modelling; generative and polyrhythmic sequencing aware of hi-hat patterns and delay lines; a modular FX section | Own design. References: Microtonic, Battery, modular drum systems, Yan's demos and the scanned techno book ([reference material](REFERENCE_MATERIAL.md)); existing drum modules, sequencers and the organic percussion study | Research and prototype design done (request 227): [design](../architecture/DRUM_MACHINE.md), [research](../research/instruments/DRUM_MACHINE_RESEARCH.md), [interface mockup](../ui/drum_machine/mockup.html). P0 built (request 229): engine in `src/drum/` with sample, synth, modal and mixed layers, sequencer, generators and returns; four listening kits. Request 230: named Optidrummer; organic first, then minimal psychedelic techno. Added evolving patterns (live Euclid, rotation, density swells), shifting sounds (drift, timbre sequences, step locks) and textures (scattered strikes, dust, swish, drip), with the Organic drift and Psychedelic 126 kits; renders in `build/auditions/optidrummer/`. Request 231: P1 built on branch `optidrummer-p1`: the `drum.machine` node with its editor, factory presets 55–60, bundled CC0 samples, and Sequencer and Drums header shortcuts (request 232). Delivered in 0.0.67 and present in 0.0.74. Next: [drum review and prioritised P2 work](OPTIDRUMMER_REVIEW_20261202.md) |
| 11 | Mutable STM32 modules: **Warps, Marbles and Tides 2 first** (request 268), then Stages, Braids, Frames, Peaks and Streams | Mutable source, MIT (STM32 projects) | **Twill** (Warps) delivered in 0.0.84: the firmware runs unchanged at 96 kHz behind a 2× bridge, with the cv_scaler laws, the internal oscillator, the vocoder and the hidden frequency shifter. **Agate** (Marbles) in 0.0.86 exposes the t, X and Y sections, six preset scales and independent clocks. Factory patches 70 and 71 demonstrate gates, pitch and slow modulation. The Tides 2 port **Estuary** in 0.0.92 has three ranges, AD/cycling/AR, four output relationships, the external clock PLL and separate audio/CV jacks. Factory 72 and 73 demonstrate chord generation and phase-related modulation. **Spans** (Stages) in 0.0.93 has six gate-grouped columns, live segment indicators and factory 74–75 for a bowed envelope and a clocked pitch sequence. Braids is next in the Mutable queue. [Stages study](../research/modules/STAGES.md). Research and port notes: [WARPS_MARBLES_TIDES.md](../research/modules/WARPS_MARBLES_TIDES.md) **Skein** (Braids) in 0.0.98: all 47 models, the quantizer, the AD envelope, bit and rate reduction, and the menu settings as controls; factory 82–83 (request 299). Frames, Peaks and Streams remain. |
