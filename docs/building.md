# Building and testing

- [What gets built](#what-gets-built)
- [Running the tests](#running-the-tests)
- [Building for a board](#building-for-a-board)
- [How the source is organised](#how-the-source-is-organised)
- [Notes for whoever changes the C code](#notes-for-whoever-changes-the-c-code)

## What gets built

The interpreter is one C file, [`src/mpbasic.c`](../src/mpbasic.c), which
builds two ways:

| Build | Result | Used for |
|---|---|---|
| Native module | `_core_<arch>.mpy`, loaded from the filesystem by a stock firmware | boards |
| Part of a firmware (`USER_C_MODULES`) | a built-in module named `_mpbasic` | the tests on the unix port; firmware builders who prefer it |

The Python package [`mpbasic/`](../mpbasic) sits on top of either. Native
code is made for one kind of processor, so the package may hold the module
several times, one for each: it imports from its own folder the one named
after the processor it runs on (`_core_xtensawin`, `_core_rv32imc`...) and,
failing that, `_mpbasic`.

You need a MicroPython source tree, v1.29 or later. The scripts take its path
as an argument or in `MPY_DIR`, and never write into it except to build
`mpy-cross`.

```sh
git clone --depth 1 --branch v1.29.0 https://github.com/micropython/micropython
make -C micropython/ports/unix submodules
```

## Running the tests

```sh
tools/test.sh /path/to/micropython
```

builds the MicroPython unix port with mpBASIC compiled in (into `build/unix`)
and runs [`tests/run.py`](../tests/run.py). It works on Linux and macOS and
takes a minute the first time.

```sh
tools/test-native.sh /path/to/micropython
```

runs the same tests against the **native module**: a plain MicroPython, without
mpBASIC, imports `_core_x64.mpy`. This is the test that proves the
loadable module works. It needs x86-64 Linux, because MicroPython has no native
modules for 64-bit ARM; the script's header has a one-line `docker run` for
other machines.

[`tests/fuzz.py`](../tests/fuzz.py) is separate: it feeds the interpreter
random and damaged programs for as long as you let it, with a host that calls
any method at any moment with anything, and fails on what is not a clean
`BasicError`. Worth running after a change to the tokenizer or the parser:

```sh
MICROPYPATH=".frozen:." build/unix/micropython tests/fuzz.py 1 100000
```

Both take one more word. With `gc` after it, `tests/run.py` runs each program
of the tests with MicroPython's garbage collector called at every allocation
the program makes, and with a third number, `tests/fuzz.py` does the same for
one program in that many:

```sh
MICROPYPATH=".frozen:." build/unix/micropython tests/run.py gc
MICROPYPATH=".frozen:." build/unix/micropython tests/fuzz.py 1 100000 20
```

[Looking for defects](#looking-for-defects) says what that is for.

### Looking for defects

The interpreter is C, and C fails in ways a test that passes does not show: a
byte written past the end of a buffer, a number that overflows, a pointer
used after its time. So there is a third script:

```sh
tools/check.sh /path/to/micropython
```

- **Static analysis** of `src/mpbasic.c`: the analyzer of the compiler (clang
  or GCC), a strict set of warnings and, where it is installed, `cppcheck`.
- **Sanitizers**: the unix port and mpBASIC built again, into
  `build/unix-san`, with the address and undefined-behaviour sanitizers. A
  read or write out of bounds on the stack or in static data, a signed
  overflow, a shift too far or a misaligned access stops being silent.
- With that build, **the tests**, twice: as they are, and with the garbage
  collector called at every allocation a program makes.
- With that build, **the fuzzer**: five seeds of 20,000 programs, one program
  in twenty with the collector called that way (`FUZZ_SEEDS`, `FUZZ_COUNT`
  and `FUZZ_GC` in the environment for more).

It ends with an error if any of them has something to say about `mpbasic.c`.
What the sanitizers report in MicroPython's own files is passed over.

Three things the sanitizers do not see are covered by how the code and the
tests are written instead. Objects on MicroPython's heap live in one block of
memory, so a write past the end of one is not caught there. The interpreter
has five tables on that heap; each grows in one place, which checks its limit
first (`TABLE_GROW`, `words_add`), and an array element is looked for again,
bounds checked, each time it is read or written (`var_slot`);
[`tests/test_robust.py`](../tests/test_robust.py) takes every limit of the
language to its edge and one past it. And the C stack of a board is 16 KB,
not the megabytes of a computer: the same file measures what the interpreter
uses of it, and calls it from every depth of recursion until Python itself
refuses.

The third is memory used after it was given back. MicroPython's collector
takes for a reference to a block only what points to its start. A string that
a statement made on its way, a literal or two pieces joined, is held by
nothing else: if the interpreter keeps a pointer into the middle of its text
and then makes a new object, the collector may run at that moment, give the
text back, and the new object is made out of whatever is there by then. It
goes wrong only when a collection falls on that one allocation, which may be
once in weeks. So the interpreter copies such a piece before it makes
anything out of it (`text_obj_clean`, `text_to_num`, `exec_mid`), and the
tests can make a collection fall on every allocation: `tests/run.py gc` does
it for every program the tests run to its end, and
`test_the_collector_may_run_at_any_allocation` for the commands that take
strings apart, however the tests are run.

The [CI workflow](../.github/workflows/ci.yml) runs all three scripts on
every push.

### On a board

The tests are plain MicroPython files with no framework, written to run on a
board as well, against the module it has loaded. With the package in `/lib`
([installed](../README.md#getting-it) with `mip` or by hand):

```sh
mpremote mount tests run tests/run.py
mpremote mount tests exec "SEED = 1; COUNT = 20000" run tests/fuzz.py
```

A board has no command line, so what would be an extra word there is a
global here: `exec "GC = 1"` before `run tests/run.py`, and `GC = 20` beside
`SEED` and `COUNT`. A collection takes milliseconds on a board, so the fuzzer
that way wants a smaller `COUNT`.

`test_modules` replaces `machine` with a fake while it runs, so it touches no
real pin; the socket tests talk to a server on the board itself, through its
real TCP stack.

Two more scripts measure instead of checking. They are run without the
mounted folder, which would add the serial line to every time they take:

```sh
mpremote run tests/bench.py                          # memory, speed, the event loop
mpremote exec "SECONDS = 3600" run tests/soak.py     # six things at once, for an hour
```

The soak also says whether the run passed, and ends with 1 if it did not: a
program failed, one of the six did nothing, a TCP exchange failed, a socket
was not given back or the heap grew. Its limits are listed at the top of the
script and can be given the way the time is:
`mpremote exec "SECONDS = 3600; HELD_MAX_US = 50000" run tests/soak.py`.

[What it costs](performance.md) has what they print on an ESP32-P4, where all
of the above has been run: the tests, 200,000 programs of the fuzzer, and the
soak.

## Building for a board

```sh
tools/build.sh                 # xtensawin and rv32imc
tools/build.sh xtensawin       # or only one
```

| Architecture | Chips |
|---|---|
| `xtensawin` | ESP32, ESP32-S2, ESP32-S3 |
| `rv32imc` | ESP32-C3, ESP32-C6, ESP32-P4 |

The result is `dist/mpbasic/`: the package compiled, with the native module
once for each architecture, as `_core_<arch>.mpy`. One folder serves every
board, which loads the module made for it. Copy it to `/lib`:

```sh
mpremote mkdir :lib                          # if the board has no /lib yet
mpremote cp -r dist/mpbasic :lib/
```

`dist/mpbasic` is kept in the repository, because that is where `mip` gets
the package from: [`package.json`](../package.json) lists its files, and
`mpremote mip install github:Tangerino/mpBASIC` copies them to the board. So
**build before you commit a change to the sources**, or what people install
is not what the repository says. A test checks that `package.json` names every
module. To try the package file as it stands in your working copy:

```sh
mpremote mip install package.json
```

Requirements: the compilers `xtensa-esp32-elf-gcc` and `riscv32-esp-elf-gcc`
(they come with ESP-IDF, and are found in `~/.espressif/tools` if not in
`PATH`), and the Python packages `pyelftools` and `ar` (`PYTHON=` selects the
interpreter that has them).

Other architectures of MicroPython's `py/dynruntime.mk` (`armv6m`, `armv7m`,
`armv7emsp`, `x64`...) build the same way with their own GCC; only `x64` is
tested.

> **Status.** The native module is tested on x64 at every push, and has been
> run on an ESP32-P4 (`rv32imc`), and on an ESP32 and an ESP32-S3
> (`xtensawin`): the whole test suite, the fuzzer and the soak. The S3 had a
> build based on MicroPython v1.27.0, whose native modules have the same
> format. An ESP32-S2 loads the same `xtensawin` file, and has not been tried;
> nor has a C3 or a C6.

## How the source is organised

```
src/mpbasic.c        the interpreter
src/Makefile         native module build (py/dynruntime.mk)
src/micropython.mk   firmware build (USER_C_MODULES)
mpbasic/__init__.py  package: imports the interpreter, asyncio runner
mpbasic/gpio.py      words: pins, ADC, PWM
mpbasic/uart.py      words: serial ports
mpbasic/net.py       words: TCP sockets
mpbasic/manifest.py  the lists of what is allowed, from a JSON file
dist/mpbasic/        the package as boards install it, built by tools/build.sh
package.json         what mip installs: the files of dist/mpbasic
tests/               tests, runnable on the unix port and on a board
tests/test_robust.py every limit at its edge, a host that misbehaves, no memory, no stack
tests/test_docs_python.py  the Python of the README and of docs/, run as it is written
tests/fuzz.py        random and damaged programs, for as long as you let it
tests/bench.py       measurements: memory, speed, the event loop
tests/soak.py        several programs at once, for as long as you let it
tools/               build.sh, test.sh, test-native.sh, check.sh
examples/            small complete programs
legacy/              the 1996 sources, for reference
```

`mpbasic.c` reads top to bottom: build glue, limits, tokens, the interpreter's
state, text helpers, the tokenizer, values, variables, timers, expressions,
statements, loading a program, running it, and the Python interface.

The design in a few sentences:

- The program is interpreted from its text. Nothing is compiled; variables and
  labels are slices of the text.
- A value is a MicroPython object. Arithmetic, formatting and math functions
  are MicroPython's, reached through its runtime: the C file contains no
  floating point code.
- `Basic.run(steps)` is a loop around one function that executes one
  statement. All the state is in the object, so the loop can stop anywhere
  between two statements and continue on the next call.
- A statement that must wait (`WAIT`, a word that returned an awaitable) only
  records what it waits for and changes the state; `run()` returns it to the
  caller.

## Notes for whoever changes the C code

A native module reaches the firmware only through a table of functions, and
its linker (`tools/mpy_ld.py`) accepts less than a real one. What follows was
learned the hard way.

- **Stay inside `py/dynruntime.h`.** Only what it declares exists. There is no
  libc: no `strlen`, no `snprintf`, no `memcmp`.
- **No floating point in C, no 64-bit division.** They pull helpers from
  libgcc that the RISC-V build cannot link, and a float crossing the table
  would break on firmware built for another float ABI. Let the runtime do the
  arithmetic on objects.
- **One source file.** With several, `mpy_ld.py` can mix up Xtensa literals of
  the same name.
- **Global variables: not `static`, not initialised.** There is no `.data`
  section, and on x64 only global symbols are relocated. Constant tables
  (`static const`) are fine.
- **Do not index a constant table with an offset**, as in `table[token -
  T_FIRST]`. GCC turns it into a pointer to before the table, which
  `mpy_ld.py` cannot express on Xtensa (`OverflowError: int too big to
  convert`). Arrange for the index to start at zero.
- **`MP_QSTR_x` is not a constant** in a native module: it cannot initialise a
  static array.
- **Do not keep heap objects in C globals**: the garbage collector does not
  look there. Per-interpreter objects live in the interpreter's own structure;
  the globals hold only functions and types that are part of the firmware.
- **Catching exceptions** needs care, because the firmware's `nlr_push` must
  save the context of the function that catches. See the top of `mpbasic.c`:
  ESP32 Xtensa firmware uses `setjmp`, the others an assembly routine that
  must be reached by a jump, not a call.
- **`mp_obj_new_str` raises on bytes that are not UTF-8.** Everything that
  becomes a string goes through `text_obj()`.
- Results of operations on big integers are never small ints, even when the
  value is small: compare them with `mp_binary_op`, not with `==`.

- **`mp_obj_get_int()` does not check in a native module.** There it takes
  the low bits of a number that does not fit and says nothing, where in a
  firmware it raises. A number from the host goes through `host_int()`.
- **Nothing checks the C stack for you.** MicroPython looks at it when a
  Python function is called. C code that calls itself must look too, and a
  native module is not given the function for it: see `STACK_CHECK` in
  `mpbasic.c`.
- **With no memory left, every exception is the same object.** MicroPython
  keeps one for that moment, and makes a new exception out of it when it
  cannot allocate: wrap the `MemoryError` you caught in another exception and
  you may get one that holds itself, or one with no arguments. See
  `error_raise()`, and the test that takes the heap away at every moment a
  program calls the host.
- **The heap of an ESP32 grows.** It takes more from the system when it is
  short, so a test cannot fill it to see what happens; `micropython.heap_lock()`
  can stand in for that. And on Xtensa its collector was seen to hold the
  last object dropped a little longer, some of the times: measure a leak more
  than once and take the least, as `tests/bench.py` does.

After any change, run the three scripts: some mistakes only show in the native
module, and some only with the sanitizers.
