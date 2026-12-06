# Diagnostic listening patches

Open **Browse**, search for **Diagnostic**, and load 01 through 06 in order. Turn off **Keep the current sequence when loading**, use the saved 120 BPM and start **Play seq**. Each patch contains its own score and needs no MIDI input or samples. Use stereo speakers or headphones for 04–06. Each example runs for eight seconds in the [listening folder](../../build/auditions/Diagnostic%20patches/).

| Preset | What to listen for | A useful check |
| --- | --- | --- |
| 01 · Anchor | One continuous, centred A3 at 220 Hz. | Raise the lower oscillator by 12 semitones. Both channels should rise to A4. |
| 02 · Four steps | A3, C4, E4, C4. The line repeats every second without gaps. | Follow four columns in Probability. Each has exactly one possible pitch. |
| 03 · Space between notes | The same phrase breaks into four separate plucks. Each has an 80 ms gate and a short release. | Lengthen the ADSR release. The gaps should start to fill while the pitches hold. |
| 04 · Separate the voices | Low plucks on the left, an octave higher on the right, struck together. | Turn the upper oscillator level to zero. The left phrase should continue alone. Both VCAs use the same envelope. |
| 05 · Offbeat answer | The left calls and the right answers halfway to the next note. | Set both delay times from 125 to 250 ms. The high answer moves onto the following low note. Feedback starts at zero. |
| 06 · Breathing answer | The offbeat high answer grows bright, then recedes, over four seconds. The left keeps its level. | Bypass the LFO assignment on the filter cutoff to hold the answer at a fixed brightness. Unplug the final right cable to isolate the original melody. |

## What establishes the baseline

The installed Optisynth renders each saved patch through its offline audio path. The checker measures pitch on both channels for all 32 steps, decay into rests, continuity of the left channel, right echo onset, and the four-second sweep. It also renders the last patch with the movement bypassed and with the right return disconnected. The measured echo was 125.00 ms. The filter changed the right A's level by 24.4 dB across the cycle. [Audio checks](../../tools/check_diagnostic_patches.py) · [Results](../../build/logs/diagnostics-313-check.log)

Two independently constructed WAVs give you listening comparisons.

- **Four steps** plays the score at concert pitch using a sine table from the installed VCV Audible Instruments binary and an independent oscillator. After aligning phase separately per note, the largest RMS waveform error over the settled portions of all 32 Optisynth notes was 0.0205%. [Optisynth](../../build/auditions/Diagnostic%20patches/Diagnostic%2002%20-%20Four%20steps.wav) · [Table reference](../../build/auditions/Diagnostic%20patches/VCV%20table%20reference%20-%20Four%20steps.wav)
- **Breathing answer** builds both voices from the written score, a linear envelope, an ideal two-pole low-pass magnitude response, and a 125 ms shift on the upper voice. Compare the stereo placement, rests and four-second movement. The largest settled-note level difference across both channels was 0.19 dB. Transient shape and filter phase can differ. [Optisynth](../../build/auditions/Diagnostic%20patches/Diagnostic%2006%20-%20Breathing%20answer.wav) · [Score reference](../../build/auditions/Diagnostic%20patches/Score%20reference%20-%20Breathing%20answer.wav)

## VCV Rack companion patches

Two Rack 2 patches implement the first two stages with **Fundamental VCO**, **Scope** and **Audio 2**. Select your normal output in Audio 2 if needed and match listening levels by ear. The VCO is three semitones below C4. Four steps adds **SEQ 3** running at four steps per second and sends 0, 0.25, 7/12 and 0.25 V to V/OCT. The archives and saved wiring were checked against the local Rack 2 format and installed module manifest. A live Rack playback comparison is still unverified. [Anchor.vcv](../../patches/diagnostics/vcv/01%20-%20Anchor.vcv) · [Four steps.vcv](../../patches/diagnostics/vcv/02%20-%20Four%20steps.vcv) · [VCV module manual](https://vcvrack.com/Free) · [VCO controls](https://github.com/VCVRack/Fundamental/blob/v2/src/VCO.cpp) · [SEQ 3 controls](https://github.com/VCVRack/Fundamental/blob/v2/src/SEQ3.cpp)

The compiled comparison reads the two arm64 binaries on disk. It locates the Plaits modal voice renderer, Rings reverb processor and Elements mallet exciter in both builds. Their symbol names identify routines; the waveform comparison uses the numerical tables. VCV Audible Instruments 2.0.0 contains 1,281 Plaits sine values including the guard region, and Optisynth 0.0.101 contains 641. Every second VCV value matches the corresponding Optisynth value exactly. Rings and Elements have matching sine tables of 5,121 and 4,097 entries respectively. These checks cover the shared waveform data. Complete module response, parameter mappings and a recording from the VCV host require separate comparisons. [Comparison script](../../tools/compare_vcv_diagnostics.py) · [Binary hashes and results](../../build/logs/diagnostics-314-vcv.log)

From the repository root, run `python3 tools/check_diagnostic_patches.py` and then `python3 tools/compare_vcv_diagnostics.py` through the workspace workload launcher. Both use NumPy. The second needs the installed arm64 macOS devices and Xcode command-line tools. Preset sources are in [patches/diagnostics](../../patches/diagnostics/).
