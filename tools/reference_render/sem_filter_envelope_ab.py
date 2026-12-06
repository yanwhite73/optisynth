"""Compare two playable filter contours to SEM V2. --fit reports candidate values.
Run with the workload launcher. Reference audio and all fit trials stay in build/.
"""
import argparse
import json
import subprocess

import numpy as np
import soundfile as sf

from sem_ab import HOST, PRESET, RATE, RENDER, ROOT
from sem_envelope_ab import read_audio, write_graph

STUDY = ROOT / "build/studies/sem-filter-env-334"
AUDITIONS = ROOT / "build/auditions/sem-filter-env-334"
# SEM normalized cutoff, amount (centre=.5), ENV2 attack, decay and sustain.
VOICES = {"Copper tongue": (.30, .80, .12, .50, .18),
          "Opening reed": (.35, .76, .50, .55, .30)}
HELD = [(57, .128, 1.408)]
SHORT = [(57, .128, .288)]
REPEATED = [(50, .128, .384), (50, .416, .672), (50, .928, 1.184), (57, 1.280, 1.920)]
HELD_TIMES = [.024, .04, .064, .09, .128, .16, .20, .24, .29, .35, .44, .56, .75, 1.1]


def notes(events):
    return ",".join(f"{key}:100:{on:.3f}:{off:.3f}" for key, on, off in events)


def reference(name, settings, events, duration):
    cut, depth, att, dec, sus = settings
    path = STUDY / (name + " - SEM.wav")
    args = ["VCF Mode=0.1", "VCF Res=0", "VCF Modulation Source=0",
            f"VCF Freq={cut}", f"VCF Modulation Amount={depth}",
            "ENV1 Attack=0", "ENV1 Decay=0.35", "ENV1 Sustain=1",
            f"ENV2 Attack={att}", f"ENV2 Decay={dec}", f"ENV2 Sustain={sus}",
            "Playing Modes=0", "Board 1 On/Off=1"]
    args.extend(f"Board {i} On/Off=0" for i in range(2, 9))
    run = subprocess.run([HOST, "render", "OBS2", path, str(duration), notes(events),
                          f"preset={PRESET}", *args], check=True, capture_output=True, text=True)
    report = json.loads(run.stdout.strip().splitlines()[-1])
    if report["preset"] != PRESET.name or any(report[k] != "none" for k in ("sockets_mid", "sockets_end")):
        raise ValueError(report)
    (STUDY / (name + " - host.json")).write_text(json.dumps(report, indent=2))
    return read_audio(path, duration)


def rack(doc, name, events, duration):
    graph = STUDY / (name + ".txt")
    path = STUDY / (name + " - rack.wav")
    write_graph(doc, graph)
    subprocess.run([RENDER, graph, path, str(duration), notes(events)], check=True)
    return read_audio(path, duration) * doc["gain"]


def harmonics(audio, key, times):
    # With a 40 ms Hann window, integrate the nearest three FFT bins per partial.
    width = 1920
    window = np.hanning(width)[:, None]
    pitch = 440 * 2 ** ((key - 69) / 12)
    bins = np.rint(np.array([1, 4, 8]) * pitch * width / RATE).astype(int)
    result = []
    for t in times:
        start = round(t * RATE) - width // 2
        powers = abs(np.fft.rfft(audio[start:start + width] * window, axis=0)) ** 2
        db = np.array([10 * np.log10(max(1e-16, powers[i-1:i+2].sum())) for i in bins])
        result.append(db[1:] - db[0])
    return np.array(result)


def fit(doc, target, times):
    # Coordinate search on actual rendered audio. Keep base cutoff fixed at its
    # displayed value so the fit cannot trade the resting cutoff for sustain.
    params = {n["id"]: n["parameters"] for n in doc["nodes"]}
    axes = [(params["filter"], "env_octaves", .1, 6, 1.0),
            (params["contour"], "attack", .001, 1, .10),
            (params["contour"], "decay", .015, 3, .33),
            (params["contour"], "sustain", 0, 1, .12)]

    def error():
        h = harmonics(rack(doc, "trial", HELD, 2.048), 57, times)
        return np.mean(abs(h - target))

    best = error()
    for scale in [1, .5, .25, .125, .0625]:
        for params, key, low, high, step in axes:
            start = pick = params[key]
            for offset in [-2, -1, 1, 2]:
                params[key] = float(np.clip(start + offset * scale * step, low, high))
                score = error()
                if score < best:
                    best, pick = score, params[key]
            params[key] = pick
    print("Fit", [(key, round(p[key], 5)) for p, key, *_ in axes], flush=True)


