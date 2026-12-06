"""Measure the SEM-style rack filter with dry and filtered sines, independently of presets.

Build with make build/reference/patch_render. Run this script from any directory.
Output is fundamental gain relative to a dry render, in dB.
"""
from pathlib import Path
import subprocess
import tempfile

import numpy as np

from analyse import read_wav

RENDER = Path(__file__).resolve().parents[2] / "build/reference/patch_render"
CUTOFF_HZ = 880


def fundamental(directory, note, level, mode=None, band=False, resonance=0):
    graph = [f"node tone osc.sine level={level}", "node mixer voice.mix voices=1 level=1"]
    source = "tone.out"
    if mode is not None:
        graph.extend([
            f"node filter analog.filter cutoff_hz={CUTOFF_HZ} resonance={resonance} "
            f"mode={mode} band={int(band)} poles=0 drive=0 env_octaves=0 key_track=0 quality=1",
            "link tone.out filter.in",
        ])
        source = "filter.out"
    graph.extend([f"link {source} mixer.in", "out mixer.out"])
    patch = directory / "graph.txt"
    wav = directory / "signal.wav"
    patch.write_text("\n".join(graph) + "\n")
    subprocess.run([RENDER, patch, wav, "1", f"{note}:127:0:0.95"], check=True)
    samples, rate = read_wav(wav)
    x = samples[rate // 4: 3 * rate // 4]
    hz = 440 * 2 ** ((note - 69) / 12)
    bin_index = round(hz * len(x) / rate)
    return 2 * abs(np.fft.rfft(x)[bin_index]) / len(x)


def main():
    modes = [("LP", 0, False), ("Notch", 0.5, False), ("HP", 1, False), ("BP", 0, True)]
    print("source_level resonance input_Hz LP_dB Notch_dB HP_dB BP_dB")
    with tempfile.TemporaryDirectory() as tmp:
        directory = Path(tmp)
        for level in (0.01, 0.5):
            for resonance in (0, 0.8):
                for note in (45, 81, 117):
                    dry = fundamental(directory, note, level)
                    if dry < level * 0.05:
                        raise RuntimeError(f"Missing dry fundamental at MIDI {note}")
                    gains = []
                    for _, mode, band in modes:
                        wet = fundamental(directory, note, level, mode, band, resonance)
                        gains.append(20 * np.log10(max(wet / dry, 1e-12)))
                    hz = round(440 * 2 ** ((note - 69) / 12))
                    print(level, resonance, hz, *(f"{gain:.2f}" for gain in gains))


if __name__ == "__main__":
    main()
