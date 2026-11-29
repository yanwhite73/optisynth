# Twin loops

Twin loops hosts the audio engine from version 5 of the Dual Looping Delay. The existing Dual looping delay study has its own module ID and saved sounds. The audio software is MIT licensed. The panel uses Optisynth graphics. [4ms firmware and licensing](https://github.com/4ms/DLD/tree/dfc4295fc9ca71be6243217ab544c2ef71705e3b) · [Hardware manual](https://4mscompany.com/DLD/manual/DLD-manual-1.1-v5.pdf)

## Source and host boundary

The upstream README describes compiling and flashing an STM32 board, including calibration and a bootloader. The host builds the looping engine, compressor and constant equal-power table as part of Optisynth. The upstream bootloader, flashing tools, board drivers, binaries and artwork are excluded. The host gets audio and control buffers exclusively through the rack. Each prepared module owns its RAM and codec buffers. It has no MIDI, audio-device, network, file or flash access. Removing the module from the patch removes its processing. The software needs a C++17 compiler and the existing Optisynth project. A mistaken address conversion in the host adapter could corrupt loop memory. The adapter confines accesses to each channel’s buffer and is exercised under sanitizers.

The upstream codec interrupt calls the engine with four frames. Each frame contains a main input and return, plus main output and send. The default 16-bit memory mode provides 8,388,608 samples per side at 48 kHz. The original read/write-head trajectories, hold transitions, crossfades, reverse, internal mix, compressor, and DC blocker run on those same four-frame groups. Hardware SDRAM reads and writes become indexed host storage. ARM saturation instructions are expressed in C++. Power-on muting and converter offsets are omitted. The adapter should preserve sample order across any host buffer size. The musical check is a short articulated pattern through A while B captures a longer phrase. Compare independent return times before and after capturing, reversing and releasing B.

## Playing it

**Twin loops / Shuttle glass** is a four-bar plucked D-minor broken chord at 104 BPM. A answers in three eighths of a beat and B answers two beats later. After the second phrase starts, switch on **Hold B**. The right channel circles the captured audio while the left plays the new notes. **Reverse B** reads the capture backwards. **Window B** moves both loop endpoints through the recorded history in units of the held loop length. Releasing Hold lets the loop play through into recording. The factory sequence and its settings travel with the preset.

In the modular rack the two large Time knobs select 1, 1½ or 2 through 16 pings. Each Range switch applies ×⅛, ×1 or +16 beats. A patched Ping input measures successive rising edges. Otherwise the host tempo supplies the beat. Lock captures the current period independently on either channel. Feed controls the amount recorded. The dry part of Mix stays at its original level when Feed is lowered. The Feedback knob has the firmware's broad unity region near the top and rises to 110% at maximum. Mix and internal crossfades use the upstream lookup table.

A mono input on A also enters B until B is patched. Stereo In feeds left and right independently. The stereo Out keeps A and B separate. The A mono output includes B while the B mono output is unpatched. The two sends expose the wet heads. Each return is added to its own memory input. Hold and reverse jacks toggle on a rising edge. Time, feedback and feed accept modulation through their jacks or the rack modulation matrix.

## Scope and repeatability

The port uses the standard 16-bit, 48 kHz firmware path with default soft clipper, runaway DC filter, input auto-muting and the short crossfade. The codec adapter has four samples of latency. Recent loop audio lives in RAM for the running instance. Saving a preset stores the controls and patch. Hardware flash/calibration, alternate 24-bit storage, quantized mode changes, pre-loop insert firmware, end-anchor trimming, unquantized time, and the full power-up system menu have not been ported. The panel exposes Window and Lock directly. Ping accepts measured digital intervals and uses host tempo when unpatched. Clock outputs follow these sample periods. These differ from the hardware timer and ADC calibration behaviour. The rack's acyclic graph also limits external send-to-return feedback patching.

`tools/compare_dld_firmware.py <local-4ms-DLD-checkout>` builds an independent C reference from the pinned Git objects with desktop replacements for STM32 saturation and memory access. It compares the two complete codec output streams across independent regeneration, nonzero return input, tempo/length changes, hold, reverse, scroll and release. Both programs run on the same compiler with floating point contraction disabled. This is an offline digital comparison. Hardware and analogue converter recordings remain unmeasured.

## Verification

The direct reference comparison of two main outputs and two sends matched all 2,304,000 codec bytes (SHA-256 `905fb149010a4db6c530305953f58681f7e5533719d56e2dce0064214af49075`). It exposed a one-LSB fade difference when the original double constants were initially represented as floats. Keeping the firmware arithmetic precision removed the mismatch.

The module regression drives both voices from A alone, checks their distinct echo arrivals at 3,000 and 6,000 samples plus the four-frame adapter delay, and compares A sample for sample while B is held. An independent run splits the same hold/reverse events into seven-sample and 24-sample callbacks. The allocation guard covers both runs. The optimized two-channel processor took roughly 0.23% of one core for this test at 48 kHz.

Factory slot 50 **Twin loops / Shuttle glass** recalls a four-bar sequence and panel. An 18-second stereo render peaked at −13.2 dBFS on the left and −12.2 dBFS on the right. The native rack check draws the complete panel at five knob sizes, verifies all 18 controls have distinct positions and all jacks clear the controls. The reference and measurement refer to digital output. Listening comparisons with the physical module are outstanding.
