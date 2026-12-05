#!/usr/bin/env python3
"""Request 303 ("ALWAYS sample patches"): render factory patches to listening files named by preset.

Usage (through the workload launcher):
  python3 tools/render_auditions.py <Optisynth binary> 82="Skein / Sync bass" 83="Skein / Crushed bells"

Each patch renders as saved for 24 s with the app's offline `--movement-audit` mode (no window or
audio device), using a candidate binary rather than Yan's running app. Only the as-saved render is
kept, at build/auditions/<module>/<preset>.wav; the audit's variants are deleted. Each render is
killed after 120 s, and a file over 20 MB stops the run (about 7 MB is expected)."""
import os, pathlib, shutil, signal, subprocess, sys, tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
if len(sys.argv) < 3:
    sys.exit(__doc__)
app = sys.argv[1]
with tempfile.TemporaryDirectory() as scratch:
    for item in sys.argv[2:]:
        number, _, title = item.partition('=')
        module, _, name = title.partition(' / ')
        if not number.isdigit() or not name or '/' in name or '..' in module:
            sys.exit(f'expected N="Module / Preset name", got {item!r}')
        work = pathlib.Path(scratch) / number
        p = subprocess.Popen([app, '--movement-audit', f'factory:{number}', str(work), 'seconds=24'],
                             start_new_session=True, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
        try:
            _, err = p.communicate(timeout=120)
        except subprocess.TimeoutExpired:
            os.killpg(p.pid, signal.SIGKILL)
            sys.exit(f'{number}: render timed out')
        wav = work / 'as-saved.wav'
        if p.returncode or not wav.exists() or wav.stat().st_size > 20_000_000:
            sys.exit(f'{number}: render failed ({p.returncode}) {err.decode()[-300:]}')
        dest = ROOT / 'build/auditions' / module.strip().lower()
        dest.mkdir(parents=True, exist_ok=True)
        shutil.move(str(wav), dest / f'{name.strip()}.wav')
        shutil.rmtree(work)
        print(dest.relative_to(ROOT) / f'{name.strip()}.wav')
