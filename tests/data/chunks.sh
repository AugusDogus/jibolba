#!/bin/bash
# tests/data/chunks.sh IMAGE: spoiled chunks (chunk_damage), then the chunks of six levels after loading against the memory of the reference.
# Called by tools/check disc. Exit code 0: good. REF: the folder of the reference (default ~/.cache/jibolba/reference); without its images that part is left out.
set -u
cd "$(dirname "$0")/../.." || exit 1
ISO=${1:?usage: tests/data/chunks.sh IMAGE}; export ISO B=build/native/san L=build/native/levels/chunks; mkdir -p "$L"
"$B/chunk_damage" "$ISO" 60 > "$L/damage.txt" 2>&1; bad=$?; tail -1 "$L/damage.txt" | cut -c1-240
one() {
    local l=${1##*/loaded_}; l=${l%.mem}
    "$B/level_run" "$ISO" "$l" 0 --compare "$1" > "$L/$l.txt" 2>&1
    grep -q '^chunks in memory.* good$' "$L/$l.txt" && echo "good $l" || echo "BAD  chunks of $l in memory: see $L/$l.txt"
}
export -f one
images=(); for l in ST1D1 ST1N1 ST1RR2 ST2RAA ST2MJINT DRMFORT; do f=${REF:-$HOME/.cache/jibolba/reference}/runs/$l/dumps/loaded_$l.mem; [ ! -r "$f" ] || images+=("$f"); done
[ ${#images[@]} -gt 0 ] || { echo "chunks in memory: not compared, the reference has no memory images here"; exit $bad; }
printf '%s\n' "${images[@]}" | xargs -P "${JOBS:-6}" -I{} bash -c 'one "$1"' _ {} > "$L/result"
grep BAD "$L/result"; good=$(grep -c ^good "$L/result"); echo "chunks in memory: $good of ${#images[@]} levels as in the reference"
[ $bad = 0 ] && [ "$good" = ${#images[@]} ]
