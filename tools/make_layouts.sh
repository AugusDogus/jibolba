#!/bin/bash
# tools/make_layouts.sh: makes src/data/file_layouts.inc and include/port/save_layouts.inc again from the source as it is now. Needs the console's compiler (build/, made by configure.py and ninja).
set -eu
R=$(cd "$(dirname "$0")/.." && pwd)
D=$(mktemp -d); trap 'rm -rf "$D"' EXIT; export D
cd "$R"
ls src/game/units/*.cpp | xargs -P "${JOBS:-6}" -I{} bash -c 'python3 tools/prodg_cc.py --dir build/compilers/ProDG/3.9.3 --wrapper build/tools/wibo -o "$D/$(basename {} .cpp).o" -- \
    -O2 -gdwarf-2 -ffast-math -fno-weak -I include -I src -I build/G2FE78/include -DBUILD_VERSION=0 -DVERSION_G2FE78 {} > "$D/$(basename {}).log" 2>&1 || { echo "ProDG failed on {}"; tail -5 "$D/$(basename {}).log"; }'
[ "$(ls "$D"/*.o | wc -l)" = "$(ls src/game/units/*.cpp | wc -l)" ]
python3 "$R/tools/console_layouts.py" "$D" "$D/types.pkl"
python3 "$R/tools/file_layouts.py" "$D/types.pkl" > "$D/new.inc"
python3 "$R/tools/save_layouts.py" "$D/types.pkl" > "$D/save.inc"
cp "$D/new.inc" "$R/src/data/file_layouts.inc"; cp "$D/save.inc" "$R/include/port/save_layouts.inc"
git -C "$R" diff --stat -- src/data/file_layouts.inc include/port/save_layouts.inc
