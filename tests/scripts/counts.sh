#!/bin/bash
# counts.sh TAPE RETRACE: which functions of the game were called more or less often than in the reference between this retrace and the next one.
# For the retrace in which run.sh finds the first difference, or in which the number of random numbers drawn differs. Overloaded names and functions that
# the console's compiler has inlined are left out. Needs a build of its own (3 minutes the first time) in build/native/counts.
# The whole lists are in build/native/scripts/counts.TAPE.RETRACE.{reference,native}. Environment as for run.sh.
set -euo pipefail
R=$(cd "$(dirname "$0")/../.." && pwd); cd "$R"; tape=${1:?usage: counts.sh TAPE RETRACE}; at=${2:?usage: counts.sh TAPE RETRACE}
export REF=${REF:-$HOME/.cache/jibolba/reference}/unfused TAK2_ROUNDING=unfused; J=${JOBS:-6}
T=${TAK2_DIR:-}; [ -n "$T" ] || { [ -d extern/tak2/src/game ] && T=$R/extern/tak2 || T=$(cd .. && pwd)/tak2; }
ISO=${TAK2_ISO:-$T/orig/G2FE78/game.iso}; B=build/native/counts O=$R/build/native/scripts; D=$O/counts.$tape.$at; mkdir -p "$D"
{ cmake -S . -B $B -G Ninja -DTAK2_DIR="$T" -DCMAKE_CXX_FLAGS="-finstrument-functions" && cmake --build $B --target script_run -j "$J"; } > "$O/build_counts.txt" 2>&1 ||
    { grep -E 'CMake Error|hooks.py|error:|undefined' -A3 "$O/build_counts.txt" | head -20; echo "the build failed, all of it is in $O/build_counts.txt"; exit 1; }
warp=$(awk -F'\t' '$2 == "goto" { print $3, $1 }' "$REF/runs/$tape/events.tsv")
TAK2_CALLSET=$at-$((at + 1)) reference/play.sh "$D/ref" --replay "$REF/tapes/$tape.t2rec" ${warp:+--goto-level $warp} --frames $((at + 3)) &
$B/script_run "$ISO" "$REF" "$tape" "$D" --last $((at + 1)) --count "$at" > "$D/log" 2>&1 || { tail -5 "$D/log"; exit 1; }
wait $! || { echo "the reference did not run"; exit 1; }
python3 - "$D" "$B/script_run" "$REF/bin/env/symbols.txt" <<'EOP'
import collections, re, subprocess, sys
folder, program, symbols = sys.argv[1:]
names = {}
for line in open(symbols):
    m = re.match(r"(\S+) = \.\w+:0x([0-9A-F]+);.*type:function", line)
    if m:
        names[int(m[2], 16)] = m[1]
reference = collections.Counter()
for line in open(folder + "/ref/log", errors="replace"):
    m = re.match(r"\[callset\] ([0-9A-F]{8}) (\d+)", line)
    if m and int(m[1], 16) in names:
        reference[names[int(m[1], 16)]] += int(m[2])
here = {}
arena = 0
for line in subprocess.run(["nm", program], capture_output=True, text=True, check=True).stdout.splitlines():
    f = line.split()
    if len(f) == 3 and f[1] in "tTwWbBdD":
        if f[2] == "gArena":
            arena = int(f[0], 16)
        elif f[1] in "tTwW":
            here.setdefault(int(f[0], 16), f[2])
native = collections.Counter()
for line in open(folder + "/calls"):
    at, calls = map(int, line.split())
    if at + arena in here:
        native[here[at + arena]] += calls
known = set(here.values())
for name, counts in (("reference", reference), ("native", native)):
    with open(folder + "." + name, "w") as f:
        f.writelines("%d %s\n" % (n, k) for k, n in counts.most_common())
both = [k for k in reference if k in known]
differ = sorted((k for k in both if native[k] != reference[k]), key=lambda k: abs(native[k] - reference[k]))
print("%d functions called in the reference, %d of them have the same name here, %d were called another number of times:" % (len(reference), len(both), len(differ)))
print("reference  native")
for k in differ:
    print("%9d %7d  %s" % (reference[k], native[k], k))
EOP
