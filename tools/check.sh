#!/bin/sh
# Look for defects in the C code: what a compiler can prove, and what only
# shows when the code runs.
#
#   tools/check.sh [MPY_DIR]
#
# 1. Static analysis of src/mpbasic.c: the analyzer of the compiler (clang or
#    GCC), a strict set of warnings and, if it is installed, cppcheck.
# 2. The MicroPython unix port and mpBASIC built with the address and
#    undefined-behaviour sanitizers, into build/unix-san: every read or write
#    out of bounds on the stack or in static data, every signed overflow, bad
#    shift or misaligned access stops being silent.
# 3. With that build: the tests (tests/run.py), and the tests again with the
#    garbage collector called at every allocation a program makes, which is
#    when a string held by a pointer the collector does not follow shows; then
#    the fuzzer (tests/fuzz.py), FUZZ_SEEDS seeds of FUZZ_COUNT programs each
#    (5 of 20000 if not given), one program in FUZZ_GC (20) run that way too.
#
# Anything found is printed and the script ends with an error. MPY_DIR is a
# MicroPython source tree, v1.29 or later, as for tools/test.sh.
set -e

ROOT=$(cd "$(dirname "$0")/.." && pwd)
MPY_DIR=${1:-${MPY_DIR:-$ROOT/../micropython}}
CC=${CC:-cc}
FUZZ_SEEDS=${FUZZ_SEEDS:-5}
FUZZ_COUNT=${FUZZ_COUNT:-20000}
FUZZ_GC=${FUZZ_GC:-20}

if [ ! -f "$MPY_DIR/py/dynruntime.mk" ]; then
    echo "MicroPython source tree not found at $MPY_DIR" >&2
    echo "usage: tools/check.sh /path/to/micropython   (or set MPY_DIR)" >&2
    exit 2
fi
MPY_DIR=$(cd "$MPY_DIR" && pwd)
cd "$ROOT"
mkdir -p build

if "$CC" --version 2>/dev/null | grep -qi clang; then
    CLANG=1
else
    CLANG=0
fi
bad=0

# ------------------------------------------------------------------------------
echo "== sanitizer build"
if [ $CLANG = 1 ]; then
    # clang does not see that MicroPython exempts its garbage collector, which
    # reads the whole stack on purpose: the list does it.
    SAN="-fsanitize=address,undefined -fno-sanitize=nonnull-attribute"
    SAN="$SAN -fsanitize-address-use-after-return=never -fsanitize-ignorelist=$ROOT/tools/sanitize-ignore.txt"
    LDSAN="-fsanitize=address,undefined"
else
    SAN="-fsanitize=address,undefined -fno-sanitize=nonnull-attribute --param asan-use-after-return=0"
    LDSAN="-fsanitize=address,undefined --param asan-use-after-return=0"
fi
make -C "$MPY_DIR/mpy-cross" -j4 >build/mpy-cross.log 2>&1 || {
    tail -n 40 build/mpy-cross.log >&2
    exit 1
}
make -C "$MPY_DIR/ports/unix" VARIANT=standard BUILD="$ROOT/build/unix-san" \
    USER_C_MODULES="$ROOT" PROG=micropython COPT="-O1" \
    CFLAGS_EXTRA="$SAN -fno-omit-frame-pointer -g -DMP_ASAN=1 -DMP_UBSAN=1" LDFLAGS_EXTRA="$LDSAN" \
    -j4 >build/unix-san.log 2>&1 || {
    tail -n 40 build/unix-san.log >&2
    exit 1
}

