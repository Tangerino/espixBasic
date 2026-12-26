#!/bin/sh
# Run the tests on this computer.
#
#   tools/test.sh [MPY_DIR]
#
# Builds the MicroPython unix port with mpBASIC compiled in (as the module
# _mpbasic) and runs tests/run.py with it. MPY_DIR is a MicroPython source
# tree, v1.29 or later; the build goes to build/unix in this repository and
# leaves that tree untouched.
#
# This tests the interpreter, the Python package and the word modules. It does
# not test the native module: for that, build it (tools/build.sh), copy it to a
# board and run tests/run.py there.
set -e

ROOT=$(cd "$(dirname "$0")/.." && pwd)
MPY_DIR=${1:-${MPY_DIR:-$ROOT/../micropython}}

if [ ! -f "$MPY_DIR/py/dynruntime.mk" ]; then
    echo "MicroPython source tree not found at $MPY_DIR" >&2
    echo "usage: tools/test.sh /path/to/micropython   (or set MPY_DIR)" >&2
    exit 2
fi
MPY_DIR=$(cd "$MPY_DIR" && pwd)

mkdir -p "$ROOT/build"
make -C "$MPY_DIR/mpy-cross" -j4 >"$ROOT/build/mpy-cross.log" 2>&1 || {
    tail -n 40 "$ROOT/build/mpy-cross.log" >&2
    exit 1
}
make -C "$MPY_DIR/ports/unix" VARIANT=standard BUILD="$ROOT/build/unix" \
    USER_C_MODULES="$ROOT" PROG=micropython -j4 >"$ROOT/build/unix.log" 2>&1 || {
    tail -n 40 "$ROOT/build/unix.log" >&2
    exit 1
}

cd "$ROOT"
MICROPYPATH=".frozen:$ROOT" exec "$ROOT/build/unix/micropython" tests/run.py
