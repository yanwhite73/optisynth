#!/usr/bin/env python3
"""Request 268: copy Marbles' six factory scales (the `preset_scales` table) verbatim from the pinned
marbles/settings.cc (MIT) into third_party/mutable/marbles/preset_scales.inc.

settings.cc itself is not vendored because it drives the STM32 flash storage. The table is data; this
copies the initialiser text unchanged and records the source checksum. Run after tools/fetch_mutable.py."""
import hashlib, pathlib, re, sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
SOURCE = ROOT / 'docs/references/mutable_review/eurorack/marbles/settings.cc'
DEST = ROOT / 'third_party/mutable/marbles/preset_scales.inc'
# SHA-256 of marbles/settings.cc at the pinned revision, as recorded in the fetch receipt.
EXPECTED = '6cf5c7387cb40f9436a0f9776054a5713e3d80006e707e8776926dc7acd15f57'

data = SOURCE.read_bytes()
digest = hashlib.sha256(data).hexdigest()
if digest != EXPECTED:
    sys.exit(f'settings.cc SHA-256 {digest} is not the pinned {EXPECTED}')
text = data.decode()
m = re.search(r'^const Scale preset_scales\[6\] = \{.*?^\};\n', text, re.S | re.M)
if not m:
    sys.exit('preset_scales table not found')
licence = '\n'.join(l for l in text.splitlines()[:26] if l.startswith('//'))
body = m.group(0).replace('const Scale preset_scales[6]', 'inline const Scale preset_scales[6]', 1)
header = (f'// Copied by tools/import_marbles_scales.py from pichenettes/eurorack marbles/settings.cc\n'
          f'// (pinned revision, SHA-256 {digest}). The table is unchanged except `inline` for a header.\n'
          f'// Original licence header follows.\n{licence}\n\n')
DEST.write_text(header + body)
print(f'{DEST.relative_to(ROOT)}: {body.count("{ 0.")} degree rows from settings.cc {digest[:16]}')
