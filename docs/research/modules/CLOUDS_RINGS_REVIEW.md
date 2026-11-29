# Halo and Cumulus branch review

27 November 2026, request 157. Reviewed `clouds-rings` at `1f562b0`, including a snapshot of the working changes to `app/PatchIO.h` and `app/RackEditor.h`. The installed standalone was 0.0.38. Tests below used the 48 kHz rack runtime in an isolated checkout. The UI and musical quality of the draft preset were outside the listening evidence collected here.

## Findings before delivery

1. **Cumulus can read past its pitch table at the top of the knob.** The ordinary suite accepts the expected +24 semitone result. AddressSanitizer reports a read immediately beyond `clouds::lut_quantized_pitch` in that same check. The wrapper passes the inclusive maximum to an interpolator that reads the following entry. The audio path uses the same function. Return the final table value at the endpoint and keep the existing full-scale test under sanitizers. See `src/modular/texture_clouds.cpp` lines 140 and 199.
2. **Both new rack tests ask the renderer to overrun their own buffers.** Each allocates 96,000 samples per channel and requests 512 frames on every call. The last call has room for 256. The first sanitizer run stops in the Halo test. Limiting the last call in both test fixtures, in the review copy only, let the suite reach the separate Cumulus pitch failure. This first failure belongs to the test caller. See `tests/physical_resonator_checks.h:150` and `tests/texture_clouds_checks.h:159`.
3. **A fresh Halo ignores a direct keyboard note from the rack.** With Halo as the sole output, its sympathetic-string model and no input cables, a host A3 at velocity 0.8 produced exactly zero on both channels. With a pattern sequencer cabled to Notes, the same model produced a 0.608 peak. The wrapper only accepts rack note triggers when it detects a Notes cable. Give the host note a path to the internal exciter while retaining the existing STRUM, pitch and audio-input behaviour. Cover both direct and cabled note paths. See `src/modular/physical_resonator.cpp:87`.
4. **Cumulus recalls Freeze on while the processor is recording.** Starting the rack with Freeze saved on gave a processor freeze meter of 0 after 480 samples. Switching it off and on gave 0 and 1 respectively. Initialisation restores the switch before firmware preparation clears it. The existing test creates the saved-on case but discards that render, then checks the external gate. Apply the saved switch after preparation and assert its effective state on recall. Preserving the recorded audio is a separate feature. See `src/modular/texture_clouds.cpp:50` and `tests/texture_clouds_checks.h:84`.
5. **A patch using just Halo’s Odd or Even jack loses part of the sound.** Rings mixes both halves into a single connected output and splits them when both are connected. Halo always sends one half to each mono jack. This can lose partials in mono or alternate ringing voices in polyphony. The combined stereo Out works around it. Verify one-jack and two-jack patches against the documented behaviour. See `src/modular/physical_resonator.cpp:89`. [Rings manual, controls and outputs](https://pichenettes.github.io/mutable-instruments-documentation/modules/rings/manual/#controls-inputs-and-outputs)

## What works and what was checked

Halo uses the Rings resonator and string-synth code. All 28 files under its vendored Rings directory matched the pinned upstream Git blobs byte for byte. Cumulus includes the Clouds granular, stretch, looping delay and spectral processors. Its four frozen-buffer storage slots are absent from the rack interface, which matters for pieces that depend on recalling a captured texture. [Upstream firmware revision](https://github.com/pichenettes/eurorack/tree/f4cfa7697095a28d292bff758beb51deb49b5a86) · [Clouds manual, saving and loading buffers](https://pichenettes.github.io/mutable-instruments-documentation/modules/clouds/manual/#saving-and-loading-buffers)

The optimised suite reported 552 passing checks. The two sanitizer runs stopped at the distinct errors above. The independent keyboard and Freeze probes used the same Runtime entry point as rack playback. Factory 42 in the draft does wire a 72 BPM sequence to Halo and feeds Halo’s stereo output into Cumulus. That wiring explains how the showcase can play while a newly added Halo is silent from the keyboard. Hardware A/B, native UI interaction and a listening judgement on factory 42 remain unverified by this review.

Local receipts are in `build/reviews/claude-157/probes.txt` and `build/logs/claude-review-157-{tests,sanitizer-clamped}.log`.

## Audition the draft preset

[Listen to Halo into Cumulus](../../../build/auditions/Halo%20into%20Cumulus.wav). This is the stereo render from Claude’s native check of factory preset 42 in the Texture category. It plays a 72 BPM sympathetic-string sequence through the granular processor and its reverb for 32 beats, followed by an eight-second tail. The prototype embeds this single combined example in the factory browser. At the time of review, installed version 0.0.38 predated both modules.

## 0.0.39 follow-up

The release addresses all five review findings. Halo plays a host note with its internal exciter when the pitch, strum and audio inputs are free. Patching a single Odd or Even jack yields the mono mix. Cumulus reapplies Freeze after buffer preparation, including when quality changes. Sanitizer qualification also exposed nonportable operations in the imported Clouds correlation, looping-delay and spectral FFT routines. Their local adaptations and upstream hashes are recorded in the provenance manifest.

Factory presets 42–44 cover the sequenced pairing and two direct keyboard instruments. The native panel checks load, serialize and recall the two keyboard examples, play two notes and measure their output and tails. The paired preset check renders 32 beats followed by eight seconds of decay. Frozen-buffer storage slots and hardware audio comparison remain open.

### The pulse in Halo / Open strings

Factory 43 contains one Halo in four-voice sympathetic-string mode. Each note excites a primary string that feeds a second string. The Rings code slowly moves the virtual pickup on the sympathetic string. Combining the pickup signals changes which harmonics reinforce or cancel during the decay. Position sets the amount of this internal movement, reaching zero at either end and its maximum halfway. To isolate it, play one note and compare the decay at the saved Position (0.27) with Position at 1. Structure changes the second string’s tuning. On repeated strikes, four-voice mode also sends alternating voices to the two stereo channels. The paired sequenced preset adds granular processing, so its wet output can pulse independently. See [the string voice](../../../third_party/mutable/rings/dsp/part.cc) and [the factory patch](../../../app/PatchIO.h).

### Feedback in Cumulus

Yan described the patch as “very nice and musical” and clarified that the transition into oscillation was a point of curiosity. The measurement used factory 44, Cumulus / Drifting repeats, on 0.0.39. The conversation did not explicitly identify the preset by name. Treat the feedback observation as a question about the sound.

The Clouds processor uses Feedback twice in its return path. At low levels with Freeze off, the multiplier before the rest of the loop is approximately 1.4 times Feedback squared. The filters, delay and soft clipping also affect the result. In the upper range, a band of frequencies can build over successive passes and then settle into a sustained tone. The knob position at which that happens depends on the patch. [Return path](../../../third_party/mutable/clouds/dsp/granular_processor.cc#L188)

In the offline test, a single A3 sounded for 150 ms with the factory settings, the same seed and no more notes. The stereo RMS in the window 18–19 seconds after the strike was below the −150 dBFS measurement floor at Feedback 0.50, −95 dBFS at 0.80 and −37 dBFS at 0.86. At 0.86 the window 9–10 seconds after the strike was −48 dBFS, showing the tail growing. The underlying sweep is in `build/studies/cumulus-feedback/original.csv`. The experiment left the factory patch and installed 0.0.39 executable intact.

### Optional feedback curve in 0.0.40

The **Gentler feedback** switch sits beside the factory panel controls and is also available on the Cumulus rack card. It defaults to off and travels with a saved patch. It changes how knob travel and Feedback CV drive the existing Clouds return. At 50% travel, the on setting sends approximately 0.65 to Clouds. At 90% it sends 0.82, then rises smoothly to the original maximum. Switching during a tail crossfades the two control values over 20 ms without resetting the delay buffer. The regeneration threshold still depends on the material and processing mode.

With the same single-note Drifting repeats test, the off setting matched all 23 rows of the 0.0.39 measurement at the recorded precision. At 50%, the 1–2 second tail window rose from −67.9 to −58.8 dBFS with the switch on. At 90%, the 18–19 second window fell from −24.9 to −72.9 dBFS. At maximum both measured −20.5 dBFS in that late window.
