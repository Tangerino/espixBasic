"""The Python of the documentation, run as it is written.

test_docs.py loads every BASIC program of the docs. This does the same for
the ```python blocks of the README and of docs/: each is taken from its file
by a line it holds and executed, with a fake `machine` and `neopixel` and with
the names its page has introduced by then (`vm`, `program`, `m`...), and what
its comments promise is checked. So an example can not name something that
nothing defines, or say what the code does not do, without a test failing.

A block that changes must still do what its test expects, and a new block
must be given to a test or listed in SHOWN_ONLY: change both together.

The docs are not on a board, and there these tests do nothing.
"""

import os
import sys
import time
import asyncio

import mpbasic

from helpers import eq

FILES = ["README.md", "docs/language.md", "docs/python-api.md", "docs/modules.md",
         "docs/building.md", "docs/performance.md", "docs/original.md", "examples/README.md"]

# Blocks that show how something is called, and are not programs. (path, the
# whole block): everything else must be run by a test below.
SHOWN_ONLY = [
    ("README.md", '>>> import mip\n>>> mip.install("github:Tangerino/mpBASIC")'),
    ("docs/modules.md", "gpio.words(pins)"),
    ("docs/modules.md", "uart.words(ports)"),
    ("docs/modules.md", "net.words(hosts, max_sockets=4)"),
    ("docs/modules.md", 'raise ValueError("there are relays 1 to 4")'),
]


# ---- the hardware that a computer does not have ---------------------------
class Pin:
    IN, OUT, OPEN_DRAIN, PULL_UP, PULL_DOWN = "IN", "OUT", "OD", "UP", "DOWN"
    made = {}   # number -> the last Pin made for it
    sets = {}   # number -> how many times it was written

    def __init__(self, n, mode=None, pull=None):
        self.n = n
        self.v = 1 if pull == "UP" else 0
        Pin.made[n] = self

    def value(self, v=None):
        if v is None:
            return self.v
        self.v = v
        Pin.sets[self.n] = Pin.sets.get(self.n, 0) + 1

    def on(self):
        self.value(1)

    def off(self):
        self.value(0)


class UART:
    def __init__(self, n, baudrate=9600, tx=None, rx=None):
        self.n = n

    def any(self):
        return 0

    def write(self, data):
        return len(data)


class FakeMachine:
    Pin = Pin
    UART = UART


class NeoPixel:
    strips = []

    def __init__(self, pin, n):
        self.px = [(0, 0, 0)] * n
        self.writes = 0
        NeoPixel.strips.append(self)

    def __setitem__(self, i, v):
        self.px[i] = v

    def write(self):
        self.writes += 1


class FakeNeopixel:
    NeoPixel = NeoPixel


# ---- taking the blocks out of the files ------------------------------------
def fenced(path, kind):
    """The ```kind blocks of a file, each without the indent it has there."""
    try:
        with open(path) as f:
            lines = f.read().split("\n")
    except OSError:
        return None
    found, block = [], None
    for line in lines:
        s = line.strip()
        if block is None:
            if s == "```" + kind:
                block = []
        elif s == "```":
            pad = min([len(b) - len(b.lstrip()) for b in block if b.strip()] or [0])
            found.append("\n".join([b[pad:] for b in block]) + "\n")
            block = None
        else:
            block.append(line)
    return found


taken = []


def block(path, holds, kind="python"):
    """The one block of a file that holds this text."""
    got = [b for b in fenced(path, kind) if holds in b]
    assert len(got) == 1, "%s: %d %s blocks hold %r" % (path, len(got), kind, holds)
    if kind == "python":
        taken.append((path, got[0]))
    return got[0]


def run_block(src, space):
    """Execute a block. One that awaits outside a function gives a coroutine."""
    try:
        exec(src, space)
        return None
    except SyntaxError as e:
        if "await" not in str(e):
            raise
    body = "".join(["    " + line + "\n" for line in src.split("\n")])
    exec("async def _block():\n    global vm, task, sockets\n" + body, space)
    return space["_block"]()


def forget_gpio():
    # mpbasic.gpio takes Pin from `machine` when it is imported: it has to be
    # imported again to find another. The package keeps it under its name too.
    sys.modules.pop("mpbasic.gpio", None)
    if hasattr(mpbasic, "gpio"):
        del mpbasic.gpio


