# Why Halo's Structure moves the pitch (request 222)

Yan, 1 December 2026: "moving structure on some patches may be introducing subtle pitch changes - why is that?" Yan asked for an explanation, not necessarily a change.

The probe is `build/studies/halo-structure-222/probe.cpp`, and its output is `measurements.txt` in the same folder. It drives the unchanged upstream resonator code the way `src/modular/physical_resonator.cpp` does: internal exciter, one strum, one voice, brightness 0.5, damping 0.8, position 0.44. It takes a 65536-point Hann FFT 50 ms after the strum and reports the fundamental against the written note in cents.

## Which resonators move

| Structure | 0 | 0.25 | 0.3 | 0.4 | 0.5 | 0.6 | 0.7 | 0.8 | 0.9 | 1 |
|---|---|---|---|---|---|---|---|---|---|---|
| Inharmonic string, C5 | +9 | +8 | +38 | +152 | +232 | +245 | +209 | +144 | +106 | +85 |
| Inharmonic string, C3 | +7 | 0 | +25 | +140 | +224 | +237 | +186 | +121 | +76 | +63 |
| String and reverb, C4 | +5 | +2 | +27 | +142 | +231 | +234 | +182 | +117 | +78 | +62 |
| Modal, all octaves | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |

- **Inharmonic string and String and reverb.** Structure sets the string's dispersion (`part.cc`, `RenderStringVoice`). Above 0.26, `string.cc` moves part of the loop delay into an allpass filter to stretch the overtones like a stiff string. An allpass with a negative gain delays low frequencies by less than its nominal length, and the code does not compensate, so the loop gets shorter and the whole note goes sharp. The arithmetic matches the measurement: at Structure 0.4 the gain is −0.35 and the allpass carries 16% of the loop, which predicts a 9% shorter loop, +152 cents; the probe measures +151.5.
  - Near 0.4 the slope is about 10 cents per 0.01 of Structure, so small knob moves give small pitch changes.
  - Below 0.26 the offset stays within about 12 cents. Part of it is a baseline offset of the string at high notes (+7 cents at C5 and +11 at C6 even at 0.25, where dispersion is off). Below 0.24 a curved-bridge model also shortens the loop while the string is loud, so loud notes start slightly sharp.
  - Brightness and damping move the fundamental by only about ±6 cents at Structure 0.41.
  - Above about 0.81, `string.cc` adds filtered noise to the loop length, which gives a slight random pitch wobble.
  - At C6 and above the allpass is skipped below about 0.35 because the string is too short (`ap_delay >= 4`), so there is no offset there.
- **Modal.** The fundamental does not move. Structure sets stiffness, which squeezes the overtones together below 0.25 and spreads them apart above it. The ear can hear that as a slight shift in pitch or colour.
- **Sympathetic strings.** Dispersion is off. Structure retunes the extra strings through octaves, fifths and unisons; the played string stays in tune. The quantised version steps through chords.
- **FM voice.** Structure sets the modulator ratio; the carrier stays on the note.

The host passes Structure straight through. This is the upstream behaviour, so the hardware should behave the same way.

## Other pitch sources in "Halo persistent lithophone"

The user preset runs Halo on the Inharmonic string at Structure 0.41, so it plays about one and a half semitones above the sequence's written notes.

- **Mala's Pitch amount (0.17).** Nothing is patched into Mala's pitch input. In that case the upstream code uses the amount knob to set internal random movement of grain pitch (`randomized_parameter.h`) over a 24-semitone range. Through the attenuverter law, 0.17 becomes 0.019, so the grain pitch wanders by up to about half a semitone. Dry/wet is at its default of 0.5, so half of the output carries it.
- **Two LFOs on Halo's FM amount.** With the FM input empty, FM amount is a fine tune of about a semitone at full scale. The two LFOs, with periods of about 17 seconds, take it between 0 and about +10 cents.
- **Mala's Time amount** is moved by the envelope and an LFO; with no time input patched, this changes how much the grain delay time is randomised.
- **The chorus** modulates its delay lines by design.

The two stereo delays have no modulated time in this patch.

## Possible changes, if wanted

- Add a pitch-compensated option to Halo's string models. This would correct the loop delay by the allpass's low-frequency delay, so Structure changes only the overtones. It would depart from the hardware, so it should be optional.
- Show Mala's amount knobs as "random amount" when their input is empty.
- Exclude Halo's FM amount from roll-generated LFO routes when its input is empty, because there it acts as tuning.
