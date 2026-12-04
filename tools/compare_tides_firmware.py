"""Compare Tides 2018 render samples from the reviewed upstream tree and the rack copy."""
from pathlib import Path
import hashlib
import subprocess

root = Path(__file__).resolve().parents[1]
cache = root / 'docs/references/mutable_review'
work = root / 'build/studies/estuary-281/firmware'
work.mkdir(parents=True, exist_ok=True)
sources = ['tides2/poly_slope_generator.cc', 'tides2/resources.cc', 'tides2/ramp/ramp_extractor.cc']
results = []
for name, tree, includes in [('reference', cache / 'eurorack', cache),
                             ('rack', root / 'third_party/mutable', root / 'third_party/mutable')]:
    binary = work / name
    subprocess.run(['clang++', '-O2', '-std=c++17', '-DTEST', '-I', tree, '-I', includes,
                    root / 'tests/fixtures/tides_reference.cpp', *(tree / src for src in sources),
                    '-o', binary], check=True)
    results.append(subprocess.check_output([binary], timeout=60))
if results[0] != results[1] or not results[0]:
    raise SystemExit('Tides reference comparison failed')
receipt = f'24 DSP combinations, free and clocked. {len(results[0]) // 4} matching float samples. SHA-256 {hashlib.sha256(results[0]).hexdigest()}'
(work / 'comparison.txt').write_text(receipt + '\n')
print(receipt)
