# Optidrummer: concept and prototype design (requests 224, 227–230)

Status: P0 built (request 229) and extended (request 230). P1 shipped in 0.0.67 (requests 231–233): the `drum.machine` rack node with its own editor and the header shortcuts (request 232). See sections 11–13. Research and sources: [DRUM_MACHINE_RESEARCH.md](../research/instruments/DRUM_MACHINE_RESEARCH.md). Interface mockup: [docs/ui/drum_machine/mockup.html](../ui/drum_machine/mockup.html).

The instrument is called **Optidrummer** (request 230). The file names keep "drum machine".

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

## 10. Questions for Yan and his answers

| Question | Answer |
|---|---|
| 1. Name | **Optidrummer** (request 230) |
| 2. 12 default lanes, up to 16? | 12 is fine to start (request 230) |
| 3. Which style first? | Organic first, then techno, both minimal and psychedelic, with evolving polyrhythms, shifting sounds and more subtle textural elements (request 230) |
| 4. Demo-set patterns and sliced hits | Not answered yet: neither is used |
| 5. Inside Optisynth or its own app? | Not answered yet: it stays inside Optisynth |

## 11. P0 engine as built (request 229)

Yan: "ok go ahead and start bulding - remember, samples + synthesis + modelling". The five questions in section 10 were not answered, so the recommended defaults apply: the working name, 12 lanes, all four styles, and the engine inside Optisynth. Yan's own sliced hits are not used until he answers question 4.

### Code

| File | Contents |
|---|---|
| `src/drum/drum_dsp.h` | 48 kHz primitives: TPT state-variable filter, one-pole, rotation-form mode, Hermite delay, deterministic random and hash, Bessel J |
| `src/drum/drum_voice.*` | Layers, voices, macros, velocity and per-hit variation |
| `src/drum/drum_pattern.*` | Steps, lanes, cycles and talas, Euclid, role idioms, hat group, organic strokes, theka, tihai, echo map and delay-aware placement |
| `src/drum/drum_fx.*` | Tempo delay (ping-pong, dub tone and saturation in the loop, wow), eight-line FDN reverb, rumble, compressors, limiter |
| `src/drum/drum_machine.*` | Kit, parts and song; the sample-accurate sequencer, voice pools and choke, mixer, buses, sends, sidechain and master |
| `src/drum/drum_files.*` | WAV reading (16/24/32-bit PCM and float, onset and peak detection) and 24-bit writing; preparation only |
| `src/drum/drum_kits.*` | The four factory kits and the voice tour |
| `src/cli/drum_render.cpp` | `build/drum-render`: kits, voice tours, stems and the macro audit |
| `tests/test_drum.cpp` | 104 checks (`make test-drum`, also under ASan/UBSan with `make asan-drum`) |
| `tools/drum_samples/` | The VCSL manifest and fetch script |

`make drum-auditions` renders everything below. Playback is real-time safe: no allocation, locks or file access in `Machine::render` (a test counts allocations), and hits land on the same sample at any block size (an integer sample clock; a test compares block sizes 512 and 37).

### Engines

