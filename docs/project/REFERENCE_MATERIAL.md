# Reference material and related projects

Yan listed these on 1 December 2026 (request 225) for future reference, starting with the drum machine engine (request 224). Paths were checked on that date.

**Handling.** These are Yan's own files. Read them offline only: do not modify, move or rename them, and do not open the Live sets in Live. The techno book is a copyrighted publication, so use it for study notes; do not copy its text into the product, its presets or public copy.

## Yan's music

| What | Location | Contents |
|---|---|---|
| Techno demo sets | `~/Music/Ableton/Sets/electronic/` | 27 Live sets, not counting backups. `minimal hypnotic techno/` holds sets 1–9 and their variants (1a, 2a, 2b, 3a, 4a, 5a, 6a, 6b, 7a, 9a). `electronic 1/` holds `industrial 1` and `midiclips`. Also: The intro, a brief interlude, wavestate sounds, newtopic, deep space, VCV Rack Buchla 1. |
| Techno demo mixdowns | `~/Music/mixdown/Techno (2025)/` | `2b`, `3a`, `4a`, `5a`, `6b` (renders of the sets with those names in `minimal hypnotic techno/`), `dub poly 1`, `movement`. |
| Other mixdowns | `~/Music/mixdown/` | Ambient (2025), Studio Jams (2025), piano pieces (2025), Electronica, Fushigi, 2026, optimystery, and earlier years (2012, 2021, 2022). |

## Notes and the techno book

`/Users/yanwhite/Documents/Music docs/Code/documents/` (outside the Optisynth repository):

- `music theory and technique/`:
  - notes on psychedelic minimal hypnotic techno, dub techno and ambient techno, and agent techno production strategies (RTF);
  - `the secrets of techno production (attack)/`: the scanned book *The Secrets of Techno Production* (Attack). This is the "techno book scanned pages" in request 224. It has a searchable PDF (about 500 MB), its extracted text (`… - searchable.txt`), a manifest and the source photos.
- `rack_preset_kit_plan.rtf`, `rack_preset_kit_status.md`: the Ableton rack preset kit.
- `claude_code_tooling.md`, `sharing-scripts-playbook.md`: tooling notes.

## Related projects

| Project | Location under `/Users/yanwhite/Documents/Music docs/Code/` | What it is |
|---|---|---|
| Optistate | `Optistate/` | Development environment for the Korg wavestate mk1: runs a local copy of the hardware application to prototype changes, then checks them on the instrument. |
| Optimystery | `ableton/randomizer/` | Max for Live randomiser for VST parameters, with ranges mined from factory preset corpora. Optisynth's roll ranges follow it ([ROLL_RANGES](../architecture/ROLL_RANGES.md)). |
| Optiseq | `ableton/sequencer/` | Optiseq 1.1 and Optiseq 2: generative Berlin School sequencer. Earlier findings are in [research/sequencers](../research/sequencers/SEQUENCER_MODELS_RESEARCH.md). |
| Optimystery Compose | `optimystery-compose/` | Compose Studio: a browser app that generates musical ideas to audition, edit and save, plus an experimental Max for Live device. Its groove measurements feed the [organic percussion study](../research/modules/ORGANIC_PERCUSSION.md). |
| Optispectral | `partials/` | The inherited spectral engine Optisynth started from. It is not an edit target for this project. |

Each project has its own repository and agent instructions; read them before using anything from it.
