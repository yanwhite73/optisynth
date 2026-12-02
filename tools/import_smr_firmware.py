#!/usr/bin/env python3
"""Import the pinned 4ms SMR firmware into third_party/4ms/smr for Carillon (request 245).

Tables and the licence are copied unchanged, with SHA-256 checksums. The DSP and control
functions Carillon needs are extracted by name into .inc fragments that are compiled as
members of optisynth::smr::Core (src/modular/carillon_firmware.h), so every rack instance
owns the firmware's state. The adaptation rules are deliberately mechanical:

  1. Unsuffixed floating literals gain an `f`, reproducing the firmware's
     -fsingle-precision-constant build flag under clang.
  2. Function-scope `static` variables become members named `<function>__<name>`; in a
     C++ member function they would otherwise be shared between instances.
  3. Hardware register writes and LED calls are redirected to plain members or no-ops.
  4. The channel mix `int32 += float` uses a saturating conversion, as ARM VCVT does.
  5. Power-on knob "wake-up" gating is disabled (`first_run` starts at 0), so a preset's
     Freq Nudge position applies immediately. tools/compare_smr_firmware.py applies the
     same change to its reference build.
  6. The ARM `usat #12` inline assembly becomes the equivalent C++ clamp.
  7. `(int32_t)x<<16` on a negative int16 (undefined before C++20) becomes `*65536`, same result.

Usage: tools/import_smr_firmware.py <local clone of github.com/4ms/SMR>
"""
import hashlib
import json
import re
import subprocess
import sys
from pathlib import Path

REVISION = '79bc953bb4b9cf47614d317b4ba9fc9f615c43ea'
ROOT = Path(__file__).resolve().parents[1]
DEST = ROOT / 'third_party' / '4ms' / 'smr'

UNCHANGED = ['LICENSE', 'filter_coef.h', 'exp_4096.h', 'exp_1voct.h', 'log_4096.h', 'twopass_calibration.h']

# (source file, functions) in the order they are emitted.
FRAGMENTS = {
    'smr_filter.inc': ('filter.c', ['change_filter_mode', 'change_filter_type', 'process_audio_block']),
    'smr_rotation.inc': ('rotation.c', ['change_scale_up', 'change_scale_down', 'jump_rotate_with_cv',
                                         'jump_scale_with_cv', 'rotate_down', 'rotate_up', 'is_spreading',
                                         'is_morphing', 'update_spread', 'update_morph', 'update_motion']),
    'smr_params.inc': ('params.c', ['diff', 'set_default_param_values', 'param_read_freq', 'param_read_q',
                                    'param_read_switches', 'process_lock_jacks', 'read_spread',
                                    'process_rotateCV', 'process_scaleCV', 'init_freq_lpf']),
    'smr_envout.inc': ('envout_pwm.c', ['update_ENVOUT_PWM', 'FreqCoef_to_PWMval']),
    'smr_lpf.inc': ('lpf.c', ['setup_fir_filter', 'apply_fir_lpf', 'apply_bracket']),
    'smr_audio_util.inc': ('audio_util.c', ['audio_convert_2x16_to_stereo24', 'audio_convert_stereo24_to_2x16']),
}

FLOAT = re.compile(r'(?<![\w.])((?:\d+\.\d*|\.\d+)(?:[eE][+-]?\d+)?|\d+[eE][+-]?\d+)(?![\w.])')


def git_show(upstream, name):
    return subprocess.check_output(['git', '-C', str(upstream), 'show', f'{REVISION}:{name}'])


def strip_comments(text):
    text = re.sub(r'/\*.*?\*/', lambda m: '\n' * m.group(0).count('\n'), text, flags=re.S)
    return re.sub(r'//[^\n]*', '', text)


def extract(text, name):
    """Return the full definition of function `name` (signature through closing brace)."""
    m = re.search(r'^[A-Za-z_][\w \t\*]*\b' + re.escape(name) + r'\s*\([^;{]*\)\s*\{', text, flags=re.M)
    if not m:
        raise SystemExit(f'function {name} not found')
    depth, i = 0, m.end() - 1
    while True:
        c = text[i]
        depth += c == '{'
        depth -= c == '}'
        i += 1
        if depth == 0:
            return text[m.start():i]


def split_declarators(rest):
    parts, depth, cur = [], 0, ''
    for c in rest:
        if c in '{(':
            depth += 1
        elif c in '})':
            depth -= 1
        if c == ',' and depth == 0:
            parts.append(cur)
            cur = ''
        else:
            cur += c
    parts.append(cur)
    return [p.strip() for p in parts if p.strip()]


def hoist_statics(fn, body):
    """Move function-scope statics to members `<fn>__<name>` and rename their uses."""
    members, names = [], []
    out = []
    for line in body.split('\n'):
        m = re.match(r'^\s*static\s+((?:const\s+)?(?:unsigned\s+|signed\s+)?[A-Za-z_]\w*\s*\**)\s*(.+);\s*$', line)
        if m:
            typ = m.group(1).strip()
            for decl in split_declarators(m.group(2)):
                d = re.match(r'(\w+)((?:\[[^\]]*\])*)\s*(?:=\s*(.+))?$', decl)
                name, dims, init = d.group(1), d.group(2), d.group(3)
                names.append(name)
                if init and typ.startswith('uint') and '-1' in init:
                    init = init.replace('-1', f'({typ})-1')
                members.append(f'    {typ} {fn}__{name}{dims}' + (f' = {init}' if init else '{}') + ';')
            continue
        out.append(line)
    body = '\n'.join(out)
    for name in names:
        body = re.sub(r'(?<![\w.])(?<!->)' + re.escape(name) + r'\b', f'{fn}__{name}', body)
    return members, body


