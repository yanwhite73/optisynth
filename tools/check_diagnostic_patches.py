"""Render the six listening fixtures with the installed app and check their musical behaviour."""
from pathlib import Path
import json
import math
import shutil
import subprocess
import tempfile
import wave

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
PATCHES = ROOT / "patches/diagnostics"
AUDITIONS = ROOT / "build/auditions/Diagnostic patches"
APP = ROOT / "app/Builds/MacOSX/build/Release/Optisynth.app/Contents/MacOS/Optisynth"
RATE = 48000
STEP = RATE // 4
PITCHES = [220., 261.625565, 329.627557, 261.625565]


def require(ok, detail):
    if not ok:
        raise ValueError(detail)


def render(patch, temporary):
    directory = temporary / patch.stem
    subprocess.run([str(APP), "--movement-audit", str(patch), str(directory), "seconds=8"], check=True)
    return directory / "as-saved.wav"


def read_pcm(path):
    with wave.open(str(path)) as w:
        require((w.getnchannels(), w.getframerate(), w.getsampwidth(), w.getnframes())
                == (2, RATE, 3, RATE * 8), f"Unexpected audio format in {path}")
        b = np.frombuffer(w.readframes(w.getnframes()), np.uint8).reshape(-1, 3).astype(np.int32)
    words = b[:, 0] | b[:, 1] << 8 | b[:, 2] << 16
    return ((words ^ 0x800000) - 0x800000).reshape(-1, 2) / 8388608.


def rms(x):
    return np.sqrt(np.mean(x*x))


def pitch(segment):
    indices = np.where((segment[:-1] <= 0) & (segment[1:] > 0))[0]
    require(len(indices) >= 4, "Too few cycles to measure pitch")
    # Interpolate the crossing, independent of initial phase and gain.
    crossing = indices - segment[indices] / (segment[indices + 1] - segment[indices])
    return RATE * (len(crossing)-1) / (crossing[-1] - crossing[0])


def check(stage, audio):
    require(np.max(abs(audio)) < .35, f"{stage}: excessive peak")
    if stage < 4:
        require(np.max(abs(audio[:, 0] - audio[:, 1])) < 1e-5, f"{stage}: expected centred mono")
    for step in range(32):
        start = step * STEP
        expected = 220 if stage == 1 else PITCHES[step % 4]
        for ch in range(2):
            lag = 6000 if stage >= 5 and ch == 1 else 0
            window = audio[start+lag+1050:start+lag+3050, ch]
            target = 2*expected if stage >= 4 and ch == 1 else expected
            cents = 1200 * math.log2(pitch(window) / target)
            require(abs(cents) < 8 and rms(window) > .0006,
                    f"{stage}: step {step+1}, channel {ch+1}, expected {target:.2f} Hz, error {cents:.1f} cents")
        if stage >= 3:
            require(rms(audio[start+7200:start+10500, 0]) < .0001, f"{stage}: missing left rest")
        else:
            require(rms(audio[start+7200:start+10500, 0]) > .07, f"{stage}: continuous note cut off")
        if stage == 4:
            require(rms(audio[start+7200:start+10500, 1]) < .0001, "Upper note missing its gate")
        if stage >= 5:
            require(rms(audio[start+1350:start+3050, 1]) < .00025, "Upper voice leaking into the downbeat")


def main():
    files = sorted(PATCHES.glob("*.optisynth"))
    require(len(files) == 6, "Expected six numbered diagnostic patches")
    AUDITIONS.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as temp:
        work = Path(temp)
        renders = [render(p, work) for p in files]
        pcm = [read_pcm(p) for p in renders]
        for stage, audio in enumerate(pcm, 1):
            check(stage, audio)
        for audio in pcm[3:]:
            require(np.max(abs(audio[:, 0]-pcm[2][:, 0])) < 1e-5, "Upper branch altered the lower voice")
        dry = pcm[3][:, 1]
        wet = pcm[4][:, 1]
        dry_start = np.flatnonzero(abs(dry) > .001)[0]
        wet_start = np.flatnonzero(abs(wet) > .001)[0]
        delay_ms = (wet_start-dry_start)*1000/RATE
        require(abs(delay_ms-125) < .25, f"Right answer delayed by {delay_ms} ms")
        # Sample the same high A in eight consecutive phrases, after the offbeat delay.
        levels = [rms(pcm[5][i*RATE+7500:i*RATE+8500, 1]) for i in range(8)]
        swing_db = 20*math.log10(max(levels)/min(levels))
        require(swing_db > 18 and np.allclose(levels[:4], levels[4:], rtol=.04),
                "Right filter should sweep deeply and repeat after four seconds")
        fixed = read_pcm(renders[-1].with_name("still.wav"))
        fixed_levels = [rms(fixed[i*RATE+7500:i*RATE+8500, 1]) for i in range(8)]
        require(max(fixed_levels)/min(fixed_levels) < 1.05, "Bypassed modulation still pulses")
        # Break the final right-hand cable in a temporary copy. This tests branch isolation.
        fixture = json.loads(files[-1].read_text())
        fixture["connections"] = [c for c in fixture["connections"]
                                  if c["to"] != {"node":"stereo", "port":"right"}]
        broken = work / "muted-right.optisynth"
        broken.write_text(json.dumps(fixture))
        isolated = read_pcm(render(broken, work))
        require(np.max(abs(isolated[:, 1])) < 1e-5 and
                np.max(abs(isolated[:, 0]-pcm[5][:, 0])) < 1e-5, "Right cable failed isolation")
        for src, patch in zip(renders, files):
            shutil.copyfile(src, AUDITIONS / (patch.stem + ".wav"))
            print(f"PASS {patch.stem}: 32 steps, both output channels")
        print(f"PASS right onset delay {delay_ms:.2f} ms, filter swing {swing_db:.1f} dB, "
              "four-second repeat, movement bypass and disconnected right cable")


if __name__ == "__main__":
    main()
