#!/bin/bash
# build.sh: makes the reference in $REF: a clone of the translated app at a fixed commit with reference.patch, built into $REF/bin. Three minutes with 6 jobs.
# The app is not in this repository: APP is a clone of it that has the commit BASE. It is only read, and only if $REF/port is not there yet.
# Aurora with the port's patch and the unpacked sources of its libraries come from an earlier build of the app (TAK2_LINUX), so nothing is loaded from the internet.
# After a change in the clone: git -C $REF/port diff BASE > reference.patch, land it, and build again.
set -euo pipefail
HERE="$(cd "$(dirname "$(readlink -f "$0")")" && pwd)"; REF="$(realpath -m "${REF:-$HOME/.cache/jibolba/reference}")"; BASE=c9913f4
L="${TAK2_LINUX:-$HOME/.cache/jibolba/linux}"; ISO="${TAK2_ISO:-$HOME/.cache/jibolba/tak2.iso}"
P="$REF/port"; export CC=clang CXX=clang++
if [ ! -d "$P/.git" ]; then git -C "${APP:?a clone of the translated app}" cat-file -e $BASE; mkdir -p "$REF"; git clone -q --no-hardlinks "$APP" "$P"; git -C "$P" checkout -q --detach $BASE; git -C "$P" apply "$HERE/reference.patch"; fi
[ "$(git -C "$P" add -AN; git -C "$P" diff $BASE | git patch-id --stable | cut -d' ' -f1)" = "$(git patch-id --stable < "$HERE/reference.patch" | cut -d' ' -f1)" ] || { echo "$P is not $BASE with reference.patch: move it away, or bring the patch up to date"; exit 1; }
cd "$P"
[ "$(cat patches/aurora/*.patch | git hash-object --stdin)" = "$(cat "$L/deps/aurora/.tak2_patched")" ] || { echo "Aurora in $L has another patch than the reference"; exit 1; }
[ -f orig/G2FE78/sys/main.dol ] || python3 tools/setup/check_disc.py "$ISO" --out orig/G2FE78
if [ ! -f runtime/aot_full/.done ]; then
  mkdir -p build/port; python3 tools/port/export_env.py build/port/env
  python3 tools/port/aot.py docs/port/aot_list.txt --out runtime/aot --per-file 6 > build/port/aot.log
  cut -d' ' -f1 build/port/env/funcs.tsv > build/port/aot_all.txt
  python3 tools/port/aot.py build/port/aot_all.txt --out runtime/aot_full --per-file 8 --max-size 0x10000 >> build/port/aot.log; touch runtime/aot_full/.done
fi
D="$L/build/port/rt/_deps"
[ -f build/port/rt/build.ninja ] || cmake -S runtime -B build/port/rt -G Ninja -DCMAKE_BUILD_TYPE=Release -DTAK2_AURORA=ON -DAURORA_DIR="$L/deps/aurora" -DAURORA_SDL3_PROVIDER=system -DTAK2_NATIVE=ON \
  -DCMAKE_DISABLE_FIND_PACKAGE_absl=ON -DCMAKE_DISABLE_FIND_PACKAGE_fmt=ON -DFETCHCONTENT_FULLY_DISCONNECTED=ON \
  -DFETCHCONTENT_SOURCE_DIR_ABSEIL-CPP="$D/abseil-cpp-src" -DFETCHCONTENT_SOURCE_DIR_DAWN_PREBUILT="$D/dawn_prebuilt-src" -DFETCHCONTENT_SOURCE_DIR_FMT="$D/fmt-src" \
  -DFETCHCONTENT_SOURCE_DIR_GOOGLETEST="$D/googletest-src" -DFETCHCONTENT_SOURCE_DIR_IMGUI="$D/imgui-src" -DFETCHCONTENT_SOURCE_DIR_TRACY="$D/tracy-src" -DFETCHCONTENT_SOURCE_DIR_XXHASH="$D/xxhash-src" > build/port/cmake.log 2>&1 || { tail -30 build/port/cmake.log; exit 1; }
cmake --build build/port/rt --target tak2_aot -j "${JOBS:-6}" > build/port/build.log 2>&1 || { grep -E "error|FAILED" -A3 build/port/build.log | head -40; exit 1; }
mkdir -p "$REF/bin"; cp build/port/rt/tak2_aot_new "$REF/bin/tak2.new"; mv "$REF/bin/tak2.new" "$REF/bin/tak2"
rm -rf "$REF/bin/env"; cp -R build/port/env "$REF/bin/env"; cp config/G2FE78/symbols.txt "$REF/bin/env/symbols.txt"; cp orig/G2FE78/sys/main.dol "$REF/bin/main.dol"; ln -sfn "$ISO" "$REF/bin/game.iso"
echo "$REF/bin/tak2: $(sha1sum < "$REF/bin/tak2" | cut -c1-40)"
