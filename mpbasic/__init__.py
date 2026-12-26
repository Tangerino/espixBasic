"""mpBASIC - a small, sandboxed BASIC interpreter for MicroPython.

Let people run their own programs on your device without giving them Python::

    import asyncio, mpbasic
    from mpbasic import gpio

    vm = mpbasic.Basic(
        'FOR I = 1 TO 10\\n PINTOGGLE 2\\n WAIT 0.5\\nNEXT\\n',
        modules=gpio.words(pins=[2]),
    )
    asyncio.run(mpbasic.run(vm))

A program can only use the BASIC language itself plus what is handed to it:
*gates* (the ``@NAME`` variables, backed by the ``read`` and ``write``
callbacks) and *words* (extra commands and functions, which are plain Python
callables grouped in dicts). See docs/ in the repository.
"""

import sys
import time


def _interpreter():
    # The interpreter is a native module next to this file. Native code is
    # made for one kind of processor, and the package may hold it for several
    # (_core_xtensawin.mpy, _core_rv32imc.mpy...): take the one for this.
    kinds = (
        None, "x86", "x64", "armv6", "armv6m", "armv7m", "armv7em", "armv7emsp", "armv7emdp",
        "xtensa", "xtensawin", "rv32imc", "rv64imc",
    )
    try:
        kind = kinds[(sys.implementation._mpy >> 10) & 0x0F]
        if kind is None:
            raise ImportError("this MicroPython loads no native modules")
        return __import__("_core_" + kind, globals(), None, True, 1)
    except (ImportError, AttributeError, IndexError) as missing:
        try:
            # The interpreter compiled into the firmware.
            import _mpbasic

            return _mpbasic
        except ImportError:
            # Neither: say that the native module is what is missing.
            raise missing


_core = _interpreter()
Basic = _core.Basic
BasicError = _core.BasicError
READY = _core.READY
WAITING = _core.WAITING
AWAITING = _core.AWAITING
IDLE = _core.IDLE
STOPPED = _core.STOPPED
del _core

__version__ = "0.1.0"


def load(path, **options):
    """Make an interpreter for the program in a file.

    ``options`` are the keyword arguments of ``Basic``.
    """
    with open(path) as f:
        return Basic(f.read(), **options)


def _whole(data, n):
    # How many of the first `n` bytes of `data` can be taken as text without
    # cutting a UTF-8 character in two: `n`, or up to three less.
    i = n
    while i > 0 and n - i < 4:
        i -= 1
        c = data[i]
        if c & 0xC0 != 0x80:
            # Not a byte from inside a character: if it starts one, is all
            # of it there?
            if 0xC0 <= c < 0xF8 and n - i < (2 if c < 0xE0 else 3 if c < 0xF0 else 4):
                return i
            break
    return n


_PENDING = object()  # what an async word has given, while it has given nothing


def _left(clock, poll_ms):
    # Milliseconds until the gates are due to be read again: 0 if they are.
    left = poll_ms - time.ticks_diff(time.ticks_ms(), clock[0])
    return left if left > 0 else 0


def _poll(vm, clock, poll_ms):
    # Read the gates of the WHEN lines if `poll_ms` have gone by since the
    # last time, and say how long it is until the next. By the clock, not by
    # what the program is doing: a WHEN line that is woken again each time it
    # ends, a WAIT or a word that takes long would otherwise leave no moment
    # to look at the gates of the other lines.
    left = _left(clock, poll_ms)
    if left <= 0:
        clock[0] = time.ticks_ms()
        vm.poll()
        left = poll_ms
    return left


async def _plain(aw):
    # An awaitable that is not a coroutine, as one that can be stepped.
    return await aw


