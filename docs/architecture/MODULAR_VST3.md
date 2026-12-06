# Optisynth modular VST3

The Apple silicon VST3 opens the same Panel, Modular and Flow views as the standalone. Each instrument track can play a single rack or a four-layer Multi. Use **Browse** for factory and personal presets, or **Import** inside the browser for a saved `.optisynth` file. Module knobs, sockets, the modulation matrix and sequencer editors operate on the track’s patch. The initial sound is the factory VA oscillator and filter. The host supplies MIDI and the sequencer transport. A DAW project stores the rack graph, module settings, modulation assignments, sequence and sample references inside the plug-in state. Keep referenced personal WAV files available at their saved paths. Reopening a rack starts with fresh delay memories.

The tempo field follows the host by default. Enable **Use patch tempo** beside it to run synced delays, sequencers and other rack-clock modules at the saved patch BPM. The field then accepts BPM edits. Save the patch to carry that choice to another track, or save the DAW project to recall it on this instance. Earlier patches default to host tempo. Play, stop and timeline navigation continue to come from the DAW. When the host supplies timeline samples or seconds, a seek in patch mode maps elapsed project time to the patch's beat grid. Delays patched to an external Ping still follow that signal.

The Favourites collection uses the standalone library’s existing one-, two- and three-star ratings. Opening Browse refreshes the ratings and library folders. The Multis tab lists saved four-layer instruments and their ratings in both formats. Hosted star edits are stored by preset ID, with the original rating, so older standalone builds can continue writing their preferences. The shared browser reads those edits on its next scan. Existing VST3-only ratings migrate on first use.

A knob’s movement marker follows its LFO while the host processes audio, including when the song transport is stopped. If the host suspends audio processing, the movement editor shows **Audio idle**.

**Matrix** in Modular view opens Cables and Movements inside the plug-in. **Sequencer** opens the first sequencer in the patch. Models with a dedicated editor open over the rack. Models such as Memory loom open their module controls in Focus view. The button is disabled for patches with no sequencer.

Use **Browse → Multis** for saved instruments or turn on **Multi** to build one on the current track. A–D select the layer to edit. **Mix** has each layer’s level, pan, mute, solo, keyboard routing and inserts. Saving the DAW project stores all layers, their mixer, the selected layer, Multi mode and tempo. Existing single-rack project states load into layer A.

## Implementation

The plug-in constructs the same Runtime and Player as the standalone. Loading and validating a document, preparing its reachable modules, reading samples and publishing the replacement run outside the audio callback. Each instance owns its Player, rate converter, keys and clock. The callback consumes host MIDI at its block offsets, renders stereo at the host rate and sets the rack clock from tempo, meter, play state and quarter-note position. A discontinuity in the reported position triggers a seek. Each module retains its own traversal and random restart behaviour.

Browser import and host recall both read the standalone rack format. An invalid import retains the current sound. If host recall encounters an unavailable WAV in an otherwise valid document, the editor displays the error and the host can still save the original rack state. The plug-in resolves the bundled Optidrummer library inside its own bundle.

The bundle identifier is `com.yanwhite.optisynth.modular`, the manufacturer code is `Ywht`, and the plug-in code is `OsM1`. The VST3 processor class is `ABCDEF019182FAEB597768744F734D31`. Preserve this identity across updates so saved sessions can find their tracks.

## Build and qualification

The standalone and VST3 have separate build scripts, installers and version numbers. Building the standalone alone leaves the installed VST3 at its previous version. For shared DSP or editor changes, check delivery status for both formats and identify the installed versions in the handoff. Edits to individual files in the shared preset library are available to both browsers immediately on a fresh load. Existing tracks recall the rack stored in the Set until the player reloads a preset.

Use the project workload launcher. Stage the factory drum resources with the existing standalone resource workflow. A worktree may point `OPTISYNTH_DRUM_RESOURCES` at the main checkout's already-staged `build/optidrummer-bundle/Optidrummer` directory.

```sh
python3 tools/build_modular_vst3.py
python3 tools/build_modular_vst3.py --host
build/modular-vst3/Release/OptisynthHostCheck build/modular-vst3/Release/Optisynth.vst3 patches/pattern-study.optisynth
```

On 4 December the offline JUCE host scanned the actual signed arm64 bundle, delivered MIDI with an intra-block onset, opened two independent racks, imported the older Pattern study, rejected malformed state and recalled the saved graph in a fresh instance. Sequenced stereo output matched sample for sample at 44.1, 48 and 96 kHz. A four-step test with only step three enabled checked tempo, a mid-song jump and a loop back to rest. Separate fixtures checked missing-file state preservation and playback with a bundled drum recording. The shared modular suite passed 923 checks. The [host check receipt](../../build/reviews/modular-vst3-0.1.0/host-check.txt) records the local artifact and results.

The processor owns the document, runtime and live control handles. The editor attaches to those handles when opened. Closing the window leaves audio and delay memory running. Host recall rebinds an open rack to the restored graph. The editor defers the library scan until browsing or stepping presets and skips the standalone startup backup. Audio devices and transport come from the host. Tempo follows the selected source. The on-screen keyboard sends notes through a bounded queue to the audio callback.

Pass a review folder as the host check’s third argument to attach the actual VST3 editor in a native macOS window, exercise edits and capture it at normal and minimum size. After qualification, `python3 tools/install_modular_vst3.py` verifies the candidate signature, archives the previous installed version and exchanges the user bundle atomically. Restart the host to load the new executable.

Version 0.1.1 passed the installed-path host check on 4 December. It exercised a filter bypass, a gain edit from 0.25 to 0.78, editor close and reopen, a host restore while the editor was open, and a fresh-instance audio comparison after editing. The normal and minimum captures use 1320 × 840 and 760 × 540 logical points. The executable SHA-256 is `c7c8ce5a1c9a97ca68e06691e4eca97b6caa74ef17f84d567f7316e8de628fa6`. [Installed check](../../build/reviews/vst3-load-291/installed-check.txt) · [Normal window](../../build/reviews/vst3-load-291/installed/rack-normal.png) · [Minimum window](../../build/reviews/vst3-load-291/installed/rack-minimum.png)

Host automation and Ableton Live qualification remain open. This preview carries a local ad-hoc signature.