- **Synth.** Sine, triangle, band-limited saw, or six band-limited squares in the classic analogue metal ratios, each with a pitch envelope. A sine can take an FM pair with its own index envelope. There is noise with exponential, linear or clap envelopes (four contacts about 8 ms apart, then the tail), a filter (low, band or high) with an envelope, and a beater click. Setting the oscillator to 0 gives noise-only transients.
- **Sample.** Velocity layers and round robin, tune, start offset after the detected onset, fade-in (a softened start, as in the book's gallop kick), decay, low- and high-pass, reverse, and stereo. Cubic interpolation reads any source rate.
- **Modal.** Up to 24 decaying modes struck by a unit-area half-sine contact (its length follows hardness and velocity) plus band-limited contact noise. Eleven bodies:
  - **Calculated or physical:** an ideal membrane (Bessel modes, strike position and angle), tabla (harmonic, strokes na, tin, tun, te and tak), bayan (ge, ke and ge with meend), free bar, wood block, bell, plate (two-dimensional modes at the strike point), vessel (Helmholtz bass and shell modes, strokes hole, shell or both) and a dense metal body.
  - **Measured:** the frame drum and pakhawaj fits from the existing hand drum study.

  Tension glide is supported: a negative glide rises, as in a bayan meend.
- **Mixed.** A recording, or a noise burst when there is no file, drives the modal body, with an amount of dry sample on top. The input gain (`kMixedDrive` = 0.06) was measured so that a body excited by claves, darbuka or a concert bass drum sounds about as loud as the dry recording. The first version normalised each mode by its resonance and came out 24 to 35 dB too quiet.
- **Voice:** three layers (Body, Transient, Air), an attack, hold and decay envelope, drive, and the six macros applied at the strike (Tune, Decay, Tone, Snap, Blend, Drive). Variation changes pitch (±8 cents), level (±1.5 dB), start, strike position, filter and hardness on every hit.

### Sequencer and generators

- **Lanes and steps.**
  - Each lane has its own length (1–64) and step size, so polymeter is a lane property.
  - Steps carry velocity, probability (repeatable: hashed, not drawn), micro-timing, ratchets with a rising velocity ramp, articulation (closed, open and pedal hats; strokes), A:B conditions, fill-only, tune, and a per-hit delay throw.
- **Song structure:** parts and a song list with per-entry fill.
- **Voices and choke:** four voices per lane; mono lanes and choke groups.
- **Generators:**
  - Euclid; role idioms (kick, gallop, ghost kick, clap, rim, ride, shaker, tom, perc, blip, doum, tak, ghost, slap, bell); the hat group (off-beat, sixteenths and contour, with the open hat on the last off-beat and a closing hit); and organic strokes.
  - Tala: the Teentaal, Jhaptaal, Rupak, Ektaal and Dadra thekas with laya, and the tihai builder.
  - The echo map, with *Leave room* and *Echo completes* placement.

### Effects (fixed routing in P0)

- **Lanes:** each lane has a level and pan and sends to the delay, reverb and rumble.
- **Buses:** four buses (kicks, tops, perc, organic), each with a compressor.
- **Returns:** the delay also feeds the reverb (capped at 0.5). The reverb and rumble are ducked by the sidechain lane.
- **Master:** glue compression, gain and a limiter at −1 dBFS.

The patchable effects graph remains P2.

### Samples

The Ableton Factory Pack one-shots on this Mac are encrypted (`AIFC` with an `able` chunk) and cannot be read, so the kits use 122 one-shots (29 MB) from the [Versilian Community Sample Library](https://github.com/sgossner/VCSL). It is CC0, which allows bundling with the app later. The files cover:
- hi-hat, claps, small shaker, claves, woodblock, cowbell, agogo, tambourine, cajon, slit drum and suspended cymbal;
- darbuka, frame drum, bongos, congas, a snare without wires, and a concert bass drum.

`tools/drum_samples/fetch_vcsl.sh` fetches them into `build/studies/drum-machine/samples/vcsl/files` (not committed). Measured darbuka strokes: 1 is the doum (143 Hz, 0.7 s), 2 the tak (725 Hz, short), 3 a ka, and 5 a slap.

### Listening kits

`build/auditions/optidrummer/` (moved from `drum-machine-p0` in request 230), each with a "voices" file that plays every lane and articulation alone at three velocities:

| Kit | Engines heard | Song |
|---|---|---|
| Hypnotic 124 | Synth kick, ghost and gallop; sample clap with a synth clap tail; Mixed rim (claves into wood); hats of sample plus metal synth; modal ride plus cymbal sample; sample shaker on 12 steps; modal tom placed with *Echo completes*; Mixed perc on 5 steps (agogo into plate); FM blip on 7 steps; sample tumba | Intro, groove, full, break, full (20 bars) |
| Dub 120 | Synth kick with a cajon transient; Mixed rim with throws every other bar; dark hats; modal echo tom; dub clap; modal bell ping; conga; a big rumble | 16 bars, with a break |
| Organic 7-8 | Frame drum sample with a measured modal frame layer; darbuka tak and ka; modelled udu (hole and shell); modal frame slaps and finger ratchets; bongos; log drum on 9 steps; Mixed kick (bass drum into membrane); agogo bell; fill-only tambourine | 2+2+3 at 100 BPM, 19 cycles |
| Teentaal | Modal tabla (na, tin, tun, te) and bayan (ge, ke, meend); modal manjira; a hybrid sam boom; shaker in the dugun | Theka, theka with sam, dugun, theka with a tihai that lands on sam, theka |

### Checks and measurements

- **Tests:** 104 checks, including:
  - the tresillo, the realignment of 5 against 16 after five bars, and tihai landing on sam in Teentaal, Jhaptaal and Rupak;
  - an empty bayan in khali, *Leave room* and *Echo completes*;
  - the membrane fundamental following the note, na damping the tabla fundamental, and the tension glide;
  - velocity layers, round robin, pitch and reverse, Mixed ringing at the body's pitch, and the macro directions;
  - swing, ratchets, conditions, fills and probability; a closed hat choking the open hat;
  - no allocation in playback.
- **Level balance:** set from K-weighted (BS.1770) momentary loudness per stem against the kick or doum. Receipt: `build/reviews/drum-machine-p0/balance.txt`.
- **Macro audit:** each kit at default, each macro at both extremes, and all macros at +1 and −1, 56 renders. All are finite and audible, and none exceeds the ceiling. Receipt: `build/reviews/drum-machine-p0/macro-audit.csv`, following lesson 187.
- **Spectrograms:** in `build/reviews/drum-machine-p0/`. The Teentaal one shows the third tihai phrase landing on sam at 32 s.
- **Cost:** 12 lanes with all returns render at about 40× real time on one core.

### Not in P0

- Parameter locks beyond tune and delay throws; Morph, Evolve, Map and Variation.
- The effects graph and inserts per lane.
- Tap Drum groove import and kit or lane saving.
- The `drum.machine` node and its editor (P1).

The engine is not yet part of the app build.

## 12. Evolving polyrhythms, shifting sounds and textures (request 230)

Yan: "I'd also like more subtle textural rhythmic elements, but organic first then techno, but more minimal psychedelic evolving polyrhythms with shifting sounds". Each item below is a function of the song position, or of the hit count in the order of play, so renders repeat exactly and timing does not depend on the block size.

**Evolving patterns.** Each lane pattern has an `Evolve` setting:
- **Rotation:** the figure moves by N steps every M loops.
- **Live Euclid:** the hit count swells between two values over a period in cycles. Empty steps take the evolve velocity, and the first step is accented.
- **Density swell:** probability rises and falls over a period, so a lane fades in and out.

These combine with lane lengths and step sizes. The new kits use lengths of 5, 7, 9, 10, 11, 13 and 15, and eighth-note triplet lanes of 12 against 16.

**Shifting sounds.**
- **Drift:** each macro and the pan of a lane move slowly on their own phase of one period, measured in cycles. The motion is a sine blended into a smoothed random walk (wander), so lanes move against each other.
- **Timbre sequences:** up to 16 entries of macro offsets and articulations, advanced by each hit. A five-entry sequence over a seven-step lane repeats every 35 hits. Examples: the udu alternates between hole and shell and between 0, +3, +7, −2 and +5 semitones; the FM blip steps through pitch and Tone.
- **Step locks:** each step can offset the six macros.
- **Tone and FM:** Tone now also deepens FM, so drifting Tone shifts FM sounds as well as filtered ones.

**Textures.**
- **Scattered strikes:** a modal layer can strike up to 16 times in a short window, densest at the start and fading. This makes seeds (a small wooden body) and seeds in a gourd (the shell of a small vessel).
- **Dust:** a Scatter noise shape on the synth gives a cloud of tiny high bursts.
- **Swish:** band noise that swells in over 38 ms and closes as it falls.
- **Drip:** a sine that rises quickly into its note.
- **Pan:** a lane's pan spread gives each hit its own place in the stereo field, and drift can move the pan.

**New kits (organic first).**

| Kit | What moves |
|---|---|
| **Organic drift** (96 BPM, 36 bars) | <ul><li>Frame-drum doum on 0, 6 and 10, with Tone and Decay drifting.</li><li>Modelled udu on a live Euclid of 2 to 4 hits over 7 steps, rotating, with a five-step stroke and pitch sequence.</li><li>Darbuka tak, swelling.</li><li>Ka ghosts that fade in and out.</li><li>Modal frame slaps and fingers as eighth-note triplets on a live Euclid of 3 to 7 hits over 12.</li><li>Textures: seeds on 11 steps, rotating; dust on 9; a drifting shaker; a pitched log drum on 10; a tine with a four-note sequence on 13 and a slow detune; brush swishes moving across the stereo field; drips on 15.</li></ul> |
| **Psychedelic 126** (126 BPM, 48 bars) | <ul><li>Swept synth kick and rumble.</li><li>Contour hats with Tone and Decay drift and a density swell.</li><li>Mixed rim on a live Euclid of 3 to 6 over 16, rotating every four bars.</li><li>FM blip on a live Euclid over 7 with a five-entry pitch and Tone sequence.</li><li>Plate ping on 5 with a slow detune.</li><li>Bell on 9.</li><li>Shaker on 12.</li><li>Textures: seeds in a gourd on 11, dust on 13, drips.</li><li>Membrane triplets on a live Euclid of 2 to 5 over 12.</li><li>A sparse clap with reverb.</li></ul> |

**Levels.** The textures are set to sit 17 to 20 dB (K-weighted) under the kick or doum. The main voices keep the balance of section 11. Receipts: `build/reviews/optidrummer/balance-new-kits.txt` and `balance-p0-kits.txt`.

**Checks.** 124 checks pass, also under ASan and UBSan. They cover:
- rotation every two loops;
- live Euclid following its swell (2 to 6 hits);
- density from sparse to full;
- drift staying in range, repeating, and differing per target;
- the timbre sequence retuning hits and switching articulation;
- a step lock retuning its hit;
- scattered strikes and dust producing several onsets;
- pan spread moving hits across the stereo field.

The macro audit now covers six kits: 84 renders, no failures (`build/reviews/optidrummer/macro-audit.csv`).

## 13. P1 in the app (requests 231–232)

Yan: "its fine Im not getting into fine tuning yet, just build". During the build, Yan asked for "header shortcuts for sequencer and drum machine window opens".

**The node.** `drum.machine` ("Optidrummer", Engines family) is one rack module.
- **Ports:** a stereo output and a notes input. Every octave from C plays the 12 lanes, so the keyboard, the typing keys or a patched sequencer can play lanes.
- **Transport:** it follows the shared clock. It loops the song, or one part without resetting its lanes. When stopped, only the tails ring.
- **Runs once:** it is global-only, so it never runs per voice.
- **Parameters** (101) can be moved, saved and rolled like any other:
  - globals: kit, what plays (the song or part A–L), fill, level, and run with transport;
  - per lane: mute, level and offsets on the six macros.

  Rolls vary only the continuous lane macros (decay, tone, snap, blend, drive). The kit and part choices never roll.
- **Patterns** are saved with the patch as plain text (`drum` on the node, `src/drum/drum_arrangement.*`). A patch without them uses the kit's own.
- **Edits on the audio thread:** step edits publish whole snapshots through a lock-free exchange, like the Performance sequencer's, so the sound keeps playing. Playheads, lane hit counters and editor pads come back through atomics.
- **Kit changes** rebuild the node off the audio thread with that kit's patterns. The lane offsets reset; what plays, fill, level and run carry over.
- **Samples:** the CC0 factory samples ship inside the app at `Contents/Resources/Optidrummer`. They are staged at build time by `tools/drum_samples/stage_bundle.sh` (which fetches them when missing) and loaded once from there. The loader uses POSIX calls, because the app's macOS target lacks `std::filesystem`.

**The editor** (`app/OptidrummerEditor.h`), 1280 × 860, minimum 1180 × 760:
- **Header:** kit, what plays, Play, Hold Fill, tempo, level, Undo and Redo (Cmd-Z, Shift-Cmd-Z, 64 levels).
- **Part tabs** (editing is separate from what plays; the playing part is underlined), Copy to new part, and Delete part.
- **Twelve lanes:**
  - Each lane shows its role colour, a hit light, its name (click to hear it), length, rate, its live or rotating state, and M to mute.
  - Each lane's steps run at its own length. Velocity shows as bar height, probability as opacity, plus marks for articulation, ratchets and fill-only steps, and the playhead.
  - Click toggles a step; Shift-click sets velocity, right-click articulation, and Alt-click probability.
- **Lane inspector:**
  - length and rate (1/32 to 1/2, with triplets);
  - Write Euclid (hits and rotation), Role pattern (the role's idiom) and Clear lane;
  - live Euclid (from, to, and over how many cycles), rotation every N loops, and the density swell;
  - the six macro offsets and the lane level.
- **Song strip:** each entry is a part and its cycles, with Add, Remove, Part, −, + and Fill.

The rack card is a launcher like the Performance sequencer's. It shows the kit, what plays and the twelve lanes with their lights, and has an Open Optidrummer button. In the Panel view the automatic layout gives Open Optidrummer, Plays, Fill and Level.

**Header shortcuts (request 232).** Row two of the header gains Sequencer (step icon) and Drums (drum icon), after the position display. Each opens the window of the first such module in the patch: a pattern, performance or reference sequencer, or an Optidrummer. A button is disabled when the patch has none, and its tooltip says so. At the 1120 px minimum the buttons show their icons only. The header layout checks cover both.

**Factory presets.** Optidrummer / Organic drift, Psychedelic 126, Hypnotic 124, Dub 120, Organic 7-8 and Teentaal (starters 55–60, Percussion, Modular view). "Keep current sequence" no longer adds the old sequencer to an Optidrummer patch, which carries its own.

**Checks.**
- **Command line:**
  - The modular suite has 734 checks (up from 695); make test and the 124 drum checks pass, the drum checks also under ASan and UBSan. Under the sanitizers, the modular suite passes the Optidrummer checks with no errors, then stops at an existing wall-clock benchmark: eight grain voices must render 10 s in under 2.5 s (`tests/grain_checks.h`), which the sanitizers' slowdown defeats.
  - The new modular checks cover: the module's ports and parameter layout; every kit playing in stereo with the transport; playheads and hit counters; silence when stopped while a key still plays lane 1; saved and live patterns; muting; refused out-of-range values; the text round trip for every kit; refused damaged text; and rendering without allocation.
- **Native suite** (candidate app, no audio device): every receipt passes. The Optidrummer receipt covers:
  - the starter with its launcher and exchange, and the Drums shortcut opening the editor;
  - captures at the normal and minimum sizes and of the card;
  - a step click editing the saved pattern, surviving save and load, and undone by Undo;
  - the starter playing offline in stereo;
  - a kit change to Teentaal with the window kept open;
  - the Sequencer shortcut opening a performance sequencer;
  - the bundled samples found.

  Captures and receipts: `build/reviews/optidrummer-p1/` (branch build) and `build/reviews/0.0.67/` (the delivered build).

**Not yet.** Parameter locks and conditions in the editor (the engine has them), Morph, the groove map, the effects graph, multi-step undo across kit changes, saving kits or lanes on their own, and the Drum voice, Groove generator and Rumble as separate modules (P2–P3).


### Editing one hit in 0.0.75

Open **Drums → Edit hits** and click a cell. The gold outline shows the selected hit. Its lane, step number and part appear above the controls. Selection leaves the hit playing. **Lane controls** returns to the quick grid, where a plain click adds or mutes a programmed hit. **Mute hit** keeps all settings for recall. **Clear hit** removes the programmed data. On a live Euclidean lane, the generator can still supply a cleared hit, so use Mute to silence that position.

Velocity and probability use percentages. Timing moves a strike up to half a step early or late. Ratchets divide a step into 1–8 strikes. **Loop length** counts passes through this lane and **Play on loop** selects the pass. A short song entry can end before the selected pass arrives. **Fill only** follows the held fill or a fill song entry. The stroke menu shows the kit articulations. Lanes with a timbre sequence can follow it or fix the stroke for one hit. The six sound offsets add to the lane settings for this strike.

**Delay throw** uses the kit delay. The normal throw briefly opens the lane send. **Last repeat only** sends the final strike and its own tail, keeping other voices out of the extra send. The ordinary lane delay and reverb still sound. **Roll role hits** regenerates only the selected lane's steps and retains its timing and evolution. Undo restores the exact previous pattern.

In **Optidrummer / Fourth-cycle rim**, Organic drift’s doum and neighbouring lanes keep their original parts. Tak step 15 has two strikes on pass four, a shorter decay and an 85% final-repeat throw. At 96 BPM the rim strikes fall at 9.6875 and 9.765625 seconds from the start. The first added delay return appears at 10.2345 seconds. The dry audition turns only that extra send down to zero.


## Writing a drum part

Open **Drums**, choose a part and click **New variation…**. The editor copies the part, writes the response and loops the copy immediately. The original part and the song chain are preserved. **Undo** returns to the previous part and playback selection. Choose **Song** to hear the chain again. To include the new part in the song, add an entry and select its part letter. Muted and zero-level lanes are skipped when choosing the response. A dimmed variation has no suitable lane, free placement or compatible paired grid in this part.

| Variation | What you hear |
| --- | --- |
| Ghost answers | A few quiet, slightly late strokes on the ghost hand or a rim, tak or clap. The generator uses empty weaker positions, leaves programmed strokes intact and gives new strokes individual probabilities. |
| Interlocking tops | A shaker, hat or ride fills gaps between written hat accents, or between bass strokes when there is no separate hat lane. Accents and quieter strokes share one line. Different lane lengths can move that relationship on later cycles. |
| Dub throws | A sparse tom, blip, bell or percussion line leaves the first two repeat positions free at the kit's delay time. Only the last hit of each double gets the extra send. The kit's underlying send remains audible. |
| Tihai to sam | On a matching full-cycle dayan/bayan grid the two hands play a three-bol phrase three times. The last Dha strikes with both hands on step one when the part loops. This operation belongs to the tabla kit. |

Tops and dub write a new response on one lane and turn off that lane's automatic evolution so the written rests can be heard. Other lanes keep their evolution, velocities, locks and timing. Ghosts add strokes without removing the lane's existing motion.

**Stroke sounds…** opens the selected lane's articulations. Choose a stroke, then its **Soft** or **Strong** slot. Choose a cabasa rub, guiro scrape, clave, snare tap or other sound from the grouped list, browse the full bundled library, or open a personal WAV. A single recording covers all velocities. With both assigned, velocities below half select Soft and those at or above half select Strong. Clearing both restores the kit voice for that stroke. Choosing another kit replaces the sounds and patterns. The folder for personal WAVs is remembered during the session.

Bundled references travel by filename. Personal WAVs remain at their original paths, with their fingerprints stored on save. Optisynth prepares the samples before swapping the playing rack. Each edited stereo stroke shares its decoded audio with the rack's sample bank. The 16 added VCSL recordings were available in the Tap Drum archive and are included in the existing CC0 manifest. No recordings from the personal Audiopool libraries are redistributed. [VCSL manifest](../../tools/drum_samples/vcsl_manifest.txt)

**Hide and grain** plays two bars of doum and cabasa, then two bars with a ghost-hand answer. **Wood into wire** plays two bars of claves over a kick, then gives the echo tom a last-repeat throw. Both are editable factory patches in the Drums category.

The distinction between an anchor and an answer comes from Optiseq's genre cards. Opticompose's linear-drumming and dub studies informed the placement of upper strokes and the space for repeats. Tap Drum's separation of a strike recording from a performance informed the sound assignment. The ghost timing and probability ranges are compositional choices. [Optiseq genre cards](../../../ableton/sequencer/docs/research/drum_genre_rule_cards.md) · [Opticompose rhythm studies](../../../optimystery-compose/research/drum_patterns_reference.md) · [Tap Drum guide](../../../drumIdea/docs/USER_GUIDE.md)
