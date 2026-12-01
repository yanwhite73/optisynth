# Drum machine research (requests 224, 227, 228)

Yan, 1 December 2026: a drum machine for techno, ambient, downtempo, organic drums and tala. It should cover samples, synthesis, modal modelling and mixed modes; generative sequencers; awareness of hi-hat patterns and delay lines; and a fully modular effects section. It should generate polyrhythmic lines, patterns, parts and evolving sequences. Inspiration: Microtonic, Battery, modular drum machines and sequencers, and organic drums such as frame drum and udu. Request 228 adds: "this might be best as a more standalone instrument, though elements could be represented as modules".

The design that follows from this research is [DRUM_MACHINE.md](../../architecture/DRUM_MACHINE.md).

## 1. Yan's own material

Locations are in [REFERENCE_MATERIAL.md](../../project/REFERENCE_MATERIAL.md). Everything here was read offline; no Live set was opened in Live.

**The techno demo sets** (`~/Music/Ableton/Sets/electronic/minimal hypnotic techno/`, 19 sets, plus `electronic 1/`) show how Yan actually builds drums:

- **Tempo.** 120 or 126 BPM in 17 of the 21 sets; the others are 95, 122, 134 and 136.
- **Drum racks appear in only 10 of the 21 sets.** The others build drums from separate tracks.
- **Kicks are layered.** Track names include kick, kick 2, ghost kick, extra kick, club kick and fat kick.
- **Hats are assembled from parts:** dynamic closed hat, 909 closed hat, air hat, hh noise tail, hh overtone 1 and hh overtone 2. A single hat sound is built from a noise tail and separate overtone layers.
- **Other tops:** ride, clap or meaty clap, shakers, tube toms and 909 toms.
- **Sliced recordings are used as percussion:** CS-80 percussion hits, Synplant hits and wavestate resamples, cut into dozens of short slices.
- **Devices.** Every set has a Delay or Echo device. Also common: Drum Buss (19), Operator for FM drums (19), Reverb, Glue compressor, Roar, Simpler, Hybrid Reverb, Echo, and Corpus as a resonator (13). The Max for Live devices include Gated Delay, Vector Delay, PitchLoop89, Convolution Reverb, the drum synths DS HH and DS Cymbal, and the SQ and ML-185 step sequencers.

The matching mixdowns are in `~/Music/mixdown/Techno (2025)/` (`2b`, `3a`, `4a`, `5a`, `6b`, `dub poly 1`, `movement`) and can serve as listening references.

**Yan's notes** (`Code/documents/music theory and technique/`):

- *Psychedelic minimal hypnotic techno* and *ambient techno*:
  - the kick stays on a strict 4/4 while the parts above it run at odd lengths (5, 7, 9, 11, 13 steps), so the downbeat seems to move;
  - the system should state when the loops realign, for example 5 against 7 takes 35 cycles;
  - FM percussion supplies the "bloop", "click" and "dripping water" sounds;
  - a slow filter breathes a dense percussion loop in and out of hearing over about 32 bars.
- *Dub techno*: delays at a dotted eighth or a quarter note; returns that feed back, ridden to the edge of self-oscillation; sidechain ducking of the wet sound by the kick; and "rumble", a kick's reverb or delay tail low-passed below about 150 Hz.
- *Dead Can Dance drums*:
  - frame drum, daf, darbuka, djembe and timpani layered over 12-bit digital drum-machine hits;
  - compound meters (6/8, 7/8, 9/8, 12/8);
  - velocity and timbre that never repeat exactly, following doum (centre) and tak (rim);
  - long, dark reverbs gated by the percussion transients;
  - tape saturation with wow and flutter.
- *Agent Ableton techno strategies*: delay and reverb returns feeding each other with the loop gain capped (0.95 is suggested); kick-keyed sidechains.

**The Secrets of Techno Production** (Attack), Yan's scanned copy. These are study notes in our own words; page numbers are the scan's PDF pages.

- **Layered kick roles** (pp. 27, 49):
  - a main kick on the four beats;
  - a "gallop" kick on the second to fourth sixteenths of each beat. It is pitched up an octave, its sample start is moved about 10 ms in to soften the attack, and its velocities follow a strong, medium, weak pattern;
  - an off-beat kick whose transient is skipped and whose attack is slowed, so it sounds reversed;
  - quiet ghost kicks before beat 3 and before the turnaround.
- **Hat roles** (pp. 29, 45, 49):
  - a closed hat on every off-beat;
  - sixteenth lines whose velocity shapes strong and weak positions over two beats;
  - a second, darker hat a tritone lower;
  - an abrasive open hat, usually on the last off-beat; moving it is a deliberate variation;
  - shakers on every sixteenth with every third accented, which gives a three-against-four "ta ta ta tss";
  - toms on the second and fourth sixteenths, away from the kick and bass;
  - sparse percussion hits placed across four bars.
