"""Offline SEM V2 / Optisynth comparison. Run from the checkout with the workload launcher.

Requires the installed SEM V2 AU and its factory bank, build/reference/render_au and
build/reference/patch_render. Source renders stay local. One gain per instrument
is set from the open-saw phrase and held fixed across every filter setting.
"""
import argparse
import json
from pathlib import Path
import subprocess

import numpy as np
import soundfile as sf

ROOT = Path(__file__).resolve().parents[2]
HOST = ROOT / "build/reference/render_au"
RENDER = ROOT / "build/reference/patch_render"
STUDY = ROOT / "build/studies/sem-ab-332"
AUDITION = ROOT / "build/auditions/sem-ab-332/SEM V2 and Optisynth.wav"
PRESET = Path("/Library/Arturia/Presets/SEM V2/Factory/Factory/Init Voice 1 (Sawtooth Wave)")
NOTES = "48:100:0:0.256,52:100:0.384:0.640,55:100:0.768:1.024,59:100:1.152:2.176"
RATE = 48000
# Displayed frequency from the AU's VCF Freq parameter. SEM V2 puts BP at the lower detent.
# Columns: name, SEM cutoff, cutoff Hz, SEM mode, rack mode, rack BP.
CASES = [
    ("open", 1, 15000, .1, 0, 0),
    ("lp", .55, 992, .1, 0, 0),
    ("middle", .55, 992, .55, .5, 0),
    ("hp", .55, 992, 1, 1, 0),
    ("bp", .55, 992, 0, 0, 1),
]


def render_reference(name, sem_cutoff, sem_mode):
    reference = STUDY / f"Arturia-{name}.wav"
    result = subprocess.run([
        HOST, "render", "OBS2", reference, "2.56", NOTES, f"preset={PRESET}",
        f"VCF Freq={sem_cutoff}", f"VCF Mode={sem_mode}", "VCF Res=0",
        "VCF Modulation Amount=0.5",
    ], capture_output=True, text=True, check=True)
    report = json.loads(result.stdout.strip().splitlines()[-1])
    if report["preset"] != PRESET.name:
        raise ValueError(f"Unexpected reference preset: {report}")
    if any(report[key] != "none" for key in ("sockets_mid", "sockets_end")):
        raise ValueError(f"Unexpected reference host socket observation: {report}")

    return report, read(reference)


def render_case(name, sem_cutoff, hz, sem_mode, mode, band):
    report, reference = render_reference(name, sem_cutoff, sem_mode)
    graph = STUDY / f"{name}.txt"
    graph.write_text(f"""node saw analog.vco saw=1 pulse=0 triangle=0 drift=0 level=0.5
node filter analog.filter cutoff_hz={hz} resonance=0 mode={mode} band={band} poles=0 drive=0 env_octaves=0 key_track=0 quality=1
node env analog.env attack=0.001 decay=0.05 sustain=1 release=0.025 velocity=0
node vca analog.vca drive=0 level=1
node voices voice.mix voices=1 level=1 spread=0
link saw.out filter.in
link filter.out vca.in
link env.out vca.cv
link vca.out voices.in
out voices.out
""")
    candidate = STUDY / f"Optisynth-{name}.wav"
    subprocess.run([RENDER, graph, candidate, "2.56", NOTES], check=True)
    return report, [reference, read(candidate)]


def read(path):
    audio, rate = sf.read(path, always_2d=True)
    if rate != RATE or audio.shape != (122880, 2) or not np.isfinite(audio).all():
        raise ValueError(f"Unexpected audio format or samples: {path}")
    return audio


def harmonic_levels(audio, fundamental):
    held = audio[int(1.4 * RATE):int(2.0 * RATE)]
    amplitudes = abs(np.fft.rfft(held * np.hanning(len(held))[:, None], axis=0))
    frequency = np.fft.rfftfreq(len(held), 1 / RATE)
    levels = []
    for harmonic in (1, 4, 12):
        # Small differences in intonation between the voices move the harmonic peaks.
        centre = harmonic * fundamental
        nearby = abs(frequency - centre) < max(4, centre * .007)
        peak = np.sqrt(np.max(np.mean(amplitudes[nearby] ** 2, axis=1)))
        levels.append(20 * np.log10(max(peak, 1e-12)))
    return np.array(levels)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sweep", action="store_true",
                        help="measure SEM V2 cutoff and mode offsets around the nominal notch")
    args = parser.parse_args()
    STUDY.mkdir(parents=True, exist_ok=True)
    AUDITION.parent.mkdir(parents=True, exist_ok=True)
    cases, reports = {}, {}
    for case in CASES:
        reports[case[0]], cases[case[0]] = render_case(*case)
    (STUDY / "renders.json").write_text(json.dumps(reports, indent=2))
    # Match the stereo RMS of held B3 on the open setting. A single common final
    # gain prevents clipping without compressing differences across conditions.
    held = slice(int(1.4 * RATE), int(2 * RATE))
    gains = [1 / np.sqrt(np.mean(a[held] ** 2)) for a in cases["open"]]
    reference_pitch = 440 * 2 ** ((59 - 69) / 12)
    baselines = [harmonic_levels(a, reference_pitch) for a in cases["open"]]
    pause = np.zeros((int(.256 * RATE), 2))
    playlist = []
    for name, pair in cases.items():
        for index, audio in enumerate(pair):
            # Range checks catch missing notes or incorrect base octave in the A/B.
            if np.max(abs(audio[held])) < 1e-5:
                raise ValueError(f"Silent held note in {name}")
            if name == "open":
                f = np.fft.rfftfreq(len(audio[held]), 1 / RATE)
                power = np.sum(abs(np.fft.rfft(audio[held] * np.hanning(len(audio[held]))[:, None], axis=0))**2, axis=1)
                if abs(f[np.argmax(power[1:])+1] - reference_pitch) > 3:
                    raise ValueError(f"Unexpected open-saw pitch in instrument {index}")
            delta = harmonic_levels(audio, reference_pitch) - baselines[index]
            print(name, ("SEM V2", "Optisynth")[index], "harmonics 1/4/12 relative to open (dB)", *np.round(delta, 1))
            playlist.extend([audio * gains[index], pause])
    output = np.concatenate(playlist[:-1])
    output_gain = .8 / np.max(abs(output))
    sf.write(AUDITION, output * output_gain, RATE, subtype="PCM_24")
    print(AUDITION)
    if args.sweep:
        print("SEM V2 notch sweep: normalised cutoff, mode, fourth harmonic dB relative to open")
        closest_error = np.inf
        target = harmonic_levels(cases["middle"][1], reference_pitch)[1] - baselines[1][1]
        for cutoff in (.515, .530, .545, .550, .560, .575, .590):
            for mode in (.50, .55, .60):
                key = f"sweep-{cutoff:.3f}-{mode:.2f}"
                _, audio = render_reference(key, cutoff, mode)
                delta = harmonic_levels(audio, reference_pitch) - baselines[0]
                print(f"{cutoff:.3f} {mode:.2f} {delta[1]:.2f}")
                error = abs(delta[1] - target)
                if error < closest_error:
                    closest_error = error
                    closest_reference = audio
                    closest_controls = (cutoff, mode)
        pair = np.concatenate([closest_reference * gains[0], pause, cases["middle"][1] * gains[1]])
        sf.write(AUDITION.with_name("Notch comparison.wav"), pair * output_gain, RATE, subtype="PCM_24")
        print("Closest tested reference controls at the held note's fourth harmonic:", closest_controls)


if __name__ == "__main__":
    main()
