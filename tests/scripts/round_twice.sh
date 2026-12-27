#!/bin/bash
# round_twice.sh: makes a second reference in $ROUNDED and plays the tape ST1RR2 with it. It is the reference with one difference: a multiplication with an
# addition rounds twice, as on the processors that the port is built for, and not once, as on the console (round_twice.patch).
#
# What it is for. In ST1RR2 the last bit decides where the kayak goes. The first one that differs comes from the first step of the level, retrace 1572:
# FloatingBody::Step, Cross(ownForward, back), 0x800DBBC4: -0.136914894 * 0.99999994 - 0.000342015526 is -0.137256905 on the console and -0.137256891 with two
# roundings. The river makes it larger, and in retrace 2300 the kayak bounces off a wall once on the console and twice here. The second reference takes the
# port's way through that place to the last bit (Tak stays in the same place until retrace 3692), so there is nothing but rounding in it, and it is what
# run.sh compares ST1RR2 with.
#
# Ten to twenty minutes the first time, and again after a change of reference/reference.patch. Environment: REF, ROUNDED, and those of reference/build.sh.
set -euo pipefail
R=$(cd "$(dirname "$0")/../.." && pwd); cd "$R"
REF=${REF:-$HOME/.cache/jibolba/reference}; ROUNDED=${ROUNDED:-${REF}_rounded}; S=$R/build/native/scripts/round_twice
mkdir -p "$S" "$ROUNDED"; cp reference/*.sh reference/tapes.txt "$S/"
cat reference/reference.patch tests/scripts/round_twice.patch > "$S/reference.patch"
ln -sfn "$REF/tapes" "$ROUNDED/tapes"
REF=$ROUNDED "$S/build.sh"
REF=$ROUNDED "$S/run.sh" ST1RR2
git hash-object --stdin < "$S/reference.patch" > "$ROUNDED/made_from"