def docs(test):
    """Run a test where the docs are, with the fake hardware; elsewhere do not."""
    def run():
        if fenced("README.md", "python") is None:
            return
        names = ("machine", "neopixel", "leds")
        saved = [(n, sys.modules.get(n)) for n in names]
        sys.modules["machine"] = FakeMachine
        sys.modules["neopixel"] = FakeNeopixel
        forget_gpio()
        Pin.made.clear()
        Pin.sets.clear()
        try:
            r = test()
            if hasattr(r, "send"):
                asyncio.run(r)
        finally:
            for n, m in saved:
                sys.modules.pop(n, None)
                if m is not None:
                    sys.modules[n] = m
            forget_gpio()
            for name in ("garden.bas", "mpbasic_manifest.json"):
                try:
                    os.remove(name)
                except OSError:
                    pass
            asyncio.new_event_loop()  # nothing of this test runs in the next one
    return run


def fresh(**more):
    """What a block finds: the modules every page uses, and what is given here."""
    from mpbasic import gpio, uart, net

    space = {"mpbasic": mpbasic, "asyncio": asyncio, "gpio": gpio, "uart": uart, "net": net}
    space.update(more)
    return space


async def failure(aw):
    """The (message, line) that a program stops with, or None if it ends."""
    try:
        await aw
        return None
    except mpbasic.BasicError as e:
        return e.args[0], e.args[1]


def press(n, ms):
    """A finger on the button of pin n (wired to ground), ms from now."""
    async def finger():
        await asyncio.sleep_ms(ms)
        Pin.made[n].v = 0
    asyncio.create_task(finger())


def levels(*pins):
    return [Pin.made[n].v for n in pins]


# ---- README ----------------------------------------------------------------
@docs
def test_readme_first_lines():
    # What the prompt shows under the two lines is what they print.
    said = []

    class Capturing:
        def __getattr__(self, name):
            return getattr(mpbasic, name)

        def Basic(self, src):
            return mpbasic.Basic(src, out=said.append)

    lines = block("README.md", ">>> import mpbasic").split("\n")
    sys.modules["mpbasic"] = Capturing()
    try:
        exec("\n".join([line[4:] for line in lines if line.startswith(">>> ")]), {})
    finally:
        sys.modules["mpbasic"] = mpbasic
    eq("".join(said), "\n".join([line for line in lines if not line.startswith(">>> ")]))


@docs
async def test_readme_garden():
    # The program of the README next to its host. Its waits are made short:
    # it waters for half a second, and the soil is looked at ten times a second.
    program = block("README.md", "Water the plants", "basic")
    assert "WAIT 10" in program and "WAIT 60" in program
    with open("garden.bas", "w") as f:
        f.write(program.replace("WAIT 10", "WAIT 0.5").replace("WAIT 60", "WAIT 0.1").replace("PRINT", "REM"))
    s = fresh()
    run_block(block("README.md", 'mpbasic.load("garden.bas"'), s)
    await asyncio.sleep_ms(250)
    assert 5 not in Pin.made, "the soil is moist, and pin 5 was touched"
    s["sensors"]["MOISTURE"] = 25
    await asyncio.sleep_ms(250)
    eq(levels(5), [1])
    s["sensors"]["MOISTURE"] = 41
    await asyncio.sleep_ms(700)
    eq(levels(5), [0])
    s["vm"].stop()
    await asyncio.sleep_ms(150)


@docs
async def test_readme_own_commands():
    program = block("README.md", "PRESSED(30)", "basic").replace("PRINT", "REM")
    for text, finger, want in ((program, 150, [0, 1, 0, 0]), (program.replace("(30)", "(0.3)"), None, [0, 0, 0, 0])):
        s = fresh(program=text)
        run_block(block("README.md", '"PRESSED": pressed'), s)
        if finger:
            press(0, finger)
        await mpbasic.run(s["vm"])
        eq(levels(16, 17, 18, 19), want)
    s["program"] = "RELAY 1, 1\nRELAY 9, 1\n"
    run_block(block("README.md", '"PRESSED": pressed'), s)
    eq(await failure(mpbasic.run(s["vm"])), ("there are relays 1 to 4", 2))


