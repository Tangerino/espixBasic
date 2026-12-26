<div align="center">

# mpBASIC

### A tiny, sandboxed BASIC for MicroPython

**Let people script your device — without handing them Python.**

[![tests](https://github.com/Tangerino/mpBASIC/actions/workflows/ci.yml/badge.svg)](https://github.com/Tangerino/mpBASIC/actions/workflows/ci.yml)
![MicroPython](https://img.shields.io/badge/MicroPython-v1.29%2B-2b2728)
![Native module](https://img.shields.io/badge/native%20module-.mpy%2C%20no%20firmware%20rebuild-0a7ea4)
![Targets](https://img.shields.io/badge/targets-ESP32%20%C2%B7%20S2%20%C2%B7%20S3%20%C2%B7%20C3%20%C2%B7%20C6%20%C2%B7%20P4-e7352c)
![Unix port](https://img.shields.io/badge/unix%20port-Linux%20%C2%B7%20macOS-555555)
![asyncio](https://img.shields.io/badge/asyncio-never%20blocks-6f42c1)
[![Release](https://img.shields.io/github/v/release/Tangerino/mpBASIC?include_prereleases&label=release)](https://github.com/Tangerino/mpBASIC/releases)
![License](https://img.shields.io/badge/license-MIT-green)
![Status](https://img.shields.io/badge/status-pre--release-orange)

</div>

## Install it, and see it run

On an ESP32 with MicroPython v1.29 or later:

```sh
mpremote mip install github:Tangerino/mpBASIC
```

That is all: nothing to build, no firmware to flash. Now ask the board:

```python
>>> import mpbasic
>>> mpbasic.run_sync(mpbasic.Basic('FOR I = 1 TO 3\nPRINT "Hello ", I, "\\n"\nNEXT\n'))
Hello 1
Hello 2
Hello 3
```

A BASIC program has just run on your board, in an interpreter of 28 KB that
MicroPython loaded from a file. [Other ways to get it](#getting-it),
[what it costs](docs/performance.md) in memory and time, and
[where it has been run](#status) so far.

## What it is for

Your customer wants "just a little logic" in the device you built: *open the
valve when the tank is low, but never for more than ten seconds*. You could
give them a Python prompt, and with it your file system, your Wi-Fi password
and the power to brick the product with `while True: pass`.

Or you can give them this:

```basic
REM Water the plants when the soil is dry: ten seconds, then let it soak in
WHEN @MOISTURE < 30 THEN
    PINSET 5, 1
    PRINT $TIME, " watering\n"
    WAIT 10
    PINSET 5, 0
    WAIT 60
END
```

and run it from your application, in a few lines:

```python
import asyncio, mpbasic
from mpbasic import gpio

sensors = {"MOISTURE": 41}                           # your application keeps these fresh
vm = mpbasic.load("garden.bas",
                  read=lambda name: sensors[name],   # the values it may see
                  modules=gpio.words(pins=[5]))      # the one pin it may touch
asyncio.create_task(mpbasic.run(vm))                 # ...and your app goes on
```

That program can read `@MOISTURE`, drive pin 5, print and wait. It cannot
import anything, open anything, reach any other pin, use up the memory or stall
the event loop, because none of that exists in its world.

## Why

| | `exec()` of user Python | mpBASIC |
|---|---|---|
| Reach `machine`, `os`, `network`, your secrets | yes | **only the words you hand over** |
| An endless loop | freezes the device | **costs one time slice** |
| Memory a program can take | all of it | **bounded**: strings 255 bytes, fixed stacks, arrays capped by you |
| When it goes wrong | any exception, anywhere | **one exception, with the line number** |
| Who can write it | programmers | anyone who ever saw BASIC, a PLC or a spreadsheet formula |

## What you get

- 🔒 **A sandbox by construction.** The language has no `import`, no files, no
  pointers. A program reaches hardware only through *words* (your Python
  callables) and *gates* (your named values).
- ⏱ **It never blocks.** The interpreter runs a slice of the program and
  returns. `WAIT`, timers and slow commands are awaited by an `asyncio` runner,
  so a BASIC program is just one more task.
- ⚡ **Event-driven, like a small PLC.** `WHEN @LEVEL > 80 THEN ...` wakes when
  the value changes. `@PUMP = 0 AFTER 30` schedules an assignment. No polling
  loops in user code.
- 🧩 **Extensible in three lines.** A new command is a Python function in a
  dict. `async def` makes it non-blocking.
- 📦 **Loadable.** A native `.mpy` module of 22 to 28 KB that a stock
  MicroPython firmware imports from its file system. One `mip` command
  installs it; no firmware rebuild.
- 🔌 **Batteries for hardware.** Ready-made words for GPIO, ADC, PWM, serial
  ports and TCP sockets, each restricted to an allow-list you provide: in
  your code, or in a [JSON manifest](docs/modules.md#manifest-permissions-in-a-file)
  that can change while programs run.
- 🌍 **Unicode.** UTF-8 strings and names: `Pressão = 3`, `"日本語"`, `"🙂"`.
- 🪶 **Small.** One C file. About 1.4 KB of RAM per running program, plus its
  text.
- 🕰 **Thirty years in the making.** The language was born in 1996 inside an
  industrial SCADA system. [The story](docs/original.md).

## A taste of the language

```basic
REM Blink five times, then report
FOR I = 1 TO 5
    PINTOGGLE 2
    WAIT 0.2
NEXT
$MSG = "blinked "; I - 1; " times at "; $TIME
PRINT $MSG, "\n"
```

```basic
REM Each hour, say how the temperature compares with the last 24 readings
DIM READING(23)
10 READING(HOUR) = @TEMP
IF COUNT < 24 THEN COUNT = COUNT + 1
SUM = 0
FOR I = 0 TO UBOUND(READING)
    SUM = SUM + READING(I)
NEXT
AVERAGE = SUM / COUNT
IF @TEMP > AVERAGE + 5 THEN
    PRINT "much warmer than the day\n"
ELSEIF @TEMP > AVERAGE THEN
    PRINT "warmer than the day\n"
ELSE
    PRINT "no warmer than the day\n"
ENDIF
IF @TEMP > 40 THEN @ALARM = 1 ELSE @ALARM = 0
WAIT 3600
GOTO 10
```

```basic
REM Talk to a modem on a serial port
UARTWRITE 1, "AT+CSQ\r\n"
$ANSWER = UARTLINE(1, 2)
IF $ANSWER = "" THEN
    PRINT "no answer\n"
ELSE
    PRINT "signal: ", $ANSWER, "\n"
ENDIF
```

```basic
REM Fetch a web page, without blocking anything
S = SOCKOPEN("example.com", 80)
SOCKWRITE S, "GET / HTTP/1.0\r\nHost: example.com\r\n\r\n"
$STATUS = SOCKLINE(S)
PRINT $STATUS, "\n"
SOCKCLOSE S
```

```basic
REM A thermostat that reacts to events
WHEN @TEMP < @SETPOINT - 0.5 THEN
    @HEATER = 1
END

WHEN @TEMP > @SETPOINT + 0.5 THEN
    @HEATER = 0
END
```

Numbers, strings, arrays, `IF`/`ELSEIF`/`ELSE`, `FOR`/`NEXT`, `GOSUB`, bit
operations, string functions, date and time: the [language reference](docs/language.md) has
it all on one page.

## Your own commands

```python
import asyncio, mpbasic
from machine import Pin

relays = [Pin(n, Pin.OUT) for n in (16, 17, 18, 19)]     # the pins of your board
button = Pin(0, Pin.IN, Pin.PULL_UP)

def relay(n, on):
    if not 1 <= n <= 4:
        raise ValueError("there are relays 1 to 4")      # stops the program, with the line number
    relays[int(n) - 1].value(1 if on else 0)

async def pressed(seconds):                              # async: takes its time, blocks nothing
    for _ in range(int(seconds * 20)):
        if not button.value():
            return 1
        await asyncio.sleep_ms(50)
    return 0

vm = mpbasic.Basic(program, modules={"RELAY": relay, "PRESSED": pressed})
```

```basic
PRINT "Press the button to open the gate\n"
YES = PRESSED(30)
IF YES THEN RELAY 2, 1
```

Arguments arrive as `int`, `float` or `str`; return the same. That is the whole
extension API. [More about words](docs/modules.md#writing-your-own-words).

## How it fits together

```mermaid
flowchart LR
    P["program.bas<br/><i>text you do not trust</i>"] --> VM
    subgraph app ["Your MicroPython application"]
        R["mpbasic.run()<br/>asyncio task"] -- "run(steps)" --> VM["mpbasic.Basic<br/>native module"]
        VM -- "words" --> W["dicts of callables<br/>gpio · uart · net · yours"]
        VM -- "@gates" --> G["read() · write() · update()"]
        VM -- "PRINT · INPUT" --> IO["out() · input()"]
    end
```

`Basic.run(steps)` executes at most `steps` statements and returns what the
program needs next: more time, a delay, or the result of something awaitable.
`mpbasic.run()` is the few lines of `asyncio` that serve it; you can write
your own loop just as easily. [The Python API](docs/python-api.md).

## Getting it

**With `mip`**, from your computer, over USB:

```sh
mpremote mip install github:Tangerino/mpBASIC
```

or from the board itself, once it is on the network:

```python
>>> import mip
>>> mip.install("github:Tangerino/mpBASIC")
```

Either way the package lands in `/lib/mpbasic`: 59 KB of files, with the
interpreter built for both families of ESP32 chips, Xtensa (ESP32, S2, S3) and
RISC-V (C3, C6, P4). The board loads the one that was made for it. If flash is
tight, delete the other: `_core_rv32imc.mpy` or `_core_xtensawin.mpy`.

`mpremote` must be 1.25 or later (`mpremote --version` tells): an older one
does not follow the relative paths of this package's `package.json`.

To stay on one version, name it:
`mpremote mip install github:Tangerino/mpBASIC@v0.1.0`. The
[changelog](CHANGELOG.md) says what each version brought.

**By hand.** The same folder is in this repository, already built:

```sh
git clone https://github.com/Tangerino/mpBASIC && cd mpBASIC
mpremote mkdir :lib                # if the board has no /lib yet
mpremote cp -r dist/mpbasic :lib/
```

**From source.** `MPY_DIR=/path/to/micropython tools/build.sh` builds
`dist/mpbasic` again, in a minute. It needs a MicroPython source tree (v1.29
or later) and the ESP-IDF compilers; the
[requirements](docs/building.md#building-for-a-board) are short.

**On Linux and macOS**, with no board at all. mpBASIC runs under the
MicroPython unix port, and Linux is where it is tested on every push: compiled
into MicroPython, and as a native module that a stock `micropython` loads
(x86-64). The `mip` package holds nothing for a computer, so it is built
there, in a minute:

```sh
git clone https://github.com/Tangerino/mpBASIC && cd mpBASIC
tools/test.sh /path/to/micropython         # builds build/unix/micropython and runs the tests
MICROPYPATH=".frozen:$PWD" build/unix/micropython examples/hello.py
```

The [examples](examples) go on from there, and [building.md](docs/building.md)
has the details. This is MicroPython on a computer, not CPython: the
interpreter is written for MicroPython's runtime.

## Status

mpBASIC 0.1.0 is the first public release, and a pre-release. It is new as a
MicroPython module, and honest about it:

| | |
|---|---|
| Interpreter, package and hardware words on the MicroPython unix port: Linux (on every push) and macOS | ✅ 135 tests |
| Native `.mpy` module loaded by a stock MicroPython v1.29.0 (x64 Linux) | ✅ the same tests |
| Robustness: random and mutated programs, with a host that calls anything at any moment and stops the program from inside its own calls ([`tests/fuzz.py`](tests/fuzz.py)) | ✅ 22,500,000 programs under the sanitizers, and 400,000 more on three boards: no crash, nothing but `BasicError` |
| The C code: static analysis (clang, GCC, cppcheck), address and undefined-behaviour sanitizers ([`tools/check.sh`](tools/check.sh)) | ✅ nothing found, on every push |
| The edges: every limit and one past it, a host that misbehaves, no memory left, no stack left ([`tests/test_robust.py`](tests/test_robust.py)) | ✅ on the unix port and on the board |
| Native module on an ESP32-P4 (`rv32imc`), installed with `mip` | ✅ the same tests, on the board; [measured](docs/performance.md). The C3 and the C6 have not been tried |
| Native module on an ESP32 and an ESP32-S3 (`xtensawin`) | ✅ the same tests, on the boards; [measured](docs/performance.md#the-other-family-xtensa). The S3 ran a build based on MicroPython v1.27.0, and loaded the same file. The S2 has not been tried |
| Real pins and serial ports on a board | 🔧 the words are tested against a fake `machine`; the sockets against the real TCP stack |
| Independent security review | ❌ none yet: a strong fence, not a vault. Found a hole? [Report it in private](SECURITY.md) |

## Documentation

| | |
|---|---|
| [The language](docs/language.md) | everything a program can say |
| [The Python API](docs/python-api.md) | running programs, gates, events, errors, the safety model |
| [Words](docs/modules.md) | the GPIO, UART and socket words, and how to write your own |
| [Examples](examples) | small complete programs, most of which need no hardware |
| [What it costs](docs/performance.md) | memory, speed and timing, measured on an ESP32-P4, an ESP32-S3 and an ESP32 |
| [Building and testing](docs/building.md) | the build, the tests, and notes on the C code |
| [From the 1996 original](docs/original.md) | where the language comes from and what changed |
| [Contributing](CONTRIBUTING.md) | reporting a bug, trying a board, and what a pull request needs |
| [Changelog](CHANGELOG.md) | what each version brought |
| [Security](SECURITY.md) | what the sandbox promises, and how to report a way out of it |

## License

[MIT](LICENSE) © Carlos Tangerino
