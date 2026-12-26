"""Several programs at work for as long as you let them, and what it costs.

    MICROPYPATH=".frozen:." build/unix/micropython tests/soak.py [SECONDS]
    mpremote exec "SECONDS = 3600" run tests/soak.py    on a board, package in /lib

Six things go on at once in one event loop, the way an application would have
them: a program that never rests, one that lives by `WAIT` and `AFTER`, one
that only reacts to events, one that calls async words, one that talks over
TCP to a server on this same machine, and a host that keeps replacing a
program that holds a socket: by stopping it, by cancelling its task, and by
both, in turn.

A line is printed now and then: what each has done since the last one, the
heap in use after a collection, how long the loop was held, and how late
`WAIT` and `AFTER` were. The end says whether memory and sockets are where
they were at the start, which is what a run of days is for.

The run passes, and the script ends with 0, if no program failed, each of the
six did its work, no TCP exchange failed, every socket was given back and the
heap did not grow. The limits are the names in LIMITS below: give another
value the way the time is given on a board, as in
`mpremote exec "SECONDS = 3600; HELD_MAX_US = 50000" run tests/soak.py`.

Collecting the garbage and printing the line hold the loop too, and on a
board for longer than any program does. That is this script's doing, so it is
timed and told apart, not counted as the programs'.

Not part of tests/run.py. It needs sockets; one minute if no time is given.
On a board, do not run it from a folder mounted with mpremote: the times
would be the serial line's, not the board's.
"""

import asyncio
import gc
import sys
import time

import mpbasic
from mpbasic import net

us = time.ticks_us
diff = time.ticks_diff

PORT = 18780
HOSTS = ["127.0.0.1:%d" % PORT]

BUSY = """
DIM A(50)
10 I = I + 1
A(I % 50) = I * 2
$S = "n" + "m"
IF I % 1000 = 0 THEN BEAT 0
GOTO 10
"""

TIMED = """
10 @LAMP = 1
@LAMP = 0 AFTER 0.02
WAIT 0.05
@MARK = 1
BEAT 1
GOTO 10
"""

EVENTS = """
END
WHEN @LEVEL > 50 THEN
    BEAT 2
END
WHEN @LEVEL <= 50 THEN
    BEAT 2
END
"""

WORDS = """
10 X = QUICK()
Y = SLOW(5)
BEAT 3
GOTO 10
"""

TALK = """
10 S = SOCKOPEN("127.0.0.1", %d, 2)
IF S = 0 THEN GOTO 90
SOCKWRITE S, "ping ", N, "\\n"
$L = SOCKLINE(S, 2)
SOCKCLOSE S
STR $N, 10, N
IF $L <> "ping " + $N THEN GOTO 90
N = N + 1
BEAT 4
WAIT 0.05
GOTO 10
90 BEAT 5
WAIT 0.2
GOTO 10
""" % PORT

# Opens a socket and never closes it: the host does, when it replaces it.
# One that could not open it is a TCP failure, not a program that was replaced.
HOLDS = """
S = SOCKOPEN("127.0.0.1", %d, 2)
IF S = 0 THEN BEAT 5 ELSE BEAT 6
Y = SLOW(2000)
""" % PORT

NAMES = ("busy(k)", "timed", "events", "words", "talks", "t.fail", "replaced")

# What a run may show and still pass. None: not looked at, because it is the
# board's to say (a loop held for 80 ms is a fault on one and a fact on another).
LIMITS = {
    "TCP_FAILED_MAX": 0,        # exchanges with the server that failed
    "HEAP_GROWTH_MAX": 4096,    # bytes: the second half of the run against the first
    "HELD_MAX_US": None,        # the longest the event loop was held
    "LATE_MAX_US": None,        # how late a WAIT or an AFTER was at most
}


def limit(name):
    return globals().get(name, LIMITS[name])