# ---- docs/modules.md -------------------------------------------------------
@docs
async def test_modules_using():
    s = fresh(program='PINSET 2, 1\nUARTWRITE 1, "hi"\nX = FREE\n')
    run_block(block("docs/modules.md", "gpio.words(pins=[2, 4, 5])"), s)
    await mpbasic.run(s["vm"])
    eq(levels(2), [1])
    assert s["vm"].get("X") > 1000, s["vm"].get("X")
    s["program"] = "PINSET 9, 1\n"
    run_block(block("docs/modules.md", "gpio.words(pins=[2, 4, 5])"), s)
    eq(await failure(mpbasic.run(s["vm"])), ("pin 9 is not available", 1))


@docs
async def test_modules_what_a_module_keeps():
    s = fresh()
    await run_block(block("docs/modules.md", 'sockets = net.words(hosts=["api.example.com:80"])'), s)
    assert "SOCKOPEN" in s["sockets"]
    await run_block(block("docs/modules.md", "sockets is what net.words() returned"), s)


@docs
async def test_modules_manifest():
    with open("mpbasic_manifest.json", "w") as f:
        f.write(block("docs/modules.md", '"gpio": {"pins": [2, 4, 5]}', "json"))
    s = fresh(program="PINSET 4, 1\nPINSET 9, 1\n")
    run_block(block("docs/modules.md", "gpio.words(pins=[2, 4, 5])"), s)  # the page's imports
    run_block(block("docs/modules.md", 'manifest.Manifest("mpbasic_manifest.json")'), s)
    eq(await failure(mpbasic.run(s["vm"])), ("pin 9 is not available", 2))
    eq(levels(4), [1])

    # The file changes, and the programs go by it from then on.
    with open("mpbasic_manifest.json", "w") as f:
        f.write('{"gpio": {"pins": [2, 4, 5, 9]}, "relay": {"outputs": [1, 2]}}')
    run_block(block("docs/modules.md", "m.reload()"), s)
    eq(await failure(mpbasic.run(mpbasic.Basic("PINSET 9, 1\n", modules=s["m"].gpio()))), None)

    # A section of your own, as the JSON beside the block has it.
    assert '{"relay": {"outputs": [1, 2]}}' in block("docs/modules.md", '"relay"', "json")
    run_block(block("docs/modules.md", 'm.allowed("relay", "outputs")'), s)
    vm = mpbasic.Basic("RELAY 1, 1\nRELAY 2, 1\nRELAY 3, 1\n", modules={"RELAY": s["relay"]})
    eq(await failure(mpbasic.run(vm)), ("relay 3 is not available", 3))
    eq(levels(16, 17, 18), [1, 1, 0])


@docs
async def test_modules_your_own_words():
    s = fresh(program="RELAY 4, 1\nU = UPTIME\nRELAY 5, 1\n")
    run_block(block("docs/modules.md", '"UPTIME": uptime, "RELAY": relay'), s)
    eq(await failure(mpbasic.run(s["vm"])), ("there are relays 1 to 4", 3))
    eq(levels(16, 17, 18, 19), [0, 0, 0, 1])
    assert s["vm"].get("U") >= 0

    # "Words that take time" goes on from there: Pin is the one imported above.
    s["program"] = block("docs/modules.md", "YES = PRESSED(60)", "basic")
    press(0, 150)
    t0 = time.ticks_ms()
    await run_block(block("docs/modules.md", '"PRESSED": pressed'), s)
    eq(s["vm"].get("YES"), 1)
    assert time.ticks_diff(time.ticks_ms(), t0) < 2000

    # And the word that has something to await when it is cancelled: however
    # the program is ended, the valve is closed and has had its time when the
    # task is over.
    run_block(block("docs/modules.md", "async def dose(seconds):"), s)
    for how in ("cancel", "stop cancel", "stop"):
        vm = mpbasic.Basic("DOSE 5\nDOSE 5\n", modules={"DOSE": s["dose"]})
        task = asyncio.create_task(mpbasic.run(vm, poll_ms=10))
        await asyncio.sleep_ms(30)
        eq((how, levels(5)), (how, [1]))
        t0 = time.ticks_ms()
        if "stop" in how:
            vm.stop()
        if "cancel" in how:
            task.cancel()
        try:
            await task
        except asyncio.CancelledError:
            pass
        took = time.ticks_diff(time.ticks_ms(), t0)
        eq((how, levels(5), vm.state()), (how, [0], mpbasic.STOPPED))
        assert 45 <= took < 500, (how, took)


