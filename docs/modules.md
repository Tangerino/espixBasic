# Words: giving programs something to do

On its own a BASIC program can compute and print. Everything else it does, it
does through **words**: commands and functions that the host application adds
to the language. A word is a Python callable; a module is a dict of them.

- [Using modules](#using-modules) · [What a module keeps](#what-a-module-keeps)
- [gpio](#gpio-pins-adc-and-pwm) · [uart](#uart-serial-ports) · [net](#net-tcp-sockets)
- [manifest](#manifest-permissions-in-a-file): the lists of what is allowed, in a file
- [Writing your own words](#writing-your-own-words)

## Using modules

```python
import gc
from machine import UART

import mpbasic
from mpbasic import gpio, uart, net

vm = mpbasic.Basic(program, modules=[
    gpio.words(pins=[2, 4, 5]),
    uart.words({1: UART(1, 9600, tx=17, rx=16)}),
    net.words(hosts=["api.example.com:80"]),
    {"FREE": gc.mem_free},               # and your own: any callable
])
```

`modules` takes one dict or a list of them. If two define the same word, the
later one wins. Each bundled module is a function that returns the dict, and
its arguments say what the program is allowed to touch: **a program cannot use
a pin, a port or a host that you did not list.** None of the three has a
default: leaving the list out is an error, not permission for everything.

### What a module keeps

The words of a bundled module keep what they make: the sockets that are open,
the pins and PWM outputs that were set up, the start of a character that a
serial read left for the next one. All of that belongs to **the dict that
`words()` returned**, not to the program that used it, and it lasts as long as
that dict:

- **A program that is over leaves things as they are**, whether it reached its
  end, failed or was stopped. Pins stay as it set them, PWM outputs keep
  running, sockets stay open and go on counting towards `max_sockets`.
- **The next program that is given the same dict finds all of it**: it can
  use the socket that the one before opened, and it has that many fewer left
  to open. Unless that is what you want, clean up between the two:

  ```python
  sockets = net.words(hosts=["api.example.com:80"])
  ...
  await net.close_all(sockets)     # when a program is over
  ```

  A program is over when `mpbasic.run()` has returned or raised: until then a
  word may still be finishing, and what it takes in that moment is only there
  to be cleaned up afterwards.

  and put the outputs where they should be, which only your application
  knows.
- **Two programs that run at the same time each get their own**: call
  `words()` once for each. With one dict for both, socket numbers would be
  common to them, and one program could read what the other asked for.

## gpio: pins, ADC and PWM

```python
gpio.words(pins)
```

`pins` is the list of pin numbers the program may use, for every word below:
reading a pin makes it an input, so reading is not harmless either. Pass
`gpio.ANY` if the program really may use every pin of the board.

| Word | |
|---|---|
| `PINMODE pin, mode[, pull]` | `mode` is `"IN"`, `"OUT"` or `"OD"` (open drain); `pull` is `"UP"`, `"DOWN"` or `""` |
| `PINSET pin, value` | drive the pin: 0 is low, anything else high |
| `PINTOGGLE pin` | invert the pin |
| `PIN(pin)` | the level of the pin: 0 or 1 |
| `ADC(pin)` | analog reading, 0 to 65535 |
| `PWM pin, freq, duty` | PWM at `freq` Hz; `duty` from 0 to 100 (percent) |
| `PWMOFF pin` | stop the PWM of the pin |

Without `PINMODE`, `PINSET` and `PINTOGGLE` make the pin an output, and
`PIN()` makes an input of a pin that nothing has set yet. Reading a pin that
the program drives does not release it: `PIN()` then tells what the output
is. A mode given with `PINMODE` is never changed by the other words.

```basic
REM A button on pin 4 lights an LED on pin 2 for five seconds
PINMODE 4, "IN", "UP"
10 IF PIN(4) = 0 THEN
    PINSET 2, 1
    WAIT 5
    PINSET 2, 0
ENDIF
WAIT 0.05
GOTO 10
```

## uart: serial ports

```python
uart.words(ports)
```

`ports` maps the numbers the program uses to UART objects that the host has
opened and configured: the program cannot change the speed or the pins. Any
object with `write`, `read` and `any` methods serves.

| Word | |
|---|---|
| `UARTWRITE port, a, b, ...` | send the text of the values, one after the other; `RESULT` is the number of bytes |
| `UARTPUT port, b1, b2, ...` | send bytes, given as numbers from 0 to 255 |
| `UARTANY(port)` | the number of bytes waiting to be read |
| `UARTGET(port)` | the next byte as a number, -1 if none is waiting |
| `UARTREAD(port[, max])` | the text that is waiting, `""` if none |
| `UARTLINE(port[, timeout])` | the next line, without its end. Waits up to `timeout` seconds (5 if left out) and gives what has arrived if the line is not complete. **Async** |

```basic
REM Ask a modem for its signal quality
UARTWRITE 1, "AT+CSQ\r\n"
$ANSWER = UARTLINE(1, 2)
IF $ANSWER = "" THEN
    PRINT "no answer\n"
ELSE
    PRINT "modem says: ", $ANSWER, "\n"
ENDIF
```

Text is UTF-8, up to 255 bytes at a time. Bytes that are not UTF-8 are read as
`?`: for binary protocols use `UARTGET` and `UARTPUT`, which deal in numbers.
`UARTREAD` and `UARTLINE` do not give half of a character: the bytes of one
that has not all arrived, or that does not fit in what is left of the 255,
wait for the next read.

## net: TCP sockets

```python
net.words(hosts, max_sockets=4)
```

`hosts` lists where the program may connect, each as `"host"` (any port) or
`"host:port"`. Pass `net.ANY` if the program really may connect anywhere.
`max_sockets` is how many it may hold open at once. Bringing the network up
(Wi-Fi, Ethernet) is the host's job.

| Word | |
|---|---|
| `S = SOCKOPEN(host, port[, t])` | connect. Gives the socket number, or 0 if the connection could not be made |
| `SOCKWRITE s, a, b, ...` | send the text of the values; `RESULT` is the number of bytes, -1 if the connection is lost |
| `$L = SOCKLINE(s[, t])` | the next line, without its end |
| `$D = SOCKREAD(s[, max[, t]])` | up to `max` bytes of what arrives |
| `SOCKEOF(s)` | 1 once the other side has closed |
| `SOCKCLOSE [s]` | close the socket, or all that are open if the number is left out |

`t` is a timeout in seconds, 10 if left out. A read that times out, or that
finds the connection closed, gives `""`; `SOCKEOF` tells the two apart.

`SOCKOPEN` gives 0 whatever the reason: the host is not there, it refuses, the
time is up, the network has no memory left. A connection that is made but only
found when the time is over, because the application was busy with something
else, counts as not made: it is closed. The time it takes to find a name
(`"api.example.com"`) counts towards `t`, but it is the one thing here that
does not let the rest of the application run meanwhile: MicroPython looks a
name up in one go. An address in numbers (`"192.168.1.20"`) is not looked up
at all, so where that matters, list the host by its address.

A string holds 255 bytes, and no more than that is ever taken from the network
to make one, whatever the other side sends. A longer line arrives in pieces of
up to 255 bytes, one for each `SOCKLINE`. A line that has not fully arrived
when the time is up is not lost: the next `SOCKLINE` goes on with it. Neither
`SOCKLINE` nor `SOCKREAD` cuts a UTF-8 character in two: one that does not
fit, or has not all arrived, is left for the next read.

All but `SOCKEOF` are **async**: the program waits, the rest of the application
keeps running. They need the `mpbasic.run()` runner and are used as a
statement or as all that is assigned, as in the table.

A socket is open until it is closed. A program that ends without its
`SOCKCLOSE`, or that is stopped, leaves it open, so close what is left when a
program is over:

```python
await net.close_all(sockets)         # sockets is what net.words() returned
```

That closes a connection that is still being made, too: a `SOCKOPEN` that was
on its way gives `0`. So does `SOCKCLOSE` without a number.

```basic
S = SOCKOPEN("example.com", 80)
IF S = 0 THEN
    PRINT "no connection\n"
    EXIT
ENDIF
SOCKWRITE S, "GET / HTTP/1.0\r\nHost: example.com\r\n\r\n"
$STATUS = SOCKLINE(S)
PRINT $STATUS, "\n"
SOCKCLOSE S
```

`SOCKOPEN` gives 0 when the connection is refused, when the host cannot be
reached and when it is not made in the time given. A connection can still be
lost at any moment after that: `SOCKWRITE` then leaves -1 in `RESULT`, and a
read gives `""` with `SOCKEOF` at 1.

A board has few sockets (an ESP32 has ten, for the whole application), so the
words do not waste them: a socket whose connection is not made is closed
there and then, also when the program is stopped while it connects.

## manifest: permissions in a file

The lists above are written in your code. A manifest keeps them in a JSON file
instead, so that what programs may use is configuration: it can be changed on
a device that is running, with no new firmware and without restarting the
programs.

```json
{
    "gpio": {"pins": [2, 4, 5]},
    "uart": {"ports": [1]},
    "net": {"hosts": ["api.example.com:80"], "max_sockets": 2}
}
```

```python
from mpbasic import manifest

m = manifest.Manifest("mpbasic_manifest.json")
vm = mpbasic.Basic(program, modules=[
    m.gpio(),
    m.uart({1: UART(1, 9600, tx=17, rx=16), 2: UART(2, 115200, tx=4, rx=5)}),
    m.net(),
])
```

| | |
|---|---|
| `Manifest(path="mpbasic_manifest.json")` | read the file. `OSError` if it cannot be read, `ValueError` if what it holds is not a manifest |
| `m.gpio()`, `m.uart(ports)`, `m.net()` | the words of the bundled modules, limited to what the file lists |
| `m.reload()` | read the file again |
| `m.allowed(section, key)` | what a list of the file allows, to test with `in`: for your own words |
| `m.get(section, key, default=None)` | a value of the file, as it is now |

- **What is not listed is not allowed.** A program that names it stops with
  an error, as with the lists in code. A section that is left out allows
  nothing of its kind.
- `"*"` in the place of a list allows everything: every pin, every port the
  host has opened, every host.
- **Serial ports are still opened by the host.** `m.uart()` takes the UART
  objects, as `uart.words()` does. The file says which of them programs may
  use, not their speed or their pins.
- `"max_sockets"` is 4 if it is left out.
- In the three sections above, a key the manifest does not know is an error:
  a misspelled permission must not pass in silence.

### Changing it while programs run

```python
m.reload()
```

reads the file again; call it when your application knows that the file has
changed. Programs that are running go by the new content from their next word
on: a pin that is no longer listed is an error the next time it is named, and
a socket that is open to a host that is no longer listed cannot be used.

- If the new file cannot be read, or is not a manifest, `reload()` raises and
  **the permissions stay as they were**.
- Taking a permission away does not undo what was done with it: a pin that
  was driven high stays high, a PWM keeps running. Putting outputs where they
  should be is the host's job, as it is when a program ends.

### Sections of your own

Any other section is yours, for your own words:

```json
{"relay": {"outputs": [1, 2]}}
```

```python
from machine import Pin

outputs = {1: Pin(16, Pin.OUT), 2: Pin(17, Pin.OUT), 3: Pin(18, Pin.OUT)}   # what the board has
relays = m.allowed("relay", "outputs")                                      # what the file allows

def relay(n, on):
    if n not in relays:
        raise ValueError("relay %d is not available" % n)
    outputs[int(n)].value(1 if on else 0)
```

`relays` follows the file: it answers for the list as it is when asked,
for everything if the file says `"*"`, and for nothing if the key is not
there. [examples/manifest.py](../examples/manifest.py) runs this without any
hardware.

### Who may write the file

The manifest is the host's. A program can neither read it nor change it: the
language has no files. But whoever can write the file decides what programs
can do, so keep the two apart. A manifest that arrives by the same way as the
programs it limits, with the same trust, limits nothing.

## Writing your own words

A word is any callable. Put it in a dict under the name programs will use:

```python
import time
from machine import Pin

relays = [Pin(n, Pin.OUT) for n in (16, 17, 18, 19)]     # the pins of your board

def uptime():
    return time.ticks_ms() // 1000

def relay(n, on):
    if not 1 <= n <= 4:
        raise ValueError("there are relays 1 to 4")
    relays[int(n) - 1].value(1 if on else 0)

vm = mpbasic.Basic(program, modules={"UPTIME": uptime, "RELAY": relay})
```

```basic
RELAY 2, 1
PRINT "up for ", UPTIME, " s\n"
```

That is the whole mechanism. The rest of this page is detail.

### Two ways to call

The same word works as a **function**, inside an expression, with its
arguments in parentheses (optional when there are none):

```basic
X = UPTIME + 10
Y = SCALE(ADC(34), 0, 100)
```

and as a **statement**, with the arguments after the name. What it returns goes
to `RESULT` if it is a number or to `$RESULT` if it is text; `None` leaves both
alone:

```basic
RELAY 2, 1
SCALE 512, 0, 100
PRINT RESULT
```

### Values

| The program passes | Python receives |
|---|---|
| a number | `int` or `float` |
| a string | `str` |

| Python returns | The program gets |
|---|---|
| `int`, `float` | a number (an `int` beyond 64 bits becomes a float) |
| `str` | a string |
| `bytes`, `bytearray` | a string; bytes that are not UTF-8 become `?` |
| `True`, `False` | 1, 0 |
| `None` | 0, or `""` when assigned to a string variable |
| anything else, or text over 255 bytes | an error that stops the program |

A word takes up to 8 arguments. Python's own rules apply to them: default
values make arguments optional, and `*args` takes any number. A call with the
wrong number of arguments stops the program with Python's message.

### Errors

Raise an exception to stop the program with a message:

```python
raise ValueError("there are relays 1 to 4")
```

The host gets `BasicError("there are relays 1 to 4", line, the_exception)`.
When a failure is something the program should handle, return a value that
says so instead (0, -1, `""`), as `SOCKOPEN` does: BASIC has no way to catch an
error.

### Words that take time

An `async def` function makes a word that waits without holding up the
application:

```python
import asyncio

button = Pin(0, Pin.IN, Pin.PULL_UP)

async def pressed(seconds):              # may take a minute
    for _ in range(int(seconds * 20)):
        if not button.value():
            return 1
        await asyncio.sleep_ms(50)
    return 0

vm = mpbasic.Basic(program, modules={"PRESSED": pressed})
await mpbasic.run(vm)
```

```basic
YES = PRESSED(60)
```

While the word waits, the interpreter is suspended and every other task runs.
Such a word must be the whole statement, or everything to the right of an `=`;
it cannot be part of a larger expression, and it needs `mpbasic.run()` (not
`run_sync`). A plain function that returns a coroutine or another awaitable is
treated the same way.

A program that breaks that rule fails before the word runs and before anything
is assigned, so that a half-understood statement can not reach an output:

```basic
T = SENSE()               REM first the word, alone
@RELAY = T > 40           REM then what is computed with it
```

`@RELAY = SENSE() > 40` in one statement is an error.

If the program comes to its end while the word waits (stopped, failed, or its
task cancelled) the word is cancelled: it gets `asyncio.CancelledError` at its
`await`, as any cancelled task does. Release what the word holds in a
`finally`, and **let the cancellation through**:

```python
valve = Pin(5, Pin.OUT)

async def dose(seconds):                 # open the valve for a while
    valve.value(1)
    try:
        await asyncio.sleep(seconds)
    finally:
        valve.value(0)                   # also when the word is cancelled,
        await asyncio.sleep_ms(50)       # and the time the valve takes to close
    return 1
```

The word is cancelled **once**, whatever ended the program and however many
times the host cancels the task, and `mpbasic.run()` waits for the word to
finish: so the `finally` above runs to its end, the valve is closed when the
task is over, and a word that never returns keeps the task from ending. A word
that catches the cancellation and returns a result changes nothing: the
program is over, and the result is thrown away.

When the host calls `vm.stop()` the word goes no further: the cancellation
comes at the `await` where the word stands, when that `await` is over or
within `poll_ms`, whichever comes first, and a word that was called and had
not begun does not begin. When the host only cancels the task, the
cancellation comes at the next turn of the event loop, and what the word was
about to do in that turn it may still do. So a host that wants nothing more to
happen [stops the program and then cancels its task](python-api.md#with-asyncio),
and finds the word over when the task is. (One wait is the word's own to end:
an `asyncio.wait_for()` whose answer arrives in the very turn of the stop may
still give it, and the word is then told at its next `await`.)

An `async` word runs in a task of its own, not in the one that called
`mpbasic.run()`: `asyncio.current_task()` inside a word is the word's.

One thing is MicroPython's and not mpBASIC's to change (seen in v1.29): a task
that is cancelled while it waits inside `asyncio.wait_for()`, with what it
waited for still pending, is cancelled a second time a moment later, and that
lands on whatever it awaits by then, a `finally` included. A word that has to
`await` while it cleans up should keep its time limit by other means than
`wait_for()`: a deadline of its own, checked between short waits, as the
socket words do when they connect.

An `async` word that returns without waiting, because the answer was at hand,
still gives the other tasks a turn: the runner sees to that.

A word that is *not* async runs to its end before anything else happens, so
keep those short.

### Names

A name starts with a letter or `_`, has up to 47 bytes, and contains no space
or operator character. Upper and lower case are the same. A name that is a
BASIC keyword is refused when the interpreter is made. Word names win over
variable names, so choose names a program is unlikely to want for a variable:
`RELAY`, not `R`.

### A module of your own

Follow the shape of the bundled ones: a function that takes the configuration
and returns the dict. State lives in the closure, so two interpreters can have
separate instances.

```python
# leds.py
import neopixel
from machine import Pin


def words(pin, count):
    """LED strip words for mpBASIC: LED n, r, g, b / LEDSHOW / LEDCOUNT."""
    strip = neopixel.NeoPixel(Pin(pin), count)

    def led(n, r, g, b):
        if not 1 <= n <= count:
            raise ValueError("there are LEDs 1 to %d" % count)
        strip[int(n) - 1] = (int(r) & 255, int(g) & 255, int(b) & 255)

    return {
        "LED": led,
        "LEDSHOW": strip.write,
        "LEDCOUNT": lambda: count,
    }
```

```python
import leds

vm = mpbasic.Basic(program, modules=[leds.words(pin=5, count=8), gpio.words(pins=[2])])
```

### Keeping the fence up

The words are what a program can do to your device, so they deserve the care
you would give an API open to strangers:

- **Check every argument** against what is allowed: ranges, allow-lists. Take
  the allowed set as configuration, as `gpio.words(pins)` does, and do not
  give it a default that allows everything.
- **Bound what you take in, too.** Read from a network or a serial port only
  as much as you will return: a word that collects a whole line before
  cutting it to 255 bytes lets the other side fill the memory.
- **Never run text.** No word should pass a string to `eval`, `exec`,
  `__import__`, or use one as a file path or a command without checking it.
- **Bound what you return and what you keep.** Return at most 255 bytes of
  text. Limit how many sockets, files or timers a program can hold.
- **Do not block.** Anything that can take more than a few milliseconds should
  be `async def`.

Python built-ins make handy words when they are harmless:
`{"CHR": chr, "ASC": ord, "LEN": len, "ROUND": round}`.
