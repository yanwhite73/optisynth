#!/usr/bin/env python3
"""Install the checked modular bundle in the current user's macOS VST3 folder."""
import ctypes
from datetime import datetime, timezone
from pathlib import Path
import plistlib
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
candidate = root / 'build/modular-vst3/Release/Optisynth.vst3'
destination = Path.home() / 'Library/Audio/Plug-Ins/VST3/Optisynth.vst3'
modular_id = 'com.yanwhite.optisynth.modular'


def verify(bundle):
    info = plistlib.loads((bundle / 'Contents/Info.plist').read_bytes())
    if info['CFBundleIdentifier'] != modular_id:
        raise ValueError(f'Unexpected plug-in at {bundle}')
    subprocess.run(['codesign', '--verify', '--strict', str(bundle)], check=True)
    return info['CFBundleShortVersionString']


def swap(a, b):
    rename = ctypes.CDLL(None, use_errno=True).renameatx_np
    rename.argtypes = [ctypes.c_int, ctypes.c_char_p, ctypes.c_int, ctypes.c_char_p, ctypes.c_uint]
    # Absolute paths with AT_FDCWD and RENAME_SWAP exchange both directory entries atomically.
    if rename(-2, bytes(a), -2, bytes(b), 2) != 0:
        raise OSError(ctypes.get_errno(), 'Could not exchange plug-in bundles')


def same(a, b):
    subprocess.run(['diff', '-qr', str(a), str(b)], check=True)


def main():
    version = verify(candidate)
    destination.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='.optisynth-', dir=destination.parent) as work:
        staged = Path(work) / candidate.name
        subprocess.run(['ditto', str(candidate), str(staged)], check=True)
        verify(staged)
        same(candidate, staged)
        if destination.exists():
            old = verify(destination)
            stamp = datetime.now(timezone.utc).strftime('%Y%m%dT%H%M%S.%fZ')
            archive = root / 'build/modular-vst3/archive' / f'{stamp}-{old}' / destination.name
            archive.parent.mkdir(parents=True)
            subprocess.run(['ditto', str(destination), str(archive)], check=True)
            verify(archive)
            same(destination, archive)
            swap(staged, destination)
            try:
                verify(destination)
                same(candidate, destination)
            except Exception:
                swap(staged, destination)
                raise
            print(f'Previous {old} saved to {archive}')
        else:
            staged.rename(destination)
    print(f'Installed {version} at {destination}')


if __name__ == '__main__':
    main()
