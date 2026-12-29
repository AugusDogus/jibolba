#!/bin/bash
# package_macos.sh OUT                    makes OUT/Jibolba-macos-universal.zip: Jibolba.app for Macs with Apple's and with Intel's processors, macOS 13 or newer. Needs a Mac
#                                         with Xcode, CMake and Ninja. Builds the app for each processor (build/native/macos-arm64 and macos-x86_64) and joins the two.
# package_macos.sh --check APP PROCESSOR...   only looks whether an app is whole: all that macOS has not is in it, for these processors (arm64, x86_64), and the signatures fit
# JOBS: default 4. Nothing of the disc is in it. The programs in the build folders keep the names for the addresses in a player's log.
# The signature has no name in it, and Apple has not looked at the app: macOS asks before the first start (docs/playing.md).
set -eu
R=$(cd "$(dirname "$0")/.." && pwd); OLDEST=13.0
fail() { echo "package_macos: $*" >&2; exit 1; }

check() {       # APP PROCESSOR...
    local app=$1 c=$1/Contents x p l bad=0; shift
    wrong() { echo "BAD  $*"; bad=1; }
    codesign --verify --deep --strict "$app" && plutil -lint -s "$c/Info.plist" || return 1
    for x in "CFBundleShortVersionString $(cat "$R/VERSION")" "LSMinimumSystemVersion $OLDEST"; do
        l=$(plutil -extract "${x% *}" raw "$c/Info.plist"); [ "$l" = "${x#* }" ] || wrong "Info.plist has $l for ${x% *}, not ${x#* }"
    done
    for x in Jibolba.icns initial_pipeline_cache.db licences/LICENSE.txt licences/THIRD_PARTY.md licences/dawn_LICENSE.txt licences/nod_LICENSE.txt licences/realesrgan_LICENSE.txt licences/ffmpeg_COPYING.LGPLv2.1; do
        [ -s "$c/Resources/$x" ] || wrong "Resources/$x is missing"
    done
    for x in libavcodec libavutil; do ls "$c/Frameworks" | grep -q "^$x\." || wrong "$x for the movies is missing"; done
    for x in "$c"/MacOS/* "$c"/Frameworks/*; do
        lipo -info "$x"
        [ "$(lipo -archs "$x" | tr ' ' '\n' | sort | xargs)" = "$(printf '%s\n' "$@" | sort | xargs)" ] || wrong "$x is not for $*"
        codesign --verify --strict "$x" || bad=1
        for p in "$@"; do
            for l in $(otool -arch "$p" -L "$x" | tail -n +2 | awk '{ print $1 }' | grep -vE '^(/System/|/usr/lib/)'); do
                case $l in @rpath/*) [ ! -f "$c/Frameworks/${l#@rpath/}" ] || continue;; esac
                wrong "$x ($p) needs $l, which is neither in the app nor part of macOS"
            done
            l=$(otool -arch "$p" -l "$x" | awk '$1 == "minos" { print $2 }')
            [ "$l" = $OLDEST ] || wrong "$x ($p) is for macOS ${l:-(no version)}, not $OLDEST"
        done
    done
    for p in "$@"; do
        l=$(otool -arch "$p" -l "$c/MacOS/Jibolba" | awk '/LC_RPATH/ { n = 3 } n && $1 == "path" { print $2 } n { n-- }')
        [ "$l" = @executable_path/../Frameworks ] || wrong "the program ($p) looks for libraries in: $l"
    done
    [ $bad = 0 ] && echo "$app: whole, for $*, $(du -sh "$app" | cut -f1 | tr -d ' ')"
}

if [ "${1:-}" = --check ]; then [ $# -ge 3 ] || { sed -n '2,7s/^# //p' "$0"; exit 2; }; shift; check "$@"; exit; fi
[ $# = 1 ] && [ "${1#-}" = "$1" ] || { sed -n '2,7s/^# //p' "$0"; exit 2; }
[ "$(uname)" = Darwin ] || fail "this needs a Mac, for Apple's SDK and signatures"
mkdir -p "$1" "$R/build/native"; OUT=$(cd "$1" && pwd)
for p in arm64 x86_64; do
    B=$R/build/native/macos-$p
    cmake -S "$R" -B "$B" -G Ninja -DCMAKE_OSX_ARCHITECTURES=$p > "$B.log" 2>&1 || { tail -20 "$B.log"; fail "the build for $p could not be configured, see $B.log"; }
    cmake --build "$B" -j "${JOBS:-4}" --target app >> "$B.log" 2>&1 || { grep -E 'error|FAILED|Undefined|, referenced' -A3 "$B.log" | head -30; fail "the build for $p failed, see $B.log"; }
    check "$B/Jibolba.app" $p || fail "the app for $p is not whole"
done

T=$(mktemp -d "$OUT/.package.XXXXXX"); trap 'rm -rf "$T"' EXIT; A=$T/Jibolba.app
one=$R/build/native/macos-arm64/Jibolba.app two=$R/build/native/macos-x86_64/Jibolba.app
# what is not compiled is there once, so it has to be the same for both
diff <(cd "$one" && find . | sort) <(cd "$two" && find . | sort) && diff -r -x Jibolba -x '*.dylib' -x _CodeSignature "$one" "$two" || fail "the apps for the two processors differ in more than their programs"
ditto "$one" "$A"; rm -r "$A/Contents/_CodeSignature"
for x in Contents/MacOS/Jibolba $(cd "$one" && ls -d Contents/Frameworks/*); do lipo -create "$one/$x" "$two/$x" -output "$A/$x"; done
codesign --force --sign - "$A"/Contents/Frameworks/*        # from the inside out: the signature of the app covers those of the libraries
codesign --force --sign - "$A"
# without the marks that this computer's Finder has put on the files. The archive is what players get, so it is the archive that is checked.
ditto -c -k --norsrc --noextattr --noqtn --keepParent "$A" "$T/zip"
mkdir "$T/unpacked"; ditto -x -k "$T/zip" "$T/unpacked"
diff -r "$A" "$T/unpacked/Jibolba.app" && check "$T/unpacked/Jibolba.app" arm64 x86_64 || fail "the packed app is not whole"
mv "$T/zip" "$OUT/Jibolba-macos-universal.zip"
echo "$OUT/Jibolba-macos-universal.zip: $(du -h "$OUT/Jibolba-macos-universal.zip" | cut -f1 | tr -d ' '), version $(cat "$R/VERSION")"
