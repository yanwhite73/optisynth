#!/bin/zsh
# Fetches the CC0 one-shots the drum machine factory kits use (request 229) from the
# Versilian Community Sample Library (https://github.com/sgossner/VCSL, CC0 1.0) into
# build/studies/drum-machine/samples/vcsl/files. Run through the workload launcher:
#   agent-workload run --kind download ... -- tools/drum_samples/fetch_vcsl.sh
set -u
here="${0:A:h}"
dest="${1:-$here/../../build/studies/drum-machine/samples/vcsl}"
fails=0
while IFS= read -r p; do
  out="$dest/files/$p"
  [[ -s "$out" ]] && continue
  mkdir -p "${out:h}"
  url="https://raw.githubusercontent.com/sgossner/VCSL/master/${p// /%20}"
  url="${url//,/%2C}"
  curl -sSfL --retry 3 -o "$out" "$url" || { echo "FAIL $p"; fails=$((fails+1)); }
done < "$here/vcsl_manifest.txt"
echo "VCSL drum samples: $(wc -l < "$here/vcsl_manifest.txt" | tr -d ' ') listed, $fails failed"
