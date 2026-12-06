"""Check Rain remembers' repeated strikes and Cistern's audible drip using the installed renderer."""
import json
import subprocess
import tempfile
import wave
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
PATCHES = ROOT / "patches/reference-studies"
APP = ROOT / "app/Builds/MacOSX/build/Release/Optisynth.app/Contents/MacOS/Optisynth"


def render(document, folder, seconds):
    patch = folder / "probe.optisynth"
    patch.write_text(json.dumps(document))
    subprocess.run([str(APP), "--movement-audit", str(patch), str(folder), f"seconds={seconds}"], check=True)
    with wave.open(str(folder / "as-saved.wav")) as audio:
        assert (audio.getnchannels(), audio.getsampwidth(), audio.getframerate()) == (2, 3, 48000)
        data = np.frombuffer(audio.readframes(audio.getnframes()), np.uint8).reshape(-1, 3).astype(np.int32)
    pcm = data[:, 0] | data[:, 1] << 8 | data[:, 2] << 16
    return (((pcm ^ 0x800000) - 0x800000) / 8388608).reshape(-1, 2)


def check_rain(folder):
    doc = json.loads((PATCHES / "Reference 06 - Rain remembers.optisynth").read_text())
    # Hear the full patch on the left and a gate-controlled test tone on the right.
    trigger = next(c["from"] for c in doc["connections"] if c["to"] == {"node": "string", "port": "trig"})
    output, = doc["outputs"]
    for node, kind in [("tone", "osc.sine"), ("gate", "utility.vca"),
                       ("mono", "utility.downmix"), ("probe", "utility.stereo")]:
        doc["nodes"].append(dict(id=node, type=kind, parameters={}))
    for source, node, port in [(trigger, "gate", "gain"), ({"node": "tone", "port": "out"}, "gate", "in"),
                               (output, "mono", "in"), ({"node": "mono", "port": "out"}, "probe", "left"),
                               ({"node": "gate", "port": "out"}, "probe", "right")]:
        doc["connections"].append({"from": source, "to": {"node": node, "port": port}})
    doc["outputs"] = [{"node": "probe", "port": "out"}]
    for take in range(2):
        for n in doc["nodes"]:
            if n["type"] == "seq.pattern":
                n["parameters"]["enabled"] = 1 - take
        audio = render(doc, folder, 30)
        gate = np.max(abs(audio[:, 1].reshape(-1, 240)), axis=1) > .015
        attacks = np.flatnonzero(np.diff(gate.astype(int), prepend=0) > 0) * .005
        gaps = np.diff(np.r_[0., attacks, 30.])
        rms = np.sqrt(np.mean(audio[:, 0].reshape(-1, 48000)**2, axis=1))
        assert len(attacks) >= 28 and gaps.max() < 1.6 and min(rms) > .004, "Missing recurring plucks"
        print(f"Rain take {take+1}: {len(attacks)} attacks, longest gap {max(gaps):.3f} s")


def check_cistern(folder):
    doc = json.loads((PATCHES / "Reference 11 - Cistern.optisynth").read_text())
    audio = render(doc, folder, 15)
    mono = audio.mean(axis=1)
    windows = np.lib.stride_tricks.sliding_window_view(mono, 2048)[::1024]
    power = (abs(np.fft.rfft(windows * np.hanning(2048), axis=1))**2).sum(axis=0)
    upper = power[np.fft.rfftfreq(2048, 1/48000) >= 500].sum() / power.sum()
    active = np.count_nonzero(np.mean(mono.reshape(-1, 480)**2, axis=1) > .016**2)
    assert upper > .7 and active >= 60 and abs(audio).max() < .89, "Drip lost pitch, duration or headroom"
    print(f"Cistern: {upper:.1%} of energy above 500 Hz, {active} audible 10 ms windows")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as temporary:
        check_rain(Path(temporary))
        check_cistern(Path(temporary))
