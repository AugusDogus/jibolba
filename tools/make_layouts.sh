#!/bin/bash
# tools/make_layouts.sh: makes src/data/file_layouts.inc again from tak2 as it is now. Needs tak2's console compiler (its build/).
set -eu
R=$(cd "$(dirname "$0")/.." && pwd); T=${TAK2_DIR:-}; [ -n "$T" ] || { [ -d "$R/extern/tak2/src/game" ] && T=$R/extern/tak2 || T=$(cd "$R/.." && pwd)/tak2; }
D=$(mktemp -d); trap 'rm -rf "$D"' EXIT; export D
cd "$T"
ls src/game/units/*.cpp | xargs -P "${JOBS:-6}" -I{} bash -c 'python3 tools/prodg_cc.py --dir build/compilers/ProDG/3.9.3 --wrapper build/tools/wibo -o "$D/$(basename {} .cpp).o" -- \
    -O2 -gdwarf-2 -ffast-math -fno-weak -I include -I src -I build/G2FE78/include -DBUILD_VERSION=0 -DVERSION_G2FE78 {} > "$D/$(basename {}).log" 2>&1 || { echo "ProDG failed on {}"; tail -5 "$D/$(basename {}).log"; }'
[ "$(ls "$D"/*.o | wc -l)" = "$(ls src/game/units/*.cpp | wc -l)" ]
python3 "$R/tools/console_layouts.py" "$D" "$D/types.pkl"
python3 "$R/tools/file_layouts.py" "$D/types.pkl" > "$D/new.inc"
cp "$D/new.inc" "$R/src/data/file_layouts.inc"; git -C "$R" diff --stat -- src/data/file_layouts.inc
