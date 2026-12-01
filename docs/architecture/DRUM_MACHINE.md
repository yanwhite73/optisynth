# Drum machine: concept and prototype design (requests 224, 227, 228)

Status: design for review. No engine code exists yet. Research and sources: [DRUM_MACHINE_RESEARCH.md](../research/instruments/DRUM_MACHINE_RESEARCH.md). Interface mockup: [docs/ui/drum_machine/mockup.html](../ui/drum_machine/mockup.html).

"Drum machine" is a working name. The product name is Yan's choice.

## 1. Concept

A standalone drum instrument with its own lanes, voices, sequencer, generators and effects. It is opened as one instrument and edited in its own full window. Inside Optisynth it is a single rack node; a few of its parts are also offered as ordinary modules (section 7). It is not a set of modules, one per drum (request 228).

It serves four ways of working that Yan named, using one model:

| Style | What it needs most |
|---|---|
| Techno (minimal, hypnotic, dub, processed) | Layered kicks, hat roles and velocity contours, odd-length top lanes, delay throws, rumble, sidechain, bus glue |
| Ambient and downtempo | Sparse, evolving parts, long tails, delay-aware placement, slow density drift |
| Organic and world percussion | Frame drum, udu, pakhawaj, darbuka-like strokes, stroke roles (doum, tak, slap, ghost), compound meters, humanised timbre |
| Tala | Cycles with sam and khali, theka templates, tihai cadences, laya (density) changes |

## 2. Structure

```
Kit ─┬─ Lane 1..16  (role, voice, inserts, sends, pattern data)
     │    └─ Voice = up to 3 layers: Body · Transient · Air
     ├─ Hat group  (closed / open / pedal articulations, choke)
     ├─ Sequencer  (cycle, lanes with own length and rate, parts A–L, song)
     ├─ Generators (role idioms, map, Euclid, tala, evolve; delay- and hat-aware)
     └─ Effects graph (lane inserts → 4 buses → returns → master, sidechains)
```

- A kit has 12 lanes by default and up to 16.
- Each lane has a **role**, which colours it, chooses its default voice and tells the generators what the lane is for. Techno roles: kick, gallop kick, ghost kick, rumble, clap, rim, closed hat, open hat, ride, shaker, tom and perc. Organic roles: doum (centre bass), tak (rim), slap, ghost, ka (finger), bass stroke and shaker or bell.
- Hats can be shown as one **hat group lane**, with closed, open and pedal per step. Open hats are choked by the next closed or pedal hit. This matches how hats are programmed, and lets the generators reason about them together.

## 3. Voices: samples, synthesis, modal and mixed

A voice has up to three **layers**, mixed and then shaped by one amplitude envelope (attack, hold, decay, and a choke time). Yan's sets build hats from a noise tail and overtone layers, and kicks from several kicks; layers do this inside one lane.

| Layer slot | Typical job |
|---|---|
| Body | Pitch and weight: kick sine, tom, membrane, vessel |
| Transient | Attack: click, stick, slap, sample start |
| Air | Noise, sizzle, shaker, room |

Each layer chooses one **source type**:

