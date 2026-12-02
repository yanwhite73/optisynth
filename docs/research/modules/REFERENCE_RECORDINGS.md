# Reference recordings for module testing · 2 December 2026

Yan asked: "are there any reference recordings to test against?" This note records what exists, what each kind can prove, and what would be needed for a real hardware comparison.

A recording is useful for **automated** testing only when its input, every control setting and the capture chain are known. Without those, it supports listening comparison only.

## What already exists in the project

- **Upstream firmware renders.** These are the reference for the open-source modules:
  - Mala (Beads), Weft (Plaits), Halo (Rings), Aether (Elements), Cumulus (Clouds) and Twin loops (DLD) run the original code at a pinned revision.
  - Each is compared offline with that code's own output. See [MALA_FIDELITY.md](MALA_FIDELITY.md), [WEFT.md](WEFT.md), [AETHER.md](AETHER.md) and [TWIN_LOOPS.md](TWIN_LOOPS.md).
  - This is stronger than any public recording for the digital signal path.
- **Hand-drum recordings.** Real frame-drum and pakhawaj WAVs tune the measured drum models. Dominant peaks and decay times are checked against them ([HAND_DRUM_ACOUSTICS.md](HAND_DRUM_ACOUSTICS.md)).
- **No hardware module recordings.** No hardware module has been recorded with known settings. Weft and Mala record this as an open gap.

## What is available publicly

| Kind | Examples | Settings known? | Use |
| --- | --- | --- | --- |
| Demo videos and reviews | [Luftrum's Clouds demo](https://www.matrixsynth.com/2015/02/eurorack-mutable-instruments-clouds.html?m=1); [DivKid's Elements and Clouds previews](https://www.synthtopia.com/content/2015/01/05/mutable-instruments-shelves-clouds-streams-elements/); [Bonedo's Rings review](https://www.bonedo.de/artikel/einzelansicht/mutable-instruments-rings-test/3.html), with audio; [Celldweller's SMR walkthrough](https://synthtopia.com/content/tag/4ms-spectral-multiband-resonator); [CTRL MOD's Mimeophon "Sonic Scenarios"](https://www.matrixsynth.com/2019/08/control-sonic-scenarios-make-noise.html) | No. Often processed or mixed with other modules | Listening only; copyrighted, not redistributable |
| Make Noise on Freesound | [makenoisemusic](https://freesound.org/people/makenoisemusic/sounds/): 106 sounds, mostly Morphagene reels | No | Not a Mimeophon reference |
| Commercial sample packs | Make Noise-system packs by third parties | No | Not a reference |
| Other software ports of the same firmware | [4ms VCV plugin](https://library.vcvrack.com/4msCompany) (Ensemble Oscillator, DLD; GPL-3.0, [source](https://github.com/4ms/4ms-vcv)); [Prism Rainbow](https://community.vcvrack.com/t/prism-rainbow-a-port-of-the-4ms-spectral-multiband-resonator-to-vcv/4705), an SMR port; [Softube 4ms SMR](https://www.softube.com/4ms_smr), licensed and closed; [Audible Instruments](https://vcvrack.com/AudibleInstruments), the Mutable code | Yes, by construction | A second opinion on a port, not on hardware. GPL code is study only. Running any of them first needs the third-party tool review |
| Research datasets | No public dataset of Eurorack module recordings was found. The nearest is the [Serge Modular Archive Instrument](https://zenodo.org/records/11189127/files/nime2023_16.pdf) (NIME 2023): hours of Serge patches, stepped through every combination of four CV settings with an ES-9, settings logged to CSV | Yes, but Serge only | A template for a capture protocol |

The searches were a first pass. The archived mutable-instruments.net pages were not checked for audio.

### Published hardware specifications (checked 2 December)

Yan pasted an AI search summary. It said the official [documentation site](https://pichenettes.github.io/mutable-instruments-documentation/) lists exact measurements for every module, including input and output impedances. The pages checked say less than that, and have no audio examples.

| Module | Stated | Not stated |
| --- | --- | --- |
| [Elements](https://pichenettes.github.io/mutable-instruments-documentation/modules/elements/) | Audio input calibrated for 10 Vpp; 100 kΩ inputs; CV ±8 V (clipped beyond); 16-bit, 32 kHz conversion | Audio output level; output impedance |
| [Plaits](https://pichenettes.github.io/mutable-instruments-documentation/modules/plaits/) | 100 kΩ inputs, DC to 2 kHz. FM/MORPH/TIMBRE ±8 V; HARMO/MODEL ±5 V; LEVEL/TRIG 0 to +8 V; V/OCT −3 to +7 V. 16-bit CV capture; output 48 kHz, 16-bit, DC-coupled (PCM5100A DAC) | Audio output level; output impedance |

The modules already use these documents: [WEFT.md](WEFT.md) uses the CV ranges, and [MALA.md](MALA.md) and [AETHER.md](AETHER.md) use the converter rates.

The firmware's embedded audio data is already compiled in: Elements' exciter samples and Plaits' wavetables and speech data are in `third_party/mutable/*/resources.cc`.

[AETHER.md](AETHER.md) lists the analogue output level as unverified. It could be derived without recordings, from the DAC's full-scale output and the output-stage gain in the published schematics in the [pichenettes/eurorack](https://github.com/pichenettes/eurorack) repository. That is not yet done.

The paste also mentioned mi-UGens, a SuperCollider port of the same code. Like Audible Instruments, it would test a port, not hardware; check its licence before studying it.

## What each kind can prove

- **Open-source modules:** hardware recordings would test only what the firmware does not contain. That covers:
  - codec filtering;
  - input and output gain staging;
  - noise;
  - pot and CV response curves;
  - latency.

  Those differences are real but secondary. The firmware comparison already covers the algorithm.
- **Closed designs:** Mimeophon, StarLab, Sealegs, Erbe-Verb and Vhikk X have no code. The manual is the only specification, and recordings with known settings would be the only ground truth. Until then, these stay labelled as manual-based models, compared by ear with demos.

## What a proper comparison would need

The modules need access to the hardware, whether owned, borrowed or rented.

The capture setup is:
- a DC-coupled interface, so CV and slow envelopes survive;
- 48 kHz;
- every setting logged.

Each module gets a short fixed set of captures, roughly an hour each:
- **Probes:** an impulse, a sine sweep, a noise burst and a held tone;
- **Controls:** each main control at about five positions;
- **CV:** stepped CV on the main inputs;
- **Output:** dry and wet where the module has both.

The same stimuli are then rendered through the Optisynth module and compared on:
- spectra;
- decay times;
- level;
- the response of each control.

**Open question for Yan:** which of these modules he owns or can borrow.
