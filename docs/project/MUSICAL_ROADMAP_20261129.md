# Musical roadmap review · 29 November 2026

Yan’s brief calls for an instrument he can compose and perform with, where a saved sound carries its phrasing, routing and movement. His listening feedback gives two starting points: the movement in Copper’s delay and the musical interaction of Halo with Cumulus. The new Aether arrangements are ready for audition. Their musical usefulness still needs Yan’s judgment. [Requests and feedback](USER_REQUESTS.md) · [Aether auditions](../research/modules/AETHER.md#musical-patches-request-171)

## Two patches to make with the current rack

| Study | Composition and signal path | Listening test |
|---|---|---|
| Shifting accents | Program a seven-step upper figure over an eight-step lower accent pattern, on the same sixteenth-note clock. Save independent part levels and a separate delay return. Over 56 steps the same accents meet again. | Mute the delay and follow where the upper note lands on each low accent. Restore the delay and mute the upper source mid-phrase. Its echoes should still have somewhere to go. |
| Played phrase and answering echo | Enter a hand-shaped, quantised two-bar phrase. Keep an early pickup, one held accent, and a whole beat where the player leaves space. Feed a filtered repeat into that gap. Give the player one control over what recirculates. | At matched level, the dry phrase should be recognisable on its own. With the delay up, a quieter, differently coloured copy of an earlier note should become the answer. Test turning the control during the rest. |

The first study follows Roach’s accounts of combining sequences of different lengths. The second draws on Rich’s account of performed, quantised material on *Filaments*. The track credits for *Neurogenesis* establish tunings, while its exact sequencer and delay routings remain open questions. Rich’s cloud-oscillator work suggests another source study using a bank of moving oscillators. Cumulus processes incoming audio into grains. Those ideas warrant separate auditions. Keep pads, leads and ostinatos as individually playable presets, with distinct registers, articulation and controls. [Artist research and track credits](../research/instruments/RICH_ROACH_PATCH_STRATEGIES.md)

## Modules worth building

1. **Finish Cumulus.** The four stock Clouds modes already play. Make a frozen capture travel with a saved preset, then finish the remaining Parasites modes. Demonstrate recall by capturing a short struck sound, saving, reopening and playing the texture without the source running.
2. **Port the 4ms Dual Looping Delay firmware.** This is the next new device most directly supported by Yan’s delay feedback. Give A a short rhythmic answer and B a longer phrase the player can capture and hold. Make both returns separately audible. Check clock changes, hold and release while the other side continues. The current dual-delay module is a manual-based model.
3. **Follow with 4ms Spectral Multiband Resonator and Ensemble Oscillator.** Give the resonator a dry percussion input so the player can hear it turn a transient into pitched colour. Demonstrate the oscillator as a sustained pitched source before adding effects. Keep the deeper repeater and reverb designs in the standing programme. [Module order and fidelity criteria](MODULE_PROGRAMME.md)

## Sequencer directions

| Priority | Instrument | First performance test |
|---|---|---|
| 1 | Independent held-note arpeggiator, usable with any voice. Separate rhythm from when the next chord tone is selected. Add latch, octave order and capture to editable notes. | Hold a new chord across the bar line while the rhythm continues. Release latch cleanly. Capture a good pass, reopen it and edit one note. |
| 2 | A Marbles-style sequencer with memory. Set rhythmic and melodic variation separately, lock a phrase, then release one stream. | Keep an eight-step rhythm while pitches evolve. Lock a pitch pass the player likes and recall that exact result from the preset. |
| 3 | A percussion sequencer organised around stroke roles. Place the return to the start of the cycle, constrain hand alternation, and vary ghost strokes independently of main accents. A separate upper lane carries shaker or hat subdivisions. | Mute the upper lane and the drum phrase should keep its identity. Vary one cycle, then land the return with the same accent and hand assignment. |

Performance already handles arranged pattern banks, Probability offers weighted pitch choices and Orbit interlocks Euclidean rings. These new instruments each need a particular performance gesture and editor. Reuse the clock, transport and save/recall underneath. [Sequencer research](../research/sequencers/SEQUENCER_MODELS_RESEARCH.md) · [UI workflow comparisons](../ui/sequencers/WORKFLOWS.md)

## Percussion and host integration

Concentrate the next drum work on frame drum and pakhawaj. For stopped frame strokes the model’s soft and hard peaks measured 95 and 88 Hz against recorded peaks of 135 and 139 Hz. The medium pakhawaj bass decayed about 50 ms early. Compare open, stopped, rim, bass and ghost strokes across force and contact position using held-out recordings. Audition synthesis alone and the hybrid with a locally mapped contact sample at matched level. [Measurements and remaining discrepancies](../research/modules/HAND_DRUM_ACOUSTICS.md)

For agent-assisted composition in Ableton, the platform milestone is a modular Optisynth VST3 with stable macro identities and a way for Opti to discover useful destinations in the saved patch. Test automation recall across preset changes and measure callback load with released voices, delay tails and live modulation still sounding. Publish the active graph, voice count and buffer size alongside the measurements. [Current host status](STATUS.md) · [Active graph architecture](../architecture/ARCHITECTURE.md)


## Build progress, 29 November

0.0.45 adds the two listening studies above, the chord arp and its capture, and **Turning Chords** to exercise the note input from a Performance score. The metered mixers and transport's dedicated sequencer roll are part of this milestone. 0.0.46 brings together the firmware delay and two-lane memory sequencer from the parallel builds, with the complete **Shuttle glass** and **Passing thread** factory patches. [Controls and preset guide](STATUS.md)
