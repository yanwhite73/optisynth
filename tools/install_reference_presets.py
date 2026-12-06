"""Install the tracked SEM studies in the local Optisynth library.

An edited patch keeps its contents. A legacy patch named in user preferences or
a multi keeps its path. Running this again leaves existing destination files alone.
"""
from pathlib import Path
import os
import shutil
import tempfile

SOURCE = Path(__file__).resolve().parents[1] / "patches/classic-voices"
LIBRARY = Path.home() / "Music/Optisynth/Presets"
STUDIES = LIBRARY / "Reference Studies"
TARGET = STUDIES / "Oberheim SEM"


def install(source, references):
    target = TARGET / source.name
    legacy = STUDIES / source.name
    if legacy.is_file():
        if legacy.read_bytes() != source.read_bytes() or any(str(legacy) in text for text in references):
            print(f"Keeping edited or referenced preset at {legacy}")
            return
        if target.exists() and target.read_bytes() != source.read_bytes():
            print(f"Keeping both existing versions of {source.name}")
            return
        # Link first, so interruption always leaves a usable copy. Preserve mtime.
        if not target.exists():
            os.link(legacy, target)
        if target.read_bytes() == legacy.read_bytes() == source.read_bytes():
            legacy.unlink()
    elif not target.exists():
        with tempfile.NamedTemporaryFile(dir=TARGET) as temp:
            shutil.copy2(source, temp.name)
            os.link(temp.name, target)
    print(target)


def main():
    TARGET.mkdir(parents=True, exist_ok=True)
    prefs = Path.home() / "Library/Application Support/Optisynth"
    files = [*prefs.glob("*.settings"), *prefs.glob("*.ratings.json"), *LIBRARY.rglob("*.optisynthset")]
    references = [p.read_text() for p in files]
    for source in sorted(SOURCE.glob("SEM*.optisynth")):
        install(source, references)


if __name__ == "__main__":
    main()
