# Spans · Mutable Instruments Stages

## Source and host boundary

Stages uses the gate jacks to decide how many independent instruments occupy its six columns. A patched gate starts a group extending right to the next patched gate. Each column to the left of the first patched gate runs independently. The first output of a group carries its contour or sequence. The other outputs expose the activity of individual segments, which lets one contour also trigger or articulate another voice. A looping Hold between two ramps provides key-held sustain. A Hold followed by stepped segments can advance through a set of unquantized values under clock control. [Original illustrated manual](https://pichenettes.github.io/mutable-instruments-documentation/modules/stages/manual/) · [Firmware history](https://pichenettes.github.io/mutable-instruments-documentation/modules/stages/firmware/)

The offline port uses the MIT-licensed segment generator and lookup tables from eurorack revision `f4cfa7697095a28d292bff758beb51deb49b5a86`. Its upstream desktop test links these with the Tides ramp extractor and stmlib units and random sources. The embedded main processes eight samples at 31,250 Hz, in column order. Follower outputs read the leading generator's segment index and phase from its shared block. Group membership depends on cable presence even while that gate is low. A separate note quantizer belongs to each column. [Firmware and test sources](https://github.com/pichenettes/eurorack/tree/f4cfa7697095a28d292bff758beb51deb49b5a86/stages)

The host adopts the numerical DSP and table dependencies. The host supplies gate flags and normalized controls in memory and gets six CV buffers back. The firmware's ADC, DAC, flash settings, UI, calibration and inter-module serial drivers stay outside the executable. It opens no audio, MIDI or network ports. No install is required. The audition option writes to the directory specified by the caller. Removing the test executable disables it. A wrong grouping, gate-edge or sample-clock assumption changes articulation and timing, so the checks exercise actual output transitions.

## First working slice

The host reproduces one board at its native rate. It binds each slider plus CV and secondary knob to the corresponding segment, detects rising and falling gates, and preserves the state of unrelated groups when a cable moves. The primary input follows the calibrated firmware clamp. At the top of the secondary knob the host uses the highest representable float below one, keeping the original 512-entry slew table in bounds. The initial offline port adopted six Stages source files byte-for-byte. The rack adaptation below records the two files subsequently changed.

Run `make test-spans asan-spans` for the optimized and sanitized checks. `python3 -I tools/render_spans.py` then plays the verified CV traces through a simple oscillator and writes two WAVs. In **Held and released**, successive gates hold the same envelope for different lengths. In **Three-step lantern**, three clocked pitches repeat at 79 BPM in eighth notes. Columns five and six supply each note's attack and decay. The render also tests narrowing the loop to two steps. The audio files illustrate the control signals and use an external test tone.

## Rack module in 0.0.93

Spans is in **Add module → Modulation**. Each of the six columns has a slider, a secondary knob, a Ramp/Step/Hold selector, a loop marker, and its own Gate, CV and Out. The band above the sliders identifies the group boundaries. The green lamps use the segment generator’s own activity signals. Labels follow the patch, including Rate for a free LFO, Glide for a step and Direction for a clocked sequence. One loop marker repeats its segment. Two mark the start and end of a loop within that gate group.

The rack advances the firmware 125 native samples per 192 host samples, processes eight native frames at a time and interpolates the six outputs. A brief high or low between native ticks is retained. One rack CV unit is 5 V and a full-scale slider spans 8 V. This is a floating-point interface to the digital generator. Analogue gain tolerances, ADC noise and DAC clipping have not been characterized against a physical unit. Each instance owns the firmware random state shared by its six columns. The pinned source and adapted hashes are in the provenance manifest. Multiple boards can be patched separately in the rack. The hardware expander chain and alternate oscillator modes are outside this version.

### Factory patches

- **Spans / Held and released** plays a 69 BPM string phrase. Gate 3 starts a four-stage bow envelope. Ramp 3 attacks, Ramp 4 decays, the loop on Hold 5 sustains and Ramp 6 releases. Column 1 is independent and slowly modulates the string tone. Try lengthening Release while the short notes answer the held ones.
- **Spans / Three-step lantern** uses a 79 BPM gated eighth-note pattern with rests. Gate 1 advances three pitches, while Gate 5 starts an independent attack/decay contour. The second echo falls on a dotted eighth. Change Third pitch, then Decay, to hear the two groups separately.

Both entries store their Performance score and open with the relevant Spans controls on the synth panel. Press **Play seq** to audition. Qualification compares 16 seconds of stereo from each factory entry with the same patch saved and reopened. The focused rack checks compare the envelope to the native board, advance the pitch loop with one-host-sample pulses, check callback splitting and allocation, and exercise independent random sequences.

## Editing a segment in 0.0.94

Follow a numbered column from its mode menu down through the fader, secondary knob and loop marker to its three sockets. The segment number lights during playback. A band spans every column controlled by the same gate. A free Ramp with Loop off outputs zero, so its column offers two ways to activate it. Enabling Loop turns it into an LFO. Patching its Gate starts a gate-controlled group.

In **Held and released**, Gate 3 drives the attack through release. Sustain sets the level while the gate is held. The firmware skips the Hold timer in this configuration, so the panel shows *Held by gate* in the knob position. Changing the type or loop markers updates the labels and available controls. The preset's timing values remain normalized to the firmware range.