# ------------------------------------------------------------------------------
echo "== static analysis"
# The headers the build above made are what the source needs to be read.
INC="-I$MPY_DIR -I$MPY_DIR/ports/unix -I$MPY_DIR/ports/unix/variants/standard -I$ROOT/build/unix-san -I$ROOT/src"
DEFS="-DUNIX -std=gnu99"
WARN="-Wall -Wextra -Wno-unused-parameter -Wshadow -Wstrict-prototypes -Wmissing-prototypes -Wformat=2"
WARN="$WARN -Wnull-dereference -Wimplicit-fallthrough -Wvla -Wpointer-arith -Wcast-align -Wdouble-promotion"
WARN="$WARN -Wfloat-conversion -Wwrite-strings"
if [ $CLANG = 1 ]; then
    "$CC" --analyze -Xclang -analyzer-output=text $INC $DEFS src/mpbasic.c -o /dev/null >build/analyze.log 2>&1 || true
    WARN="$WARN -Wconversion -Wno-sign-conversion -Wunreachable-code -Wcomma -Wconditional-uninitialized"
else
    "$CC" -fanalyzer -fsyntax-only $INC $DEFS src/mpbasic.c >build/analyze.log 2>&1 || true
fi
"$CC" -fsyntax-only $INC $DEFS $WARN src/mpbasic.c >build/warnings.log 2>&1 || true
for log in analyze warnings; do
    # What is said about the headers of MicroPython is not ours to answer.
    if grep -E "^(src/|$ROOT/src/)mpbasic\.c:[0-9]+:[0-9]+: (warning|error)" build/$log.log; then
        echo "   $log: see build/$log.log" >&2
        bad=1
    elif grep -q "fatal error" build/$log.log; then
        cat build/$log.log >&2
        bad=1
    else
        echo "   $log: nothing"
    fi
done
if command -v cppcheck >/dev/null 2>&1; then
    # It reads the file alone, without the headers of MicroPython: it has to
    # be told that what reports an error does not come back.
    cppcheck --quiet --std=c99 --enable=warning,portability,performance --inline-suppr \
        --suppress=missingIncludeSystem --suppress=missingInclude --suppress=unknownMacro \
        --error-exitcode=3 -DUNIX "-DMP_NORETURN=__attribute__((noreturn))" \
        src/mpbasic.c 2>build/cppcheck.log || bad=1
    if [ -s build/cppcheck.log ]; then
        cat build/cppcheck.log
    else
        echo "   cppcheck: nothing"
    fi
else
    echo "   cppcheck: not installed, skipped"
fi

# ------------------------------------------------------------------------------
# What a sanitizer finds in the MicroPython tree is reported and passed over:
# only the lines about mpbasic.c are ours. A read or write out of bounds ends
# the run wherever it is.
export ASAN_OPTIONS=detect_stack_use_after_return=0:halt_on_error=1:detect_leaks=0
export UBSAN_OPTIONS=halt_on_error=0:print_stacktrace=0
export MICROPYPATH=".frozen:$ROOT"

verdict() {
    # $1: what ran, $2: its log, $3: its exit status
    if grep -a -q "AddressSanitizer" "$2"; then
        grep -a -A 30 "AddressSanitizer" "$2" | head -n 60 >&2
        bad=1
    elif grep -a "runtime error" "$2" | grep -a "mpbasic\.c"; then
        bad=1
    elif [ "$3" != 0 ]; then
        tail -n 30 "$2" >&2
        bad=1
    else
        echo "   $1: $(grep -a -E "passed,|nothing but" "$2" | tail -n 1)"
    fi
}

echo "== the tests, with sanitizers"
status=0
build/unix-san/micropython tests/run.py >build/san-tests.log 2>&1 || status=$?
verdict tests build/san-tests.log $status

echo "== the tests again, the collector called at every allocation"
status=0
build/unix-san/micropython tests/run.py gc >build/san-tests-gc.log 2>&1 || status=$?
verdict tests build/san-tests-gc.log $status

echo "== the fuzzer, with sanitizers"
seed=1
while [ $seed -le "$FUZZ_SEEDS" ]; do
    status=0
    build/unix-san/micropython tests/fuzz.py $seed "$FUZZ_COUNT" "$FUZZ_GC" >build/san-fuzz.log 2>&1 || status=$?
    verdict "fuzz" build/san-fuzz.log $status
    seed=$((seed + 1))
done

if [ $bad != 0 ]; then
    echo "check.sh: defects found" >&2
    exit 1
fi
echo "check.sh: nothing found"