def _word(vm, aw, got, told, done):
    # An async word, in a task of its own, stepped from here.
    #
    # In a task of its own: awaited inside the task of run(), a cancellation
    # of that task went straight into the word, and run() heard of it only
    # when the word was done with it. Nobody could tell that the word had been
    # cancelled already, and one that was cleaning up after the first
    # cancellation was sent a second. This way the task of run() is told
    # first, and is the only one that ever cancels the word.
    #
    # Stepped from here: the word is its own task now, and what ends the
    # program reaches it a turn of the event loop later. A word that was just
    # called would begin in that turn, and one whose wait was over would go on
    # to what it does next. So before each of its steps, the first too, the
    # program is looked at: if it is no longer waiting for the word, the word
    # is told so there and then, where it would have gone on.
    import asyncio

    got.append(_PENDING)  # the word has begun: from here on its end is waited for
    cancel = None  # a cancellation on its way to the word
    try:
        while True:
            if cancel is None and not told and vm.state() != AWAITING:
                told.append(1)
                cancel = asyncio.CancelledError()
            try:
                if cancel is None:
                    step = aw.send(None)
                else:
                    e, cancel = cancel, None
                    step = aw.throw(e)
            except StopIteration as e:
                r = e.value
                break
            try:
                yield step
            except asyncio.CancelledError as e:
                # From run(), which says so in `told` before it cancels, and
                # does it once. Or from inside the word: asyncio.wait_for()
                # cancels the task that waits to tell it that the wait is
                # over, and what it has to say travels in the exception. That
                # one is the word's own business, and is passed on as it is;
                # a program that is stopped is seen at the word's next step.
                cancel = e
    except (Exception, asyncio.CancelledError) as e:
        r = e
    got[0] = r
    done.set()


async def _watch(vm, done, why, clock, poll_ms):
    # Runs while an async word is awaited. The program stands still meanwhile,
    # but what it scheduled with AFTER does not, the gates of its WHEN lines
    # are still read, and a program that is stopped must not wait for the word
    # to finish: `why` then says what happened, and the runner is woken.
    import asyncio

    try:
        while True:
            ms = vm.tick()
            left = _poll(vm, clock, poll_ms)
            if vm.state() != AWAITING:
                why.append(None)
                break
            await asyncio.sleep_ms(left if ms is None or ms > left else ms)
    except Exception as e:
        # An AFTER assignment or the reading of a gate failed, and that has
        # stopped the program.
        why.append(e)
    done.set()


async def _await_word(vm, aw, event, clock, poll_ms):
    """What an async word gives, or the exception it raised.

    The program stands still meanwhile, but what it scheduled with ``AFTER``
    does not, and the gates of its ``WHEN`` lines are read every ``poll_ms``.

    If the program is over before the word is (stopped, failed, or the task
    cancelled) the word is cancelled: once, whatever ended the program and
    however many times the task is cancelled, and this returns only when the
    word has finished what it does about it. So a word that awaits in a
    ``finally`` is not cut short there, and nothing finds it half done. Once
    the program is stopped the word takes no further step but those.
    """
    import asyncio

    got = []  # nothing: the word has not begun; else what it gave, or _PENDING
    told = []  # not empty: the word has been told that the program is over
    why = []  # filled by the watch: None, or the error that stopped the program
    done = event()
    if not (hasattr(aw, "send") and hasattr(aw, "throw")):
        aw = _plain(aw)
    word = asyncio.create_task(_word(vm, aw, got, told, done))
    watch = cancelled = None
    try:
        # A word whose answer is at hand gives it in its first turn, and
        # needs no watch. Either way the other tasks get a turn here: a
        # program that calls such words in a loop does not hold the loop.
        await asyncio.sleep_ms(0)
        if not got or got[0] is _PENDING:
            watch = asyncio.create_task(_watch(vm, done, why, clock, poll_ms))
            await done.wait()
    except asyncio.CancelledError as e:
        # The task of run() was cancelled. The program is over from this
        # moment, whatever the word does about its own cancellation.
        cancelled = e
        vm.stop()
    if watch:
        watch.cancel()
    if not got or got[0] is _PENDING:
        # The program is over and the word is not. A word that has not begun
        # never does; one that has is told here, unless it was told already
        # when it came to its next step.
        if not told:
            told.append(1)
            word.cancel()
        while got and got[0] is _PENDING:
            done.clear()
            try:
                await done.wait()
            except asyncio.CancelledError as e:
                # Cancelled (again) while the word finishes: it has been told.
                cancelled = e
    if cancelled:
        raise cancelled
    if why and why[0] is not None:
        raise why[0]
    r = got[0] if got else None
    if not told and isinstance(r, asyncio.CancelledError):
        # A cancellation of the word's own making, that nobody here asked
        # for: it ends the program as a cancellation of the task does.
        raise r
    return r


