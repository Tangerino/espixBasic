#!/bin/sh
# Run the tests against the native module, on x86-64 Linux.
#
#   tools/test-native.sh [MPY_DIR]
#
# tools/test.sh tests the interpreter compiled into MicroPython. This one
# tests what a board loads: it builds a plain MicroPython unix port, without
# mpBASIC, and the native module for x64, and runs the same tests with the
# module imported from its .mpy file.
#
# MPY_DIR is a MicroPython source tree, v1.29 or later, with the submodules of
# the unix port (make -C ports/unix submodules). Needs the Python packages
# pyelftools and ar.
#
# Native modules exist for x86-64 but not for 64-bit ARM, so on a Mac run it
# in a container, from the root of this repository:
#
#   docker run --rm --platform linux/amd64 -v "$PWD":/repo:ro python:3.12-bookworm sh -c '
#     git clone -q --depth 1 --branch v1.29.0 https://github.com/micropython/micropython /mpy &&
#     make -C /mpy/ports/unix submodules >/dev/null &&
#     pip install -q pyelftools ar && cp -r /repo /work && rm -rf /work/build &&
#     /work/tools/test-native.sh /mpy'
set -e

ROOT=$(cd "$(dirname "$0")/.." && pwd)
MPY_DIR=${1:-${MPY_DIR:-$ROOT/../micropython}}

if [ "$(uname -s)-$(uname -m)" != Linux-x86_64 ]; then
    echo "this test needs x86-64 Linux: see the top of $0 for how to run it in a container" >&2
    exit 2
fi
if [ ! -f "$MPY_DIR/py/dynruntime.mk" ]; then
    echo "MicroPython source tree not found at $MPY_DIR" >&2
    exit 2
fi
MPY_DIR=$(cd "$MPY_DIR" && pwd)
mkdir -p "$ROOT/build"

make -C "$MPY_DIR/mpy-cross" -j4 >"$ROOT/build/mpy-cross.log" 2>&1 || {
    tail -n 40 "$ROOT/build/mpy-cross.log" >&2
    exit 1
}
make -C "$MPY_DIR/ports/unix" VARIANT=standard BUILD="$ROOT/build/unix-plain" \
    PROG=micropython -j4 >"$ROOT/build/unix-plain.log" 2>&1 || {
    tail -n 40 "$ROOT/build/unix-plain.log" >&2
    exit 1
}
# Not in dist, which is the package for boards.
DIST="$ROOT/build/dist-x64" MPY_DIR="$MPY_DIR" "$ROOT/tools/build.sh" x64

cd "$ROOT"
if "$ROOT/build/unix-plain/micropython" -c 'import _mpbasic' >/dev/null 2>&1; then
    echo "this MicroPython has mpBASIC compiled in: the native module would not be tested" >&2
    exit 1
fi
# The package comes from build/dist-x64: the sources in this repository are
# not in the path of a script that is in tests/.
MICROPYPATH=".frozen:$ROOT/build/dist-x64" "$ROOT/build/unix-plain/micropython" tests/run.py
# And again with the garbage collector called at every allocation a program
# makes: a native module keeps what it holds alive by means of its own.
MICROPYPATH=".frozen:$ROOT/build/dist-x64" exec "$ROOT/build/unix-plain/micropython" tests/run.py gc
