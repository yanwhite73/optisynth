#!/usr/bin/env python3
"""Generate Murmur's build-time tables (requests 253-254): third_party/4ms/enosc/data.hh and data.cc.

The pinned Ensemble Oscillator firmware (4ms/enosc 1f38755, BSD-2-Clause) generates these files at
build time with data/data.py and lib/easiglib/data_compiler.py. This session does not execute
downloaded code, so this first-party script recomputes the same tables from the formulas in
data/data.py (read, not run) and writes them in data_compiler.py's formats:
  s1_15     -> "s1_15::inclusive(f(%f))"     uint32 -> "%d"
  float     -> "%.32f_f"                     list/ndarray -> Buffer<T, N> written as {{{ ... }}}
The runtime tables the oscillators read (sine, Chebyshev, fold, fold maximum, triangles) are
computed by src/dynamic_data.cc, not by these files; these feed easiglib (e.g. fast_exp2).

Usage: tools/generate_murmur_data.py [output directory, default third_party/4ms/enosc]
"""
import sys
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[1]


class s1_15(np.float64):
    pass


def tables():
    data = {}
    # sine: 257 points over one period, as s1_15
    size = 256
    spc = np.arange(0., size + 1) / size
    data['sine'] = [s1_15(i) for i in np.sin(spc * 2 * np.pi)]
    # exp2 over one octave in u0.23
    size = 1024
    spc = np.arange(0., size) / size
    data['exp2_u0_23'] = ((2 ** spc) * (2 ** 23)).astype(np.uint32)
    # normalisation factors from repeated self-convolution of a box
    size, resolution, threshold = 17, 512, 8E-11
    u = np.ones(resolution)
    v = u
    factors = []
    for i in range(size):
        half = u[int(len(u) / 2):]
        half = np.append(half, 0.)
        factor = np.argmax(half < threshold) / float(resolution / 2)
        factors.append(1.0 / factor)
        u = np.convolve(u, v) / resolution
    factors = factors * np.arange(1., size + 1) - 1
    factors[1] = -0.4
    data['normalization_factors'] = factors
    # Chebyshev polynomials 1..12 on [-1, 1]
    size, number = 256 + 1, 12
    cheby = []
    lin = np.linspace(-1, 1, size)
    chm = [1] * size
    chn = lin
    for i in range(number):
        y = 2 * lin * chn - chm
        chm = chn
        chn = y
        cheby.append(chm)
    data['cheby'] = cheby
    # six-fold curve
    size, folds = 1024 + 1, 6
    x = np.linspace(0, folds, size)
    g = 1. / (1 + abs(x))
    data['fold'] = g * (x + np.sin(16 * x * g))
    # eight triangle shapes, mirrored to nine points
    triangles = [
        [0., 0.25, 0.5, 0.75, 1.],
        [0., 0.33333, 0.66666, 1., 1.],
        [0., 0.5, 1., 1., 1.],
        [0., 1., 1., 1., 1.],
        [0., 0.5, 1.0, 0.5, 1.],
        [0., 1., 0., 0.5, 1.],
        [0., 1.0, -1.0, 0.5, 1.],
        [0., 1.0, -1.0, 1.0, -1.0],
    ]
    data['triangles'] = [[-x for x in i][::-1][:-1] + i for i in triangles]
    # harmonic intervals in semitones above the fundamental
    harm = np.arange(1, 16 + 1)
    data['harm'] = 12 * np.log2(harm) - 12
    return data


# ---- data_compiler.py's formats ----
def type_of(value):
    t = type(value)
    if t is s1_15:
        return 's1_15'
    if t in (int, np.int32):
        return 's32'
    if t is np.int16:
        return 's16'
    if t is np.uint32:
        return 'uint32_t'
    if t is np.uint16:
        return 'u16'
    if t is bool:
        return 'bool'
    if t in (float, np.float64):
        return 'f'
    if t is str:
        return 'string'
    if t is tuple:
        return 'tuple<%s>' % ', '.join(map(type_of, value))
    if t in (list, np.ndarray):
        return 'Buffer<%s, %d>' % (type_of(value[0]), len(value))
    raise TypeError(t)


def is_base_type(value):
    return type(value) in (int, bool, s1_15, np.int16, np.int32, np.uint16, np.uint32, np.float64, np.float32)


def value_of(value, indent):
    t = type(value)
    if t in (int, np.int32):
        return '%d_s32' % value
    if t is np.int16:
        return '%d_s16' % value
    if t is np.uint16:
        return '%d_u16' % value
    if t is np.uint32:
        return '%d' % value
    if t is s1_15:
        return 's1_15::inclusive(f(%f))' % value
    if t is bool:
        return 'true' if value else 'false'
    if t in (float, np.float64):
        return '%.32f_f' % value
    if t is str:
        return '"%s"' % value
    if t is tuple:
        return '{' + ''.join(value_of(v, indent + 1) + ',' for v in value) + '}'
    if t in (list, np.ndarray):
        out = '{{{\n'
        for v in value:
            out += ' ' * indent * 2 + value_of(v, indent + 1) + ',\n'
        return out + ' ' * (indent - 1) * 2 + '}}}'
    raise TypeError(t)


def main():
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / 'third_party' / '4ms' / 'enosc'
    out.mkdir(parents=True, exist_ok=True)
    data = tables()
    header = ('#include "lib/easiglib/numtypes.hh"\n#include "lib/easiglib/buffer.hh"\n\n#pragma once\n\n'
              'using namespace std;\n\nstruct Data {\n')
    for name, value in data.items():
        if is_base_type(value):
            header += '  static constexpr %s %s = %s;\n' % (type_of(value), name, value_of(value, 0))
        else:
            header += '  static const %s %s;\n' % (type_of(value), name)
    header += '};'
    implementation = '#include "data.hh"\n\nusing namespace std;\n\n'
    for name, value in data.items():
        if not is_base_type(value):
            implementation += '/* %s */\nconst %s Data::%s = %s;\n\n' % (name, type_of(value), name, value_of(value, 1))
    (out / 'data.hh').write_text(header)
    (out / 'data.cc').write_text(implementation)
    print('wrote', out / 'data.hh', 'and', out / 'data.cc')


if __name__ == '__main__':
    main()
