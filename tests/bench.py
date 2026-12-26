"""Measure mpBASIC where it runs: memory, speed, and how it shares the loop.

    MICROPYPATH=".frozen:." build/unix/micropython tests/bench.py      here
    mpremote run tests/bench.py                 on a board, package in /lib

Nothing is checked, only measured and printed: the numbers say what a program
costs on the machine at hand. Times come from the clock of that machine, and
memory is what the garbage collector counts after a collection.

On a board, run it as above and not from a folder mounted with mpremote: with
one, every import searches the computer's disk through the serial line, and
the times are no longer the board's.
"""

import gc
import sys
import time

gc.collect()
_before = gc.mem_alloc()
import mpbasic

gc.collect()
IMPORT = gc.mem_alloc() - _before

import asyncio

us = time.ticks_us
diff = time.ticks_diff


def row(what, value, unit=""):
    print("  %-46s %10s %s" % (what, value, unit))


def title(text):
    print()
    print(text)


def grown(make):
    """Bytes of heap that what `make` returns holds."""
    gc.collect()
    a = gc.mem_alloc()
    kept = make()
    gc.collect()
    b = gc.mem_alloc()
    return b - a, kept


# -----------------------------------------------------------------------------
# Memory


def memory():
    title("Memory (bytes of heap)")
    row("import mpbasic", IMPORT)
    one, vm = grown(lambda: mpbasic.Basic("END\n"))
    row("a program of one line", one)
    src = "".join(["X%d = %d\n" % (i, i) for i in range(50)])
    n, vm = grown(lambda: mpbasic.Basic(src))
    row("a program of 50 lines, 50 variables", n)
    row("  of which is its text", len(src))
    n, vm = grown(lambda: run_to_end(mpbasic.Basic("DIM A(100)\n")))
    row("an array of 100 numbers, on top", n - one)
    n, vms = grown(lambda: [mpbasic.Basic("X = 1\nWAIT 1\n") for i in range(10)])
    row("ten programs side by side, each", n // 10)


def run_to_end(vm):
    while vm.run(1000) is not None:
        pass
    return vm


# -----------------------------------------------------------------------------
# The C stack


def stack():
    """How much C stack is in use when a program calls a word, from run() on."""
    try:
        from micropython import stack_use
    except ImportError:
        return
    title("The C stack (bytes in use when the program calls a word)")
    seen = [0]

    def word(*args):
        seen[0] = max(seen[0], stack_use())
        return 1

    def used(src):
        seen[0] = 0
        vm = mpbasic.Basic(src, modules={"W": word})
        base = stack_use()
        vm.run(100000)
        return seen[0] - base

    n = 23
    row("a statement: X = W()", used("X = W()"))
    row("5000 operators in one expression", used("X = 1%s + W()" % (" + 1" * 5000)))
    row("5000 IFs on one line", used("%sX = W()" % ("IF 1 THEN " * 5000)))
    row("25 GOSUBs deep", used("GOSUB 10\nEND\n10 D = D + 1\nIF D < 25 THEN GOSUB 10\nIF D = 25 THEN X = W()\nRETURN"))
    row("25 FOR loops deep", used("".join(["FOR I%d = 1 TO 1\n" % i for i in range(25)]) + "X = W()\n" + "NEXT\n" * 25))
    row("32 IF blocks deep", used("IF 1 THEN\n" * 32 + "X = W()\n" + "ENDIF\n" * 32))
    row("%d signs: - - - W()" % n, used("X = %sW()" % ("-" * n)))
    row("%d parentheses: (((W())))" % n, used("X = %sW()%s" % ("(" * n, ")" * n)))
    row("%d indexes: A(A(A(W())))" % n, used("DIM A(3)\nX = %sW()%s" % ("A(" * n, ")" * n)))
    row("%d calls of words: W(W(W(1)))" % n, used("X = %s1%s" % ("W(" * n, ")" * n)))


# -----------------------------------------------------------------------------
# Speed


def statements(src, **options):
    """How many statements a program runs, counted one at a time."""
    vm = mpbasic.Basic(src, **options)
    n = 0
    while vm.run(1) is not None:
        n += 1
    return n


def rate(body, n=20000, before="", after="", **options):
    """Statements a second, and the time of a turn, of a loop around `body`."""

    def src(turns):
        return "%sFOR I = 1 TO %d\n%sNEXT\nEND\n%s" % (before, turns, body, after)

    each = (statements(src(30), **options) - statements(src(10), **options)) / 20
    vm = mpbasic.Basic(src(n), **options)
    t0 = us()
    run_to_end(vm)
    dt = diff(us(), t0)

    # What a turn leaves for the collector: the heap that 1000 turns take
    # when nothing is collected meanwhile.
    vm = mpbasic.Basic(src(1100), **options)
    while vm.get("I") < 100:
        vm.run(10)
    gc.collect()
    gc.disable()
    a = gc.mem_alloc()
    run_to_end(vm)
    left = gc.mem_alloc() - a
    gc.enable()
    gc.collect()
    return int(n * each * 1000000 / dt), dt * 1000 // n, each, left // 1000


def speed():
    title("Speed, and the garbage a turn of the loop leaves (20000 turns; NEXT is a statement too)")
    print("  %-36s %9s %9s %9s %9s" % ("", "stmt/s", "ns/turn", "stmt/turn", "garbage"))

    def show(what, *args, **kw):
        r, turn, each, left = rate(*args, **kw)
        print("  %-36s %9d %9d %9s %7d B" % (what, r, turn, each, left))

    show("empty loop", "")
    show("X = X + I * 2", "X = X + I * 2\n")
    show("X = (I + 3) * (I - 1) / 7", "X = (I + 3) * (I - 1) / 7\n")
    show("X = X + 0.5", "X = X + 0.5\n")
    show("IF ... THEN ... ELSE on one line", "IF I % 2 = 0 THEN X = X + 1 ELSE X = X - 1\n")
    show("IF block with ELSE", "IF I % 2 = 0 THEN\nX = X + 1\nELSE\nX = X - 1\nENDIF\n")
    show("GOSUB and RETURN", "GOSUB 100\n", after="100 X = X + 1\nRETURN\n")
    show("array element: A(I % 100) = I", "A(I % 100) = I\n", before="DIM A(100)\n")
    show('string: $S = "abc" + "def"', '$S = "abc" + "def"\n')
    show("string: MID $S, text, 3, 4", 'MID $S, "hello, world", 3, 4\n')
    show("gate written: @G = I", "@G = I\n", write=lambda name, value: None)
    show("gate read: X = @G", "X = @G\n", read=lambda name: 1)
    show("word as a function: X = F(I)", "X = F(I)\n", modules={"F": lambda x: x})
    show("word as a command: F I", "F I\n", modules={"F": lambda x: x})


# -----------------------------------------------------------------------------
# The event loop


async def held(steps, ms=400):
    """How long a program that never rests keeps the loop, each time."""
    vm = mpbasic.Basic("10 X = X + 1\nGOTO 10\n")
    task = asyncio.create_task(mpbasic.run(vm, steps=steps))
    await asyncio.sleep_ms(0)
    worst = total = count = 0
    end = time.ticks_add(time.ticks_ms(), ms)
    while diff(end, time.ticks_ms()) > 0:
        t = us()
        await asyncio.sleep_ms(0)
        d = diff(us(), t)
        total += d
        count += 1
        if d > worst:
            worst = d
    task.cancel()
    try:
        await task
    except asyncio.CancelledError:
        pass
    return total // count, worst


async def late(src, due_us, **options):
    """How late the second write to a gate is, in microseconds."""
    marks = []
    words = options.pop("modules", None)
    vm = mpbasic.Basic(src, write=lambda name, value: marks.append(us()), modules=words)
    await mpbasic.run(vm, **options)
    gaps = [diff(marks[i + 1], marks[i]) - due_us for i in range(len(marks) - 1)]
    return sum(gaps) // len(gaps), max(gaps)


async def loop():
    title("The event loop: how long a busy program holds it (microseconds)")
    print("  %-46s %10s %9s" % ("", "average", "worst"))
    for steps in (10, 50, 200, 1000):
        avg, worst = await held(steps)
        what = "steps=%d%s" % (steps, " (the default)" if steps == 200 else "")
        print("  %-46s %10d %9d" % (what, avg, worst))

    t = us()
    gc.collect()
    print("  %-46s %10d" % ("for comparison, one gc.collect()", diff(us(), t)))

    title("Timing: how late (microseconds)")
    print("  %-46s %10s %9s" % ("", "average", "worst"))
    avg, worst = await late("FOR I = 1 TO 11\n@M = I\nWAIT 0.05\nNEXT\n", 50000)
    print("  %-46s %10d %9d" % ("WAIT 0.05, ten times", avg, worst))

    async def slow():
        await asyncio.sleep_ms(120)

    avg, worst = await late("@M = 0\n@M = 1 AFTER 0.02\nSLOW\n", 20000, modules={"SLOW": slow})
    print("  %-46s %10d %9d" % ("AFTER 0.02 while an async word takes 120 ms", avg, worst))

    title("Async words (500 calls of one that does not wait)")

    async def quick():
        return 17

    turns = [0]

    async def other():
        while True:
            turns[0] += 1
            await asyncio.sleep_ms(0)

    vm = mpbasic.Basic("FOR I = 1 TO 500\nX = QUICK()\nNEXT\n", modules={"QUICK": quick})
    task = asyncio.create_task(other())
    await asyncio.sleep_ms(0)
    turns[0] = 0
    gc.collect()
    a = gc.mem_alloc()
    t0 = us()
    await mpbasic.run(vm)
    dt = diff(us(), t0)
    gc.collect()
    b = gc.mem_alloc()
    task.cancel()
    await asyncio.sleep_ms(0)
    row("each call", dt // 500, "us")
    row("turns another task had meanwhile", turns[0])
    row("heap held when the loop is over", b - a, "bytes")


# -----------------------------------------------------------------------------
# Sockets


async def sockets():
    title("Sockets: 50 exchanges with a server on this machine (microseconds)")
    from mpbasic import net

    port = 18781

    async def serve(reader, writer):
        try:
            writer.write(await reader.readline())
            await writer.drain()
        except OSError:
            pass
        writer.close()
        await writer.wait_closed()

    try:
        server = await asyncio.start_server(serve, "127.0.0.1", port)
    except (OSError, AttributeError) as e:
        print("  not measured: no server can be started here (%r)" % e)
        return

    talk = (
        'FOR I = 1 TO 50\nS = SOCKOPEN("127.0.0.1", %d, 2)\nSOCKWRITE S, "ping\\n"\n'
        '$L = SOCKLINE(S, 2)\nSOCKCLOSE S\nIF $L = "ping" THEN OK = OK + 1\nNEXT\n@OK = OK\n'
    ) % port
    worst = [0]

    async def watch():
        # What another task of the application would see: how long each turn
        # of the loop takes to come round.
        while True:
            t = us()
            await asyncio.sleep_ms(0)
            d = diff(us(), t)
            if d > worst[0]:
                worst[0] = d

    async def exchanges(beside=None):
        answered = []
        words = net.words(["127.0.0.1:%d" % port])
        vm = mpbasic.Basic(talk, modules=words, write=lambda name, value: answered.append(value))
        other = asyncio.create_task(mpbasic.run(mpbasic.Basic(beside))) if beside else None
        watcher = asyncio.create_task(watch())
        await asyncio.sleep_ms(0)
        worst[0] = 0
        t0 = us()
        try:
            await mpbasic.run(vm)
        finally:
            dt = diff(us(), t0)
            held = worst[0]
            for task in (watcher, other):
                if task:
                    task.cancel()
            await asyncio.sleep_ms(0)
            await net.close_all(words)
        return dt // 50, held, answered[0] if answered else 0

    print("  %-34s %10s %11s %9s" % ("", "each takes", "loop held", "answered"))
    try:
        each, held, ok = await exchanges()
        print("  %-34s %10d %11d %9d" % ("open, write, read a line, close", each, held, ok))
        each, held, ok = await exchanges("10 X = X + 1\nGOTO 10\n")
        print("  %-34s %10d %11d %9d" % ("the same, beside a busy program", each, held, ok))

        # Nobody listens on the next port.
        words = net.words(["127.0.0.1:%d" % (port + 1)])
        got = []
        vm = mpbasic.Basic(
            'S = SOCKOPEN("127.0.0.1", %d, 2)\n@S = S\n' % (port + 1),
            modules=words, write=lambda name, value: got.append(value),
        )
        t0 = us()
        await mpbasic.run(vm)
        dt = diff(us(), t0)
        await net.close_all(words)
        print("  %-34s %10d %11s %9s" % ("a refused connection: SOCKOPEN is", dt, "", got[0]))
    finally:
        server.close()
        await server.wait_closed()


# -----------------------------------------------------------------------------
# Does it leak


def left_behind(work):
    # What `work` adds to the heap: the least of three times. A collector that
    # finds on the stack a reference to the last thing dropped keeps it a
    # while longer, as happens on an Xtensa processor, and that is not growth:
    # something that leaks is there every time.
    least = None
    for i in range(3):
        gc.collect()
        a = gc.mem_alloc()
        work()
        gc.collect()
        more = gc.mem_alloc() - a
        if least is None or more < least:
            least = more
    return max(least, 0)


def churn():
    title("Heap after programs come and go (bytes more than before)")
    # Each is dropped with an AFTER still pending.
    src = 'DIM A(20)\nFOR I = 0 TO 20\nA(I) = I * I\n$S = $S + "x"\nNEXT\nX = 1 AFTER 60\n'

    def programs():
        for i in range(1000):
            mpbasic.Basic(src).run(1000)

    programs()
    row("1000 programs loaded, run and dropped", left_behind(programs))

    vm = mpbasic.Basic("10 X = X + 1\n$S = \"n\" + \"m\"\nGOTO 10\n")

    def turns():
        for i in range(1000):
            vm.run(1000)

    turns()
    row("one program, a million statements", left_behind(turns))


def main():
    impl = sys.implementation
    print("mpBASIC on %s" % getattr(impl, "_machine", sys.platform))
    print("MicroPython %s, %s" % (".".join([str(v) for v in impl.version[:3]]), sys.platform))
    gc.collect()
    print("heap: %d bytes in use, %d free" % (gc.mem_alloc(), gc.mem_free()))
    memory()
    stack()
    speed()
    asyncio.run(loop())
    asyncio.run(sockets())
    churn()
    gc.collect()
    print()
    print("heap: %d bytes in use, %d free" % (gc.mem_alloc(), gc.mem_free()))


main()
