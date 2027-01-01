# ESPiXBasic user guide

ESPiXBasic runs a BASIC program from a file or lets you write one at a terminal. The same source runs on your computer, as an application under ESPiX, or on a board booting the standalone ESP-IDF firmware. This guide describes the interpreter in this checkout, including its named-label extension.

| I want to… | Start here |
|---|---|
| Run my first command | [Build and start BASIC](#build-and-start-basic) |
| Write a program I can keep | [Measure three readings](#measure-three-readings) |
| Type or change a program at the prompt | [Use the terminal editor](#use-the-terminal-editor) |
| Look up a statement, operator or limit | [Language reference](language-reference.md) |
| Pass input from a shell script | [Files, pipes and greetings](#files-pipes-and-greetings) |
| Play a game | [Frost Watch](#play-frost-watch) or [Tic-Tac-Toe and Hangman](#tic-tac-toe-and-hangman) |
| Run BASIC on an ESP32 | [Use an ESP32 board](#use-an-esp32-board) |
| Understand an error | [Troubleshooting](#troubleshooting) |

## Build and start BASIC

From the repository root on Linux or macOS, use CMake 3.22 or later with a C compiler such as GCC or Clang.

```sh
cmake -S . -B build
cmake --build build
./build/basic examples/count.bas
```

The example prints three ticks followed by `done`. Start an interactive session with `./build/basic`. The Phosphor greeting ends at `READY>`. Type only the text after the prompt and press Return. The following is a transcript.

```text
READY> PRINT 6 * 7, "\n"
42
READY> watts = 750
READY> PRINT watts / 1000, " kW\n"
0.75 kW
READY> QUIT
```

An unlabelled statement runs immediately. Variables survive between commands in that session. `PRINT` joins its items directly, so the example supplies the space before `kW` and the newline `\n`.

To run the project's regression suites on your computer, install Python 3 before configuring CMake and run `ctest --test-dir build --output-on-failure`. The interpreter itself uses native C.

## Measure three readings

Save the following program as `readings.bas` in the repository root with a plain-text editor. It reads three values, computes their mean and reports it using a named subroutine.

```basic
total = 0
FOR sample = 1 TO 3
    INPUT "Reading in kW? ", reading
    total = total + reading
NEXT
GOSUB show_mean
END

show_mean:
    PRINT "Mean: ", total / 3, " kW\n"
    RETURN
```

Run `./build/basic readings.bas` and enter `12`, `15` and `18` on separate lines. The result is `Mean: 15 kW`. The main program ends before the subroutine. Without that `END`, execution would eventually reach the subroutine a second time and try to return without a caller.

A text value has a variable name starting with `$`, such as `$station`. Use a text variable for menu choices when the spelling matters. For a numeric reading, include the leading zero in a fraction such as `0.5`. The language reference explains conversions, comparisons and the supported numeric range. [Variables and values](language-reference.md#variables-and-values)

## Use the terminal editor

At `READY>`, enter `EDIT` to start a **new draft**. Paste the BASIC listing above or type it one physical line at a time. At `EDIT>`, even an unlabelled `PRINT` is stored as program text. Enter `.END` on its own line to replace the stored program with the draft. Then type `LIST` to inspect it and `RUN` to execute it. Each `RUN` starts with fresh variables.

| Command | Where | Effect |
|---|---|---|
| `HELP` | `READY>` | Show the terminal commands. |
| `EDIT` | `READY>` | Begin an empty draft. The previous stored program is available until the draft is committed. |
| `.END` | `EDIT>` | Finish the draft. An empty draft replaces the program with an empty listing. |
| `.CANCEL` | `EDIT>` | Discard the draft and return to the previous program. |
| `LIST` | `READY>` | Print the stored source in the order entered. |
| `RUN` | `READY>` | Reset variables and execute the stored source from the start. |
| `NEW` | `READY>` | Clear the stored program and variables. |
| `QUIT` or `BYE` | `READY>` | End the terminal session. |

### Change one line by its label

A label marks a destination in the source. It can also identify a stored line for editing at `READY>`. The following session replaces the first line in place, then deletes the second.

```text
READY> status: PRINT "Waiting\n"
READY> done: PRINT "Done\n"
READY> STATUS: PRINT "Ready\n"
READY> done:
READY> LIST
STATUS: PRINT "Ready\n"
READY> RUN
Ready
```

A previously unseen label with a statement appends a line. To insert or change unlabelled lines, edit the original file or replace the program with `EDIT`. A bare `done:` has different uses according to where you type it. In a file or at `EDIT>` it declares a destination. At `READY>` it deletes the matching stored line. A new draft preserves indentation and blank lines.

Use `GOTO name` to jump and `GOSUB name` with `RETURN` to come back. Labels and variables can share a name because the destination of a jump is taken literally. Traditional numeric labels such as `020` are optional too. Their spelling matters and they do not sort the program. Named labels are an ESPiXBasic extension to the upstream mpBASIC dialect.

### Keep your work

The terminal editor keeps its program in RAM. Keep the master copy as a `.bas` file on your computer or on the ESPiX filesystem. If you have entered a program at a terminal, use `LIST` and copy the source into a file before quitting or resetting the board. Leave out the prompts and editor commands. On the standalone console, a reset starts a new session.

## Files, pipes and greetings

The shell accepts `basic [--greeting STYLE] [-i | [--] file.bas]`. Use `./build/basic` in place of `basic` in the examples below, which run from the repository root.

| Invocation from the repository root | Behaviour |
|---|---|
| `./build/basic` in a terminal | Show the greeting and start at `READY>`. |
| `./build/basic readings.bas` | Run that file. Its `INPUT` statements read from standard input. |
| `./build/basic < commands.txt` | Read terminal commands or immediate statements from a stream. Use `EDIT` and `.END` for a multi-line listing sent this way. |
| `./build/basic -i < commands.txt` | Force the greeting and prompts into a redirected terminal session. |
| `./build/basic -- --example.bas` | Run a file whose name starts with dashes. |
| `./build/basic --help` | Display command-line usage. |

For a repeatable run of `readings.bas`, pipe its answers in order. The program still prints its own input prompts. BASIC diagnostics go to standard error. A failed file run returns a non-zero exit status.

```sh
printf '12\n15\n18\n' | ./build/basic readings.bas
```

Choose the startup display with `--greeting phosphor`, `classic`, `compact`, `friendly` or `off`. Phosphor shows the ASCII logo, Classic includes a help hint, Compact shows the name and version, Friendly suggests a first command, and Off starts at the prompt. The setting affects interactive startup. A file run or an ordinary pipe prints the program's output and diagnostics.

## Play Frost Watch

```sh
./build/basic examples/frost_watch.bas
```

You have three battery charges to keep seedlings between **4 and 10 °C inclusive** until 06:00. Choose the **valley floor** or the **hillside**. At the start of each hour the game shows the tray temperature, battery charge, heater state and forecast temperature drop.

Enter `5` or `9` to set the thermostat. Below that setting the heater comes on, above it the heater turns off, and exactly at the setting it keeps its previous state. One hour of heating uses one charge and adds 4 °C. The forecast drop follows. Bringing the tray to dawn within the band wins the game. With an empty battery, heating is unavailable.

Type `?` at the thermostat prompt to read the instructions again without spending a turn, or `0` at either menu to quit. To follow the source, start at `choose_station:` and then find `set_temperature:`. The `show_help:` subroutine is shared by the introduction and the in-game help. [Game listing](../examples/frost_watch.bas)

## Tic-Tac-Toe and Hangman

Run `./build/basic examples/tic_tac_toe.bas` for two players sharing a keyboard. The board numbers go from 1 at the top left to 9 at the bottom right. X goes first. Choose an empty square each turn and aim for three marks in a row, column or diagonal. If the board fills without a winning line the round is a draw. [Tic-Tac-Toe listing](../examples/tic_tac_toe.bas)

Run `./build/basic examples/hangman.bas` for a one-player word game. Choose a card, then guess one letter per turn. A correct guess uncovers every occurrence of that letter. Six different misses end the round. Repeating a guess costs nothing. The game copies your input and applies `UCASE $letter`, so `e` and `E` count as the same guess. [Case conversion and substrings](language-reference.md#case-conversion-and-substrings) · [Hangman listing](../examples/hangman.bas)

For either game on the standalone console, enter `EDIT`, paste the listing, enter `.END`, then type `RUN`. The [historical notes](../README.md#from-the-microcomputer-magazines) link to period versions on the ZX81 and MSX.

## Use an ESP32 board

### Under ESPiX

Build an application for the board's ESPiX target from the same source revision as the listing. The integration branch supplies the application build files. The repository instructions give the worktree and build commands for ESP32-S3 and ESP32-S31. [Build the ESPiX application](../README.md#run-on-espix)

For an S3 application built using those instructions, the following commands run from the **native repository root**. Replace `BOARD` with the ESPiX device's hostname or address. They copy the executable and the game to the board and launch a terminal for the game.

```sh
scp ../espix-basic-pr/apps/basic/build-esp32s3/basic.staged esp@BOARD:basic
scp examples/frost_watch.bas esp@BOARD:frost_watch.bas
ssh -t esp@BOARD './basic frost_watch.bas'
```

For an S31 build, substitute `build-esp32s31` in the first path. To start the editor instead, run `ssh -t esp@BOARD ./basic`. Authoring a file on the host and copying it to the board also gives you a saved copy of the listing.

### Standalone UART firmware

For a development board running BASIC directly, use the `ports/espidf` project and an activated ESP-IDF v6.1.1 shell. Flashing replaces the board's existing firmware. Run these commands from the repository root.

```sh
cd ports/espidf
idf.py set-target esp32s3
idf.py build
idf.py -p "$PORT" flash monitor
```

Set `PORT` to the USB-to-UART serial device before running the last command. For an ESP32-P4 select `esp32p4` and check its silicon revision in `menuconfig`. Connect to the primary UART using the configured console baud rate (default **115200**) and disable local echo in your serial terminal. The firmware echoes your keystrokes.

At `READY>`, type `EDIT`, paste the contents of `examples/frost_watch.bas`, and enter `.END` on a new line. Check with `LIST` and type `RUN`. Another `RUN` starts another game. To change the firmware's startup greeting, open `idf.py menuconfig`, select **Component config → ESPiXBasic terminal → Startup greeting**, then rebuild and flash. [Standalone port and board revisions](../ports/espidf/README.md)

## Troubleshooting

Diagnostics of the form `line 7: unknown label` refer to the **physical source line**, counting from one, including blank lines and comments. The number in the diagnostic is independent of any label. When an immediate statement fails it is usually reported as line 1.

| What you see | What to check |
|---|---|
| `unknown label` or `duplicate label` | Declare each target once. Write `show_help:` at the start of its line and `GOSUB show_help` at the call. For a numeric target compare the full spelling, including leading zeroes. |
| `missing ENDIF` or `unmatched ELSE or ELSEIF` | In a block, put `THEN` at the end of the header line and end the block with `ENDIF`. For a multi-line program at the prompt, use `EDIT`. |
| `RETURN without GOSUB` | Check that the main path ends or jumps around the subroutine and that each subroutine was entered via `GOSUB`. |
| `end of input` | An `INPUT` had no answer left to read. Provide one input line per prompt when running from a file or pipe. |
| `Invalid input or line exceeds 1024 bytes` | Shorten the physical line being pasted at the terminal and check for a NUL byte. If a draft was discarded, type `LIST` to recover the previous listing. |
| `statement limit exceeded` | Trace the loop or jump controlling repetition. The default execution budget is 1,000,000 statements per execution. |
| The prompt appears on the same line as the output | Add `"\n"` to the `PRINT` where the output line should end. |
| The board echoes every character twice | Disable local echo in the serial terminal. |
| An older binary rejects the game at its first named label | Rebuild from the revision containing Frost Watch and install that executable or firmware on the target. |

For syntax, numeric behaviour, storage limits and examples organised by statement, see the [language reference](language-reference.md). The [project history](../README.md#from-wizscript-to-espixbasic) links the 1996 WizScript source and its mpBASIC descendant.