- **Delay as rhythm** (p. 29): a single tom sent to a ping-pong delay with no feedback gives exactly one echo on each side. A reverb on the delay softens the echoes. The echoes are part of the pattern.
- **Groove** (pp. 12, 45, 133):
  - velocity is the main source of groove;
  - swing pulls the sixteenth grid towards a sixteenth-triplet grid, as on the Linn LM-1;
  - a groove template can be applied at partial strength, for example an MPC 16 template at 50%;
  - grooves can be extracted from audio.
- **Step sequencers** (pp. 117–118): per-step pitch, length, velocity and accent; odd pattern lengths for polyrhythm; ratchets; a 1.5-beat loop against a four-beat kick.
- **Bus processing:** parallel glue compression (about 40% wet) and a Drum Buss-style resonant boost tuned to the kick's fundamental, related to the track's key (p. 81).

## 2. Existing Optisynth parts

- **Drum and percussion voices:**
  - `drum.analog`;
  - `drum.frame` and `drum.pakhawaj`, which are stroke-mapped hand drums ([HAND_DRUM_ACOUSTICS](../modules/HAND_DRUM_ACOUSTICS.md));
  - `drum.skin_vessel` (frame drum to udu) and `drum.droplet` ([ORGANIC_PERCUSSION](../modules/ORGANIC_PERCUSSION.md));
  - Weft's drum models (Plaits);
  - Aether and Halo as resonators;
  - the modal synth and `modal.voice`.