async def run(vm, steps=200, poll_ms=100):
    """Run a program as an asyncio task, until it ends.

    The program never holds the event loop for more than ``steps`` statements,
    nor past an async word. ``WAIT``, ``AFTER`` timers and async words are
    awaited here, so other tasks run meanwhile. An ``AFTER`` assignment is made
    when it is due even if the program is then waiting for an async word.

    The gates that ``WHEN`` lines name are read every ``poll_ms`` milliseconds,
    with the ``read`` callback, whatever the program is doing: running,
    waiting, or awaiting a word. A host that reports changes itself, with
    ``Basic.update()``, is not kept waiting for that.

    A program with ``WHEN`` lines ends only with ``EXIT`` or ``Basic.stop()``.
    After ``Basic.stop()`` the program does nothing more, and this returns
    within ``poll_ms``: a ``WAIT`` is cut short and an async word is cancelled
    where it stands, having taken no further step. Cancelling the task ends the
    program and that word at the task's next turn in the event loop. Either
    way, and with both, the word is cancelled once, and this returns or raises
    only when the word has finished what it does about it: so a word may await
    in a ``finally``, and one that catches the cancellation changes nothing
    for the program, which is over. Raises ``BasicError`` if the program fails.
    """
    import asyncio

    # asyncio loads this the first time it is asked for, which takes
    # milliseconds on a board: now, and not at the first async word of a
    # program, which would be held up for as long.
    event = asyncio.Event
    clock = [time.ticks_ms()]  # when the gates were last read
    try:
        while True:
            r = vm.run(steps)
            if r is None:
                if vm.state() == STOPPED:
                    return
                await asyncio.sleep_ms(_left(clock, poll_ms))
            elif isinstance(r, int):
                if r:
                    # Never past the next reading of the gates, which is never
                    # more than poll_ms away: the program may be stopped.
                    left = _left(clock, poll_ms)
                    if r > left:
                        r = left
                await asyncio.sleep_ms(r)
            else:
                # An async word: await it for the program, which may have been
                # stopped by the time the word is over.
                r = await _await_word(vm, r, event, clock, poll_ms)
                if vm.state() == AWAITING:
                    vm.resume(r)
            _poll(vm, clock, poll_ms)
    except asyncio.CancelledError:
        vm.stop()
        raise


def run_sync(vm, steps=1000, poll_ms=100):
    """Run a program until it ends, blocking the caller.

    For scripts and the REPL, where there is no event loop. Async words cannot
    be used: a program that calls one fails with ``BasicError``. The gates of
    the ``WHEN`` lines are read every ``poll_ms``, as ``run()`` does.
    """
    clock = [time.ticks_ms()]
    while True:
        r = vm.run(steps)
        if r is None:
            if vm.state() == STOPPED:
                return
            time.sleep_ms(_left(clock, poll_ms))
        elif isinstance(r, int):
            if r:
                # Never past the next reading of the gates.
                left = _left(clock, poll_ms)
                if r > left:
                    r = left
            time.sleep_ms(r)
        else:
            if hasattr(r, "close"):
                r.close()
            vm.resume(RuntimeError("async word needs mpbasic.run()"))
        _poll(vm, clock, poll_ms)
