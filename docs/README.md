# Optisynth documentation

Start with [current status](project/STATUS.md), [user requests](project/USER_REQUESTS.md)
and the [engineering log](project/ENGINEERING_LOG.md).

Yan's own music, notes, scanned techno book and related projects (request 225): [reference material](project/REFERENCE_MATERIAL.md).

Layers A–D and the layer mixer (request 234): [design](architecture/LAYERS.md).

Optidrummer, the drum machine (requests 224, 227–230): [concept, prototype design and engine](architecture/DRUM_MACHINE.md), [research](research/instruments/DRUM_MACHINE_RESEARCH.md), [interface mockup](ui/drum_machine/mockup.html).

[Independent musical roadmap review](project/MUSICAL_ROADMAP_20261129.md) covers the next playable patch studies, module priorities, sequencer instruments and percussion comparisons.

[Diagnostic listening patches](verification/DIAGNOSTIC_PATCHES.md) cover tuning, note events, gates, stereo branches, delay and modulation, with VCV companion patches.

App delivery uses one stable location; the workflow and request 53 correction are
in [AGENTS](../AGENTS.md#build-delivery-discipline) and
[the engineering log](project/ENGINEERING_LOG.md#request-53-inconsistent-app-delivery--19-november-2026).

Sequencer UI research: [illustrated atlas with 54 references](ui/sequencers/README.md)
and [workflow comparison](ui/sequencers/WORKFLOWS.md).
Polyphony and analog pad modules: [voice-group contract](architecture/VOICE_GROUPS.md); [performance lessons from Arturia, Diva and Korg](research/platforms/PERFORMANCE_QUALITY_LESSONS.md).
Hardware-derived rack modules: [dual optical gate and dual looping delay](research/modules/GATE_AND_LOOP_DELAY.md).
Randomise (requests 172, 179, 180): [Optimystery-style roll ranges](architecture/ROLL_RANGES.md).
Current sequencer implementation: [Memory loom](architecture/MEMORY_LOOM.md), [Probability and Orbit](architecture/REFERENCE_SEQUENCERS.md)
with [native visual evidence](ui/REFERENCE_SEQUENCERS_REVIEW.md), [four-track Performance sequencer](architecture/PERFORMANCE_SEQUENCER.md),
[Pattern / Motion](architecture/PATTERN_MOTION.md), and the
[Pattern, Euclidean and Stage foundation](architecture/FIRST_SEQUENCERS.md).
Standing module programme (requests 8–136): [faithful reproductions, order and status](project/MODULE_PROGRAMME.md).
Mala (programme item 1, requests 136–140): [the open Beads design in the rack](research/modules/MALA.md).
Twin loops (programme item 5): [DLD v5 firmware, panel and comparison](research/modules/TWIN_LOOPS.md).
Carillon (programme item 6, request 245): [the open SMR design in the rack](research/modules/CARILLON.md).
FM, wavefolding and squelch bass (request 253): [open sources, licences and cost](research/modules/FM_FOLD_SQUELCH.md).
Murmur (requests 253–254): [the open Ensemble Oscillator with an FM bass voice: design](research/modules/MURMUR.md).
Items 7–8 (request 265): [Mimeophon-style repeater and deep delay / reverb: references, open cores, plan](research/modules/REPEATER_AND_DEEP_SPACE.md).
Aether (programme item 3, request 165): [the open Elements design in the rack](research/modules/AETHER.md).
Reference recordings (2 December): [what exists to test modules against, and what a hardware comparison needs](research/modules/REFERENCE_RECORDINGS.md).
Module fidelity (request 115): [how much open-source DSP is faithfully recreated, and what else can be approached](research/modules/MODULE_FIDELITY_REVIEW.md). See also the [Halo and Cumulus implementation review](research/modules/CLOUDS_RINGS_REVIEW.md).
Handoff to Codex, 26 November (requests 115–117): [module panels and deep delay/reverb modules](project/HANDOFF_CLAUDE_TO_CODEX_20261126.md).
Interface (requests 71–72): [rack density, synth-panel view and preset browser](ui/SYNTH_PANEL_AND_PRESETS.md); [existing JUCE UI frameworks and code](research/platforms/JUCE_UI_OPTIONS.md).
Sound goals (request 44): [ambient Berlin School and analog pads](project/SOUND_GOALS.md);
[project review, 19 November](project/PROJECT_REVIEW_20261119.md).

| Folder | Contents | Start here |
| --- | --- | --- |
| `project/` | Status, verbatim requests, engineering history, backups and document relocation record | [Status](project/STATUS.md) |
| `architecture/` | Engine, graph/routing, sample loading and complete Spectral integration | [Architecture](architecture/ARCHITECTURE.md) |
| `ui/` | Contextual panels, interaction design, sequencer UI and visual-reference coverage | [UI research](ui/README.md) |
| `research/modules/` | Mutable integration review, other builders, delay/reverb candidates | [Module makers](research/modules/OPEN_SOURCE_MODULE_MAKERS.md) |
| `research/sequencers/` | Sequencer model/method comparisons, earlier Optiseq findings and source manifest | [Sequencer research](research/sequencers/SEQUENCER_MODELS_RESEARCH.md) |
| `research/instruments/` | Classic-synth circuit documentation, plugin emulations and open-source models (Oberheim, Prophet) | [Oberheim and Prophet sources](research/instruments/OBERHEIM_PROPHET_SOURCES.md) |
| `research/platforms/` | Lessons from modular environments and their performance architecture | [VCV lessons](research/platforms/VCV_ARCHITECTURE_LESSONS.md) |
| `research/` | Research overview, classic-synth manual/schematic catalogue and download receipts | [Research index](research/RESEARCH.md) |
| `verification/` | Historical build receipts and original source-snapshot provenance | [Source snapshot](verification/source_snapshot_20261117.json) |
| `legacy/optispectral/` | Inherited Spectral design, handoffs, parameter/export documentation and registries | [Archive notes](legacy/optispectral/README.md) |
| `references/` | Local downloaded manuals, diagrams, screenshots and source evidence; git-ignored | [Collection catalogue](research/RESEARCH.md) |

Put new documents in their topic folder. Keep current project instructions in
`project/`; implementation contracts in `architecture/`; interface/screenshots
analysis in `ui/`; evidence and source comparisons in `research/`. New raw reference
collections belong in named subfolders of `references/`, with their URL/hash
catalogue tracked alongside the related research. Do not put copied screenshots
or upstream source into application assets merely because they are references.

The [relocation record](project/document_locations_20261117.json) maps all 37 former
flat paths to their new locations. Historical JSON receipts and inherited documents
retain their original contents; paths inside them describe the layout at the time.
Current links, agent instructions and helper file paths use this folder structure.

No synth implementation or build accompanies this documentation reorganisation.

- [Pattern / Motion performance sequencer](architecture/PATTERN_MOTION.md) — request 49 implementation and playback contract.
