# ESPiXBasic

<img src="docs/logos/phosphor.webp" width="360" alt="Phosphor logo, a green pixel B with a block cursor above the ESPiXBasic wordmark">

ESPiXBasic brings BASIC to the [ESPiX](https://github.com/RoanBrand/espix) terminal. The native C executable `basic` runs `.bas` programs. The same interpreter can boot directly to a UART prompt as standalone ESP-IDF firmware.

## From WizScript to ESPiXBasic

In 1996, Carlos Tangerino wrote **WizScript** at his company, **NOVA Sistemas**, for the **Wizcon** industrial SCADA system. Plant operators could write short BASIC programs that reacted to process values and updated their screens. The change log at the top of `script.c` records the first release on **23 October 1996**, along with the implementation of `IF`, `ELSE` and `ENDIF`. [Original C source](https://github.com/Tangerino/mpBASIC/blob/4d816b4dc935b0b8f32deef3d24a2dcca25f5bfc/legacy/script.c#L1-L9)

Tangerino later brought the language to MicroPython as **mpBASIC**. **ESPiXBasic derives from mpBASIC** and carries its dialect forward in a standalone C interpreter. A program can still use an optional label and jump to it with `GOTO`, just as it could in WizScript. [mpBASIC project](https://github.com/Tangerino/mpBASIC) · [History of the interpreter](https://github.com/Tangerino/mpBASIC/blob/4d816b4dc935b0b8f32deef3d24a2dcca25f5bfc/docs/original.md)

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

Run `./build/basic` in a terminal to see the default Phosphor greeting. The small block inside the lower half of the B represents the cursor.

```text
##########
###     ###
###     ###
##########
### ##  ###
###     ###
##########
ESPiXBasic 0.1.1
READY>
```

| Option | What appears before the first prompt |
|---|---|
| `phosphor` (default) | ASCII logo, name and version |
| `classic` | Name, version and a hint to type `HELP` |
| `compact` | Name and version on one line |
| `friendly` | Welcome and a BASIC command that prints 42 |
| `off` | Only the `READY>` prompt |

Select another style with `./build/basic --greeting STYLE`, for example `--greeting off` to start at the prompt. Files and piped commands run silently apart from the program's own output and diagnostics. Use `-i` to request prompts when redirecting terminal input. For standalone firmware, select the greeting in [ESP-IDF menuconfig](ports/espidf/README.md).

### Play Geada na Serra

Midnight in a hillside greenhouse. You have six hours and three battery charges to keep the seedlings between 4 and 10 °C. Pick a station, read the forecast and set the thermostat before each hour. Baixada and Encosta have different weather. Reaching dawn with a charge to spare is an extra challenge at Baixada.

```sh
./build/basic examples/geada_na_serra.bas
```

The game uses Portuguese prompts and fits a 40-column terminal. Enter `?` at the thermostat prompt for help, or `0` at either prompt to leave. On the standalone UART console, type `EDIT`, paste the listing, enter `.END` on its own line, then type `RUN`. Each turn samples the temperature and applies the half-degree control band from Carlos Tangerino's mpBASIC thermostat. [Game listing](examples/geada_na_serra.bas) · [Original thermostat](https://github.com/Tangerino/mpBASIC/blob/4d816b4dc935b0b8f32deef3d24a2dcca25f5bfc/examples/thermostat.bas)

A period game to explore is *Lemonade* (Commodore 64, 1982), where a weather report informs each Saturday’s purchases for a lemonade stand. [Commodore 64 game entry](https://www.mobygames.com/game/63033/lemonade/)

## Run on ESPiX

Use the binary for the installed ESPiX target. The distribution includes terminal ELFs for ESP32-S3 (full profile with PSRAM) and ESP32-S31, built against v0.6.0. For an S3, from the unpacked distribution:

```sh
scp bin/esp32s3/basic esp@BOARD:basic
ssh -t esp@BOARD ./basic
```

Replace `BOARD` with the device's hostname or address. On the S31 select `bin/esp32s31/basic`. To install it as a command, run `sudo mv basic /bin/basic` on the board. The S3 ELF includes libc to avoid a dependence on its exact build ID. The S31 ELF uses the system `/lib/libc.so`. The P4 build below is standalone ESP-IDF firmware.

To build this revision through ESPiX, use the `espix-app` integration branch in a separate worktree and copy the native sources into its `apps/basic/` entry. With the ESPiX development toolchain for the target available:

```sh
git worktree add --detach ../espix-basic-pr origin/espix-app
cp src/*.c src/*.h ../espix-basic-pr/apps/basic/src/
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

`native` descends from mpBASIC `4d816b4` and retains its MIT license. The native port reuses the upstream keyword table, lexical helpers, precedence rules and dialect tests. It replaces the MicroPython value and callback model with C data and terminal streams. `espix-app` descends from RoanBrand/espix `9ad1188` and contains the reviewable `apps/basic/` contribution. These branches keep independent upstream histories and can be compared or proposed separately.

`tests/upstream_cases.json` reproduces 154 source/output pairs from the [upstream language suite](https://github.com/Tangerino/mpBASIC/blob/4d816b4dc935b0b8f32deef3d24a2dcca25f5bfc/tests/test_language.py). They are literal, successful examples from the supported sections. Their expected outputs were also reproduced with the original interpreter. `tests/language.py` adds native cases and error paths. `tests/terminal.py` exercises the executable's editor, file mode and input handling. `tests/conditionals.py` and `tests/labels.py` exercise branch selection and optional labels. The distribution's `bin/BUILD.txt` records target artifacts and the checks performed on them.
