#!/usr/bin/env python3
"""Import the pinned Ensemble Oscillator DSP into third_party/4ms/enosc for Murmur (requests 253-254).

Files are copied unchanged from 4ms/enosc at REVISION (BSD-2-Clause, see LICENSE), keeping the
upstream layout so its bare #include names resolve with -I src -I lib/easiglib. Only the DSP and
its easiglib closure are taken: drivers, UI, flash, control (hardware ADC conditioning) and the
bootloader stay out. The build-time tables (data.hh, data.cc) come from tools/generate_murmur_data.py.
The desktop build defines TEST, as upstream's own test target does (persistent_storage.hh then
uses its in-memory stand-in, and easiglib takes its portable branches off __arm__).

Usage: tools/import_enosc.py <local clone of github.com/4ms/enosc>
"""
import hashlib
import json
import subprocess
import sys
from pathlib import Path

REVISION = '1f3875544658bbfad0c77f046103d267eabd01f4'
ROOT = Path(__file__).resolve().parents[1]
DEST = ROOT / 'third_party' / '4ms' / 'enosc'
FILES = ['LICENSE',
         'src/oscillator.hh', 'src/distortion.hh', 'src/polyptic_oscillator.hh', 'src/quantizer.hh',
         'src/parameters.hh', 'src/dynamic_data.hh', 'src/dynamic_data.cc',
         'lib/easiglib/numtypes.hh', 'lib/easiglib/numtypes.cc', 'lib/easiglib/math.hh', 'lib/easiglib/math.cc',
         'lib/easiglib/dsp.hh', 'lib/easiglib/dsp.cc', 'lib/easiglib/signal.hh', 'lib/easiglib/filter.hh',
         'lib/easiglib/buffer.hh', 'lib/easiglib/bitfield.hh', 'lib/easiglib/util.hh', 'lib/easiglib/units.hh',
         'lib/easiglib/persistent_storage.hh']


def main():
    upstream = Path(sys.argv[1])
    provenance = {'repository': 'https://github.com/4ms/enosc', 'revision': REVISION, 'licence': 'BSD-2-Clause',
                  'unchanged': {}, 'generated': {'data.hh': 'tools/generate_murmur_data.py',
                                                 'data.cc': 'tools/generate_murmur_data.py'}}
    for name in FILES:
        data = subprocess.check_output(['git', '-C', str(upstream), 'show', f'{REVISION}:{name}'])
        target = DEST / name
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)
        provenance['unchanged'][name] = hashlib.sha256(data).hexdigest()
    (DEST / 'PROVENANCE.json').write_text(json.dumps(provenance, indent=2, sort_keys=True) + '\n')
    print('imported', len(FILES), 'files')


if __name__ == '__main__':
    main()