1. **Synth.** An oscillator (sine, triangle or saw) with a pitch envelope (amount, time, curve), an optional FM pair (ratio, index and index envelope, for clicks, bloops and drips), and noise through a multimode filter with exponential, linear or modulated envelopes. This is a small, fixed parameter set, as in Microtonic, so every drum is quick to shape.
2. **Sample.** A one-shot with velocity layers and round robins, start offset (for softening transients, as with the book's gallop kick), reverse, pitch, and an envelope. It uses the existing sample loading, saved paths and tags.
3. **Modal.** A body from the existing models: membrane (frame drum), vessel (udu), pakhawaj, bar or bell (the modal synth), plate, and Halo- or Aether-style resonators. It is struck by a built-in exciter whose hardness, position and damping follow velocity and stroke.
4. **Mixed (exciter into body).** A sample or noise burst excites a modal body. This gives a real hand's contact through a tunable shell, or a 909 hat through a metal plate.

Every voice exposes the same **six macros** whatever its sources: Tune, Decay, Tone, Snap (transient level and hardness), Blend (body against air) and Drive. The macros make generation, morphing and parameter locks work across mixed kits; the full layer controls stay available underneath.

**Tuning and key.** A lane can follow the song key: tuned kick or tom fundamentals, and a bus resonance tuned to the kick (the book's p. 81 example).

**Velocity** controls level, pitch envelope amount, transient hardness and layer balance, each with its own amount. A sequence of hits never repeats the same timbre exactly (Dead Can Dance note): a small random variation of start offset, strike position and filter, with an amount per lane.

## 4. Sequencer

**Cycle.** The kit has one cycle that defines strong and weak positions and a landing point:

- 4/4, 3/4, 6/8, 7/8, 9/8 or 12/8 bars, with groupings (for example 7/8 as 2+2+3);
- talas: Teentaal (16: 4+4+4+4), Jhaptaal (10: 2+3+2+3), Rupak (7: 3+2+2), Ektaal (12) and Dadra (6), with sam and khali marked;
- a custom cycle: a length, groupings, and the strength of each position.

The ruler above the grid shows the cycle: beat groups, accents, and for talas the sam (×) and khali (0) marks.

**Lanes.**
- **Length and rate.** Each lane has its own length (1–64 steps) and rate (1/32 to 1/2, with triplet and dotted rates), so polymeter is a lane property. The interface states the realignment, for example "5 against 16: realigns after 5 bars".
- **Per-step values:**
  - trig, velocity, probability, micro-timing (±50% of a step) and ratchet (1–8 with a velocity ramp);
  - a condition: every A:B cycles, fill only, not fill, first cycle, the previous condition on this lane, or the same step on another lane;
  - parameter locks on any voice macro, layer control or send.
- **Groove:** swing per kit and per lane (50–75%); groove templates applied at a chosen strength, taken from Yan's recordings or demos (Tap Drum can extract them); and role-based humanising of micro-timing and velocity. The humanising amounts are calibrated on the Groove MIDI measurements, which come through Compose under CC BY 4.0.

**Parts and song.**
- **Parts:** 12 parts (A–L), each a full set of lane patterns, chained or arranged in a song list.
- **Fills:** fill-conditioned steps play while Fill is held, or automatically on every N-th cycle.
- **Morph:** a slider between two parts, or between two kit sounds, interpolates velocities, probabilities and voice macros. This is the Microtonic idea applied to patterns as well as sounds.

## 5. Generators

Every generator writes ordinary steps that can then be edited. Each is seeded, so the same settings and seed give the same result. Each can target a lane, a group (all hats, all organic lanes) or the whole part, and protects locked steps.

1. **Role idioms.** Rules per role, written in our own words from the book and Yan's sets:
   - **Kick:** four on the floor; ghost kicks before beat 3 and the turnaround.
   - **Gallop:** the second to fourth sixteenths with a strong, medium, weak velocity pattern, pitched up, with a softened start.
   - **Off-beat kick:** a slow attack and a skipped transient.
   - **Closed hat:**
     - off-beats;
     - or a sixteenth line with a two-beat velocity contour;
     - or a second, darker hat a tritone lower.
   - **Open hat:** the last off-beat by default; "move it" is a variation.
   - **Shaker:** every sixteenth, accenting every third.
   - **Clap and rim:** beats 2 and 4.
   - **Toms:** the second and fourth sixteenths, away from the kick.
   - **Perc:** sparse placements over four bars.
   - **Organic strokes:** doum on strong positions, tak on weak positions, ghost strokes between them, with hand alternation.
2. **Map.** A two-dimensional map of whole-kit grooves with a density control per lane, so a part can be thickened or thinned in order of importance. This follows Grids' method but with our own data: idiom rules, Yan's demo patterns (read offline) and the Groove MIDI measurements. Grids' map is GPL and is not used.
3. **Euclidean and odd lengths.** k hits over n steps, rotation, and suggested odd lengths (5, 7, 9, 11, 13) for top lanes against a 4/4 kick, with the realignment shown.
4. **Tala.** Theka templates per tala, mapped from bols to stroke roles (for example dha and dhin to bass with tone, na and tin to rim tone, ge to a bass stroke, ke to a damped slap). A **tihai builder** repeats a chosen phrase three times so that the last hit lands on sam. **Laya** changes the density (single, double, triple or quadruple) for a lane or a part.
5. **Evolve.** Over N cycles a part drifts in density, rotates selected lanes, moves the open hat, opens or closes probabilities, and adds a fill every 8 or 16 cycles. "Lock" sets how much stays fixed. The result can be committed to new parts.
6. **Variation.** Randomise, with role-aware ranges and the existing undo, applies to voices (macros and layers) and to patterns.

**Hat awareness.** The generators treat hats as one group: closed and open hits do not collide, open hats are followed by a choke, densities across hat lanes are balanced, and rolls are placed before transitions. The interface shows the group as one lane with articulations.

**Delay awareness.** Each lane knows its delay sends and the delay time (for example a dotted eighth, ping-pong, feedback F). The sequencer computes where the echoes land and how loud they are.
- **The grid** draws echo ghosts at those positions, fading with feedback.
- **Generators** have three modes:
  - *Leave room*: avoid placing hits where strong echoes fall.
  - *Echo completes*: place one hit and let the echoes finish the figure, like the book's single tom with one bounce on each side.
  - *Ignore*.
- **Throws:** a per-step parameter lock on a send produces a dub throw on one hit.

## 6. Effects: a small modular graph

- **Per lane:** inserts chosen from a list: drive or saturation, filter, transient shaper, EQ, bit and rate reduction (12-bit character), gate and compressor.
- **Buses:** four, defaulting to Kicks, Tops, Perc and Organic, each with inserts. A bus can run in parallel, for example 40% glue.
- **Returns:**
  - **Delays:** tempo-synced delay with dotted and ping-pong options, Twin loops and the dual looping delay;
  - **Reverbs:** a reverb with a gate keyed by the percussion transients (the "cathedral" burst), Prism tank, and Mala or Cumulus for textures.
  - **Rumble:** the kick's reverb or delay tail low-passed below about 150 Hz and ducked by the kick.

  Returns can feed one another, as in the dub technique, with the loop gain capped at 0.95 and shown.
- **Sidechains:** the kick, or any lane, ducks buses and returns; gates are keyed by transients.
- **Master:** glue compression, a resonant boost tuned to the kick or key, and a limiter.
- **"Fully modular":** the effects section is drawn as a small graph using Optisynth's graph engine and cables. Lanes and buses are fixed nodes; effects can be added and patched freely, including cross-feeds and sidechain keys.

## 7. Place in Optisynth

- **One node.** The whole instrument is one rack node, `drum.machine`, with a stereo output and four bus outputs, a clock input, and per-lane trigger, note and velocity outputs, so its sequencer can also play other modules. Its card opens the full editor.
- **Parts offered as ordinary modules,** sharing the same code:
  - **Drum voice:** one layered voice, played from any sequencer;
  - **Groove generator:** the sequencer and generators driving up to 16 note outputs;
  - **Rumble:** the rumble return as an effect.
- **Reuse:** the existing drum and modal models, the sample and grain code, the effects, the graph engine, the sequencers' timing, Randomise, and the preset browser. The kit is saved as part of the patch, and kits and lanes can be saved on their own.
- **Later:** the same engine could become its own app or plugin target. The prototype lives inside Optisynth.

## 8. Interface

See the [mockup](../ui/drum_machine/mockup.html). It is a static sketch with a few working interactions, not a build. The editor has five areas:

1. **Top bar:**
   - transport, tempo and cycle (4/4, 7/8, Teentaal…), and swing;
   - parts A–L, Fill, and a Morph slider between two parts;
   - Generate and Vary, with undo.
2. **Lane list** (left): role colour and name, mute and solo, level meter, length and rate, choke group, and a layer badge (S, Y, M or X for sample, synth, modal or mixed).
3. **Grid** (centre):
   - the cycle ruler, with tala marks when relevant;
   - each lane ends at its own length and then repeats faintly, so polymeter is visible;
   - velocity is shown as bar height and probability as fill;
   - conditions, ratchets and parameter locks have small marks;
   - echo ghosts are shown for lanes with delay sends;
   - the hat group is one lane with closed, open and pedal colours.
4. **Voice editor** (bottom): the selected lane's six macros, then its three layers, each with a source chip (Synth, Sample, Modal, Mixed) and its controls, and the lane's inserts and sends. Parameter-locked controls show their per-step value while a step is held.
5. **Generate panel** (right): the target (lane, group or part); the generator (Idioms, Map, Euclid, Tala, Evolve); its controls; the delay mode (leave room, echo completes, ignore); the seed; and Apply, which writes into the grid with undo.

A Mixer page shows lanes, buses, returns and sends with meters, and the effects graph. The rules shared by all Optisynth editors apply: the scroll wheel never changes values, drag edits are deliberate, and keyboard shortcuts are listed.

## 9. Prototype plan

Each phase ends with something Yan can hear or use, and with the checks the project requires: native captures for interface work, and a roll audit for anything that makes sound (lesson 187).

| Phase | Deliverable | Yan can |
|---|---|---|
| P0 Listening sketch | An offline engine: 12 lanes, Synth, Sample and Modal layers, idiom and Euclid generators, delay echoes. Renders of four kits in `build/auditions/`: minimal hypnotic techno (124 BPM), dub techno (120), organic in 7/8, and Teentaal (about 90). | Listen and say which voices and patterns are right before any interface work |
| P1 Instrument | The `drum.machine` node with the editor: lanes, grid, voice editor, the generate panel with idioms, Euclid and tala, echo ghosts, and a basic mixer | Program and generate parts in the app |
| P2 Depth | Parameter locks, conditions, ratchets, parts and morph, Evolve, the map, the effects graph with buses, returns, sidechain and rumble | Build evolving tracks |
| P3 Modules and extras | Drum voice, Groove generator and Rumble as modules; Tap Drum groove import; kit and lane saving | Use parts in other patches |

**Acceptance examples:**
- **Hats:** "Generate hats" on a techno part gives off-beat or contoured hats, never random clutter. Muting the hat group leaves the kick and clap figure intact.
- **Polymeter:** a 5-step perc lane against a 16-step kick shows "realigns after 5 bars" and sounds that way.
- **Tihai:** the tihai builder's last hit lands on sam in Teentaal, Jhaptaal and Rupak.
- **Delay:** with a dotted-eighth delay on the perc lane, *Leave room* produces no hit on a position where an echo above −12 dB lands, and *Echo completes* produces a figure whose echoes are audible in the render.
- **Mixed voices:** a mixed kit (sample transient on a modal body) can be morphed and parameter-locked with the six macros.

## 10. Questions for Yan

1. Name: keep "Drum machine" for now, or choose a name?
2. Is 12 default lanes (up to 16) right?
3. For the first listening sketch, which comes first: minimal hypnotic techno, dub, organic, or tala?
4. May the patterns in your demo sets (read offline from the .als files) seed the map, and may your sliced hits (CS-80, Synplant, wavestate) be used in the prototype kits? They would not be shipped without your decision.
5. Should the prototype stay inside Optisynth (recommended), or start as its own app?
