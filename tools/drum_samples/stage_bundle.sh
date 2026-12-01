#!/bin/sh
# Stages Optidrummer's factory samples for the app bundle (request 231):
# build/optidrummer-bundle/Optidrummer/ holds the CC0 VCSL one-shots, flattened
# by file name, and becomes Contents/Resources/Optidrummer in Optisynth.app.
# The files are fetched once by tools/drum_samples/fetch_vcsl.sh (not committed).
set -eu
cd "$(dirname "$0")/../.."
src=build/studies/drum-machine/samples/vcsl/files
dst=build/optidrummer-bundle/Optidrummer
expected=$(grep -c . tools/drum_samples/vcsl_manifest.txt)
have=$(find "$src" -name '*.wav' 2>/dev/null | wc -l | tr -d ' ')
if [ "$have" -lt "$expected" ]; then
    echo "Optidrummer samples missing ($have of $expected): fetching from VCSL (CC0)"
    tools/drum_samples/fetch_vcsl.sh
fi
rm -rf "$dst"; mkdir -p "$dst"
find "$src" -name '*.wav' -exec ln -f {} "$dst"/ \;
cat > "$dst/LICENSE-VCSL.txt" <<'TXT'
Optidrummer factory samples: one-shots from the Versilian Community Sample Library
(https://github.com/sgossner/VCSL), released by Versilian Studios under CC0 1.0
Universal (public domain dedication). The file list is tools/drum_samples/vcsl_manifest.txt
in the Optisynth source.
TXT
count=$(find "$dst" -name '*.wav' | wc -l | tr -d ' ')
[ "$count" -eq "$expected" ] || { echo "Staged $count of $expected Optidrummer samples" >&2; exit 1; }
echo "Staged $count Optidrummer samples in $dst"
