# Running BASIC from Python

For the application that hosts the interpreter. The language itself is in
[language.md](language.md); the ready-made hardware words are in
[modules.md](modules.md).

- [The idea](#the-idea)
- [Basic](#basic)
- [Running a program](#running-a-program)
- [Gates](#gates)
- [Words](#words)
- [Errors](#errors)
- [Reference](#reference)
- [What a program can and cannot do](#what-a-program-can-and-cannot-do)

## The idea

```python
import asyncio
import mpbasic
from mpbasic import gpio

program = """
FOR I = 1 TO 10
    PINTOGGLE 2
    WAIT 0.5
NEXT
"""

vm = mpbasic.Basic(program, modules=gpio.words(pins=[2]))
asyncio.run(mpbasic.run(vm))
```

`Basic` holds one program. The program can compute, and nothing else: every
contact with the outside goes through what you pass in.

| You pass | The program gets |
|---|---|
| `modules=` | *words*: commands and functions, which are Python callables |
| `read=`, `write=` | *gates*: the `@NAME` variables |
| `out=` | where `PRINT` goes |
| `input=` | what `INPUT` asks |

Nothing is available by default except `PRINT` to the console.

## Basic

```python
vm = mpbasic.Basic(program, *, read=None, write=None, out=None, input=None,
                   localtime=None, ticks_ms=None, modules=None, elements=1000)
```

`program` is the text, a `str` or `bytes`. It is checked as a whole right
here: a program with unbalanced blocks, missing labels or characters that mean
nothing raises `BasicError` before anything runs. `mpbasic.load(path, ...)`
does the same from a file.

| Argument | |
|---|---|
| `read(name)` | called each time the program reads the gate `@name`; returns its value |
| `write(name, value)` | called when the program assigns to a gate. Without it gates are read-only |
| `out(text)` | receives what `PRINT` writes, a `str`. Without it, the console |
| `input(prompt)` | answers `INPUT`: returns the text or number. May be `async def`. Without it `INPUT` is an error |
| `localtime()` | returns the time as `time.localtime()` does: a tuple of whole numbers, the year first. Without it, `time.localtime()`. Use it to give the program local time: on ESP32 the clock is UTC. A field that is not a whole number is an error for the statement that asks for it |
| `ticks_ms()` | the millisecond counter behind `WAIT`, `AFTER` and `CLOCK`: what `time.ticks_ms()` gives, and that function if you say nothing. It is there for tests, which can make a week pass in a moment |
| `modules` | the words: a dict `{"NAME": callable}`, or a list of such dicts |
| `elements` | how many [array](language.md#arrays) elements the program may have, all its arrays together. `0` forbids arrays |

The program text is used where it is, not copied: an interpreter costs about
1.4 KB on a 32-bit board, plus 20 bytes for each variable the program names.
An array adds one machine word for each element (4 bytes on a 32-bit board);
an element that holds a float or a string also has that object, which for a
string is up to 255 bytes. `elements` is what bounds this.

## Running a program

### With asyncio

```python
await mpbasic.run(vm, steps=200, poll_ms=100)
```

Runs the program to its end as part of your event loop. It executes at most
`steps` statements, then lets other tasks run, and so on: a program with an
endless loop cannot freeze the application. It also lets them run at every
`async` word, whether that word had to wait or had its answer at hand. `WAIT`,
`AFTER` and words that take time are awaited, not slept through. While the
program waits for such a word an `AFTER` assignment is still made on time,
and the gates of its `WHEN` lines are still read.

```python
async def main():
    task = asyncio.create_task(mpbasic.run(vm))
    ...                      # the rest of the application
    task.cancel()            # stops the program
```

There are two ways to end a program:

- **`vm.stop()` ends the program.** From that call on it executes no
  statement, writes no gate and calls no word, whatever it was doing and
  wherever `stop()` is called from: another task, or a callback or a word of
  the program itself, in which case the statement that made the call is left
  unfinished. Nothing brings a stopped program back. **A word that was being
  awaited goes no further either**: it gets `asyncio.CancelledError` where it
  stands, at the moment it would have gone on or within `poll_ms`, whichever
  comes first, and a word that had been called and had not begun never
  begins. `run` then returns, raising nothing; a `WAIT` is cut short in the
  same time.
- **Cancelling the task ends the program and the word** at the next turn of
  the event loop, which is when a task learns that it was cancelled. The
  program executes no statement in between, and the word it was waiting for
  then gets `asyncio.CancelledError` where it stands. What was already due
  when you cancelled is not undone by it: an `AFTER` assignment whose time
  had come may still be made in that turn, a word whose wait was already over
  takes the step it was about to take, and one that had just been called
  begins.

Both together, `vm.stop()` and then `task.cancel()`, leave nothing to chance:
after the first call nothing comes from the program, nor from its word but
what the word does about being cancelled, and with the second the word is told
at the next turn of the loop, not within `poll_ms`. Whichever it was:

- **The word is cancelled once, and `run` ends when the word has.** What a
  word awaits in a `finally`, to give a bus back or to close a connection, is
  let finish: a second `cancel()` of the task does not reach it, nor does the
  runner send one of its own. So when the task is over, so is the word, and
  not before: clean up after a program once you have awaited its task. And a
  word that never ends keeps the task from ending.
- **What the word does about it changes nothing for the program**, which is
  over. A word that catches the cancellation and returns a result, where it
  [should](modules.md#words-that-take-time) let it through, has that result
  thrown away.

And:

- A program with `WHEN` lines never ends by itself: it rests and waits for
  events. It ends with `EXIT`, `vm.stop()` or cancellation.
- If the program fails, `run` raises `BasicError`.
- `await asyncio.wait_for(mpbasic.run(vm), 5)` is a time limit: when the time
  is up the program is over, and the word it was waiting for is cancelled as
  above.

To put another program in the place of one that is running, end it, wait for
its runner, close what it left open and start the new one:

```python
vm.stop()                    # the old program does nothing more from here on
task.cancel()                # and the word it was waiting for is cancelled
try:
    await task               # over when that word is
except asyncio.CancelledError:
    pass
await net.close_all(sockets) # sockets = net.words(...), one of `words`
vm = mpbasic.Basic(new_program, read=read, write=write, modules=words)
task = asyncio.create_task(mpbasic.run(vm))
```

Without the `task.cancel()` the result is the same a little later: the runner
notices the `stop()` within `poll_ms`, and a word that was in the middle of
something goes on until then. If the task that does this may itself be
cancelled, mind that its `except` catches that cancellation too, when it
arrives during the `await`. What the words of a program keep when it is over,
and why it must be closed, is in
[What a module keeps](modules.md#what-a-module-keeps).

### Without asyncio

```python
mpbasic.run_sync(vm)
```

The same, blocking, for scripts and the REPL: the gates of `WHEN` lines are
read every `poll_ms` here too. Words that take time (`async def`) are not
available this way.

### By hand

Both runners are a few lines over one method, which you can call yourself:

```python
r = vm.run(steps)
```

It executes at most `steps` statements and returns what the program needs
next:

| Returns | Meaning |
|---|---|
| `0` | more to do: call again |
| an `int` above 0 | nothing to do for that many milliseconds |
| `None` | nothing to do until a gate changes, or the program is over: see `vm.state()` |
| anything else | an awaitable, from an async word: await it and give the result to `vm.resume(value)`, or the exception if it failed |

While you await for the program, call `vm.tick()` so that what it scheduled
with `AFTER` still happens on time; `mpbasic.run()` does. A program can be
stopped while you await: `resume()` is for one whose `state()` is still
`AWAITING`.

However little a program has to do, call `run()` or `tick()` now and then:
at least once in a few days. The millisecond counter of a board starts again
from zero (every 12 days on an ESP32), and that is how the interpreter keeps
count across it, for `CLOCK` and for what is waiting. `mpbasic.run()` does.

In an application that has its own main loop and no async words, that can be
as little as:

```python
while vm.state() != mpbasic.STOPPED:
    vm.run(100)              # a slice of the program
    vm.poll()                # let WHEN lines see the gates
    do_everything_else()
```

## Gates

A gate is how a program sees a value of your application: `@TEMPERATURE`,
`@RELAY1`, `@SETPOINT`. You decide what exists, and what can be written.

```python
values = {"TEMPERATURE": 21.5, "HEATER": 0}

def read(name):
    return values[name]            # an unknown name raises: the program stops

def write(name, value):
    if name != "HEATER":
        raise ValueError("%s is read only" % name)
    values[name] = value

vm = mpbasic.Basic(program, read=read, write=write)
```

Names arrive in upper case, without the `@`. A gate holds a number or a string
of up to 255 bytes; `True`, `False` and `None` are taken as 1, 0 and 0, and
`bytes` as text.

**Events.** `WHEN` lines wake when a gate they name changes. The interpreter
learns about changes in two ways, which can be mixed:

- **You tell it**: `vm.update("TEMPERATURE", 22.0)` from wherever the value
  changes (an interrupt handler's scheduled callback, a task reading a sensor,
  a message from the network). It returns `True` if `WHEN` lines are now due.
- **It asks**: `vm.poll()` reads, with `read`, each gate that a `WHEN` line
  names. `mpbasic.run()` and `run_sync()` do this every `poll_ms`, whatever
  the program is doing: running, in a `WAIT`, or waiting for a word. A line
  that is found due runs when what is running reaches its `END`; a gate that
  can not be read stops the program there and then, and cancels the word it
  was waiting for. What cannot wait `poll_ms` to be noticed is better told
  with `update`.

Without a `read` callback a gate is simply the last value given to it by
`update` or by the program.

**State, not events.** A `WHEN` line sees the gates as they are when it runs.
Two `update()` calls for the same gate before the next `run()` are one change,
and the line finds the second value:

```python
vm.update("LEVEL", 95)
vm.update("LEVEL", 80)
vm.run()                    # WHEN @LEVEL > 90 does not act: LEVEL is 80
```

For control this is right: a program should not act on a reading that is no
longer true. If every value matters, run the program for each one, which is
what the return value of `update()` is for; `mpbasic.run()` may be running the
same program meanwhile:

```python
if vm.update("LEVEL", level):
    vm.run()
```

What cannot wait for the program at all (a pulse to count, a peak to hold)
belongs in your code, with the result offered as a gate.

`vm.gates()` lists the gates a program uses, so they can be checked before it
runs.

## Words

A word is a Python callable under a name:

```python
import time
from machine import Pin

buzzer = Pin(15, Pin.OUT)

def beep(ms=100):
    buzzer.on()
    time.sleep_ms(ms)
    buzzer.off()

vm = mpbasic.Basic(program, modules={"BEEP": beep, "UPTIME": time.ticks_ms})
```

```basic
BEEP 250
IF UPTIME > 60000 THEN
    BEEP
ENDIF
```

Arguments arrive as `int`, `float` or `str`. Return an `int`, `float`, `str`,
`bool`, `bytes` or `None`. An `async def` function makes a word that takes
time without blocking. All of it, with the rules for names, is in
[modules.md](modules.md#writing-your-own-words).

## Errors

```python
try:
    await mpbasic.run(vm)
except mpbasic.BasicError as e:
    message, line = e.args[0], e.args[1]
    print("line %d: %s" % (line, message))
```

`BasicError` is raised for mistakes in the program, when it is loaded or while
it runs. `args` is `(message, line)`; the line is 0 when the mistake is about
the program as a whole (`FOR without NEXT`).

An exception raised by your own code (a word, a gate callback) stops the
program too, and arrives as `BasicError(message, line, original_exception)`, so
that a person can be told which line did it. `KeyboardInterrupt` and other
exceptions that are not `Exception` pass through unchanged.

The line is that of the statement that asked, even when the failure comes
later: a gate that cannot be written when the time of an `AFTER` comes is
told with the line of the `AFTER`, and a gate that `poll()` cannot read with
the first `WHEN` line that names it.

There is one more that can come out as itself: `MemoryError`. When the device
has no memory left there may be none to make a `BasicError` with, and the
interpreter does not hand you half of one.

After an error the program is stopped for good.

## Reference

### `mpbasic`

| | |
|---|---|
| `Basic(program, ...)` | an interpreter holding one program |
| `load(path, ...)` | the same, reading the program from a file |
| `await run(vm, steps=200, poll_ms=100)` | run to the end under asyncio |
| `run_sync(vm, steps=1000, poll_ms=100)` | run to the end, blocking |
| `BasicError` | the exception |
| `READY` `WAITING` `AWAITING` `IDLE` `STOPPED` | values of `vm.state()` |

### `Basic` methods

| | |
|---|---|
| `run(steps=1000)` | execute up to `steps` statements; a negative number is no limit. Returns as described [above](#by-hand) |
| `resume(value)` | give the program the result of the awaitable `run()` returned; an exception instance makes the program fail with it. `RuntimeError` if the program is not `AWAITING` |
| `update(name, value)` | tell that a gate has a new value. `True` if `WHEN` lines are now due |
| `poll()` | read the gates that `WHEN` lines name. `True` if any changed. If `read` fails the program stops with `BasicError`, as when it reads a gate itself |
| `tick()` | make the `AFTER` assignments that are due; returns the milliseconds to the next one, `None` if none is waiting. `run()` does this itself: `tick()` is for the time spent awaiting an async word |
| `gates()` | list of the gate names the program uses |
| `get(name)` | value of a variable, named as in the program: `"TOTAL"`, `"$MSG"`, `"@LEVEL"`. An array comes as a list |
| `set(name, value)` | give a value to a number or string variable, for example before running. A list or tuple makes it an array |
| `vars()` | dict of every variable and its value |
| `state()` | what the program is doing, see below |
| `line()` | line number of the statement being executed |
| `stop()` | end the program, whatever it is doing and wherever it is called from: it executes nothing more, and nothing brings it back. `mpbasic.run()` notices within `poll_ms`, cancels the word it was awaiting, if any (which goes on until then), and returns when that word is over |

| State | The program... |
|---|---|
| `READY` | has statements to execute |
| `WAITING` | is in a `WAIT` |
| `AWAITING` | waits for the result of an async word |
| `IDLE` | reached `END` and rests until a gate changes or an `AFTER` is due |
| `STOPPED` | is over: it ended, was stopped, or failed |

Arrays cross the border as lists, and always as copies:

```python
vm.set("SETPOINT", [20.5, 21, 21, 19])   # the program reads SETPOINT(0) to SETPOINT(3)
vm.run()
print(vm.get("READING"))                 # [0, 0, 21.5, ...]
```

An array given this way needs no `DIM` in the program, and its elements count
towards `elements` like any other. Every element must fit the variable:
numbers for `NAME`, text for `$NAME`.

An interpreter is not re-entrant: `run()` and `tick()` called from inside one
of its own words raise. Everything else (`update`, `get`, `set`, `stop`) may be called
from a word or a callback; `stop()` from there ends the program on the spot,
with the statement that made the call left as it is. Use each interpreter
from one thread.

## What a program can and cannot do

The point of mpBASIC is to run text written by someone you do not fully trust.
This is what it rests on:

- **No way out.** The language has no `import`, no `eval`, no files, no
  pointers. A program reaches only the words and gates you pass. Words are
  looked up in your dicts, never in Python's namespaces.
- **Bounded memory.** Strings stop at 255 bytes, integers at 64 bits, and
  every stack has a fixed depth (see [Limits](language.md#limits)). A program
  cannot grow a value until memory runs out. Its variables are counted when it
  is loaded. Arrays are the one thing a short program can make large, so you
  set their size: `elements` is the most a program may have in all, 1000 if
  you say nothing, and `DIM` beyond it is an error.
- **Bounded time.** `run()` returns after `steps` statements, whatever the
  program does. An endless loop costs its share of the CPU and no more.
- **Bounded stack.** Only an expression inside an expression makes the
  interpreter use more of the C stack, and that stops at 24 levels: under 1 KB
  for an ordinary statement and [4 to 5 KB at the very most](performance.md#the-c-stack)
  on an ESP32. Called where there is not that much left, from the bottom
  of a deep recursion of your own, it does what Python does there: `run()`
  raises `RuntimeError` (`maximum recursion depth exceeded`) with nothing
  done, or the program stops with a `BasicError` that carries it. It does not
  write past the end of the stack.
- **Errors are contained.** Whatever goes wrong inside a program comes out as
  one exception type, with a line number; or as `MemoryError`, when there is
  not the memory for that.
- **Stopped is stopped.** After `stop()`, an error or `EXIT` a program
  executes no statement, writes no gate, calls no word or callback (not even
  the clock) and makes no `AFTER` assignment, even when the stop came from
  inside one of its own callbacks in the middle of a statement. An `async`
  word that it was waiting for takes no further step: it is cancelled where
  it stands, and one that had not begun does not begin. Nothing brings the
  program back: to run again is to make a new `Basic`. The host may still ask
  it what it holds, with `get()` and `vars()`.
- **A word is cancelled once.** However a program comes to its end while it
  waits for an `async` word, that word gets one `CancelledError`, and
  `mpbasic.run()` waits for it to finish what it does about it.

And this is what remains yours to do:

- **Words are the attack surface.** A word that takes a pin number must check
  it; one that takes a host name must check it. The bundled modules take
  allow-lists for this reason, and have no default: `gpio.words()` and
  `net.words()` must be told which pins and which hosts. The lists can also
  live in a file that is read again while programs run: the
  [manifest](modules.md#manifest-permissions-in-a-file). Never expose a word
  that runs text as Python.
- **Leave the device safe when a program ends.** A program can end at any
  statement: its own error, `EXIT`, your `stop()`. What it switched on stays
  on, the sockets it opened stay open, and what it scheduled with `AFTER` is
  dropped. When `run()` returns or raises, put the outputs where they should
  be and close what is left (`net.close_all()`), and keep in your own code
  the limits that must hold whatever a program does.
- **End a program that can act with `vm.stop()` and `task.cancel()`, and
  await the task.** `stop()` is what ends it there and then: no statement, no
  output, no further step of a word. `cancel()` has the word told at the next
  turn of the event loop, where `stop()` alone may take `poll_ms`; alone, it
  leaves the program that one turn, in which an `AFTER` assignment that was
  due is still made and a word may go on. Only when the task has ended is the
  word over, with what it does when it is cancelled.
- **Write `async` words that end.** One that is cancelled is waited for: if
  it never returns, neither does `mpbasic.run()`.
- **Decide how long a program may run** (`asyncio.wait_for`) and how big a
  program you accept.
- **A word runs to its end.** The step limit counts statements; a word that
  blocks for a second holds the application for a second. Make slow words
  `async def`.

The interpreter has been run against more than twenty million random and
damaged programs ([`tests/fuzz.py`](../tests/fuzz.py)) on the MicroPython unix
port, under the sanitizers, without a crash, but it has had no independent
security review. Treat it as a strong fence, not a vault.
[SECURITY.md](../SECURITY.md) says how to report a hole in it.