def release_contour(doc, name, settings, fit_release):
    # Interrupt ENV2 while the filter is open; a long hold would release at sustain.
    ref = reference(name + " short", settings, SHORT, 1.024)
    times = SHORT[0][2] + np.array([.024, .048, .072, .096, .128, .160])
    target = harmonics(ref, 57, times)

    def score():
        sound = rack(doc, name + " short", SHORT, 1.024)
        return float(np.mean(abs(harmonics(sound, 57, times) - target)))

    if fit_release:
        env = next(n["parameters"] for n in doc["nodes"] if n["id"] == "contour")
        scores = []
        for seconds in [.025, .05, .10, .15, .20, .30, .42, .55, .72, .9, 1.2, 1.6]:
            env["release"] = seconds
            scores.append((score(), seconds))
        error, env["release"] = min(scores)
        print("Interrupted key release", env["release"], "s, error", round(error, 2), "dB", flush=True)
    return score()


def rms(a):
    return np.sqrt(np.mean(a ** 2))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fit", action="store_true")
    args = parser.parse_args()
    STUDY.mkdir(parents=True, exist_ok=True)
    AUDITIONS.mkdir(parents=True, exist_ok=True)
    # Control for the amplifier and voice allocator: repeat the identical gesture
    # through an open filter with ENV2 disconnected on both instruments.
    base = ROOT / "patches/classic-voices/SEM - Opening reed.optisynth"
    control = json.loads(base.read_text())
    next(n["parameters"] for n in control["nodes"] if n["id"] == "filter").update(
        cutoff_hz=15000, env_octaves=0)
    control_pair = [reference("Open filter repeats", (1, .5, .5, .55, .3), REPEATED, 2.56),
                    rack(control, "Open filter repeats", REPEATED, 2.56)]
    def onset_level(audio, on):
        return 20 * np.log10(rms(audio[round((on+.016)*RATE):round((on+.048)*RATE)]))

    def restrike_change(pair):
        return [round(onset_level(a, REPEATED[1][1]) - onset_level(a, REPEATED[0][1]), 2)
                for a in pair]

    results = {"open_filter_second_minus_first_db": restrike_change(control_pair)}
    playlist = []
    for name, settings in VOICES.items():
        preset = ROOT / "patches/classic-voices" / ("SEM - " + name + ".optisynth")
        doc = json.loads(preset.read_text())
        ref = reference(name + " held", settings, HELD, 2.048)
        times = np.array(HELD_TIMES) + HELD[0][1]
        target = harmonics(ref, 57, times)
        if args.fit:
            fit(doc, target, times)
        release_error = release_contour(doc, name, settings, args.fit)
        held = rack(doc, name + " held", HELD, 2.048)
        matched = harmonics(held, 57, times)
        # One gain per instrument, established on the first held note and retained.
        if not playlist:
            gains = [1/rms(a[round(.4*RATE):RATE]) for a in (ref, held)]
        repeats = [reference(name + " repeats", settings, REPEATED, 2.56),
                   rack(doc, name + " repeats", REPEATED, 2.56)]
        # The neutral-modulation control measures the change due to ENV2 itself.
        flat = reference(name + " neutral", (settings[0], .5, *settings[2:]), HELD, 2.048)
        change = target - harmonics(flat, 57, times)
        if abs(change).max() < 4:
            raise ValueError(f"{name}: reference modulation had little effect")
        errors, attacks = [], []
        for key, on, off in REPEATED:
            t = on + np.array([.032, .096, .192])
            errors.extend(abs(harmonics(repeats[0], key, t) - harmonics(repeats[1], key, t)))
            attacks.append([round(20*np.log10(rms(a[round((on+.016)*RATE):round((on+.048)*RATE)])*g), 1)
                            for a, g in zip(repeats, gains)])
        for pair in [(ref, held), repeats]:
            for a, gain in zip(pair, gains):
                if rms(a) < .002 or abs(a).max() >= .999:
                    raise ValueError(f"Invalid audition level for {name}: {rms(a)}, {abs(a).max()}")
                playlist.extend([a * gain, np.zeros((round(.192 * RATE), 2))])
        # A disconnected ENV2 must fail even when the amplifier still passes audio.
        if np.mean(abs(target-matched)) > 1.5 or release_error > 1.5:
            raise ValueError(f"{name}: held or interrupted filter sweep has drifted")
        repeat_bound = 1.5 if name == "Copper tongue" else 4.5
        if np.mean(errors) > repeat_bound:
            raise ValueError(f"{name}: repeated notes exceed the measured spectral tolerance")
        results[name] = dict(short_release_mean_error_db=release_error, held_mean_error_db=np.mean(abs(target-matched)),
                             repeated_mean_error_db=np.mean(errors), repeat_onsets_db=attacks,
                             second_minus_first_db=restrike_change(repeats),
                             reference_max_sweep_db=abs(change).max(), rack_phrase_rms_db=20*np.log10(rms(repeats[1])),
                             rack_phrase_peak_db=20*np.log10(abs(repeats[1]).max()))
    print(json.dumps(results, indent=2))
    label = "fit" if args.fit else "saved"
    (STUDY / (label + ".json")).write_text(json.dumps(results, indent=2) + "\n")
    if not args.fit:
        audio = np.concatenate(playlist[:-1])
        sf.write(AUDITIONS / "SEM filter contours.wav", audio * (.8 / abs(audio).max()), RATE, subtype="PCM_24")


if __name__ == "__main__":
    main()