def adapt(fn, body):
    members, body = hoist_statics(fn, body)
    body = re.sub(r'^\s*extern\s[^;]*;\s*$\n?', '', body, flags=re.M)   # members, not globals
    body = FLOAT.sub(lambda m: m.group(1) + 'f', body)
    # Rule 3: hardware registers become members.
    body = re.sub(r'TIM[13]->ENVOUT_PWM_CC_(\d)\s*=\s*ENVOUT_PWM\[(\d)\];', r'envout_cc[\1-1]=ENVOUT_PWM[\2];', body)
    # Rule 4: saturating int32 accumulation of the mix.
    body = body.replace('filtered_buffer[i] += (f_blended * channel_level[j]);',
                        'filtered_buffer[i] = smr_sat_add(filtered_buffer[i], f_blended * channel_level[j]);')
    body = body.replace('filtered_bufferR[i] += (f_blended * channel_level[j]);',
                        'filtered_bufferR[i] = smr_sat_add(filtered_bufferR[i], f_blended * channel_level[j]);')
    # Rule 6: ARM `usat #12` (signed saturate to 0..4095) as C++.
    body = body.replace('asm("usat %[dst], #12, %[src]" : [dst] "=r" (result) : [src] "r" (result));',
                        'result = int32_t(result) < 0 ? 0u : (result > 4095u ? 4095u : result);')
    # Rule 7: `(int32_t)int16 << 16` shifts negative values, undefined before C++20; multiplying by 65536 gives
    # the same two's-complement result for every int16 without the undefined behaviour.
    body = body.replace('((int32_t)(*src++))<<16', '((int32_t)(*src++))*65536')
    # Rule 5: no power-on wake-up gating of the Freq Nudge knobs.
    if fn == 'param_read_freq':
        members = [m.replace('param_read_freq__first_run[2] = {1,1}', 'param_read_freq__first_run[2] = {0,0}') for m in members]
    return members, body


def main():
    upstream = Path(sys.argv[1])
    DEST.mkdir(parents=True, exist_ok=True)
    (DEST / 'filter_coefs').mkdir(exist_ok=True)
    provenance = {'repository': 'https://github.com/4ms/SMR', 'revision': REVISION, 'unchanged': {}, 'adapted': {}}
    tables = UNCHANGED + sorted(subprocess.check_output(
        ['git', '-C', str(upstream), 'ls-tree', '--name-only', REVISION, 'filter_coefs/'], text=True).split())
    for name in tables:
        data = git_show(upstream, name)
        (DEST / name).write_bytes(data)
        provenance['unchanged'][name] = hashlib.sha256(data).hexdigest()
    for out, (src, functions) in FRAGMENTS.items():
        raw = git_show(upstream, src)
        text = strip_comments(raw.decode('latin-1'))
        members, bodies = [], []
        for fn in functions:
            mem, body = adapt(fn, extract(text, fn))
            members += mem
            bodies.append(body)
        header = (f'// Generated by tools/import_smr_firmware.py from 4ms/SMR {REVISION[:7]} {src} (MIT, see LICENSE).\n'
                  f'// Adapted per the rules in that tool; do not edit by hand.\n')
        (DEST / out).write_text(header + '\n\n'.join(bodies) + '\n')
        (DEST / out.replace('.inc', '_state.inc')).write_text(header + '\n'.join(members) + '\n')
        provenance['adapted'][out] = {'source': src, 'source_sha256': hashlib.sha256(raw).hexdigest(),
                                      'functions': functions}
    # The custom bank's factory notes (user_scales.c), as a member initialiser table.
    raw = git_show(upstream, 'user_scales.c')
    m = re.search(r'float DEFAULT_user_scalebank\[21\]\s*=\s*\{([^}]*)\};', strip_comments(raw.decode('latin-1')))
    values = FLOAT.sub(lambda v: v.group(1) + 'f', m.group(1))
    (DEST / 'smr_user_scales.inc').write_text(
        f'// Generated by tools/import_smr_firmware.py from 4ms/SMR {REVISION[:7]} user_scales.c (MIT, see LICENSE).\n'
        f'static constexpr float DEFAULT_user_scalebank[21]={{{values}}};\n')
    provenance['adapted']['smr_user_scales.inc'] = {'source': 'user_scales.c', 'source_sha256': hashlib.sha256(raw).hexdigest(),
                                                    'functions': ['DEFAULT_user_scalebank']}
    (DEST / 'globals.h').write_text('// Optisynth shim, not upstream: filter_coef.h includes "globals.h" for NUM_FILTS/NUMSCALES,\n'
                                    '// which carillon_tables.cpp defines before including the tables.\n#pragma once\n')
    (DEST / 'PROVENANCE.json').write_text(json.dumps(provenance, indent=2, sort_keys=True) + '\n')
    print('imported', len(provenance['unchanged']), 'files and', len(FRAGMENTS), 'fragments')


if __name__ == '__main__':
    main()
