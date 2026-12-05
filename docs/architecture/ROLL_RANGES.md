# Roll ranges: Optimystery-style controls for Randomise

Requests 172, 179 and 180. Yan judged the 0.0.44 rolls inadequate: "nudges 2–5 controls per module by
4.5–19%". He asked for range controls like Optimystery's. This document fixes the mechanism and the
acceptance checks before implementation.

## What Optimystery does, and what carries over

| Optimystery (source) | Optisynth |
| --- | --- |
| AMOUNT 0–100%, measured from the saved state ([generator_spec](../../../ableton/randomizer/docs/product/generator_spec.md)) | **Amount** 0–100%. Each chosen control lands anywhere inside ± Amount × its range, centred on the saved value. At 100% it can land anywhere in the range. At 0 nothing changes |
| All / Granular mode; per-family probability and warp ([design §3](../../../ableton/randomizer/docs/product/design.md)) | **Per-family warp** switch. Off: Amount applies everywhere. On: each family uses its own Warp |
| Family probability (0 excludes) | **Chance** per family, 0–100%: the likelihood that a module of that family joins a patch or selection roll. It is also the family's weight when a chain picks modules. 0 excludes the family |
| Device count min–max | **Modules** min–max (1–8), for a selection and for a chain's length (unchanged) |
| — | **Controls** min–max (1–16) per rolled module. Controls shown on the synth panel come first |
| Quantized type selectors are rolled (Collision, Meld, Wavetable) | **Model change** 0–100%: the chance that a rolled module also switches its model, mode, shape or quality to a different value |
| LFO targets min–max (1–16), instrument % ([LFO rows](../../../ableton/randomizer/docs/architecture/lfo_rows_contract.md)) | **Routes** min–max (1–16) per routing roll. **Sound share** %: how many routes land on sound modules rather than effects; the other side fills in when one has too few targets |
| Rate and depth ranges | **Rate** min–max (0.01–10 Hz) and **Depth** min–max (1–100% of the target's range) for new movements |
| Per-row dice | **Reroll movements** redraws the rate, shape and depth of every randomiser-made movement inside the current ranges. Routes from the patch's own sources keep their source |
| Curated targets; feedback and resonance capped at 0.85; level, gain, pitch and tuning excluded | Feedback and resonance are rolled but capped at 85% of their range. Tuning, output level and gain stay excluded. Momentary and state switches (Play, Seed, Freeze, Hold) never change |
| Locks | **Locks** per module and per control, saved with the patch. Every roll skips them |
| — | **Level check** (corrected in 0.0.50, request 185). Each roll listens to 3 s of the patch before and after: its sequencer if it has one, otherwise three held notes sent both as a note and as keyboard events, so polyphonic patches are judged. It refuses a draw more than 20 dB quieter, below −54 dBFS, clipping, or more than 12 dB louder. In 0.0.54 it reserves 3 dB above the relative quiet limit and the absolute floor when the original level allows it, to cover variation between performances. From 0.0.55, candidates near the quiet boundary also need to pass repeat renders against the louder of two baselines. After five refusals it eases Amount and Warp by a quarter on each further draw, up to ten draws. It reports the level change and any easing. `--roll-audit` measures this across every factory and library patch |

Families follow each module's own family:
- Sources: oscillators, drums, Weft, the Spectral engine.
- Resonators: Halo, Aether, the modal resonator.
- Filters.
- Envelopes.
- Modulation: LFOs.
- Effects: Mala, Cumulus, the delays and reverbs.
- Sequencers.
- Utilities (mixers, VCAs) set levels and are never rolled.

A sequencer joins a patch roll only when its Chance is above 0, which is off by default. When it does,
it uses Roll seq's Keep mode, so the phrase keeps its pitches and rhythmic identity.

Chains can now insert any rack module whose audio input and output match the link. That includes
Halo, Aether (through STRK IN), Mala, Cumulus and the delays. Modules are weighted by family Chance,
each new module is rolled with the current Amount, and the graph must compile.

Settings persist in the app preferences. Locks persist in the patch.

## Status

Implemented in 0.0.47 (`app/PatchVariation.h`, `app/VariationPanel.h`, the roll handling in `app/RackEditor.h`, and `rollLocks` in `app/PatchIO.h`). All ten checks below pass in the native suite (`rollRangeChecks`). Their receipt is `roll-ranges-check.txt` in the review folder, beside the panel capture `roll-ranges-panel.png`.

Two constraints came from the runtime and now shape every roll:
- A once-per-rack module (Halo, Aether, the effects) cannot sit inside a per-voice path. Chains inserted inside a voice use only voice-capable modules.
- Nothing per-voice can feed or modulate a module after the voice mixer. Cables and routes respect this.

Defaults: Amount 35%, 2–6 controls, 1–3 modules, every sound family at 100% Chance, Sequencers 0%, Model change 0%, 1–3 routes at 0.03–0.5 Hz and 5–20% depth, sound share 60%.

Not yet built:
- A separate reroll for each movement row, as in Optimystery. Reroll movements redraws them all.
- Tempo-synced movement rates. The rack LFO has no sync.
- Routes into the modules' CV sockets. Routes move the controls themselves, which has the same effect as an attenuverted CV.

## Acceptance checks (native, before delivery)

1. Amount 0 changes nothing. At Amount 20 every change stays within 20% of the range, in normalised
   units for logarithmic controls. At 100, 200 rolls of one control cover at least 80% of its range.
2. Controls min–max bounds the number of changed controls per module.
3. A family with Chance 0 is never rolled and never inserted. With per-family warp on, each family
   stays within its own Warp.
4. Model change at 100% switches Weft's model and Aether's resonator; at 0% they never change.
   Momentary switches never change.
5. Routes min–max bounds the routes added. New rates and depths fall inside their ranges. Sound share
   0 and 100 put every route on effects or on sound modules, falling back when one side is empty.
   Reroll movements keeps the routes but redraws their values inside the ranges.
6. Chains insert modules beyond the seven generic processors, compile, and respect family Chance.
7. Locked modules and locked controls never change. Locks survive save and recall.
8. Feedback and resonance never exceed 85% of their range after a roll.
9. Across 30 rolls at Amount 60 on three factory patches, none leaves the patch silent or clipping.
   Each roll reports its level change.
10. The panel shows every control; wheel scrolling never changes them. The settings persist, and the
    existing variation receipt still passes.

## New-patch generation and inclusion (0.0.51)

Generate builds a new graph. The module range counts every node, including the voice, sequencer, envelope, processors and LFOs. Family buttons store their on/off state separately from their chance. Switching a family off and back on recalls its weight. A legacy zero chance starts switched off. In 0.0.54, Module & wiring lists each instance with its own Roll, lock and Protect controls buttons. The padlock on the module and the lock in the list control the same setting. From 0.0.55, a direct module roll gives priority to the eligible controls on its displayed section or page, including automatically generated panels. These locks save with the patch. The two audio wiring actions on this tab operate on the rack. On the main Patch tab, the random subset action shows the configured module count. LFO rate and amount ranges sit directly above Add modulation routes and Reroll generated LFOs. A generated rack needs an enabled source or resonator. The initial voices are Weft, Modal percussion, Bass drum, Halo and Aether. A sequencer, when chosen, sends notes to the voice and any envelope. An envelope shapes a voice parameter. LFOs use the saved movement ranges. Inserted processors follow the audio path and its channel count.

Generation renders three seconds of the candidate and targets −22 dBFS RMS, with a 0.95 linear peak ceiling for that render. It retries up to twelve draws if the combination is unplayable or too quiet. An incompatible family selection leaves the current sound in place. Undo restores the previous document, dirty flag and preset identity. Generation writes a library file only when the player saves it.

The module catalogue searches name, type, family and description together. Text and family filters intersect. Enter, double-click and the Add button all add the selected module. The family colours also appear on the Randomise controls, rack cards and focus list. Native checks exercise both panels and use an isolated settings file and library. The roll audit writes each freshly generated graph's module count, measured RMS, peak and attempts to `generated-racks.csv`.

In 0.0.52 the Generate action starts the standalone output when needed and auditions the newly published graph. Keyboard-only graphs receive A3, C4 and E4 for 0.8 seconds each, with one second between onsets. Sequenced graphs use a three-second preview clock while the transport is stopped. Real transport playback takes precedence. The generated-rack audit now includes the player's audition path and 44.1 kHz stereo output conversion.

## Per-module dice ranges (request 198)

Each module instance can store a custom Amount interval (0–100%) and control-count interval (1–16) in the patch. The rack, focus panel, synth panel and Randomise module list share the same settings. A context click opens the settings. A single click rolls. A section containing multiple modules offers a choice of instance.

For a custom sound-module roll, each candidate draws an Amount inside that interval. This bounds each chosen knob's normalised displacement from its current value. For example, Amount 10–20% and Controls 1–1 selects a single eligible control and moves it by up to the drawn amount. The local roll keeps the model and respects protected controls. Level-check retries stay inside the configured limits.

A sequencer uses its existing Keep-mode generator. With custom limits enabled, the die selects up to the requested number of changed score values (steps on Performance), then applies the chosen percentage of that selection, rounded up. A fixed 50% and four available edits applies two. A zero Amount leaves the score as it was. Disabling the local settings restores the sequencer's full Keep-mode roll. Global Randomise actions continue to use their own settings.

## Heard edits and CV cables (request 203, 0.0.57)

- **Idle amount knobs.** `socketLinks()` maps each amount knob to its socket, and marks sockets that carry their own modulation when empty: Halo FM, Weft's internal envelope, Mala's attenurandomisers. `idleAmount` removes the others from every roll while their socket is empty, as well as the VCO's PWM depth without a pulse wave. Bypassed modules never roll.
- **CV cable roll (`Roll::cv`).** It chooses a free control socket on an included, unlocked, unbypassed module. Pitch, gate, trigger, note and state sockets are excluded. It patches an upstream LFO, envelope or sequencer CV lane (40%, linked sockets only), or a new movement inside the Rate range, and sets the linked amount knob to 35–80% of its travel. A socket without an amount knob gets a new movement whose LFO depth is drawn from the Depth range. The voice-group rule applies.
- **Audibility.** `rollChecked` renders 3 s (dice) or 6 s (movements and cables) and computes `rollDifference` between the edit and the original. The edit must exceed the original's own take-to-take difference by 6 dB, and reach −36 dB of difference energy. Patches whose takes already differ by more than −15 dB are judged on level only.
- **Repair (`Roll::repair`).** It moves a movement off an idle amount knob onto its base control at the same share of range, and drops exact duplicates.
- **Audit.** `--roll-audit` adds CV-cable rolls and reports single draws with no audible change, and the same after the check.

## Shares, Vary patch, LFOs and the change list (requests 205–206, 0.0.59)

- **Control share.** `RollSettings::share` with `shareMin`/`shareMax` (1–100%). In `vary()`, the count is `max(1, round(eligible × share%))`. Here `eligible` is the module's rollable controls after locks, bypass and idle amount knobs. Stored settings without a `share` key load with it on. A custom module die sets `share=false` and uses its exact counts. The dice editor's starting counts are the share applied to that module.
- **Vary patch.** `Roll::patch` with `modulesMax < kAllModules` (9) chooses `integer(modulesMin, modulesMax)` eligible modules by weighted family Chance. With **All**, each module joins with its family's Chance, as before. `Roll::subset` remains in the engine, but the panel and audit no longer use it.
- **LFOs.** `routesMin`/`routesMax` (0–16; the maximum is at least 1) are the LFO range. `generate()` spends its Modules budget (capped at 8) on the voice, sequencer, envelope and processors, then adds `integer(routesMin, routesMax)` LFO movements. Add modulation routes adds at least one. `budgetCount()` counts a generated patch the way the budget does: LFO movements are excluded and the pad voice counts as one.
- **Analog pads.** `generatePad()` builds one of the four `padPatch()` voices with its `padPanel()`. It rolls every module except the voice mixer and mod wheel, and adds an optional sequencer, a processor chain and LFOs within the ranges. Generate chooses it for half of its source choices.
- **Audition.** `Player::applyAudition` sends key events alongside the mono note, so voice groups hear the three audition notes. The key is released on the gate, on a new step, at the end and on cancel.
- **Change list.** `RollChanges` (`app/RollChanges.h`) compares the patch before and after a roll. It lists connections and movements as new, kept, depth changed or removed, and the panel controls that changed on each module.

## Rerolling routes (requests 212–214, 0.0.60)

- **`Roll::rerollRoutes`.** This removes the unlocked routes whose source is a roll-made LFO (`movement_N`). It drops those LFOs if nothing else uses them, then adds the same number of routes with `modulation(..., movementsOnly=true)`. New routes draw only from roll-made LFOs, new or existing, so they can be rerolled again. Before this, 35% of new routes reused the patch's own envelopes and LFOs, and those routes could not be told apart from the patch's own routes. The roll is judged like movements: level, plus audibility over 6 s.
- **`RollSettings::varyRoutes`.** With it on, `Roll::patch` also runs the reroll, or adds routes from the LFO range when the patch has no rolled routes, and the editor commits the roll as structural. With it off, the audit asserts that module and patch rolls leave every cable, route and depth unchanged (request 213).
- **Roll-made LFOs and Vary patch (request 213).** An audit of 117 patches at Yan's settings found no Vary patch or module-dice draw that changed a cable, route or depth. Vary patch did roll the roll-made LFO modules (`movement_N`), though. Their depth scales every route they feed and their rate decides whether movement is heard, so in effect it reshaped the routing. Without `varyRoutes`, `Roll::patch` now skips those LFOs. The audit guard and the native check include their parameters. The patch's own LFOs still vary as ordinary modules.


## Whole-patch variation and sonic impact

Vary patch compares three-second stereo performances. It measures energy in five frequency bands per channel over successive 100 ms windows, normalises the energy of each take, then measures the distance between profiles. Two performances of the original give a reference for the patch's own variability. This captures changes in attack, decay, stereo balance and tone. A uniform change in gain gives the same profile.

For patches with four or more active sources, resonators, filters or effects, the comparison also measures the overall frequency balance across the phrase. Those patches use a higher target distance so changing the timing alone carries less weight.

Amount sets both the maximum knob displacement and the desired profile distance. On each rolled source, resonator, filter or effect, the first eligible continuous control draws from the outer half of the available displacement on its chosen side, subject to caps. Other controls use the usual distribution. Generated LFOs belong to the routing operation and do not consume the Vary module count.

Vary accepts the first level-safe draw reaching the target. It compares up to three level-safe draws before keeping a smaller measurable change and identifying it as the strongest measured within the ranges. When the original itself varies substantially between takes, the best level-safe change can carry a “within normal take-to-take variation” status. A repeatable patch with no measurable change stays as it was. This is an offline proxy for sound change. Changes that emerge only in a long delay tail can fall outside the comparison.

### Playback during Vary and Undo

When a variation changes routing, matching module instances keep their processors and receive the new base controls and score. The sequencer clock, held notes and delay tails continue through the edit. Run the impact audit with `impact=1 reroute=1` to check the accepted values after the audio handover across the patch library.

## LFO Rate min and Rate max (request 252, 0.0.77)

The two Hz controls in Randomise bound the base rate whenever a roll varies an LFO or assigns one to a new knob or CV socket. Amount scales the reach within that interval on a logarithmic scale. Setting both endpoints to the same value fixes the rate. Generated analog pads also bring their template LFOs inside the selected interval.

An existing LFO can feed another target if its base rate lies inside the interval. Otherwise the roll can choose another source or create a fresh LFO. This preserves the speed of a shared movement on its existing destinations. Recall restores the saved rate. Manual edits and the personal default for the wave button remain available independently of Randomise.

## Optidrummer in Randomise (0.0.78)

**Generate new patch** can select Optidrummer under Sources. It draws from the six kits, starts at the kit tempo and previews the internal song. The generator can route its stereo output through the enabled processors and assign movements. The kit supplies its own clocked pattern.

**Vary patch** can select an existing Optidrummer under Sources. The module die selects that particular instance. Sound rolls choose lane macros from populated, unmuted lanes with level. For internal playback the lane must have hits or evolving Euclidean pulses in the selected loop or song. A cable into Notes or disabling internal transport also enables lanes played externally.

The Sequencers switch and Chance govern pattern edits on a selected drum machine. With it enabled, Amount sets the reach of accent changes and the number of eligible hits to vary. Softer hits can also move to an adjacent empty step. The roll edits the looped part or the first part in Song mode. Kick, doum and bayan patterns retain their anchors, and dayan strokes retain their positions. Muted and programmed special hits are preserved. Undo last roll restores both the sound and pattern. In Multi the roll targets the selected layer.

### Even device odds (0.0.82)

**Randomise → Even device odds** is a saved preference. It starts off for existing and new settings. With Sources and Resonators enabled, Generate gives one starting place each to Weft, Modal percussion, Bass drum, Optidrummer, the analog pad, Halo and Aether. The pad variants and drum kits are chosen after selecting their device. Turning a family off or setting its chance to zero removes its devices. Positive family weights resume when the option is turned off.

Chain insertion draws uniformly among compatible processors at the chosen cable. Sequencers and envelopes retain their slot probabilities and already draw uniformly within a slot. In Vary, the existing rules first determine the count and any LFO selections; each remaining place goes to an eligible unlocked non-LFO module instance, without replacement. Movement generation, rate and depth continue to use the LFO controls.

Generate tries up to three arrangements with its first voice. Each remaining attempt can draw a fresh voice, within the existing twelve-attempt budget. The measured distribution of accepted patches can therefore differ from the initial odds.

## Auditioning a roll while the editor is open

The Randomise drawer and module dice send one audition at a time to a low-priority worker. The worker tests a copy of the rack using the same generated-patch, level and variation rules as the offline audit. The current patch keeps playing. A second click while checking leaves the first roll in progress. The editor publishes an accepted roll on its timer. Changing the patch, a control, a lock or the selected layer before publication discards the result. Undo becomes available after the roll is installed.

The standalone’s `--roll-presentation <review-folder>` check exercises two Generate actions and one Vary action in a dense rack with Randomise open. It records click-to-runtime publication, publication-to-editor completion, offscreen paint and total time for accepted rolls. Use this to assess what the player waits for after pressing the button. The separate stale-result check measures whether controls remain usable during an audition.

## Device coverage and wiring, 0.0.95

Generate draws source devices from the installed module catalogue. Note-producing sequencers use their declared event outputs. A chord arp receives note events from another sequencer. The sample player and grain engine get portable built-in recordings, Spectral gets an embedded patch, and generated drum kits retain their bundled sample references. Channel converters and parallel dry/processed mixers use module places in the requested range. No filter is a deliberate passthrough available in Add module.

Spans, Agate and Estuary use places in the Modulation family. Ordinary LFO movement retains its own count and rate controls. A Spans generator configures a running segment or receives a gate before its output is routed. A clocked patch can drive Agate or Estuary from an existing pulse. Generate measures the contribution of the new control device by rendering with its route removed. When repeat takes differ, it compares their profiles as a baseline.

**Add routes** can use control outputs from rack devices, including an independent or currently disconnected source. **Connect a free input** matches audio channel counts or note events. **Patch a CV cable** matches pulse outputs to gates and clocks, and pitch CV to a pitch input. Sequencer lanes encoded as MIDI note divided by 127 have a different scale from the rack's pitch sockets. The planner checks downstream dependencies and voice boundaries. Changing Spans controls respects the connected output group and skips the unused time knob on a loop-held segment.

Coverage is checked with the release executable's `--roll-audit <folder> devices=1`. The receipt records a seeded generated patch for every eligible device, after recall and an independent playback render. A second receipt measures the change caused by each of the three new modulation sources on the same oscillator. Coverage counts devices on an active path. It does not claim every possible combination of jacks or rank musical taste. [Device coverage](../../build/studies/routing-295/coverage/device-coverage.csv) · [Route comparisons](../../build/studies/routing-295/coverage/route-impact.csv)

## Routing dice

In a module's menu, **Roll this module's routing** auditions a single wiring edit. **Randomise → Module & wiring → Route** does the same for the chosen row. In **Dice settings**, enable **Roll routing instead of score** (or **controls**) to make routing the regular die action for that instance. The choice saves with the patch. An older patch uses the original score or control die.

The roll may connect a free socket, replace the source at one socket, or apply an existing control output to a parameter. One endpoint always belongs to the selected device. Cycles, incompatible port types and voice boundaries are excluded. A roll can decline when all compatible routings are silent or unavailable. The status names both endpoints for an accepted edit and Undo restores the previous connections. **Reroll LFO routes** remains specific to generated LFOs. **Vary patch rerolls routes too** can additionally wire a sequencer selected for the patch roll.

### Eligibility of sound-shaping controls (request 307)

A knob roll picks from eligible controls on the selected devices. The share is a percentage of that pool. At 100% it can still miss a closed selector, an unpatched input amount, or a protected setting. Model change is a separate draw. An individual section die gives the first place to a displayed control. For other places, a deeper control can also enter when the number of visible controls exactly equals the requested count.

The socket's function takes precedence over its parameter ID. A patched filter's envelope or FM amount (stored as `env_octaves`) and the CV Polarizer's patched A and B attenuators (stored as `gain_a` and `gain_b`) can vary. The OB, Notch Morph, Spectral and Digital SVF filters all use this rule. On the Braids-based Macro oscillator the FM and Timbre CV attenuators require their respective cables.

The Macro oscillator's Bits, Sample rate and Signature have ordered positions and follow the knob Amount in whole steps. Envelope-to-FM, Timbre and Color require a trigger path. Attack and Decay also require a destination for the envelope. The engine keeps these graded menu settings out of its continuous LFO destination list. OB Xpander mode, OB Band-pass in classic two-pole mode and the Carillon filter algorithm follow Model change.

### Prefer ranges from favourites (request 308)

**Randomise → Patch → Prefer ranges from favourites** is an optional, saved preference. Generate, Vary, module control dice and inserted-chain knob rolls use values from matching device types and parameter IDs. The preference leaves module selection, models, scores, wiring and dedicated LFO settings under their existing controls.

All starred patches contribute equally per active device instance. The saved document supplies the values, including overwritten factory patches and audible layers of starred multis. The roll worker reads patch parameters without loading samples. It reuses the profile until the starred set or the size or modification time of a source file changes. Missing files and unsupported devices contribute no values.

For each eligible knob, the worker sorts the values in the knob's normalised scale (logarithmic for time and frequency controls which use log sliders) and drops the outer tenth at each end when there are at least ten examples. A narrow band expands to a tenth of slider travel, clipped at the limits. Three quarters of draws with evidence prefer this band. Within reach they draw from its overlap with Amount. Outside its reach they move toward it within Amount. Other draws keep ordinary variation, including when a device has no evidence. Locks, cable-dependent eligibility, feedback limits and the existing playback checks apply.

The offline roll audit accepts `favouriteSettings=<absolute settings file>` and uses the same range builder and selection code as the player. The native regression measures 200 corresponding on/off draws against a starred user patch and an overwritten factory patch, then changes and unstars the reference files to check refresh and fallback.
