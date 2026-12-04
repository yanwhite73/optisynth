# Optisynth modular VST3

The first Apple silicon build plays one standalone rack per instrument track. Open the plug-in editor and choose **Open patch…** to load a saved `.optisynth` file. The initial sound is the factory VA oscillator and filter. The host supplies MIDI and the sequencer transport. A DAW project stores the rack graph, module settings, modulation assignments, sequence and sample references inside the plug-in state. Keep referenced personal WAV files available at their saved paths. Reopening a rack starts with fresh delay memories.

## Implementation

The plug-in constructs the same Runtime and Player as the standalone. Loading and validating a document, preparing its reachable modules, reading samples and publishing the replacement run outside the audio callback. Each instance owns its Player, rate converter, keys and clock. The callback consumes host MIDI at its block offsets, renders stereo at the host rate and sets the rack clock from tempo, meter, play state and quarter-note position. A discontinuity in the reported position triggers a seek. Each module retains its own traversal and random restart behaviour.

Open patch and host recall both read the standalone rack format. An invalid import retains the current sound. If host recall encounters an unavailable WAV in an otherwise valid document, the editor displays the error and the host can still save the original rack state. The plug-in resolves the bundled Optidrummer library inside its own bundle.

The bundle identifier is `com.yanwhite.optisynth.modular`, the manufacturer code is `Ywht`, and the plug-in code is `OsM1`. The VST3 processor class is `ABCDEF019182FAEB597768744F734D31`. Preserve this identity across updates so saved sessions can find their tracks.

## Build and qualification

Use the project workload launcher. Stage the factory drum resources with the existing standalone resource workflow. A worktree may point `OPTISYNTH_DRUM_RESOURCES` at the main checkout's already-staged `build/optidrummer-bundle/Optidrummer` directory.

```sh
python3 tools/build_modular_vst3.py
python3 tools/build_modular_vst3.py --host
build/modular-vst3/Release/OptisynthHostCheck build/modular-vst3/Release/Optisynth.vst3 patches/pattern-study.optisynth
```

On 4 December the offline JUCE host scanned the actual signed arm64 bundle, delivered MIDI with an intra-block onset, opened two independent racks, imported the older Pattern study, rejected malformed state and recalled the saved graph in a fresh instance. Sequenced stereo output matched sample for sample at 44.1, 48 and 96 kHz. A four-step test with only step three enabled checked tempo, a mid-song jump and a loop back to rest. Separate fixtures checked missing-file state preservation and playback with a bundled drum recording. The shared modular suite passed 923 checks. The [host check receipt](../../build/reviews/modular-vst3-0.1.0/host-check.txt) records the local artifact and results.

Next integration work includes multi files and mixer recall, the rack editor, stable host automation controls and host-specific transport and lifecycle testing. Ableton Live verification is performed by Yan. This build carries a local ad-hoc signature.