def verdict(s, heaps, worst, sockets_before, sockets_after):
    """Why the run did not pass: a list, empty if it did."""
    why = list(s.errors)
    idle = [NAMES[i] for i in range(len(NAMES)) if NAMES[i] != "t.fail" and s.beats[i] == 0]
    if idle:
        why.append("did nothing: %s" % ", ".join(idle))
    failed = s.beats[NAMES.index("t.fail")]
    if failed > limit("TCP_FAILED_MAX"):
        why.append("%d TCP exchanges failed" % failed)
    if sockets_after != sockets_before:
        held = [n for n in sockets_before[1] if n not in sockets_after[1]]
        why.append("%d sockets free before, %d after%s" % (
            sockets_before[0], sockets_after[0], held and ", these were not given back: %s" % held or ""))
    # The least of each half: what is in use moves with what the programs are
    # doing when it is looked at, and a leak lifts the floor.
    settled = heaps[1:] or heaps
    half = len(settled) // 2
    growth = min(settled[half:]) - min(settled[:half] or settled)
    if growth > limit("HEAP_GROWTH_MAX"):
        why.append("the heap grew by %d bytes" % growth)
    if limit("HELD_MAX_US") is not None and worst[0] > limit("HELD_MAX_US"):
        why.append("the loop was held for %d us" % worst[0])
    if limit("LATE_MAX_US") is not None and max(worst[1:]) > limit("LATE_MAX_US"):
        why.append("a WAIT or an AFTER was %d us late" % max(worst[1:]))
    return why


def free_sockets(most=64):
    """The sockets that can still be made, found by making them: how many, and
    the number the system gives each.

    A board has few, and one that was not given back is one less. A computer
    has more than are made here, so the count says nothing there: but each new
    socket takes the lowest number that is free, and one that is still held
    leaves its number out.
    """
    import socket

    made = []
    try:
        while len(made) < most:
            made.append(socket.socket())
    except OSError:
        pass
    numbers = []
    for s in made:
        try:
            numbers.append(s.fileno())
        except (AttributeError, OSError):
            pass
        s.close()
    return len(made), tuple(numbers)


class Soak:
    def __init__(self):
        self.beats = [0] * len(NAMES)
        self.errors = []
        self.held = 0  # the longest the loop was held, in microseconds
        self.late_wait = 0
        self.late_after = 0
        self.lamp = None
        self.mark = None
        self.level = 0
        self.over = False

    def beat(self, n):
        self.beats[int(n)] += 1

    async def quick(self):
        return 17

    async def slow(self, ms):
        await asyncio.sleep_ms(int(ms))
        return ms

    def write(self, name, value):
        now = us()
        if name == "LAMP":
            if value:
                self.lamp = now
            elif self.lamp is not None:
                self.late_after = max(self.late_after, diff(now, self.lamp) - 20000)
        elif name == "MARK":
            if self.mark is not None:
                self.late_wait = max(self.late_wait, diff(now, self.mark) - 50000)
            self.mark = now

    def words(self):
        return {"BEAT": self.beat, "QUICK": self.quick, "SLOW": self.slow}

    async def run(self, vm, src, poll_ms=100):
        # A program that should never end: if it does, that is to be known.
        try:
            await mpbasic.run(vm, poll_ms=poll_ms)
            self.errors.append("a program ended: %r" % src[:30])
        except mpbasic.BasicError as e:
            self.errors.append("%s at line %s" % (e.args[0], e.args[1]))

    async def program(self, src, **options):
        await self.run(mpbasic.Basic(src, **options), src)

    async def events(self):
        # The program runs in a task of its own, watched like the others: one
        # that fails must not go unnoticed behind the events it has counted.
        vm = mpbasic.Basic(EVENTS, modules=self.words())
        task = asyncio.create_task(self.run(vm, EVENTS, poll_ms=10))
        try:
            while True:
                self.level = 90 - self.level
                vm.update("LEVEL", self.level)
                await asyncio.sleep_ms(25)
        finally:
            task.cancel()

    async def replace(self):
        # What the documentation says to do when a program gives way to another.
        # `over` ends it: cancelled while it awaits the program it has just
        # cancelled, this task can not tell whose cancellation it is given.
        n = 0
        while not self.over:
            sockets = net.words(HOSTS, max_sockets=1)
            vm = mpbasic.Basic(HOLDS, modules=[self.words(), sockets])
            task = asyncio.create_task(mpbasic.run(vm))
            try:
                # Once it holds its socket, however long connecting takes.
                seen = self.beats[6]
                for i in range(400):
                    if self.beats[6] != seen:
                        break
                    await asyncio.sleep_ms(5)
                await asyncio.sleep_ms(20)
                n += 1
                if n % 3 != 1:
                    vm.stop()
                if n % 3 != 2:
                    task.cancel()
                try:
                    await task
                except asyncio.CancelledError:
                    pass
            except mpbasic.BasicError as e:
                self.errors.append("%s at line %s" % (e.args[0], e.args[1]))
            finally:
                # Also when this task is itself cancelled, at the end: what a
                # program left is closed when its task is over, not before.
                task.cancel()
                try:
                    await task
                except (asyncio.CancelledError, mpbasic.BasicError):
                    pass
                await net.close_all(sockets)
            await asyncio.sleep_ms(50)

    async def watch(self):
        while True:
            await asyncio.sleep_ms(10)
            t = us()
            await asyncio.sleep_ms(0)
            d = diff(us(), t)
            if d > self.held:
                self.held = d


