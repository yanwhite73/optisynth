"""Compare the SEM V2 and rack amp contours on complete keyboard voices, offline.

Run from the checkout using agent-workload. Both sides receive an A4 at velocity
100, with key events on the offline AU host's block boundaries. WAVs stay local.
"""
import argparse
import json
from pathlib import Path
import subprocess

import numpy as np
import soundfile as sf

from sem_ab import HOST, PRESET, RATE, RENDER, ROOT

STUDY = ROOT / "build/studies/sem-env-333"
AUDITIONS = ROOT / "build/auditions/sem-env-333"
ON = 0.128
# SEM controls, then the attack/decay in seconds and sustain in dB displayed by the AU.
PLUCK = (.10, .55, .15, .0143, .242, -28.1)
SWELL = (.55, .55, .35, .454, .242, -10.1)
CASES = [
    ("Level reference", (0, .55, 1, .001, .242, 0), 1.280),
    ("Short pluck", PLUCK, .128),
    ("Held pluck", PLUCK, 1.280),
    ("Held swell", SWELL, 1.280),
    ("Early release", SWELL, .128),
    ("Independent setting", (.35, .45, .25, .125, .0975, -16.9), 1.280),
]


def render_case(name, settings, gate_time):
    attack, decay, sustain, attack_s, decay_s, sustain_db = settings
    off = ON + gate_time
    duration = off + 1.280
    notes = f"69:100:{ON:.3f}:{off:.3f}"
    reference = STUDY / f"{name} - SEM.wav"
    result = subprocess.run([
        HOST, "render", "OBS2", reference, str(duration), notes, f"preset={PRESET}",
        "VCF Freq=1", "VCF Mode=0.1", "VCF Res=0", "VCF Modulation Amount=0.5",
        f"ENV1 Attack={attack}", f"ENV1 Decay={decay}", f"ENV1 Sustain={sustain}",
    ], check=True, capture_output=True, text=True)
    report = json.loads(result.stdout.strip().splitlines()[-1])
    if report["preset"] != PRESET.name or any(report[k] != "none" for k in ("sockets_mid", "sockets_end")):
        raise RuntimeError(report)

    preset_name = "SEM contour - Slow swell" if settings == SWELL else "SEM contour - Short keys"
    preset = ROOT / "patches/classic-voices" / (preset_name + ".optisynth")
    doc = json.loads(preset.read_text())
    env = next(node["parameters"] for node in doc["nodes"] if node["id"] == "env")
    # Use the actual two saved sounds for their matching comparison cases.
    # Fit to measured SEM decay-halfway and release -20 dB times at .35/.55/.65.
    # A rack decay closes half the distance in ln(2)/4.6 of the parameter time;
    # release falls 20 dB in ln(10)/4.6. Interpolate only inside the tested range.
    if settings not in (PLUCK, SWELL):
        controls = [.35, .55, .65]
        if not controls[0] <= decay <= controls[-1]:
            raise ValueError("Decay outside the characterised range")
        half = np.interp(decay, controls, [.067, .125, .163])
        down20 = np.interp(decay, controls, [.194, .360, .473])
        env.update(attack=max(.001, attack_s * .80), decay=half * 4.6 / np.log(2),
                   release=down20 * 4.6 / np.log(10), sustain=10 ** (sustain_db / 20))
    pair = [read_audio(reference, duration)]
    for label in ("matched", "nominal"):
        if label == "nominal":
            env.update(attack=attack_s, decay=decay_s, release=decay_s, sustain=10 ** (sustain_db / 20))
        graph = STUDY / f"{name}-{label}.txt"
        write_graph(doc, graph)
        output = STUDY / f"{name} - Optisynth {label}.wav"
        subprocess.run([RENDER, graph, output, str(duration), notes], check=True)
        pair.append(read_audio(output, duration) * doc["gain"])
    return pair, report


def write_graph(doc, graph):
    if doc.get("modulations") or doc.get("samples") or doc.get("spectral"):
        raise ValueError("This comparison supports cable-only analog racks")
    lines = []
    for node in doc["nodes"]:
        values = " ".join(f"{key}={value}" for key, value in node["parameters"].items())
        lines.append(f"node {node['id']} {node['type']} {values}")
    for cable in doc["connections"]:
        lines.append(f"link {endpoint(cable['from'])} {endpoint(cable['to'])}")
    for out in doc["outputs"]:
        lines.append(f"out {endpoint(out)}")
    graph.write_text("\n".join(lines) + "\n")