@docs
async def test_modules_a_module_of_your_own():
    made = {}
    exec(block("docs/modules.md", "# leds.py"), made)

    class leds:
        pass

    leds.words = made["words"]
    sys.modules["leds"] = leds
    s = fresh(program="LED 1, 255, 0, 0\nLED 8, 1, 2, 3\nLEDSHOW\nN = LEDCOUNT\nPINSET 2, 1\nLED 9, 0, 0, 0\n")
    run_block(block("docs/modules.md", "leds.words(pin=5, count=8)"), s)
    eq(await failure(mpbasic.run(s["vm"])), ("there are LEDs 1 to 8", 6))
    strip = NeoPixel.strips[-1]
    eq((strip.px[0], strip.px[7], strip.writes), ((255, 0, 0), (1, 2, 3), 1))
    eq((s["vm"].get("N"), levels(2)), (8, [1]))


# ---- docs/python-api.md ----------------------------------------------------
@docs
def test_api_first_program():
    # A whole program, with its own asyncio.run(): only its waits are shortened.
    src = block("docs/python-api.md", "PINTOGGLE 2")
    assert "WAIT 0.5" in src
    exec(src.replace("WAIT 0.5", "WAIT 0.02"), {})
    eq(Pin.sets.get(2), 10)


@docs
def test_api_signature():
    # Every keyword of the signature that is shown is one the constructor takes.
    src = block("docs/python-api.md", "vm = mpbasic.Basic(program, *,")
    names = [part.split("=")[0].strip() for part in src.split("*,")[1].replace(")", "").split(",")]
    eq(names, ["read", "write", "out", "input", "localtime", "ticks_ms", "modules", "elements"])
    mpbasic.Basic("X = 1\n", read=None, write=None, out=None, input=None,
                  localtime=None, ticks_ms=None, modules=None, elements=1000)
    try:
        mpbasic.Basic("X = 1\n", colour=1)
    except TypeError:
        return
    raise AssertionError("a keyword that does not exist was taken")


@docs
async def test_api_running():
    s = fresh(vm=mpbasic.Basic("X = 3 * 4\n"))
    await run_block(block("docs/python-api.md", "await mpbasic.run(vm, steps=200, poll_ms=100)"), s)
    eq((s["vm"].get("X"), s["vm"].state()), (12, mpbasic.STOPPED))

    s = fresh(vm=mpbasic.Basic("X = 3 * 5\n"))
    run_block(block("docs/python-api.md", "mpbasic.run_sync(vm)"), s)
    eq(s["vm"].get("X"), 15)

    s = fresh(vm=mpbasic.Basic("X = 3 * 6\nWAIT 0.05\n"), steps=10)
    run_block(block("docs/python-api.md", "r = vm.run(steps)"), s)
    eq(s["vm"].get("X"), 18)
    assert 40 <= s["r"] <= 50, s["r"]  # the milliseconds its WAIT still has

    turns = []
    s = fresh(vm=mpbasic.Basic("FOR I = 1 TO 1000\nX = X + 1\nNEXT\n"), do_everything_else=lambda: turns.append(1))
    run_block(block("docs/python-api.md", "do_everything_else()"), s)
    eq(s["vm"].get("X"), 1000)
    assert len(turns) > 5, len(turns)


