"""Run the mpBASIC tests.

    tools/test.sh                    on this computer (MicroPython unix port)
    mpremote mount . run tests/run.py    on a board, against the native module

Every function called test_* in the modules below is a test. One that is a
coroutine runs under asyncio.

With `gc` after the name of this file (on a board: `exec "GC = 1"` before
`run`), the programs that the tests run to their end have the garbage
collector called at every allocation they make:

    MICROPYPATH=".frozen:." build/unix/micropython tests/run.py gc

The collector takes for a reference only what points to the start of a block
of memory. A string that the interpreter holds by a pointer into its middle is
given back while in use, and what is made of it afterwards is wrong: once in
weeks, when a collection happens to fall right there, or at once when one
falls everywhere. tools/check.sh runs the tests both ways.
"""

import gc
import sys

if "tests" not in sys.path:
    sys.path.insert(0, "tests")

MODULES = ["test_language", "test_host", "test_robust", "test_modules", "test_docs", "test_docs_python"]


def main():
    import asyncio

    if "gc" in getattr(sys, "argv", [])[1:] or globals().get("GC"):
        if not hasattr(gc, "threshold"):
            print("this MicroPython has no gc.threshold(): the collector can not be called at every allocation")
            return False
        import helpers

        helpers.COLLECT_ALWAYS = True
        print("with the garbage collector called at every allocation of a program")

    passed = 0
    failed = []
    for name in MODULES:
        mod = __import__(name)
        for attr in sorted(dir(mod)):
            if not attr.startswith("test_"):
                continue
            try:
                r = getattr(mod, attr)()
                if hasattr(r, "send"):
                    asyncio.run(r)
                passed += 1
            except Exception as e:
                failed.append("%s.%s" % (name, attr))
                print("FAIL %s.%s" % (name, attr))
                sys.print_exception(e)
    print("%d passed, %d failed" % (passed, len(failed)))
    for f in failed:
        print("  failed:", f)
    return not failed


if not main():
    sys.exit(1)
