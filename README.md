# espixBasic

A native terminal BASIC for [ESPiX](https://github.com/RoanBrand/espix), derived from [Carlos Tangerino's mpBASIC](https://github.com/Tangerino/mpBASIC/tree/4d816b4dc935b0b8f32deef3d24a2dcca25f5bfc). The C executable `basic` interprets `.bas` source. The interpreter, scalar values, expression evaluator, I/O and control flow run without a Python runtime or `.mpy` files. The same core also builds as a standalone ESP-IDF UART application.

## Logo options

| Phosphor | Loopback | Fold |
|:---:|:---:|:---:|
| ![Pixelated green B with a block cursor above the espixBasic wordmark](docs/logos/phosphor.webp) | ![Copper B shaped like a circuit trace with two solder pads above the espixBasic wordmark](docs/logos/loopback.webp) | ![Coral and cream ribbon folded into a B above the espixBasic wordmark on blue](docs/logos/fold.webp) |

## Run on your computer

From the repository root, with CMake 3.22+ and a C compiler (GCC or Clang):

```sh
cmake -S . -B build
cmake --build build
./build/basic examples/count.bas
ctest --test-dir build --output-on-failure
./build/basic
```

Python 3 is used by the host tests. Running or building `basic` requires only C and the math library. A terminal session can edit and run this program:

```basic
EDIT
INPUT "Your name? ", $NAME
FOR I = 1 TO 3
    PRINT "Hello ", $NAME, " (", I, ")\n"
NEXT
.END
RUN
```

`EDIT` starts a fresh draft. Type or paste the program in execution order, then enter `.END` to replace the stored program or `.CANCEL` to discard the draft. A `.bas` file contains only the program between these editor commands.

Labels are optional numeric tokens at the start of a physical line. `GOTO 020` targets `020`, which is distinct from `20`. Hexadecimal labels ignore letter case. A label may occupy a line by itself in a file or in `EDIT`. The interpreter executes the source in the order written, including lines with labels.

At the prompt, an unlabelled statement runs immediately. A labelled statement updates the matching label in place or appends a new line. A bare label at the prompt deletes the stored line. `LIST` shows the source, `RUN` starts it with fresh variables, `NEW` clears the program and variables, and `QUIT` exits. With redirected input, use `-i` to show prompts. Interactive programs live in RAM. On ESPiX, edit a `.bas` file to keep it between sessions.

### Startup greeting

Run `basic --greeting friendly` to start an interactive session with a first command to try:

```text
Welcome to espixBasic 0.1.1!
Try PRINT 6 * 7, "\n"
READY>
```

| Option | What appears before the first prompt |
|---|---|
| `classic` (default) | Name, version and a hint to type `HELP` |
| `compact` | Name and version on one line |
| `friendly` | Welcome and a BASIC command that prints 42 |
| `off` | Only the `READY>` prompt |

Files and piped commands run silently apart from the program's own output and diagnostics. Use `-i` to request prompts when redirecting terminal input. For standalone firmware, select the greeting in [ESP-IDF menuconfig](ports/espidf/README.md).

## Run on ESPiX

Use the binary for the installed ESPiX target. The distribution includes terminal ELFs for ESP32-S3 (full profile with PSRAM) and ESP32-S31, built against v0.6.0. For an S3, from the unpacked distribution:

```sh
scp bin/esp32s3/basic esp@BOARD:basic
ssh -t esp@BOARD ./basic
```

Replace `BOARD` with the device's hostname or address. On the S31 select `bin/esp32s31/basic`. To install it as a command, run `sudo mv basic /bin/basic` on the board. The S3 ELF includes libc to avoid a dependence on its exact build ID. The S31 ELF uses the system `/lib/libc.so`. The P4 build below is standalone ESP-IDF firmware.

To rebuild the app through ESPiX, check out the `espix-app` branch in a separate worktree. It carries the interpreter under `apps/basic/` and an entry in the application catalogue. With the ESPiX development toolchain for the target available:

```sh
git worktree add ../espix-basic-pr espix-app
cd ../espix-basic-pr
IDF_TARGET=esp32s3 tools/build-apps.sh basic
```

The result is `apps/basic/build-esp32s3/basic.staged`. Substitute `esp32s31` for an S31 build. If rebuilding S31 libc from source, install the Espressif LLVM runtime (`esp-clang`) as well as `riscv32-esp-elf`. The app's `manual` marker makes the build opt-in. The [ESPiX developer guide](https://github.com/RoanBrand/espix/blob/v0.6.0/docs/DEVELOPING.md) covers SDK installation.

## Standalone ESP-IDF UART

`ports/espidf` is an independent firmware project for a development board. It starts the BASIC terminal on the primary UART at the configured console baud (default 115200), without installing ESPiX. In an activated ESP-IDF **v6.1.1** shell:

```sh
cd ports/espidf
idf.py set-target esp32s3
idf.py build
idf.py -p PORT flash monitor
```

Replace `PORT` with the UART bridge port, e.g. `/dev/cu.usbserial-...` on macOS. To build for P4, select `esp32p4` and verify the silicon revision in `menuconfig`. The supplied P4 image targets revisions **3.1 through 3.99**. Use `idf.py` on a development board you intend to reflash. The UART firmware handles its own echo and backspace. Leave the host terminal's local echo off. Use reset to restart after `QUIT` in standalone mode.

## Dialect in this release

- Numeric and `$`-prefixed string scalars, assignment, arithmetic, comparisons, logical and bitwise operators, math functions and scalar `SETBIT`, `RESETBIT`, `TOGGLEBIT`.
- `PRINT`, `INPUT`, `REM`, conditional blocks and inline `IF`, `FOR`/`NEXT`/`EXITFOR`, `GOTO`, `GOSUB`/`RETURN`, `END` and `EXIT`.
- The mpBASIC conventions are intentional: `PRINT` adds a newline only when requested, comma and semicolon concatenate items, and `NEXT` stands alone.
- The scope is the terminal dialect. Arrays, date/time words, timers and `WHEN`, gates, host extension words, GPIO, networking and the full mpBASIC library are outside this first version. Float evaluation uses C `double`; behavior can differ from single-precision MicroPython builds. The editor/file entry points limit program source to 32 KiB. Execution has a configurable `BASIC_STEP_LIMIT` (default 1,000,000) to return control after a runaway program.

## Provenance and verification

`main` descends from mpBASIC `4d816b4` and retains its MIT license. The native port reuses the upstream keyword table, lexical helpers, precedence rules and dialect tests. It replaces the MicroPython value and callback model with C data and terminal streams. `espix-app` descends from RoanBrand/espix `9ad1188` and contains the reviewable `apps/basic/` contribution. These branches keep independent upstream histories and can be compared or proposed separately.

`tests/upstream_cases.json` reproduces 154 source/output pairs from the [upstream language suite](https://github.com/Tangerino/mpBASIC/blob/4d816b4dc935b0b8f32deef3d24a2dcca25f5bfc/tests/test_language.py). They are literal, successful examples from the supported sections. Their expected outputs were also reproduced with the original interpreter. `tests/language.py` adds native cases and error paths. `tests/terminal.py` exercises the executable's editor, file mode and input handling. `tests/conditionals.py` and `tests/labels.py` exercise branch selection and optional labels. The distribution's `bin/BUILD.txt` records target artifacts and the checks performed on them.