def endpoint(port):
    return f"{port['node']}.{port['port']}"


def read_audio(path, duration):
    audio, rate = sf.read(path, always_2d=True)
    if rate != RATE or abs(len(audio) - round(duration * RATE)) > 1 or audio.shape[1] != 2 or not np.isfinite(audio).all():
        raise ValueError(f"Invalid render: {path}")
    return audio


def contour(audio):
    # Centred RMS over two cycles at A4. Sample the contour every millisecond.
    width = round(2 * RATE / 440)
    centres = np.arange(width, len(audio) - width, RATE // 1000)
    energy = np.r_[0., np.cumsum(np.mean(audio ** 2, axis=1))]
    left = centres - width // 2
    rms = np.sqrt(np.maximum(0, (energy[left + width] - energy[left]) / width))
    return centres / RATE, rms


def measure(audio, gate_time):
    t, rms = contour(audio)
    off = ON + gate_time
    held = (t >= ON) & (t < off)
    peak = max(rms[held])
    if peak < 1e-4:
        raise ValueError("Silent note")
    before = np.median(rms[(t > off - .008) & (t < off - .002)])
    crossings = t[(t >= off) & (rms <= before * .1)]
    if not len(crossings):
        raise ValueError("Release did not reach -20 dB within the capture")
    t10, t90 = [t[held][np.argmax(rms[held] >= peak * fraction)] for fraction in (.1, .9)]
    # After peak, measure time to close half the gap to the final held level.
    # Report this only on long gates. Short notes interrupt the decay.
    decay_half = None
    if gate_time >= 1:
        peak_index = int(np.argmax(rms[held]))
        held_rms, held_t = rms[held][peak_index:], t[held][peak_index:]
        half = np.flatnonzero(held_rms <= (peak + before) / 2)
        if len(half):
            decay_half = round(1000 * (held_t[half[0]] - held_t[0]))
    return (decay_half, round((t90 - t10) * 1000), round(20 * np.log10(before), 1),
            round((crossings[0] - off) * 1000))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sweep", action="store_true", help="repeat the decay calibration and interpolation checks")
    args = parser.parse_args()
    STUDY.mkdir(parents=True, exist_ok=True)
    AUDITIONS.mkdir(parents=True, exist_ok=True)
    reports, matched, nominal = {}, [], []
    pause = np.zeros((round(.2 * RATE), 2))
    print("case | instrument | decay halfway (ms) | attack 10-90% (ms) | level at release (dB rel. reference) | release -20 dB (ms)")
    for name, settings, gate_time in CASES:
        pair, reports[name] = render_case(name, settings, gate_time)
        if name == "Level reference":
            gains = [1 / np.sqrt(np.mean(x[RATE // 2:RATE] ** 2)) for x in pair]
            continue
        print(f"Pair begins at {sum(map(len, matched))/RATE:.3f} s")
        for sound, gain, instrument in zip(pair, gains, ("SEM V2", "matched", "nominal")):
            sound = sound * gain
            print(name, instrument, *measure(sound, gate_time), sep=" | ")
            if instrument != "nominal":
                matched.extend([sound, pause])
            if instrument != "matched":
                nominal.extend([sound, pause])
    for name, segments in [("Matched keyboard envelopes", matched), ("Nominal keyboard envelopes", nominal)]:
        output = np.concatenate(segments[:-1])
        sf.write(AUDITIONS / (name + ".wav"), output * (.8 / abs(output).max()), RATE, subtype="PCM_24")
    if args.sweep:
        print("Decay control | SEM halfway / -20 dB (ms) | rack halfway / -20 dB (ms)")
        for control, seconds in [(.35, .0386), (.4, .0615), (.45, .0975), (.5, .154),
                                 (.55, .242), (.6, .381), (.65, .598)]:
            settings = (.10, control, .15, .0143, seconds, -28.1)
            key = f"Decay {control}"
            pair, reports[key] = render_case(key, settings, 2.56)
            sem, rack = [measure(x, 2.56) for x in pair[:2]]
            print(control, (sem[0], sem[3]), (rack[0], rack[3]), sep=" | ")
            if abs(sem[0] - rack[0]) > 15 or abs(sem[3] - rack[3]) > 15:
                raise ValueError(f"Contour timing differs by over 15 ms at {control}")
    (STUDY / "renders.json").write_text(json.dumps(reports, indent=2))


if __name__ == "__main__":
    main()