async def serve(reader, writer):
    try:
        line = await reader.readline()
        writer.write(line)
        await writer.drain()
    except OSError:
        pass
    writer.close()
    await writer.wait_closed()


async def main(seconds):
    impl = sys.implementation
    print("mpBASIC soak on %s, MicroPython %s, for %d s" % (
        getattr(impl, "_machine", sys.platform), ".".join([str(v) for v in impl.version[:3]]), seconds))
    # The first lookup of an address makes some systems open something that
    # they then keep (macOS, one descriptor): that is not a socket of ours.
    import socket

    socket.getaddrinfo("127.0.0.1", PORT)
    sockets_before = free_sockets()
    server = await asyncio.start_server(serve, "127.0.0.1", PORT)
    s = Soak()
    talk = net.words(HOSTS, max_sockets=1)
    tasks = [asyncio.create_task(t) for t in (
        s.program(BUSY, modules=s.words()),
        s.program(TIMED, modules=s.words(), write=s.write),
        s.events(),
        s.program(WORDS, modules=s.words()),
        s.program(TALK, modules=[s.words(), talk]),
        s.replace(),
        s.watch(),
    )]

    every = max(5, min(600, seconds // 12))
    print("%7s %9s %8s %8s %8s  %s" % ("seconds", "heap", "held us", "WAIT us", "AFTER us", " ".join(["%8s" % n for n in NAMES])))
    start = time.ticks_ms()
    heaps = []
    last = list(s.beats)
    worst = [0, 0, 0]
    report = [0, 0]  # the longest collection and the longest print
    while True:
        left = seconds * 1000 - diff(time.ticks_ms(), start)
        if left <= 0:
            break
        await asyncio.sleep_ms(min(every * 1000, left))
        # What the programs did, before this report disturbs them.
        measured = (s.held, s.late_wait, s.late_after)
        worst = [max(worst[i], measured[i]) for i in range(3)]
        now = list(s.beats)
        t = us()
        gc.collect()
        report[0] = max(report[0], diff(us(), t))
        heaps.append(gc.mem_alloc())
        t = us()
        print("%7d %9d %8d %8d %8d  %s" % (
            (diff(time.ticks_ms(), start) // 1000, heaps[-1]) + measured
            + (" ".join(["%8d" % (now[i] - last[i]) for i in range(len(now))]),)))
        report[1] = max(report[1], diff(us(), t))
        last = now
        # Let what the report delayed go by, and measure afresh.
        await asyncio.sleep_ms(300)
        s.held = s.late_wait = s.late_after = 0
        s.mark = s.lamp = None

    s.over = True
    for t in tasks:
        t.cancel()
    # A program is over when its task is, and what it left is closed then.
    for t in tasks:
        try:
            await asyncio.wait_for(t, 10)
        except asyncio.CancelledError:
            pass
        except asyncio.TimeoutError:
            s.errors.append("a task was still there 10 s after it was cancelled")
    await net.close_all(talk)
    server.close()
    await server.wait_closed()
    await asyncio.sleep_ms(200)
    gc.collect()

    print()
    print("in all: %s" % ", ".join(["%s %d" % (NAMES[i], s.beats[i]) for i in range(len(NAMES))]))
    print("the loop was held for %d us at most; WAIT was %d us late at most, AFTER %d us" % tuple(worst))
    print("(not counted: this report, which took up to %d us to collect and %d us to print)" % tuple(report))
    # The first line is taken while things are still being made.
    settled = heaps[1:] or heaps
    print("heap in use: %d at the first line, then %d to %d, %d at the last" % (
        heaps[0], min(settled), max(settled), heaps[-1]))
    sockets_after = free_sockets()
    print("sockets free: %d before, %d after" % (sockets_before[0], sockets_after[0]))
    print("errors: %s" % (s.errors or "none"))
    why = verdict(s, heaps, worst, sockets_before, sockets_after)
    print("result: %s" % ("FAILED: " + "; ".join([str(w) for w in why]) if why else "passed"))
    return not why


_argv = getattr(sys, "argv", [])
if not asyncio.run(main(int(_argv[1]) if len(_argv) > 1 else globals().get("SECONDS", 60))):
    sys.exit(1)