- **Samples:** the sample player and the grain sampler, with saved paths and tags under way in another session.
- **Sequencers:** Orbit (four Euclidean rings), Euclidean, Probability grid, the four-track Performance sequencer, Pattern / Motion, Memory loom, and Randomise with roll ranges.
- **Effects:** Twin loops, the dual looping delay, Mala, Cumulus, stereo delay, chorus and Prism tank.
- **Related projects:**
  - *Optimystery Compose* has groove measurements from 465 Groove MIDI performances (Magenta's Groove MIDI Dataset, CC BY 4.0) and an 18-sample CC0 frame-drum bank from VCSL;
  - *Tap Drum* (`Code/drumIdea`) turns tapped recordings into drum patterns with a groove amount, a possible way to enter or extract grooves;
  - *Optiseq* holds the Berlin School sequencing research.

## 3. External references

**Microtonic (Sonic Charge, closed source).**
- **Voices:** eight synthesised channels. Each mixes an oscillator (sine, triangle or saw, with pitch modulation) and a noise generator (low-, band- or high-pass filter, with exponential, linear or modulated envelopes), with distortion and EQ in the mix section, and velocity sensitivity for level and pitch modulation.
- **Patterns:** 12 patterns (A–L) of up to 16 steps, with normal and accented triggers, chained, and synced to the host.
- **Morph** (version 3): interpolates between two patches.
- **Randomisation:** "smart alteration and randomisation".
- **Lesson:** a small, fixed set of parameters per channel makes every drum quick to shape, and morphing is a performance control.

Sources: [product page](https://soniccharge.com/microtonic), [manual mirror, architecture](https://www.manualsdir.com/manuals/349731/sonic-charge-microtonic.html?page=4).

**Battery 4 (Native Instruments, closed source).**
- **Cell matrix:** up to 128 cells in 8 rows (A–H) by 16 columns. Each cell holds up to 128 samples, layered or split by velocity, and has a colour (kicks and snares have their own).
- **Editing:** Ctrl/Cmd-click edits several cells at once, and a row or column header selects the whole line.
- **Pages:** Main, Effects, Modulation (two LFOs, a modulation envelope, slots), Setup (voice groups, with exclusive groups for choking) and Editor.
- **Routing:** each cell goes to the master, one of four buses or a direct out. The master page has reverb, delay, filter/EQ, compressor, transient master, saturation and limiter.
- **Lesson:** a kit is a grid of cells routed to buses, and many cells can be edited together.

Source: [Battery manual, Cell Matrix](https://docs.native-instruments.com/online-guides/battery-manual/en/cell-matrix).

**Grids (Mutable Instruments; AVR code, GPL-3.0, so study only).**
- **Method:** a two-dimensional map, built by machine learning from drum loops, gives a rhythmic skeleton for kick, snare and hat at any X/Y position. A density control per channel then adds or removes notes in the skeleton's order of importance.
- **Controls:** chaos perturbs the densities, adding rolls and ghost notes; accent outputs mark structurally important steps; a Euclidean mode sets cycle length and fill per channel.
- **Use here:** the method is a good model for "generate, then thin or thicken". The map data and code must not be copied. Our own map would come from Yan's patterns, the book's idioms written as rules, and the CC BY Groove MIDI measurements.

Sources: [manual](https://pichenettes.github.io/mutable-instruments-documentation/modules/grids/manual/), [open-source page and licence](https://mutable-instruments.net/modules/grids/open_source/).

**Elektron sequencing (closed source; concepts only).**
- **Per-step control:** parameter locks (one step changes any sound parameter), micro-timing, retrigs and per-track length and scale for polymeter.
- **Trig conditions:** a probability; A:B, which plays on the A-th of every B cycles; FILL; and PRE and NEI, which follow the previous condition on the same track and on the neighbouring track.
- Some details here come from user forums rather than the manual, so the exact rules should be checked against an Elektron manual before copying a behaviour.

Sources: [condition discussion](https://www.elektronauts.com/t/nei-and-pre-trig-conditions/51959), [Digitakt notes](https://davetron5000.github.io/synth-docs/synths/elektron-digitakt.html).

**Tala (Hindustani).**
- **Terms:** a tala is a repeating cycle of beats (matras) grouped into sections (vibhags). Sam is the first beat, the strongest point and the landing point of phrases. Khali is the "empty", waved section.
- **Examples:**
  - Teentaal: 16 beats in 4+4+4+4, sam on 1 and khali on 9;
  - Jhaptaal: 10 beats in 2+3+2+3, khali on 6;
  - Rupak: 7 beats in 3+2+2; sources disagree on whether sam and khali share beat 1.
- **Theka:** the defining phrase of bols (stroke syllables such as dha, dhin, na, tin, ta, ge and ke). For Teentaal it is dha dhin dhin dha in each section, with the khali section unvoiced (na tin tin na).
- **Tihai:** a phrase played three times so that it lands on sam.
- **Laya:** the density level, at single, double, triple or quadruple speed.
- **Use here:** strong and weak positions, a landing point and stroke roles map directly onto a cycle ruler, accent maps and generators.

Sources: [Teental](https://en.wikipedia.org/wiki/Teental), [Jhaptal](https://en.wikipedia.org/wiki/Jhaptal), [Rupak](https://www.wikipedia.org/wiki/Rupak_Tala), [NIOS Hindustani music text](https://www.nios.ac.in/media/documents/Hindustani_Music_242/hindustanimusictheorybook1/HMB1Ch3.pdf).

**Euclidean rhythms** (Toussaint, "The Euclidean algorithm generates traditional musical rhythms", 2005): k hits spread as evenly as possible over n steps reproduce many traditional patterns. This is already implemented in Orbit and Euclidean.

## 4. Licences

| Source | Licence | Use |
|---|---|---|
| Plaits drum models (in the tree), and Peaks drums | MIT | Adopt after review |
| Grids | GPL-3.0 | Study the method only; build our own map |
| Microtonic, Battery, Elektron | Closed | Concepts only; no names, layouts or presets copied |
| Groove MIDI Dataset (via Compose) | CC BY 4.0 | Measurements may inform generators, with attribution |
| VCSL frame-drum bank (via Compose) | CC0 | May ship |
| Yan's sets, slices and recordings | Yan's own | For Yan's kits; whether to ship them is Yan's decision |
| *The Secrets of Techno Production* | Copyrighted | Study notes in our own words only |

## 5. What this means for the design

1. **One instrument, not a module per drum** (request 228). A kit of lanes, each with a layered voice, shares one sequencer and one effects section. Some parts can appear as rack modules, for example a single drum voice, the groove generator and the rumble generator.
2. **Layers inside a voice.** Yan already builds one hat from a noise tail and overtones, and one kick from several kicks. A voice therefore needs body, transient and air layers. Each layer can be synthesis, a sample, a modal body, or a sample or noise exciting a modal body (the "mixed" mode).
3. **Roles drive generation.** A lane has a role (kick, gallop, closed hat, open hat, shaker, clap, rim, tom, perc, doum, tak, bass stroke…). The generators use the role's idioms, so "generate hats" produces off-beats, sixteenth velocity contours or three-against-four accents rather than random hits.
4. **The cycle is explicit.** 4/4 bars, compound meters and talas define strong and weak positions and a landing point. Generators, accents, fills and tihais follow it.
5. **Polymeter is a lane property.** Each lane has its own length and rate, and the interface shows when the lanes realign.
6. **Delay awareness.** The sequencer knows each lane's delay send and the delay time, so it can show echo positions on the grid and generate around them: keeping them clear, or leaving a single hit for the echoes to complete.
7. **Velocity and micro-timing are first-class**, with swing, partial-strength groove templates and role-based humanising.
8. **Effects as a small patchable graph:** inserts per lane, four buses, returns that can feed each other with the loop gain capped, kick sidechain, rumble, and gated reverb keyed by transients.