@docs
async def test_api_cancelling_and_replacing():
    endless = "FOR I = 1 TO 100000\n@BEAT = I\nWAIT 0.01\nNEXT\n"
    seen = {}

    def write(name, value):
        seen[name] = value

    def read(name):
        return seen.get(name, 0)

    s = fresh(vm=mpbasic.Basic(endless, write=write))
    run_block(block("docs/python-api.md", "task.cancel()            # stops the program"), s)
    await s["main"]()
    await asyncio.sleep_ms(60)
    eq(seen.get("BEAT"), None)  # cancelled before its first statement

    from mpbasic import net

    s["vm"] = mpbasic.Basic(endless, write=write)
    s["task"] = asyncio.create_task(mpbasic.run(s["vm"]))
    await asyncio.sleep_ms(100)
    s["sockets"] = net.words(hosts=["api.example.com:80"])
    s.update(words=[s["sockets"]], read=read, write=write, new_program="@NEW = 7\n")
    await run_block(block("docs/python-api.md", "the old program does nothing more from here on"), s)
    beat = seen.get("BEAT")
    assert beat >= 1, beat
    await asyncio.sleep_ms(100)
    eq((seen.get("NEW"), seen.get("BEAT")), (7, beat))


@docs
async def test_api_gates():
    s = fresh(program="@HEATER = 1\nX = @TEMPERATURE\n@TEMPERATURE = 5\n")
    run_block(block("docs/python-api.md", 'values = {"TEMPERATURE": 21.5, "HEATER": 0}'), s)
    eq(await failure(mpbasic.run(s["vm"])), ("TEMPERATURE is read only", 3))
    eq((s["values"]["HEATER"], s["vm"].get("X")), (1, 21.5))

    # State, not events: two updates before the program runs are one change.
    s = fresh(vm=mpbasic.Basic("N = 0\nWHEN @LEVEL > 90 THEN N = N + 1\n"))
    s["vm"].run()
    run_block(block("docs/python-api.md", 'vm.update("LEVEL", 80)'), s)
    eq(s["vm"].get("N"), 0)
    s["level"] = 95
    run_block(block("docs/python-api.md", 'if vm.update("LEVEL", level):'), s)
    eq(s["vm"].get("N"), 1)


@docs
async def test_api_words():
    # The BASIC under the block is the program: BEEP 250, and BEEP alone if
    # the machine has been up for a minute. The computer the tests usually
    # run on has; a container just started has not, nor a board just reset.
    # So what the block made runs as it is, whichever of the two this is, and
    # then the same program with an uptime of each kind.
    s = fresh(program=block("docs/python-api.md", "BEEP 250", "basic"))
    run_block(block("docs/python-api.md", "def beep(ms=100):"), s)
    await mpbasic.run(s["vm"])
    assert Pin.sets.get(15) in (2, 4) and levels(15) == [0], Pin.sets
    for uptime, beeps in ((61000, 2), (59000, 1)):
        Pin.sets.clear()
        vm = mpbasic.Basic(s["program"], modules={"BEEP": s["beep"], "UPTIME": lambda: uptime})
        t0 = time.ticks_ms()
        await mpbasic.run(vm)
        took = time.ticks_diff(time.ticks_ms(), t0)
        eq((Pin.sets.get(15), levels(15)), (2 * beeps, [0]))
        assert 240 + 100 * (beeps - 1) <= took < 1000, took


@docs
async def test_api_errors_and_arrays():
    said = []

    def show(*values):
        said.append(" ".join([str(v) for v in values]))

    s = fresh(vm=mpbasic.Basic("X = 1\nY = X / 0\n"), print=show)
    await run_block(block("docs/python-api.md", "message, line = e.args[0], e.args[1]"), s)
    eq(said, ["line 2: Division by zero"])

    # An array given by the host needs no DIM, and comes back as a list.
    del said[:]
    s = fresh(vm=mpbasic.Basic("DIM READING(5)\nREADING(2) = SETPOINT(0) + 1\nN = UBOUND(SETPOINT)\n"), print=show)
    run_block(block("docs/python-api.md", 'vm.set("SETPOINT", [20.5, 21, 21, 19])'), s)
    eq(said, ["[0, 0, 21.5, 0, 0, 0]"])
    eq(s["vm"].get("N"), 3)


# ---- and none is left out --------------------------------------------------
def test_zz_every_python_block_is_run():
    # Runs after the others (the names are sorted): what they took is known.
    if fenced("README.md", "python") is None:
        return
    count = 0
    for path in FILES:
        for src in fenced(path, "python") or ():
            count += 1
            if (path, src.strip()) in SHOWN_ONLY or (path, src) in taken:
                continue
            raise AssertionError("%s has a Python block that no test runs:\n%s" % (path, src))
    assert count > 25, count
