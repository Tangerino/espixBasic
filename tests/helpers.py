"""What the tests share."""

import gc

import mpbasic

# With this set, the programs that out_of() runs have the garbage collector
# called at every allocation they make: tests/run.py tells when and why.
COLLECT_ALWAYS = False


def out_of(src, **options):
    """Run a program to its end and return what it printed."""
    buf = []
    vm = mpbasic.Basic(src, out=buf.append, **options)
    usual = gc.threshold() if COLLECT_ALWAYS else None
    if COLLECT_ALWAYS:
        gc.threshold(0)
    try:
        # A test program is short: one that is still running after this many
        # statements is in a loop, and must fail instead of hanging the tests.
        for _ in range(200):
            r = vm.run(1000)
            if r != 0:
                break
        else:
            raise AssertionError("program does not end: %r" % src)
        mpbasic.run_sync(vm, poll_ms=5)
    finally:
        if COLLECT_ALWAYS:
            gc.threshold(usual)
    return "".join(buf)


def error_of(src, **options):
    """Run a program that must fail: the (message, line) of its BasicError."""
    try:
        out_of(src, **options)
    except mpbasic.BasicError as e:
        return e.args[0], e.args[1]
    raise AssertionError("no error: %r" % src)


def eq(got, want):
    if got != want:
        raise AssertionError("got %r, want %r" % (got, want))


def check_table(table, **options):
    """Each entry is (program, what it must print)."""
    for src, want in table:
        got = out_of(src, **options)
        if got != want:
            raise AssertionError("%r printed %r, want %r" % (src, got, want))


def check_errors(table, **options):
    """Each entry is (program, message, line)."""
    for src, msg, line in table:
        got = error_of(src, **options)
        if got != (msg, line):
            raise AssertionError("%r failed with %r, want %r" % (src, got, (msg, line)))
