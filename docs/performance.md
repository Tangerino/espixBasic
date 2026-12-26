# What it costs

Numbers measured on a board, not estimated: an **ESP32-P4** (RISC-V, heap in
external RAM) with a custom build of MicroPython v1.29.0, running the native
module as `mip` installs it. They are what two scripts of this repository
print, [`tests/bench.py`](../tests/bench.py) and
[`tests/soak.py`](../tests/soak.py), so you can have the numbers of your own
board in a minute: [measure yours](#measure-yours). An ESP32-S3 and an ESP32
of the first kind, both about half as fast, have
[a section of their own](#the-other-family-xtensa).

- [Flash](#flash)
- [Memory](#memory)
- [The C stack](#the-c-stack)
- [Speed](#speed)
- [The event loop](#the-event-loop)
- [Timing](#timing)
- [Words that are coroutines](#words-that-are-coroutines)
- [Sockets](#sockets)
- [Left running](#left-running)
- [The other family: Xtensa](#the-other-family-xtensa)
- [Measure yours](#measure-yours)

## Flash

| | bytes |
|---|---:|
| The interpreter, RISC-V (`_core_rv32imc.mpy`) | 27,608 |
| The interpreter, Xtensa (`_core_xtensawin.mpy`) | 22,392 |
| The package: runner, GPIO, UART, sockets, manifest | 9,227 |
| **All of it, as `mip` installs it** | **59,227** |

A board needs only one of the two interpreters, so what it really uses is
32 to 37 KB. The other may be deleted.

## Memory

Bytes of heap, counted by the garbage collector after a collection.

| | bytes |
|---|---:|
| `import mpbasic` (the interpreter is loaded into RAM, once) | 31,984 |
| A program of one line | 1,488 |
| A program of 50 lines and 50 variables | 2,608 |
| ... of which is its text | 430 |
| An array of 100 numbers, on top | 592 |
| Ten programs side by side, each | 1,656 |

A thousand programs loaded, run and dropped leave the heap exactly where it
was, and so does one program after a million statements: **0 bytes** in both
cases.

## The C stack

A task of MicroPython has 16 KB of C stack on an ESP32, for everything. This
is how much of it is in use when a program calls one of your words, counted
from the `run()` that the program is in. The second column is an ESP32 of the
first kind, whose Xtensa processor spends more on every call:

| The program | bytes, ESP32-P4 (RISC-V) | bytes, ESP32 (Xtensa) |
|---|---:|---:|
| `X = W()`: a statement | 672 | 896 |
| 5,000 operators in one expression | 880 | 1,120 |
| 5,000 `IF`s on one line | 672 | 896 |
| 25 `GOSUB`s deep, 25 `FOR` loops deep, 32 `IF` blocks deep | 672 | 896 |
| 23 signs: `- - - W()` | 1,856 | 2,128 |
| 23 parentheses: `(((W())))` | 2,592 | 3,968 |
| 23 indexes: `A(A(A(W())))` | 2,960 | 4,704 |
| 23 calls of words: `W(W(W(1)))` | 3,840 | 5,120 |

Long is free and deep is not: only an expression inside an expression takes
more stack, and the language stops that at 24 levels. So 3.8 KB, or 5.1 KB on
Xtensa, is the most a program can make the interpreter use, whatever it says.
(An ESP32-S3 measured 32 bytes less than the ESP32 on every row.)

The interpreter looks at the stack as it goes down, as MicroPython does for
Python. Called from the bottom of a recursion of your own, where there is not
room for what the program asks, it raises `RuntimeError` (`maximum recursion
depth exceeded`) or stops the program with a `BasicError` that carries it.
The tests call it from every depth there is, down to where Python itself
refuses; before it looked, that restarted the board.

## Speed

20,000 turns of a `FOR` loop around each line; `NEXT` counts as a statement.
The last column is the memory a turn leaves behind for the garbage collector.

| The loop holds | statements a second | garbage a turn |
|---|---:|---:|
| nothing | 304,154 | 0 |
| `X = X + I * 2` | 113,890 | 0 |
| `X = (I + 3) * (I - 1) / 7` | 72,359 | 16 B |
| `X = X + 0.5` | 59,540 | 64 B |
| `IF ... THEN ... ELSE` on one line | 94,269 | 0 |
| an `IF` block with `ELSE` | 104,055 | 0 |
| `GOSUB` and `RETURN` | 205,111 | 0 |
| `A(I % 100) = I` | 102,172 | 0 |
| `$S = "abc" + "def"` | 30,536 | 128 B |
| `MID $S, text, 3, 4` | 46,551 | 64 B |
| `@G = I`, a gate written | 126,264 | 0 |
| `X = @G`, a gate read | 128,361 | 0 |
| `X = F(I)`, a word as a function | 104,046 | 0 |
| `F I`, a word as a command | 148,588 | 0 |

So: a hundred thousand statements a second, give or take. Integer arithmetic,
branches, arrays, gates and calls to your words make no garbage at all; floats
and strings do, as they do in Python, and the collector takes it back (one
collection took 1.7 ms here).

mpBASIC interprets the text of the program as it goes: there is no bytecode.
It is the right tool for the logic of a device, the few lines that decide when
the pump runs. It is not for number crunching, and a word written in Python or
C is the place for anything heavy.

## The event loop

A program that never rests still gives the loop back every `steps`
statements. This is how long the other tasks of your application wait for it:

| `mpbasic.run(vm, steps=...)` | the loop is held for | at worst |
|---|---:|---:|
| 10 | 0.26 ms | 0.33 ms |
| 50 | 0.53 ms | 0.56 ms |
| 200, the default | 1.52 ms | 1.53 ms |
| 1000 | 6.77 ms | 6.80 ms |

A program that waits (`WAIT`, a `WHEN` that has not fired, a word that is a
coroutine) holds nothing: it costs no time until it has something to do.

## Timing

| | late by, on average | at worst |
|---|---:|---:|
| `WAIT 0.05`, ten times | 9.0 ms | 10.0 ms |
| `@X = 0 AFTER 0.02`, due while a word of 120 ms is awaited | 9.5 ms | 9.5 ms |

The 10 ms are the board's: its firmware wakes a sleeping event loop on a tick
of that length, so a wait ends on time or one tick late, and which of the two
changes from one run to the next. `asyncio.sleep_ms(50)` from Python takes 50
or 60 ms here in just the same way. An `AFTER` is not held up by a word that
takes long: it happens on time while the word is awaited.

Timing in BASIC is good for seconds and tenths of a second. What needs a
millisecond belongs in a word, in a timer or in hardware (PWM, a counter).

## Words that are coroutines

A call to an `async def` word that returns at once costs **0.43 ms**, and the
other tasks get a turn at every one of them: in a loop of 500 such calls
another task ran 500 times. Nothing piles up meanwhile: the heap in use when
such a loop is over is the same after 50 calls, 500 and 5,000.

Such a word runs in a task of its own. That is what lets `run()` cancel it
exactly once, whatever ends the program, and wait until it has finished. The
price is a turn of the event loop before the word starts and, for a word that
had to wait, another before the program goes on: a fraction of a millisecond
on a loop with nothing else to do, and beside a task that never rests the time
that task holds the loop, twice. The figures for sockets below include it.

## Sockets

An ESP32 has **ten sockets**, for the whole application. The socket words do
not waste them: a connection that is refused, that times out or whose program
is stopped meanwhile gives its socket back there and then, and a host that
replaces a program closes what it left open with
[`net.close_all()`](modules.md#what-a-module-keeps).

Connecting does not hold the loop. A program that opens a connection, writes,
reads a line and closes, fifty times over, with the server in another task of
the same board:

| | each exchange | the loop was held, at worst |
|---|---:|---:|
| The program and its server | 21 ms | 7.1 ms |
| The same, beside a program that never rests | 39 ms | 8.6 ms |

Both ends of the connection are on the board here, so this is the cost of the
two together. A connection that is refused gives `0` to `SOCKOPEN` after
3 ms.

## Left running

[`tests/soak.py`](../tests/soak.py) puts six things in one event loop, the way
an application would have them: a program that never rests, one that lives by
`WAIT` and `AFTER`, one that only reacts to events, one that calls coroutine
words, one that talks over TCP, and a host that keeps replacing a program that
holds a socket: with `vm.stop()`, by cancelling its task, and with both, in
turn. Five minutes of it:

| | |
|---|---:|
| Statements run by the busy program | 6.3 million |
| Rounds of `WAIT` and `AFTER` | 5,209 |
| `WHEN` lines fired | 9,158 |
| Calls to coroutine words | 7,908 |
| TCP exchanges, and how many failed | 1,761, none |
| Programs replaced while holding a socket | 1,742 |
| Heap in use, lowest to highest | 68,176 to 71,024 bytes |
| Sockets free, before and after | 10 and 10 |
| Longest the loop was held by all six together | 20.1 ms |
| `WAIT` and `AFTER` late by, at worst | 18.5 and 19.4 ms |
| Errors | none |

The heap does not grow and no socket is lost. Five minutes are not days: the
script takes the time you give it, and a long run on your own hardware, with
your own words, is worth having before you ship.

On the same board the fuzzer, [`tests/fuzz.py`](../tests/fuzz.py), went
through 200,000 random and damaged programs at some 1,000 a second, with a
host that called any method at any moment and, for one program in four,
stopped it from inside one of its own calls. None did anything but run or end
in a `BasicError`, and none did anything at all once stopped.

## The other family: Xtensa

Everything above is a RISC-V chip. The ESP32 of the first kind, the S2 and the
S3 have an Xtensa processor and load the other file of the package. Two of
them ran the same scripts:

- an **ESP32-S3** at 240 MHz with 8 MB of octal SPI RAM, on a build based on
  MicroPython v1.27.0, with the package installed by `mip`;
- an **ESP32** at 240 MHz with its heap in external SPI RAM, on a custom build
  of MicroPython v1.29.0, with the package loaded from a computer by
  `mpremote mount`.

| | ESP32-S3 | ESP32 | ESP32-P4 (RISC-V) |
|---|---:|---:|---:|
| `import mpbasic`, bytes of heap | 9,072 | 7,776 | 31,984 |
| A program of one line, bytes of heap | 1,424 | 1,408 | 1,488 |
| A program of 50 lines and 50 variables | 2,544 | 2,528 | 2,608 |
| An empty loop, statements a second | 170,854 | 141,235 | 304,154 |
| `X = X + I * 2` | 70,821 | 59,172 | 113,890 |
| `GOSUB` and `RETURN` | 120,094 | 100,463 | 205,111 |
| `A(I % 100) = I` | 64,961 | 54,235 | 102,172 |
| `X = @G`, a gate read | 79,207 | 46,913 | 128,361 |
| `X = F(I)`, a word as a function | 66,679 | 41,431 | 104,046 |
| `X = X + 0.5`, which makes a float | 32,920 | 12,596 | 59,540 |
| `$S = "abc" + "def"`, which makes a string | 14,116 | 7,496 | 30,536 |
| The loop held by a busy program, `steps=200` | 2.5 ms | 3.7 ms | 1.5 ms |
| One `gc.collect()` | 3.2 ms | 7.4 ms | 1.7 ms |
| A call to a word that is a coroutine | 0.77 ms | | 0.43 ms |
| A TCP exchange with a server on the board | 32 ms | | 21 ms |
| ... during which the loop was held | 9.1 ms | | 7.1 ms |
| A refused connection: `SOCKOPEN` is back after | 5.4 ms | | 3 ms |
| A thousand programs loaded, run and dropped: heap left | 0 | 0 | 0 |

The S3 does a bit more than half of what the P4 does, down the whole table.
The ESP32 does a bit less than half where a statement takes no memory, and a
fifth where it makes a float or a string: each of those is a piece of a heap
that, on that board, is in external RAM of the slow kind. `import` takes less
of the heap on both than on the P4, because most of the interpreter's machine
code is put somewhere else on these chips. If `steps=200` holds your loop
longer than you like on a board like these, [give `run()` fewer](python-api.md).

Five minutes of [`tests/soak.py`](../tests/soak.py):

| | ESP32-S3 | ESP32 |
|---|---:|---:|
| Statements run by the busy program | 3.7 million | 1.3 million |
| Rounds of `WAIT` and `AFTER` | 4,801 | 4,413 |
| `WHEN` lines fired | 8,115 | 4,548 |
| Calls to coroutine words | 4,625 | 1,639 |
| TCP exchanges, and how many failed | 1,234, none | 519, none |
| Programs replaced while holding a socket | 1,404 | 675 |
| Heap in use, lowest to highest | 44,880 to 47,472 bytes | 50,432 to 52,256 bytes |
| Sockets free, before and after | 10 and 10 | 10 and 10 |
| Longest the loop was held by all six together | 27 ms | 84 ms |
| `WAIT` late by, at worst | 27 ms | 68 ms |
| Errors | none | none |

Both also ran the whole test suite, and 100,000 random and damaged programs
each from the fuzzer: nothing but `BasicError`, and no restart from any depth
of Python recursion ([the C stack](#the-c-stack) has their figures above).

The figures of the ESP32 were taken with the package loaded from a computer,
not installed. That changes nothing in how a program runs once it is loaded,
but a module imported for the first time is fetched through the serial line:
so its rows for sockets and coroutine words were left out, and the two worst
times of its soak may owe something to it.

## Measure yours

With the package [installed](../README.md#getting-it):

```sh
mpremote run tests/bench.py                          # a minute
mpremote exec "SECONDS = 3600" run tests/soak.py     # as long as you like
mpremote mount tests exec "SEED = 1; COUNT = 20000" run tests/fuzz.py
```

Run the first two as written, not from a folder mounted with `mpremote
mount`: with one, every import goes looking for its file on your computer,
through the serial line, and the times you get are no longer the board's.
Both also run on the unix port: `MICROPYPATH=".frozen:." build/unix/micropython
tests/bench.py`.

What has not been measured yet: an ESP32-S2 (it loads the same file as the
ESP32), a RISC-V chip smaller than the P4 (C3, C6), and real pins and serial
ports under load. Numbers from other boards are welcome.
