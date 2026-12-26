#!/bin/sh
# Build mpBASIC for a board: the native module and the Python package.
#
#   tools/build.sh [ARCH ...]        default: xtensawin rv32imc
#
#   xtensawin   ESP32, ESP32-S2, ESP32-S3
#   rv32imc     ESP32-C3, ESP32-C6, ESP32-P4
#
# Output: dist/mpbasic/, the package as a board takes it: the Python modules
# compiled, and the interpreter once for each architecture, as
# _core_<arch>.mpy. A board loads the one made for it, so the same folder
# serves them all: copy it to the board (to /lib or /), or let mip do it.
# That folder is kept in the repository, because mip installs from there.
#
# Environment:
#   DIST      where to write, in the place of dist
#   MPY_DIR   MicroPython source tree, v1.29 or later (default ../micropython).
#             Its mpy-cross must be built: make -C $MPY_DIR/mpy-cross
#   PYTHON    Python that has the pyelftools and ar packages (default python3)
#
# The compilers are xtensa-esp32-elf-gcc and riscv32-esp-elf-gcc. They come
# with ESP-IDF; if they are not in PATH they are looked for where ESP-IDF
# installs them (~/.espressif/tools).
set -e

ROOT=$(cd "$(dirname "$0")/.." && pwd)
MPY_DIR=${MPY_DIR:-$ROOT/../micropython}
PYTHON=${PYTHON:-python3}
DIST=${DIST:-$ROOT/dist}
[ $# -gt 0 ] || set -- xtensawin rv32imc

if [ ! -f "$MPY_DIR/py/dynruntime.mk" ]; then
    echo "MicroPython source tree not found at $MPY_DIR (set MPY_DIR)" >&2
    exit 2
fi
MPY_DIR=$(cd "$MPY_DIR" && pwd)
MPY_CROSS=$MPY_DIR/mpy-cross/build/mpy-cross
if [ ! -x "$MPY_CROSS" ]; then
    echo "mpy-cross is not built: make -C $MPY_DIR/mpy-cross" >&2
    exit 2
fi
"$PYTHON" -c 'import elftools, ar' 2>/dev/null || {
    echo "$PYTHON lacks the packages pyelftools and ar: pip install pyelftools ar (or set PYTHON)" >&2
    exit 2
}

# Put the newest installed version of an ESP-IDF toolchain in PATH.
#   need_gcc xtensa-esp32-elf-gcc xtensa-esp-elf
need_gcc() {
    command -v "$1" >/dev/null 2>&1 && return 0
    for dir in $(ls -d "${IDF_TOOLS_PATH:-$HOME/.espressif}/tools/$2"/*/"$2"/bin 2>/dev/null | sort -r); do
        if [ -x "$dir/$1" ]; then
            PATH="$dir:$PATH"
            return 0
        fi
    done
    echo "$1 not found: install ESP-IDF, or put the compiler in PATH" >&2
    exit 2
}

# The build logs go here, and a fresh checkout does not have it yet.
mkdir -p "$ROOT/build"
out=$DIST/mpbasic
mkdir -p "$out"

for arch in "$@"; do
    cross=
    case "$arch" in
        xtensawin)
            need_gcc xtensa-esp32-elf-gcc xtensa-esp-elf
            ;;
        rv32imc)
            # dynruntime.mk expects riscv64-unknown-elf-: the ESP32 chips have their own.
            need_gcc riscv32-esp-elf-gcc riscv32-esp-elf
            cross=CROSS=riscv32-esp-elf-
            ;;
        *)
            # Any other architecture of py/dynruntime.mk, with its default compiler.
            ;;
    esac
    # dynruntime.mk writes the result and its library cache where it runs.
    rm -f "$ROOT/src/_core.mpy"
    make -C "$ROOT/src" ARCH="$arch" MPY_DIR="$MPY_DIR" BUILD="$ROOT/build/natmod/$arch" \
        PYTHON="$PYTHON" $cross >"$ROOT/build/natmod-$arch.log" 2>&1 || {
        tail -n 40 "$ROOT/build/natmod-$arch.log" >&2
        exit 1
    }
    mv "$ROOT/src/_core.mpy" "$out/_core_$arch.mpy"
    rm -rf "$ROOT/src/.mpy_ld_cache-$arch"
done

# -s gives the name a traceback shows. Without it that is the path of the
# file on the machine that built it, which is nobody else's business and
# would make the same sources compile to different bytes on each machine.
for py in "$ROOT"/mpbasic/*.py; do
    name=$(basename "$py")
    "$MPY_CROSS" -s "mpbasic/$name" -o "$out/${name%.py}.mpy" "$py"
done
echo "$out:"
for f in "$out"/*.mpy; do
    printf '  %-22s %6d bytes\n' "$(basename "$f")" "$(wc -c <"$f")"
done
