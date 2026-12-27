#!/bin/bash
# tests/libc/reference.sh [--accept]: compares src/clib with the translated program, 5 million calls of each maths function and every text function.
# One minute with 6 jobs. --accept: writes the sums of the results to tests/libc/sums.txt, for libc_test, if nothing differs.
# Environment: REF (the reference that reference/build.sh makes), TAK2_DIR (default ../tak2 or extern/tak2), JOBS (default 6).
set -euo pipefail
R="$(cd "$(dirname "$0")/../.." && pwd)"; REF="${REF:-$HOME/.cache/jibolba/reference}"
T="${TAK2_DIR:-}"; [ -n "$T" ] || { [ -d "$R/extern/tak2/src/game" ] && T="$R/extern/tak2" || T="$(cd "$R/.." && pwd)/tak2"; }
A="$REF/port/build/port/rt"; O="$R/build/native/libc_reference"; J="${JOBS:-6}"
[ -f "$A/libaotfull.a" ] || { echo "reference.sh: $A has no libaotfull.a. Make the reference first: reference/build.sh"; exit 1; }
mkdir -p "$O"
F=(-O2 -w -fsigned-char -fwrapv -fno-strict-aliasing -ffp-contract=off)
for f in console_math console_text console_libc; do clang++ -std=gnu++20 "${F[@]}" -I "$R/src" -I "$T/include" -c "$R/src/clib/$f.cpp" -o "$O/$f.o" & done
clang "${F[@]}" -include stddef.h -Dqsort=Game__Qsort -I "$T/include/newlib" -c "$T/src/libc/qsort.c" -o "$O/qsort.o" &
clang++ -std=gnu++20 "${F[@]}" -DTAK2_AOT=1 -I "$R/src" -I "$T/include" -I "$REF/port/runtime/src" -c "$R/tests/libc/reference_libc.cpp" -o "$O/reference_libc.o" &
for p in $(jobs -p); do wait "$p"; done
clang++ "$O"/{reference_libc,console_math,console_text,console_libc,qsort}.o "$A/libgcrt.a" "$A/libaotfull.a" "$A/libgcrt.a" -lpthread -o "$O/reference_libc"
P=("$O/reference_libc" "$REF/bin/main.dol" "$REF/bin/env")
printf '%s\n' sinf cosf tanf asinf acosf atanf atan2f expf logf log10f powf fmodf floorf ceilf sqrtf text |
  xargs -P "$J" -I{} bash -c '"$@" > "$0" 2>&1 || { echo "$0: exit code $?" >> "$0"; exit 1; }' "$O/{}.txt" "${P[@]}" {} && rc=0 || rc=1
cat "$O"/*.txt | grep -v '^\['
[ $rc = 0 ] || { echo "reference.sh: there are differences. The output is in $O"; exit 1; }
[ "${1:-}" != --accept ] || { "${P[@]}" --sums > "$R/tests/libc/sums.txt"; echo "written: $R/tests/libc/sums.txt"; }
