#!/bin/bash
# tests/functions/make_types.sh: makes console_types.inc again from types.txt and tak2 as it is now. Needs tak2's console compiler (its build/). A minute.
# TYPES=FILE uses the output of tools/console_layouts.py that is already there.
set -eu
H=$(cd "$(dirname "$0")" && pwd); R=$(cd "$H/../.." && pwd); T=${TAK2_DIR:-}; [ -n "$T" ] || { [ -d "$R/extern/tak2/src/game" ] && T=$R/extern/tak2 || T=$(cd "$R/.." && pwd)/tak2; }
D=$(mktemp -d); trap 'rm -rf "$D"' EXIT; export D
if [ -z "${TYPES:-}" ]; then
    cd "$T"
    ls src/game/units/*.cpp | xargs -P "${JOBS:-6}" -I{} bash -c 'python3 tools/prodg_cc.py --dir build/compilers/ProDG/3.9.3 --wrapper build/tools/wibo -o "$D/$(basename {} .cpp).o" -- \
        -O2 -gdwarf-2 -ffast-math -fno-weak -I include -I src -I build/G2FE78/include -DBUILD_VERSION=0 -DVERSION_G2FE78 {} > "$D/$(basename {}).log" 2>&1 || { echo "ProDG failed on {}"; tail -5 "$D/$(basename {}).log"; }'
    [ "$(ls "$D"/*.o | wc -l)" = "$(ls src/game/units/*.cpp | wc -l)" ]
    TYPES=$D/types.pkl; python3 "$R/tools/console_layouts.py" "$D" "$TYPES"
fi
python3 "$H/make_types.py" "$TYPES" "$H/types.txt" > "$D/new.inc"
cp "$D/new.inc" "$H/console_types.inc"; echo "console_types.inc: $(grep -c ^CONSOLE_TYPE "$H/console_types.inc") classes"
