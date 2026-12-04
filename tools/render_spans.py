#!/usr/bin/env python3
"""Audition the native-rate Spans regression patches through a simple tonal voice."""
from array import array
from pathlib import Path
import math
import subprocess
import sys
import tempfile
import wave

ROOT = Path(__file__).resolve().parents[1]
RATE = 31250


def control(path):
    samples = array("f")
    samples.frombytes(path.read_bytes())
    return samples


def audition(path, envelope, pitch=None):
    pcm = array("h")
    phase = 0.0
    for n, level in enumerate(envelope):
        hz = 196.0 if pitch is None else 196.0 * 2 ** (8 * pitch[n])
        phase = (phase + hz / RATE) % 1.0
        fundamental = math.sin(math.tau * phase)
        overtone = math.sin(2 * math.tau * phase)
        tone = level * (0.36 * fundamental + 0.10 * level * overtone)
        pcm.append(round(32767 * tone))
    if sys.byteorder != "little":
        pcm.byteswap()
    with wave.open(str(path), "wb") as out:
        out.setparams((1, 2, RATE, 0, "NONE", ""))
        out.writeframes(pcm.tobytes())


def main():
    destination = ROOT / "build/auditions/spans"
    destination.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as workspace:
        folder = Path(workspace)
        subprocess.run([ROOT / "build/test_spans", folder], check=True)
        audition(destination / "Held and released.wav", control(folder / "envelope.cv"))
        audition(destination / "Three-step lantern.wav", control(folder / "articulation.cv"),
                 control(folder / "pitch.cv"))


if __name__ == "__main__":
    main()
