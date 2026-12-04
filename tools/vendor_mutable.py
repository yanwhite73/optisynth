#!/usr/bin/env python3
"""Adopt reviewed Mutable source files and their include closure into third_party/mutable.

Usage: python3 tools/vendor_mutable.py ROOT [ROOT ...]
  ROOT is a repository path such as plaits/dsp/voice.cc or stmlib/dsp/units.cc. Each root and
  every file it includes (recursively) is copied from the review cache that tools/fetch_mutable.py
  fills (docs/references/mutable_review), never from the network, and never executed.

The manifest third_party/mutable/PROVENANCE.json is merged, not rewritten: records for files that
are not touched stay as they are. Files with a local adaptation (a record carrying source_sha256)
or taken from another revision (a record carrying revision) are left unchanged; the tool only
checks that the cached upstream source still matches the recorded source hash. Request 167 found
the previous version rewrote the manifest with the Plaits records alone, which would have dropped
every Beads, Rings and Clouds record.
"""
import hashlib, json, pathlib, re, shutil, sys

root = pathlib.Path(__file__).resolve().parents[1]
cache = root / 'docs/references/mutable_review'
dest = root / 'third_party/mutable'
manifest_path = dest / 'PROVENANCE.json'

# Local adaptations applied when a file is adopted for the first time. Each keeps the upstream
# hash as source_sha256 so later runs leave the adapted copy alone.
INTERPOLATE = b'inline float Interpolate(const float* table, float index, float size) {\n  index *= size;\n  MAKE_INTEGRAL_FRACTIONAL(index)\n  float a = table[index_integral];'
# Request 167: Pow2Fast adds a negative octave count to the float's exponent with a signed left
# shift, which is undefined before C++20 (UBSan, six-operator FM). Shifting the same bits as unsigned
# gives the identical two's-complement result.
POW2FAST = b'  r.w += x_integral << 23;'
# Stages draws its random choices from one generator shared by its six columns.
# Keep the original LCG and give each board its own state for concurrent rack renders.
STAGES_INIT = b'  void Init(stmlib::HysteresisQuantizer2* step_quantizer);'
STAGES_RANDOM = b"""  void set_random_state(uint32_t* state) { random_state_ = state; }
 private:
  uint32_t local_state_ = 0x21u;
  uint32_t* random_state_ = &local_state_;
  float NextRandom() {
    *random_state_ = *random_state_ * 1664525u + 1013904223u;
    const float value = static_cast<float>(*random_state_) / 4294967296.0f;
    return value < 1.0f ? value : 0x1.fffffep-1f;
  }
 public:
"""
ADAPTATIONS = {
    'stages/segment_generator.h': lambda data: data.replace(
        STAGES_INIT, STAGES_INIT + b'\n' + STAGES_RANDOM) if data.count(STAGES_INIT) == 1 else None,
    'stages/segment_generator.cc': lambda data: data.replace(
        b'Random::GetFloat()', b'NextRandom()') if data.count(b'Random::GetFloat()') == 3 else None,
    # Firmware fills a global member-function table in Init. Separate rack instances can
    # prepare while others render. Give each generator its own table.
    'tides2/poly_slope_generator.h': lambda data: data.replace(
        b'  static RenderFn render_fn_table_', b'  RenderFn render_fn_table_')
        if data.count(b'  static RenderFn render_fn_table_') == 1 else None,
    'tides2/poly_slope_generator.cc': lambda data: data.replace(
        b'PolySlopeGenerator::RenderFn PolySlopeGenerator::render_fn_table_[RAMP_MODE_LAST][\n    OUTPUT_MODE_LAST][RANGE_LAST];', b'')
        if data.count(b'PolySlopeGenerator::RenderFn PolySlopeGenerator::render_fn_table_') == 1 else None,
    'stmlib/dsp/dsp.h': lambda data: data.replace(
        INTERPOLATE, INTERPOLATE + b'\n  if (index_fractional == 0.0f) return a;  // Exact table entries need no neighbour.')
        if data.count(INTERPOLATE) == 1 else None,
    'plaits/dsp/fm/dx_units.h': lambda data: data.replace(
        POW2FAST, b'  r.w += static_cast<int32_t>(static_cast<uint32_t>(x_integral) << 23);  // Defined shift of the same bits.')
        if data.count(POW2FAST) == 1 else None,
}


def sha(data):
    return hashlib.sha256(data).hexdigest()


def main(roots):
    if not roots:
        sys.exit(__doc__)
    manifest = json.loads(manifest_path.read_text())
    receipt = json.loads((cache / 'receipt.json').read_text())
    if receipt['revisions'] != manifest['revisions']:
        sys.exit(f"review cache revisions {receipt['revisions']} differ from the manifest's {manifest['revisions']}")
    records = {r['path']: r for r in manifest['files']}
    order = [r['path'] for r in manifest['files']]
    todo, seen, adopted, kept = list(roots), set(), [], []
    while todo:
        path = todo.pop(0)
        if path in seen:
            continue
        seen.add(path)
        if '..' in pathlib.PurePosixPath(path).parts:
            sys.exit(f'refusing path {path}')
        repo = 'stmlib' if path.startswith('stmlib/') else 'eurorack'
        source = (cache / repo / (path[7:] if repo == 'stmlib' else path)).read_bytes()
        if b'Permission is hereby granted' not in source:
            sys.exit(f'{path}: no MIT notice in the cached source')
        target = dest / path
        record = records.get(path)
        if record and 'revision' in record:
            # Taken from another revision on purpose (for example clouds/dsp/window.h).
            if sha(target.read_bytes()) != record['sha256']:
                sys.exit(f'{path}: local copy no longer matches its recorded hash')
            kept.append(path)
            data = target.read_bytes()
        elif record and 'source_sha256' in record:
            if sha(source) != record['source_sha256']:
                sys.exit(f'{path}: upstream source changed since the local adaptation was recorded')
            if sha(target.read_bytes()) != record['sha256']:
                sys.exit(f'{path}: adapted copy no longer matches its recorded hash')
            kept.append(path)
            data = target.read_bytes()
        else:
            data = source
            new = {'path': path}
            if path in ADAPTATIONS:
                adapted = ADAPTATIONS[path](source)
                if adapted is None:
                    sys.exit(f'{path}: adaptation marker not found')
                new['source_sha256'] = sha(source)
                data = adapted
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(data)
            new['sha256'] = sha(data)
            if record != new:
                adopted.append(path)
            if path not in records:
                order.append(path)
            records[path] = new
        for include in re.findall(r'^#include "([^"]+)"', data.decode(), re.M):
            todo.append(include)
    shutil.copyfile(cache / 'stmlib/LICENSE', dest / 'LICENSE-stmlib')
    shutil.copyfile(cache / 'eurorack/README.md', dest / 'README-upstream.md')
    manifest['files'] = [records[p] for p in order]
    manifest_path.write_text(json.dumps(manifest, indent=2) + '\n')
    print(f'{len(seen)} files in the closure: {len(adopted)} adopted or updated, {len(kept)} locally adapted kept; '
          f'{len(manifest["files"])} records in the manifest; no upstream scripts executed')
    for path in adopted:
        print('  adopted', path)


if __name__ == '__main__':
    main(sys.argv[1:])
