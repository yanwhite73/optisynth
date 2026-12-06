#!/usr/bin/env python3
"""Request 324: fit a rack patch's shaping parameters towards a reference render.

fit_patch.py <template.txt> <reference.wav> <notes> <off_s> <seconds> <spec.json> [renders]

The template is a patch_render text patch with {name} slots. spec.json maps each name to
[low, high, start, "lin"|"log"]. A coordinate search (bounded by `renders`, default 160) moves one
slot at a time and keeps changes that bring the rack render closer to the reference on:
  - the level curve (dB re each render's own peak, 20 ms frames, onset to off + 0.5 s);
  - the brightness curve (log2 of the spectral centroid over the same frames);
  - the sustain balance (octave bands, 120 Hz to 8 kHz).
Pitch is not fitted: transpose the template by hand first. Prints the best values and the
remaining distance. Writes nothing except temporary renders in a temporary folder."""
import json, math, os, subprocess, sys, tempfile
import numpy as np
sys.path.insert(0, os.path.dirname(__file__))
import analyse

RENDER = os.path.join(os.path.dirname(__file__), '../../build/reference/patch_render')


def curves(path, off, seconds, window=None):
    """Level and brightness curves, plus octave-band balance over `window` (start_s, end_s).
    Without a window, the balance is taken where this render is within 6 dB of its peak
    (at most 0.5 s), which is how the window is chosen from the reference."""
    x, rate = analyse.read_wav(path)
    x = x[:int(seconds * rate)]
    hop, size = int(rate * 0.02), 2048
    hann, freqs = np.hanning(size), np.fft.rfftfreq(size, 1 / rate)
    level, bright = [], []
    for i in range(0, int(min(len(x), (off + 0.5) * rate)) - size, hop):
        seg = x[i:i + size]
        p = np.abs(np.fft.rfft(seg * hann)) ** 2
        level.append(10 * math.log10(float(np.mean(seg ** 2)) + 1e-20))
        bright.append(math.log2(float(np.sum(freqs * p) / (np.sum(p) + 1e-20)) + 1))
    level = np.array(level); level -= level.max()
    if window is None:
        loud = np.where(level > -6)[0]
        first = loud[0] * hop / rate
        window = (first, min(first + 0.5, loud[-1] * hop / rate + size / rate))
    seg = x[int(window[0] * rate):int(window[1] * rate)]
    p = np.abs(np.fft.rfft(seg * np.hanning(len(seg)))) ** 2
    f = np.fft.rfftfreq(len(seg), 1 / rate)
    edges = [120, 250, 500, 1000, 2000, 4000, 8000]
    total = np.sum(p) + 1e-20
    bands = np.array([10 * math.log10((np.sum(p[(f >= lo) & (f < hi)]) + 1e-20) / total) for lo, hi in zip(edges, edges[1:])])
    return np.maximum(level, -60), np.array(bright), np.maximum(bands, -80), window


def distance(a, b):
    n = min(len(a[0]), len(b[0]))
    level = float(np.mean((a[0][:n] - b[0][:n]) ** 2))
    # Brightness only where the reference sounds: the centroid of silence means nothing.
    heard = a[0][:n] > -45
    bright = float(np.mean((a[1][:n][heard] - b[1][:n][heard]) ** 2)) * 100 if heard.any() else 0.0
    bands = float(np.mean((a[2] - b[2]) ** 2)) * 0.5
    return level + bright + bands, (round(level, 1), round(bright, 1), round(bands, 1))


def main():
    template, reference, notes, off, seconds, spec_path = sys.argv[1:7]
    budget = int(sys.argv[7]) if len(sys.argv) > 7 else 160
    off, seconds = float(off), float(seconds)
    text = open(template).read()
    spec = json.load(open(spec_path))
    ref = curves(reference, off, seconds)
    values = {k: v[2] for k, v in spec.items()}
    with tempfile.TemporaryDirectory() as tmp:
        def score(vals):
            patch = os.path.join(tmp, 'patch.txt'); wav = os.path.join(tmp, 'out.wav')
            open(patch, 'w').write(text.format(**{k: f'{v:.6g}' for k, v in vals.items()}))
            subprocess.run([RENDER, patch, wav, str(seconds), notes], check=True, timeout=60)
            return distance(ref, curves(wav, off, seconds, ref[3]))
        best, parts = score(values)
        renders, step = 1, 0.5
        while renders < budget and step > 0.02:
            improved = False
            for k, (lo, hi, _, scale) in spec.items():
                for direction in (1, -1):
                    if renders >= budget:
                        break
                    trial = dict(values)
                    if scale == 'log':
                        trial[k] = min(hi, max(lo, values[k] * (2 ** (direction * step * 2))))
                    else:
                        trial[k] = min(hi, max(lo, values[k] + direction * step * (hi - lo) * 0.5))
                    if trial[k] == values[k]:
                        continue
                    s, p = score(trial); renders += 1
                    if s < best:
                        best, parts, values, improved = s, p, trial, True
                        break
            if not improved:
                step /= 2
        print(json.dumps({'distance': round(best, 2), 'level_bright_bands': parts, 'renders': renders,
                          'values': {k: round(v, 4) for k, v in values.items()}}))


if __name__ == '__main__':
    main()
