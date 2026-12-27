#!/bin/bash
# package_linux.sh OUT [BUILD]: puts the player's program and what must lie beside it into the folder OUT, which is made anew. BUILD: default build/native/opt.
# The program uses SDL3, FreeType, PNG, SQLite and zstd of the system it was built on, so the folder is for this computer or one like it.
set -eu
R=$(cd "$(dirname "$0")/.." && pwd); [ $# -ge 1 ] || { sed -n '2,3s/^# //p' "$0"; exit 2; }
O=$1 B=${2:-$R/build/native/opt}
[ -x "$B/jibolba" ] || { echo "package_linux: $B/jibolba is missing: cmake --build $B"; exit 1; }
[ -e "$B/initial_pipeline_cache.db" ] || { echo "package_linux: $B/initial_pipeline_cache.db is missing, without it the first start stops again and again: build with -DJIBOLBA_PIPELINES=ON"; exit 1; }
[ ! -e "$O" ] || [ -x "$O/jibolba" ] || { echo "package_linux: $O is there and is not such a folder; nothing was changed"; exit 1; }
rm -rf "$O.new"; mkdir -p "$O.new"
cp "$B/jibolba" "$B/initial_pipeline_cache.db" "$R/LICENSE" "$R/THIRD_PARTY.md" "$O.new/"; strip --strip-debug "$O.new/jibolba"
# FFmpeg's libraries for the movies stay replaceable (LGPL), so they lie beside the program under the names it looks for
for name in $(readelf -d "$B/jibolba" | sed -n 's/.*NEEDED.*\[\(libav[^]]*\)\]/\1/p'); do cp -L "$(ldd "$B/jibolba" | awk -v n="$name" '$1 == n { print $3 }')" "$O.new/$name"; done
missing=$(ldd "$O.new/jibolba" | grep 'not found') && { echo "package_linux: not on this system: $missing"; exit 1; }
rm -rf "$O"; mv "$O.new" "$O"
echo "$O: $(du -sh "$O" | cut -f1), $(ls "$O" | tr '\n' ' ')"
