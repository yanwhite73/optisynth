#!/bin/bash
# Lint Optisynth's own module code (not vendored firmware): strict warnings, then clang's static analyser.
# Fails on any warning in the listed files, and if a compile does not run at all.
# Usage: tools/lint.sh            (run from the repository root; also `make lint`)
set -u
cd "$(dirname "$0")/.."
INC=(-I. -DTEST -Ithird_party/mutable -Ithird_party/4ms/enosc -Ithird_party/4ms/enosc/src -Ithird_party/4ms/enosc/lib/easiglib)
WARN=(-std=c++17 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion -Wdouble-promotion -Wimplicit-fallthrough -Wunused)
# Headers are checked through one translation unit; sources directly.
HEADERS=(src/modular/carillon.h src/modular/murmur.h src/modular/murmur_engine.h src/modular/warps_module.h src/modular/marbles_module.h src/modular/tides_module.h src/modular/spans_module.h src/modular/spans_engine.h src/modular/skein_module.h)
SOURCES=(src/modular/murmur_engine.cpp src/modular/tides_module.cpp src/modular/spans_module.cpp)
PATTERN='src/modular/(carillon|murmur|warps|marbles|tides|spans|skein)[^:/]*:[0-9]+:[0-9]+: (warning|error)'
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
for h in "${HEADERS[@]}"; do printf '#include "%s"\n' "$h"; done > "$work/headers.cpp"
status=0; findings=0
run(){ # file, extra flags...
    local file=$1; shift
    if ! clang++ "$@" "${INC[@]}" "$file" > "$work/out.txt" 2>&1; then
        if ! grep -qE "$PATTERN" "$work/out.txt"; then echo "lint: compile failed for $file"; head -5 "$work/out.txt"; status=1; return; fi
    fi
    local hits; hits=$(grep -E "$PATTERN" "$work/out.txt" | sort -u)
    if [ -n "$hits" ]; then echo "$hits"; findings=$((findings+$(echo "$hits" | wc -l))); fi
}
for f in "$work/headers.cpp" "${SOURCES[@]}"; do
    run "$f" "${WARN[@]}" -fsyntax-only
    run "$f" -std=c++17 --analyze -o /dev/null
done
if [ $status -ne 0 ] || [ $findings -ne 0 ]; then echo "lint: $findings finding(s)"; exit 1; fi
echo "lint: clean (${#HEADERS[@]} headers, ${#SOURCES[@]} sources; warnings and static analyser)"
