# FM, wavefolding and squelch bass — open sources and cost · 3 December 2026

Request 253. Yan: "what can we build in terms of an fm engine? I like fm modulation but also wave folding, and some of the organic squelch bass sounds found in techno - what exists thats open source? is it computationally expensive?"

Licences below were read from each repository's licence file on 3 December unless marked otherwise. Under the project rule, GPL and LGPL code is for study only.

## Already in Optisynth

**Weft** runs the open Plaits design (MIT; [WEFT.md](WEFT.md)). It already has:
- two-operator FM with feedback;
- a waveshaping model with a wavefolder;
- six-operator FM playing three built-in DX7-format banks;
- the internal low-pass gate, which gives plucked, "organic" decays.

**Measured cost:** 0.10–0.53 % of one core per instance. The heaviest model is two-operator FM, because it oversamples 4×.

## Open sources we may build on

| Source | What it gives | Licence (file read) | Notes |
| --- | --- | --- | --- |
| [4ms Ensemble Oscillator](https://github.com/4ms/enosc) | 16 oscillators with FM between them, wavefolding ("crossfold"), phase distortion and warp, organised by scale and harmonic spread | BSD-2-Clause (Matthias Puech and Dan Green, 2020) | Already next in the module programme (item 6). Combines FM and folding in one engine. |
| [Open303](https://github.com/RobinSchmidt/Open303) (Robin Schmidt) | TB-303 emulation: oscillator, the 303 filter, accent and slide envelopes | MIT (`License.txt`) | The classic acid squelch. The original plug-in wrapper needs the Steinberg VST SDK; only the engine would be used. |
| [DaisySP](https://github.com/electro-smith/DaisySP) | `fm2` (two-operator FM), `wavefolder`, `ladder` filter, `overdrive` and others | MIT | Small, readable building blocks; already on the module-makers shortlist. |
| [music-synthesizer-for-android](https://github.com/google/music-synthesizer-for-android) (msfa, Raph Levien) | An accurate DX7 engine | Apache-2.0 (repository archived) | The engine inside Dexed. [Dexed](https://github.com/asb2m10/dexed) as a whole is GPL-3.0, so study only. |

**First-party from published research** (the algorithms are published; the code would be ours):
- **Buchla 259 wavefolder.** Esqueda, Pöntynen, Välimäki and Parker, [DAFx 2017](https://dafx.de/paper-archive/details/zmNQ8s5sZVhM_ObMB_D8tg). Antialiased with band-limited ramps and 8× oversampling.
- **Lockhart and Serge wavefolders.** Esqueda, Bilbao and Välimäki, [Applied Sciences 2017](https://acris.aalto.fi/ws/portalfiles/portal/16820117/esqueda_et_al_applsci_07_01328_v2_1.pdf), open access. Uses first-order antiderivative antialiasing (ADAA).
- **Ladder and diode filters.** Zavalishin's *The Art of VA Filter Design*, already the basis of the OB filter ([FILTERS_AND_CHARACTER.md](FILTERS_AND_CHARACTER.md)).

**Study only (GPL):**
- [Surge XT](https://surge-synthesizer.github.io/sst-docs/docs/sst-waveshapers): FM2 and FM3 oscillators, wavefolders and filters.
- Vital and Dexed.
- [chowdsp_utils](https://ccrma.stanford.edu/~jatin/chowdsp/chowdsp_utils/classchowdsp_1_1WestCoastWavefolder.html): its Buchla-style ADAA wavefolder sits in a module listed as GPL-3.0. Not confirmed from the file.

## Computational cost

None of these is expensive on this Mac. Cost comes from three things: oversampling to control aliasing, nonlinear filter stages, and polyphony.

| Part | Typical cost | What drives it |
| --- | --- | --- |
| FM operator | A phase step, a sine lookup and an envelope per sample: very cheap | Aliasing at high modulation index or with feedback. Weft's 4× oversampled two-op FM is 0.53 % of a core. A six-op voice is a handful of operators. |
| Wavefolder | A few arithmetic operations per sample | Folding creates strong aliasing. It needs 4–8× oversampling or ADAA (about 2–3× the plain cost); still well under 1 % of a core per voice (estimate). |
| Squelch filter (303 or ladder) | Four stages with a saturating nonlinearity, solved each sample | The heaviest part. Probably 0.5–2 % of a core per voice with 2× oversampling (estimate). A mono bass is one voice. |
| Ensemble Oscillator | 16 oscillators at once | It runs on a microcontroller; desktop cost is unmeasured. |

The per-voice figures for the folder, the filter and the Ensemble Oscillator are estimates. They become measurements when built, as Weft's 0.10–0.53 % and Carillon's 1.1 % were.

## Recommendation

1. **Ensemble Oscillator next**, as the module programme already says. It is the open engine that combines FM and wavefolding, and its BSD-2 licence suits the project.
2. **An acid / squelch bass voice from Open303** (MIT): the 303 filter with accent and slide, sequenced from the pattern sequencer next to Optidrummer.
3. **A first-party wavefolder module** from the Lockhart, Serge and Buchla papers, with ADAA. It can follow any oscillator, including Weft's FM and the VA oscillator.
4. **Later, if wanted:** a full DX7-compatible FM voice from msfa (Apache-2.0). Weft's six-op mode already covers the DX7 sound with built-in banks.

Each needs the usual full read of source and documentation before use, a pinned revision, and its own design note.
