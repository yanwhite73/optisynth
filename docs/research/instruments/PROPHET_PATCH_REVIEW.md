# Review of the six Prophet keyboard patches in 0.0.102

Request 326, 6 December 2026. Reviewed the factory definitions in commit 6093df9 and the installed 0.0.102 standalone. The installed 0.1.8 VST3 predates this batch. The audio references are Claude’s saved offline renders of the corresponding Prophet V3 programmes. Hardware fidelity and musical preference remain listening questions.

## Findings

1. **Clangerous bells misses the interval that identifies the reference.** On held C4, the reference’s strongest partial is 362 Hz, with 263 Hz only 4.3 dB lower and a third component at 99 Hz. In the shipping graph, 263 Hz dominates and the next distinct peak is already 23.9 dB down. Bypassing reverb retains the discrepancy. The dry fit distance looks good because the 263 Hz and 362 Hz peaks fall in the same analysis band. Compare individual sustaining partials and their levels before accepting an FM bell fit.
2. **Electric piano ships a different oscillator mix from the one fitted.** The fit template explicitly sets saw to zero on both oscillators. The factory definition only enables pulse. Both saws inherit the VCO default of one. Turning off just those two saws takes the shipped single-note distance from 110.4 to 78.3. The remaining difference includes the deliberate change to the attack. Velocity sensitivity does work.
3. **The reported distances describe the templates. The effects and final voicing change what comes off the keys.** A quarter-second after key-up, the shipped Sync lead is only 18 dB below its held level. The reference and the dry shipping graph are both over 100 dB down. The wet Low strings and Brass tails are 15 and 8 dB down respectively. This matters when playing detached phrases. The longer Brass envelope was intentional. The final graphs warrant their own comparison, with the dry voice and the added space identified separately.
4. **A clean checkout cannot repeat the six calibrations from the reviewed commit.** The renderer and fitter sources are tracked. The actual templates, search bounds, starting points, note scripts and fit outputs live under the ignored build/studies/classic-patches directory. The fitter expects a prebuilt build/reference/patch_render, without a tracked build target. Commit the small first-party inputs and the renderer build recipe before expanding to another bank. Reference audio can be regenerated locally from a licensed instrument.

## Measurements

Rendered each factory graph exported from prophetPatch() through the project’s 48 kHz offline renderer. The graph included the factory routing, modulation and reverb. Used the same held C4 and C3–E3–G3–C4 chord as the saved reference, velocity 100, key-up at 2.5 s. The dry column changes only the output tap to the voice mixer. These are raw rack renders before patch gain and the standalone master. The distances use the project fitter’s own relative-level, centroid and band weighting. Read each row across to see the effect of changing that patch. Distances have no percentage or perceptual calibration.

| Patch | Published template, C4 | Shipping voice dry, C4 | Shipping with effects, C4 | Shipping with effects, chord |
| --- | ---: | ---: | ---: | ---: |
| Brass | 16.0 | 429.6 | 598.9 | 761.0 |
| Low strings | 22.0 | 32.9 | 195.3 | 226.7 |
| Sync lead | 7.3 | 17.3 | 258.3 | 320.3 |
| Electric piano | 45.3 | 157.5 | 110.4 | 74.6 |
| Clangerous bells | 11.3 | 11.6 | 44.9 | 42.6 |
| Unison glide lead | Set by hand | 714.6 | 406.7 | 392.2 |

Low strings reaches its measured attack in 140 ms in both versions. On Sync lead, the chord’s spectral centroid at 300 ms is 321 Hz in Prophet V3 and 333 Hz in Optisynth. Its held single note at one second is within 0.5 dB of the reference relative to each peak. These are two good places to start a keyboard audition.

The existing native keyboard receipt gives RMS 0.02994–0.03010 across the six patches, with a maximum peak of 0.147 in that exercise. In a separate C4 render, changing velocity from 35 to 115 increased the piano’s first-second level by 4.31 dB, compared with 0.72–1.85 dB on the other patches. Five patches allocate five-note polyphony. Unison glide lead stacks five slots on one pitch. All six graphs wire the mod wheel to a 5.5 Hz vibrato on both oscillators. The wheel sweep and the glide between overlapping notes still need performance comparisons.

## Before fitting the next bank

Keep a short acceptance phrase alongside the calibration note. Include detached notes to expose release, a held chord, soft and hard strikes, and overlapping pitches for glide. Use a wheel sweep where the patch routes it. For bell/FM programmes, compare the pitch and strength of the dominant partials over time. Validate both channels of the final factory graph. The current fitter sees the left channel, scores one held C4, and pools the spectrum into six broad bands starting at 120 Hz. Archive the factory-graph result separately from the optimiser’s best result.

The exact results from this review are in build/reviews/prophet-review-326/measurements.txt and dry-and-peaks.txt. The original native loudness receipt is in build/reviews/classic-0.0.102/classic-patches-check.txt. Code entry points are [the factory graph](../../../app/PatchIO.h), [the VCO defaults](../../../src/modular/analog.cpp), [the objective](../../../tools/reference_render/fit_patch.py) and [the WAV reader](../../../tools/reference_render/analyse.py).
