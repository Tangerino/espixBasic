"""The program and its host: gates, WHEN lines, timers, words and the API."""

import asyncio
import time

import mpbasic
from helpers import out_of, error_of, eq

KEYWORDS = (
    "abs after and clock cos day decimalpoint dim else elseif end endif exit exitfor floor for "
    "gosub goto hour if input lcase ln log max mid min minute month next noafter not notrace or "
    "pop print push readgate rem resetbit return second setbit sin sqrt step str strcat strcmp "
    "strcpy strlen then to togglebit traceall ubound ucase val wait when xor year"
).split()


class Plant:
    """Gates kept in a dict, with a record of what the program wrote."""

    def __init__(self, **values):
        self.values = values
        self.written = []

    def read(self, name):
        return self.values[name]

    def write(self, name, value):
        self.values[name] = value
        self.written.append((name, value))


def make(src, plant=None, **options):
    """An interpreter whose output is collected in the list it returns."""
    out = []
    if plant:
        options["read"] = plant.read
        options["write"] = plant.write
    return mpbasic.Basic(src, out=out.append, **options), out


def test_keywords():
    # Every keyword is found, in any case, and none can be taken by a word.
    eq(len(KEYWORDS), 62)
    for kw in KEYWORDS:
        for name in (kw, kw.upper()):
            try:
                mpbasic.Basic("", modules={name: len})
                raise AssertionError("%s is not a keyword" % name)
            except ValueError:
                pass
    for name in ("ab", "abss", "yea", "years", "a", "zz", "forx", "en"):
        mpbasic.Basic("", modules={name: len})


def test_gates():
    p = Plant(IN=21, NAME="pump")
    eq(out_of('@OUT = @IN * 2\nPRINT @OUT, " ", @in, " ", @NAME', read=p.read, write=p.write), "42 21 pump")
    eq(p.written, [("OUT", 42)])
    p = Plant()
    out_of('STRCPY @MSG, "v", 1\n@F = 2.5\nSETBIT @BITS, 2', read=lambda n: p.values.get(n, 0), write=p.write)
    eq(p.written, [("MSG", "v1"), ("F", 2.5), ("BITS", 4)])
    # Without a read callback a gate is what was last written or updated.
    w = []
    eq(out_of("@A = 5\nPRINT @A + 1", write=lambda n, v: w.append((n, v))), "6")
    eq(w, [("A", 5)])
    eq(out_of("PRINT @A"), "0")
    eq(error_of("X = 1\n@A = 5"), ("Gates are read only", 2))
    eq(error_of("PRINT @A", read=lambda n: [1]), ("Value from Python is not a number or a string of up to 255 bytes", 1))
    # None and booleans from Python are numbers; bytes are text.
    eq(out_of("PRINT @A, @B, @C, @D", read={"A": None, "B": True, "C": False, "D": b"x\xffy"}.get), "010x?y")


def test_unicode_names():
    seen = []

    def read(name):
        seen.append(name)
        return 7

    # The host gets the name of a gate in upper case.
    eq(out_of("PRINT @nível, @Nível", read=read), "77")
    eq(seen, ["NÍVEL", "NÍVEL"])
    vm, out = make('Ação = 1\nEND\nWHEN @Pressão > 1 THEN\nPRINT "alta"\nEND\n')
    vm.run()
    eq(vm.gates(), ["PRESSÃO"])
    eq(vm.update("pressão", 2), True)
    vm.run()
    eq(out, ["alta"])
    eq(vm.get("@PRESSÃO"), 2)
    eq(vm.get("ação"), 1)
    eq(vm.vars(), {"AÇÃO": 1, "@PRESSÃO": 2})
    eq(out_of("PRINT ligação, LIGAÇÃO(), 温(2)", modules={"Ligação": lambda: 1, "温": lambda x: x * 2}), "114")
    # Bytes from Python are text: what is not UTF-8 in them shows as "?".
    eq(out_of("PRINT @A", read=lambda n: b"\xc3\xa7\xff\xe6\x97"), "ç???")
    eq(out_of("PRINT @A", read=lambda n: "日本"), "日本")


def test_gate_callback_error():
    def read(name):
        raise OSError(5)

    vm, out = make("X = 1\nY = @SENSOR\n", read=read)
    try:
        vm.run()
        raise AssertionError("no error")
    except mpbasic.BasicError as e:
        eq(e.args[1], 2)
        assert isinstance(e.args[2], OSError), e.args
        assert "5" in e.args[0], e.args
    eq(vm.state(), mpbasic.STOPPED)


def test_readgate_and_names():
    p = Plant(A=1, B=2)
    vm, out = make("READGATE @A\nX = @B\n", p)
    eq(sorted(vm.gates()), ["A", "B"])
    vm.run()
    eq(vm.get("@A"), 1)
    eq(vm.get("x"), 2)


def test_when_update():
    vm, out = make('N = 0\nEND\nWHEN @T > 30 THEN\nN = N + 1\nPRINT "hot ", @T, ";"\nEND\n')
    eq(vm.run(), None)
    eq(vm.state(), mpbasic.IDLE)
    eq(vm.update("T", 35), True)
    eq(vm.run(), None)
    eq(out, ["hot 35;"])
    # The same value again is not a change.
    eq(vm.update("T", 35), False)
    eq(vm.run(), None)
    eq(len(out), 1)
    # A change that leaves the condition false runs the line, not what follows.
    eq(vm.update("T", 20), True)
    vm.run()
    eq(len(out), 1)
    eq(vm.update("t", 31), True)
    vm.run()
    eq(out, ["hot 35;", "hot 31;"])
    eq(vm.get("N"), 2)
    eq(vm.update("OTHER", 1), False)
    eq(vm.state(), mpbasic.IDLE)
    vm.stop()
    eq(vm.update("T", 99), False)


def test_when_first_value():
    # The first value a gate gets counts as a change, whatever it is.
    vm, out = make('END\nWHEN @A = 0 THEN\nPRINT "zero"\nEND\n')
    vm.run()
    eq(vm.update("A", 0), True)
    vm.run()
    eq(out, ["zero"])


def test_when_reached_by_the_program():
    # A WHEN line runs when it is woken, and only then. The flow of the
    # program that reaches one ends there, as at END: a program made of WHEN
    # lines alone does not run the first of them twice when it starts.
    p = Plant(MOISTURE=20)
    vm, out = make('WHEN @MOISTURE < 30 THEN\nPRINT "water;"\nEND\n', p)
    eq(vm.run(), None)
    eq((out, vm.state()), ([], mpbasic.IDLE))
    eq(vm.poll(), True)
    vm.run()
    eq(out, ["water;"])
    eq(vm.poll(), False)
    vm.run()
    eq(out, ["water;"])

    # What comes before the first WHEN is the main program, with END or not,
    # and the statements of a WHEN line end at the next one too.
    vm, out = make('PRINT "main;"\nWHEN @A > 1 THEN\nPRINT "a;"\nWHEN @B > 1 THEN\nPRINT "b;"\nEND\n')
    vm.run()
    eq(out, ["main;"])
    vm.update("A", 5)
    vm.run()
    eq(out, ["main;", "a;"])
    vm.update("B", 5)
    vm.run()
    eq(out, ["main;", "a;", "b;"])

    # Jumping to a WHEN line is reaching it.
    vm, out = make('GOTO 10\nPRINT "skipped"\n10 WHEN @A > 1 THEN\nPRINT "a;"\nEND\n')
    vm.run()
    eq((out, vm.state()), ([], mpbasic.IDLE))
    vm.update("A", 2)
    vm.run()
    eq(out, ["a;"])


def test_when_poll():
    p = Plant(LEVEL=10, DOOR=0)
    vm, out = make(
        'END\n'
        'WHEN @LEVEL > 50 AND @DOOR = 0 THEN\nPRINT "fill;"\nEND\n'
        'WHEN @DOOR THEN\nPRINT "door;"\nEND\n', p)
    vm.run()
    eq(vm.poll(), True)
    vm.run()
    eq(out, [])
    eq(vm.poll(), False)
    p.values["LEVEL"] = 60
    eq(vm.poll(), True)
    vm.run()
    eq(out, ["fill;"])
    p.values["DOOR"] = 1
    eq(vm.poll(), True)
    vm.run()
    eq(out, ["fill;", "door;"])
    eq(vm.poll(), False)


def test_when_chain():
    # What a program writes to a gate wakes the WHEN lines that name it.
    p = Plant(A=0, B=0)
    vm, out = make(
        '@A = 1\nEND\n'
        'WHEN @A = 1 THEN\n@B = 1\nPRINT "a;"\nEND\n'
        'WHEN @B = 1 THEN\nPRINT "b;"\nEND\n', p)
    eq(vm.run(), None)
    eq(out, ["a;", "b;"])
    eq(vm.state(), mpbasic.IDLE)


def test_when_runs_when_idle():
    # A change that arrives while the program runs waits for its END.
    vm, out = make('WAIT 0.02\nPRINT "main;"\nEND\nWHEN @A THEN\nPRINT "when;"\nEND\n')
    assert vm.run() > 0
    eq(vm.update("A", 1), True)
    time.sleep_ms(30)
    eq(vm.run(), None)
    eq(out, ["main;", "when;"])


def test_when_with_goto_and_gosub():
    vm, out = make(
        'END\n'
        'WHEN @A THEN GOSUB 100\nEND\n'
        '100 PRINT "sub;"\nRETURN\n')
    vm.run()
    vm.update("A", 1)
    vm.run()
    eq(out, ["sub;"])


def test_program_without_when_ends():
    vm, out = make("X = 1\nEND\n")
    vm.run()
    eq(vm.state(), mpbasic.STOPPED)
    vm, out = make("END\nWHEN @A THEN\nEXIT\n")
    vm.run()
    eq(vm.state(), mpbasic.IDLE)
    vm.update("A", 1)
    vm.run()
    eq(vm.state(), mpbasic.STOPPED)


def test_poll_callback_error():
    # A gate that can not be read stops the program, in poll() as in run().
    def read(name):
        raise OSError("sensor gone")

    vm, out = make('X = 1\nEND\nWHEN @A THEN\nPRINT 1\nEND\n', read=read)
    vm.run()
    eq(vm.state(), mpbasic.IDLE)
    try:
        vm.poll()
        raise AssertionError("no error")
    except mpbasic.BasicError as e:
        eq(e.args[0], "sensor gone")
        assert isinstance(e.args[2], OSError), e.args
    eq(vm.state(), mpbasic.STOPPED)
    eq(vm.poll(), False)
    # The same for a value the language does not have.
    vm, out = make('END\nWHEN @A THEN\nPRINT 1\nEND\n', read=lambda name: {})
    vm.run()
    try:
        vm.poll()
        raise AssertionError("no error")
    except mpbasic.BasicError as e:
        eq(e.args[0], "Value from Python is not a number or a string of up to 255 bytes")
    eq(vm.state(), mpbasic.STOPPED)
    # And the runners report it as any other failure of the program.
    vm, out = make('END\nWHEN @A THEN\nPRINT 1\nEND\n', read=read)
    try:
        mpbasic.run_sync(vm, poll_ms=1)
        raise AssertionError("no error")
    except mpbasic.BasicError as e:
        eq(e.args[0], "sensor gone")


def test_when_sees_state():
    # WHEN lines look at what the gates are when they run, not at each value
    # the gates went through: two changes before a run() are one change.
    src = 'END\nWHEN @LEVEL > 90 THEN\nPRINT "over ", @LEVEL, ";"\nEND\n'
    vm, out = make(src)
    vm.run()
    vm.update("LEVEL", 95)
    vm.update("LEVEL", 80)
    vm.run()
    eq(out, [])
    # A host for which every value matters runs the program for each one:
    # update() says when there is something to run.
    vm, out = make(src)
    vm.run()
    for level in (50, 95, 80, 99, 99):
        if vm.update("LEVEL", level):
            vm.run()
    eq(out, ["over 95;", "over 99;"])
    # While the lines of a WHEN run, a change of its gate is kept for later:
    # the line runs again when they are done, with the value of that moment.
    vm, out = make('END\nWHEN @LEVEL > 90 THEN\nPRINT "over ", @LEVEL, ";"\nWAIT 0.01\nEND\n')
    vm.run()
    vm.update("LEVEL", 95)
    vm.run()
    eq(vm.state(), mpbasic.WAITING)
    vm.update("LEVEL", 97)
    vm.update("LEVEL", 96)
    time.sleep_ms(15)
    vm.run()
    time.sleep_ms(15)
    vm.run()
    eq(out, ["over 95;", "over 96;"])
    vm.stop()


def test_tick():
    p = Plant(OUT=0)
    vm, out = make("@OUT = 1 AFTER 0.02\nX = 7 AFTER 0.05\nEND\n", p)
    eq(vm.tick(), None)
    vm.run()
    ms = vm.tick()
    assert 0 < ms <= 20, ms
    eq(p.written, [])
    time.sleep_ms(25)
    ms = vm.tick()
    assert 0 < ms <= 30, ms
    eq(p.written, [("OUT", 1)])
    eq(vm.get("X"), 0)
    time.sleep_ms(30)
    eq(vm.tick(), None)
    eq(vm.get("X"), 7)
    # A write that fails stops the program, as it does in run().
    def write(name, value):
        raise OSError("valve stuck")

    vm, out = make("@OUT = 1 AFTER 0.001\nEND\n", write=write)
    vm.run()
    time.sleep_ms(5)
    try:
        vm.tick()
        raise AssertionError("no error")
    except mpbasic.BasicError as e:
        eq(e.args[0], "valve stuck")
    eq(vm.state(), mpbasic.STOPPED)
    eq(vm.tick(), None)
    # Not from inside the program.
    box = []

    def word():
        try:
            vm2.tick()
        except RuntimeError as e:
            box.append(str(e))

    vm2 = mpbasic.Basic("W\n", modules={"W": word})
    vm2.run()
    eq(box, ["program is already running"])


def test_after():
    p = Plant(OUT=0)
    vm, out = make("@OUT = 1 AFTER 0.04\nX = 7 AFTER 0.02\nPRINT \"set;\"\nEND\n", p)
    ms = vm.run()
    assert 0 < ms <= 20, ms
    eq(vm.state(), mpbasic.IDLE)
    eq(p.written, [])
    eq(vm.get("X"), 0)
    mpbasic.run_sync(vm, poll_ms=5)
    eq(p.written, [("OUT", 1)])
    eq(vm.get("X"), 7)
    eq(vm.state(), mpbasic.STOPPED)


def test_after_restart_and_cancel():
    vm, out = make("X = 1 AFTER 10\nX = 2 AFTER 0.02\nY = 5 AFTER 0.02\nNOAFTER Y\nEND\n")
    mpbasic.run_sync(vm, poll_ms=5)
    eq(vm.get("X"), 2)
    eq(vm.get("Y"), 0)
    eq(error_of("".join(["V%d = 1 AFTER 10\n" % i for i in range(9)])), ("Too many AFTER timers", 9))
    eq(error_of('$A = "x" AFTER 1'), ("Syntax error (AFTER)", 1))


def test_after_wakes_when():
    p = Plant(LAMP=0)
    vm, out = make(
        '@LAMP = 1\n@LAMP = 0 AFTER 0.03\nEND\n'
        'WHEN @LAMP = 0 THEN\nPRINT "off;"\nEXIT\n', p)
    t0 = time.ticks_ms()
    mpbasic.run_sync(vm, poll_ms=5)
    assert time.ticks_diff(time.ticks_ms(), t0) >= 25
    eq(out, ["off;"])
    eq(p.written, [("LAMP", 1), ("LAMP", 0)])


def test_words():
    calls = []

    def say(*args):
        calls.append(args)

    words = {
        "DBL": lambda v: v * 2,
        "SAY": say,
        "ADD": lambda a, b: a + b,
        "NAME": lambda: "pump",
        "ANSWER": lambda: 42,
        "JOIN": lambda *a: "-".join([str(x) for x in a]),
    }
    eq(out_of("X = DBL(21)\nPRINT X", modules=words), "42")
    eq(out_of("PRINT DBL(2) + DBL(DBL(1.5)) * 2", modules=words), "16")
    eq(out_of("PRINT ADD(1, ADD(2, 3)), ANSWER, ANSWER(), (ANSWER) + 1", modules=words), "6424243")
    eq(out_of('$A = NAME + "!"\nPRINT $A, NAME(), dbl(1)', modules=words), "pump!pump2")
    eq(out_of('$A = JOIN("a", 1, 2.5); "."\nPRINT $A', modules=words), "a-1-2.5.")
    out_of('SAY\nSAY 1\nSAY "a", 2 + 3, (1 + 1) * 2\nsay -1', modules=words)
    eq(calls, [(), (1,), ("a", 5, 4), (-1,)])
    # As a statement a word leaves its result in RESULT or $RESULT.
    eq(out_of('ADD 2, 3\nPRINT RESULT\nNAME\nPRINT $RESULT\nSAY\nPRINT RESULT', modules=words), "5pump5")
    eq(out_of("ADD 2, 3\nPRINT 1", modules=words), "1")
    eq(error_of("PRINT ADD(1,2,3,4,5,6,7,8,9)", modules=words), ("Too many arguments", 1))
    eq(error_of("PRINT ADD(1, 2", modules=words), ("Unbalanced parentheses", 1))
    eq(error_of("X = SAY() + 1\nPRINT ADD(1)", modules=words)[1], 2)


def test_word_tables():
    a = {"ONE": lambda: 1, "WHO": lambda: "a"}
    b = {"TWO": lambda: 2, "who": lambda: "b"}
    eq(out_of("PRINT ONE, TWO, WHO", modules=[a, b]), "12b")
    eq(out_of("PRINT ONE, TWO, WHO", modules=(b, a)), "12a")
    eq(out_of("PRINT 1", modules=[]), "1")
    eq(out_of("PRINT 1", modules=None), "1")
    for bad in ({"PRINT": len}, {"1A": len}, {"A B": len}, {"": len}, {"$A": len}, {"A" * 48: len}):
        try:
            mpbasic.Basic("", modules=bad)
            raise AssertionError("accepted %r" % bad)
        except ValueError:
            pass
    for bad in ({1: len}, 5, [5]):
        try:
            mpbasic.Basic("", modules=bad)
            raise AssertionError("accepted %r" % bad)
        except (TypeError, AttributeError):
            pass


def test_word_errors():
    def fail(x):
        raise ValueError("pin %d is not available" % x)

    vm, out = make("X = 1\nFAIL 7\nPRINT X\n", modules={"FAIL": fail, "OBJ": lambda: [1]})
    try:
        vm.run()
        raise AssertionError("no error")
    except mpbasic.BasicError as e:
        eq(e.args[:2], ("pin 7 is not available", 2))
        assert isinstance(e.args[2], ValueError)
    eq(vm.state(), mpbasic.STOPPED)
    eq(error_of("X = OBJ()", modules={"OBJ": lambda: [1]}),
       ("Value from Python is not a number or a string of up to 255 bytes", 1))
    eq(error_of("PRINT BIG()", modules={"BIG": lambda: "a" * 256})[1], 1)
    # An exception with no text is reported by its name.
    eq(error_of("STOP", modules={"STOP": lambda: [].pop(), "X": len})[0], "pop from empty list")

    def bare():
        raise RuntimeError

    eq(error_of("BARE", modules={"BARE": bare}), ("RuntimeError", 1))


def test_not_an_exception_passes():
    def interrupt():
        raise KeyboardInterrupt

    vm, out = make("INTERRUPT\n", modules={"INTERRUPT": interrupt})
    try:
        vm.run()
        raise AssertionError("no error")
    except KeyboardInterrupt:
        pass
    eq(vm.state(), mpbasic.STOPPED)


def test_reentry():
    box = []

    def again():
        return box[0].run()

    vm, out = make("AGAIN\n", modules={"AGAIN": again})
    box.append(vm)
    try:
        vm.run()
        raise AssertionError("no error")
    except mpbasic.BasicError as e:
        eq(e.args[:2], ("program is already running", 1))

    # A word may stop the program it runs in.
    vm, out = make('PRINT "a"\nHALT\nPRINT "b"\n', modules={"HALT": lambda: box[1].stop()})
    box.append(vm)
    vm.run()
    eq(out, ["a"])


def test_api():
    vm, out = make('X = 5\n$S = "txt"\nF = 2.5\nEND\nWHEN @G THEN\nEND\n')
    eq(vm.line(), 1)
    vm.run()
    eq(vm.vars(), {"X": 5, "$S": "txt", "F": 2.5, "@G": 0})
    eq(vm.get("x"), 5)
    eq(vm.get("$s"), "txt")
    vm.set("X", 9)
    vm.set("$S", "new")
    vm.set("F", True)
    eq((vm.get("X"), vm.get("$S"), vm.get("F")), (9, "new", 1))
    for call in (lambda: vm.get("NOPE"), lambda: vm.set("NOPE", 1)):
        try:
            call()
            raise AssertionError("no KeyError")
        except KeyError:
            pass
    for call in (lambda: vm.set("X", "a"), lambda: vm.set("$S", 1), lambda: vm.set("X", {})):
        try:
            call()
            raise AssertionError("no TypeError")
        except TypeError:
            pass
    try:
        vm.set("@G", 1)
        raise AssertionError("no ValueError")
    except ValueError:
        pass
    try:
        vm.resume(1)
        raise AssertionError("no RuntimeError")
    except RuntimeError:
        pass
    try:
        mpbasic.Basic("", bogus=1)
        raise AssertionError("no TypeError")
    except TypeError:
        pass
    eq((mpbasic.READY, mpbasic.WAITING, mpbasic.AWAITING, mpbasic.IDLE, mpbasic.STOPPED), (0, 1, 2, 3, 4))
    assert issubclass(mpbasic.BasicError, Exception)


def test_array_api():
    # The host sees an array as a list, and gives one with a list or a tuple.
    vm, out = make('DIM A(2), $S(1)\nA(1) = 5\n$S(0) = "x"\nEND\nWHEN @G THEN\nPRINT A(0), A(1), $S(1)\nEND\n')
    vm.run()
    eq(vm.get("A"), [0, 5, 0])
    eq(vm.get("$S"), ["x", ""])
    eq(vm.vars(), {"A": [0, 5, 0], "$S": ["x", ""], "@G": 0})
    # What get() returns is a copy: changing it changes nothing in the program.
    got = vm.get("A")
    got[0] = 99
    got.append(1)
    eq(vm.get("A"), [0, 5, 0])
    given = [7, 8.5]
    vm.set("A", given)
    given[0] = 0
    vm.set("$S", ("a", b"bc"))
    eq((vm.get("A"), vm.get("$S")), ([7, 8.5], ["a", "bc"]))
    vm.update("G", 1)
    vm.run()
    eq(out, ["78.5bc"])
    # Each element must fit the variable, and nothing changes if one does not.
    for value in ([1, "a"], [1, [2]], [None, {}], ("x",)):
        try:
            vm.set("A", value)
            raise AssertionError("no TypeError")
        except TypeError:
            pass
    try:
        vm.set("$S", [1])
        raise AssertionError("no TypeError")
    except TypeError:
        pass
    eq((vm.get("A"), vm.get("$S")), ([7, 8.5], ["a", "bc"]))
    # A plain value makes the variable a plain variable again.
    vm.set("A", 3)
    eq(vm.get("A"), 3)
    vm.set("A", [])
    eq(vm.get("A"), [])


def test_array_from_host():
    # A table the host supplies: the program does not DIM it.
    vm, out = make("FOR I = 0 TO UBOUND(T)\nS = S + T(I)\nNEXT\nPRINT S, \" \", $N(1)\n")
    vm.set("T", [10, 20, 30.5])
    vm.set("$N", ["zero", "one"])
    vm.run()
    eq(out, ["60.5 one"])
    # Without it the program fails, as it has no array.
    vm, out = make("PRINT T(0)\n")
    try:
        vm.run()
        raise AssertionError("no error")
    except mpbasic.BasicError as e:
        eq(e.args, ("(T) is not an array, a function or a command", 1))


def test_array_limit():
    # The elements the host gives count as the ones the program makes.
    vm, out = make("DIM B(5)\nPRINT UBOUND(B)\n", elements=10)
    vm.set("B", [0] * 10)
    try:
        vm.set("B", [0] * 11)
        raise AssertionError("no ValueError")
    except ValueError:
        pass
    eq(len(vm.get("B")), 10)
    vm.run()
    eq(out, ["5"])
    vm, out = make("DIM A(6)\nDIM B(3)\n", elements=10)
    vm.set("B", [0] * 4)
    try:
        vm.run()
        raise AssertionError("no error")
    except mpbasic.BasicError as e:
        eq(e.args, ("Too many array elements (A)", 1))
    # Replacing an array by a plain value gives its elements back.
    vm, out = make("DIM A(9)\nPRINT B\n", elements=10)
    vm.set("B", [0] * 10)
    vm.set("B", 4)
    vm.run()
    eq(out, ["4"])
    for bad in (-1, 1000001):
        try:
            mpbasic.Basic("", elements=bad)
            raise AssertionError("no ValueError")
        except ValueError:
            pass
    mpbasic.Basic("", elements=1000000)


def test_set_before_run():
    vm, out = make("PRINT LIMIT * 2, $WHO\n")
    vm.set("LIMIT", 21)
    vm.set("$WHO", "x")
    vm.run()
    eq(out, ["42x"])


def test_load():
    name = "_mpbasic_test.bas"
    with open(name, "w") as f:
        f.write('PRINT "from file"\n')
    try:
        out = []
        vm = mpbasic.load(name, out=out.append)
        mpbasic.run_sync(vm)
        eq(out, ["from file"])
    finally:
        import os

        os.remove(name)


def test_many_programs():
    # Programs are independent of one another.
    vms = [mpbasic.Basic("X = %d\n10 X = X + 1\nGOTO 10\n" % (i * 1000)) for i in range(5)]
    for _ in range(3):
        for vm in vms:
            vm.run(20)
    eq([vm.get("X") for vm in vms], [30, 1030, 2030, 3030, 4030])


async def test_async_words():
    async def slow(x):
        await asyncio.sleep_ms(10)
        return x * 2

    async def text():
        await asyncio.sleep_ms(1)
        return "abc"

    async def nothing():
        await asyncio.sleep_ms(1)

    words = {"SLOW": slow, "TEXT": text, "NOTHING": nothing, "NAP": lambda ms: asyncio.sleep_ms(ms)}
    vm, out = make(
        'X = SLOW(21)\n'
        'SLOW X\n'
        '$S = TEXT()\n'
        '$T = TEXT\n'
        '$N = NOTHING()\n'
        'N = NOTHING()\n'
        'NAP 5\n'
        'PRINT X, " ", RESULT, " ", $S, $T, "[", $N, "]", N\n', modules=words)
    await mpbasic.run(vm)
    eq(out, ["42 84 abcabc[]0"])
    eq(vm.state(), mpbasic.STOPPED)

    # The result of an async word goes to an element as it goes to a variable.
    vm, out = make(
        'DIM A(2), $S(2)\n'
        'I = 1\n'
        'A(I + 1) = SLOW(4)\n'
        '$S(I) = TEXT()\n'
        'PRINT A(2), $S(1), A(1)\n', modules=words)
    await mpbasic.run(vm)
    eq(out, ["8abc0"])

    vm, out = make("X = 1 + SLOW(1)\n", modules=words)
    try:
        await mpbasic.run(vm)
        raise AssertionError("no error")
    except mpbasic.BasicError as e:
        eq(e.args, ("An async word must be the whole statement, or all that is assigned", 1))


async def test_async_word_alone():
    # Nothing may follow an async word in an assignment. A program that has
    # something there fails before the word runs and before anything is
    # stored: what the word gives must never reach a gate in the place of the
    # expression the program wrote.
    ran = []

    async def sense():
        ran.append(1)
        await asyncio.sleep_ms(1)
        return 32

    for src in ("@RELAY = SENSE() > 40", "@RELAY = SENSE() AFTER 3", "@RELAY = SENSE() + 1",
                "@RELAY = SENSE() AND 1", "@RELAY = SENSE() MIN 5", "@RELAY = SENSE() = 32",
                '$S = SENSE(), "x"', '$S = SENSE(); "x"', "X = SENSE() - 1",
                "DIM A(2)\nA(1) = SENSE() * 2", "IF 1 THEN @RELAY = SENSE() > 40"):
        p = Plant()
        vm, out = make(src + "\n", p, modules={"SENSE": sense})
        try:
            await asyncio.wait_for(mpbasic.run(vm), 2)
            raise AssertionError("no error: " + src)
        except mpbasic.BasicError as e:
            eq(e.args[0], "An async word must be the whole statement, or all that is assigned")
        eq((src, p.written, ran), (src, [], []))
        eq(vm.state(), mpbasic.STOPPED)

    # Another statement may follow on the line, as after any assignment.
    p = Plant()
    vm, out = make("@RELAY = SENSE() PRINT @RELAY\n", p, modules={"SENSE": sense})
    await asyncio.wait_for(mpbasic.run(vm), 2)
    eq((p.written, out, ran), ([("RELAY", 32)], ["32"], [1]))


async def test_async_word_fails():
    async def fail():
        await asyncio.sleep_ms(1)
        raise OSError(113)

    vm, out = make('PRINT "a"\nX = FAIL()\nPRINT "b"\n', modules={"FAIL": fail})
    try:
        await mpbasic.run(vm)
        raise AssertionError("no error")
    except mpbasic.BasicError as e:
        eq(e.args[1], 2)
        assert isinstance(e.args[2], OSError)
    eq(out, ["a"])
    eq(vm.state(), mpbasic.STOPPED)


async def test_async_input():
    async def ask(prompt):
        await asyncio.sleep_ms(1)
        return "12.5"

    vm, out = make("INPUT X\nINPUT $S\nPRINT X * 2, $S\n", input=ask)
    await mpbasic.run(vm)
    eq(out, ["2512.5"])


def test_async_word_without_runner():
    async def slow():
        return 1

    vm, out = make("X = 1\nX = SLOW()\n", modules={"SLOW": slow})
    r = vm.run()
    assert hasattr(r, "send")
    eq(vm.state(), mpbasic.AWAITING)
    # Until the result arrives, run() gives the same thing to await.
    assert vm.run() is r
    r.close()
    vm.resume(5)
    eq(vm.run(), None)
    eq(vm.get("X"), 5)
    eq(error_of("X = 1\nX = SLOW()\n", modules={"SLOW": slow}), ("async word needs mpbasic.run()", 2))


async def test_runner_shares_the_loop():
    # A program that never ends does not keep other tasks from running.
    ticks = []

    async def other():
        for i in range(5):
            ticks.append(i)
            await asyncio.sleep_ms(2)

    vm, out = make("10 X = X + 1\nGOTO 10\n")
    task = asyncio.create_task(mpbasic.run(vm, steps=50))
    await other()
    eq(len(ticks), 5)
    assert vm.get("X") > 50, vm.get("X")
    eq(vm.state(), mpbasic.READY)
    task.cancel()
    await asyncio.sleep_ms(5)
    # Cancelling the task stops the program.
    eq(vm.state(), mpbasic.STOPPED)


async def test_after_during_async_word():
    # What AFTER scheduled happens on time while the program waits for a word.
    log = []
    t0 = time.ticks_ms()

    def write(name, value):
        log.append((name, value, time.ticks_diff(time.ticks_ms(), t0)))

    async def slow():
        await asyncio.sleep_ms(150)
        return 3

    src = '@OUT = 1\n@OUT = 0 AFTER 0.03\n@AUX = 5 AFTER 0.06\nX = SLOW()\nPRINT X\n'
    vm, out = make(src, write=write, modules={"SLOW": slow})
    await asyncio.wait_for(mpbasic.run(vm), 2)
    eq([(n, v) for n, v, t in log], [("OUT", 1), ("OUT", 0), ("AUX", 5)])
    assert 25 <= log[1][2] <= 90, log
    assert 55 <= log[2][2] <= 120, log
    eq(out, ["3"])

    # A word that fails while assignments are waiting fails the program.
    async def broken():
        await asyncio.sleep_ms(10)
        raise OSError("no answer")

    vm, out = make("X = 1 AFTER 0.5\nBROKEN\n", modules={"BROKEN": broken})
    try:
        await asyncio.wait_for(mpbasic.run(vm), 2)
        raise AssertionError("no error")
    except mpbasic.BasicError as e:
        eq((e.args[0], e.args[1]), ("no answer", 2))

    # Cancelling the runner cancels the word it was waiting for.
    seen = []

    async def endless():
        try:
            await asyncio.sleep(30)
        except asyncio.CancelledError:
            seen.append("cancelled")
            raise

    vm, out = make("X = 1 AFTER 0.5\nENDLESS\n", modules={"ENDLESS": endless})
    task = asyncio.create_task(mpbasic.run(vm))
    await asyncio.sleep_ms(30)
    eq(vm.state(), mpbasic.AWAITING)
    task.cancel()
    await asyncio.sleep_ms(20)
    eq(seen, ["cancelled"])
    eq(vm.state(), mpbasic.STOPPED)

    # An assignment that fails while the program waits stops it, and the word.
    def stuck(name, value):
        raise OSError("valve stuck")

    seen.clear()
    vm, out = make("@OUT = 0 AFTER 0.02\nENDLESS\n", write=stuck, modules={"ENDLESS": endless})
    try:
        await asyncio.wait_for(mpbasic.run(vm), 2)
        raise AssertionError("no error")
    except mpbasic.BasicError as e:
        eq(e.args[0], "valve stuck")
    await asyncio.sleep_ms(20)
    eq(seen, ["cancelled"])


async def test_stop_while_waiting():
    # stop() ends a program whatever it is waiting for: the runner returns
    # within poll_ms, raising nothing, and a word that was being awaited is
    # cancelled.
    seen = []

    async def endless():
        try:
            await asyncio.sleep(30)
        except asyncio.CancelledError:
            seen.append("cancelled")
            raise

    for src in ("ENDLESS\nPRINT 1\n", "X = ENDLESS()\nPRINT 1\n", "X = 1 AFTER 5\nENDLESS\nPRINT 1\n",
                "WAIT 30\nPRINT 1\n", "X = 1 AFTER 30\nEND\n", "END\nWHEN @A > 1 THEN\nPRINT 1\nEND\n"):
        del seen[:]
        vm, out = make(src, modules={"ENDLESS": endless})
        task = asyncio.create_task(mpbasic.run(vm, poll_ms=20))
        await asyncio.sleep_ms(10)
        t0 = time.ticks_ms()
        vm.stop()
        await asyncio.wait_for(task, 2)
        assert time.ticks_diff(time.ticks_ms(), t0) < 150, src
        eq((src, out, vm.state()), (src, [], mpbasic.STOPPED))
        eq(seen, ["cancelled"] if "ENDLESS" in src else [])

    # The same when run() is awaited where it is called: the caller goes on.
    del seen[:]
    vm, out = make("ENDLESS\nPRINT 1\n", modules={"ENDLESS": endless})

    async def stopper():
        await asyncio.sleep_ms(10)
        vm.stop()

    asyncio.create_task(stopper())
    await mpbasic.run(vm, poll_ms=20)
    eq((out, seen, vm.state()), ([], ["cancelled"], mpbasic.STOPPED))
    await asyncio.sleep_ms(5)

    # A word that takes no notice of being cancelled can not resume the program.
    async def stubborn():
        try:
            await asyncio.sleep(30)
        except asyncio.CancelledError:
            pass
        return 7

    vm, out = make("X = STUBBORN()\nPRINT X\n", modules={"STUBBORN": stubborn})
    task = asyncio.create_task(mpbasic.run(vm, poll_ms=20))
    await asyncio.sleep_ms(10)
    vm.stop()
    await asyncio.wait_for(task, 2)
    eq((out, vm.state(), vm.get("X")), ([], mpbasic.STOPPED, 0))

    # A word that is over before anyone looks is not disturbed.
    async def quick():
        return 5

    vm, out = make("X = QUICK()\nPRINT X\n", modules={"QUICK": quick})
    await asyncio.wait_for(mpbasic.run(vm, poll_ms=20), 2)
    eq(out, ["5"])


async def test_async_word_that_does_not_wait():
    # A word that has its answer at hand awaits nothing, so awaiting it gives
    # the event loop no turn. A program that calls such a word in a loop must
    # still let other tasks run, and must not leave a task behind at each call.
    import gc

    async def quick():
        return 17

    turns = [0]

    async def other():
        while True:
            turns[0] += 1
            await asyncio.sleep_ms(0)

    calls = 300
    vm, out = make("FOR I = 1 TO %d\nX = QUICK()\nQUICK\nY = Y + RESULT\nNEXT\n" % calls, modules={"QUICK": quick})
    task = asyncio.create_task(other())
    try:
        await asyncio.sleep_ms(0)
        turns[0] = 0
        gc.collect()
        before = gc.mem_alloc()
        await asyncio.wait_for(mpbasic.run(vm, steps=10), 10)
        gc.collect()
        grown = gc.mem_alloc() - before
    finally:
        task.cancel()
    eq((vm.get("X"), vm.get("Y")), (17, 17 * calls))
    assert turns[0] >= 2 * calls, turns[0]
    # It was 350 bytes for each call, until the program ended.
    assert grown < 8000, grown


async def test_cancel_stops_at_once():
    # stop() is noticed within poll_ms, and until then the word that is
    # awaited goes on. Cancelling the runner's task ends the program and the
    # word where they are: the word does nothing more.
    acted = []

    async def act():
        await asyncio.sleep_ms(40)
        acted.append("acted")
        return 1

    vm, out = make("X = ACT()\nPRINT X\n", modules={"ACT": act})
    task = asyncio.create_task(mpbasic.run(vm, poll_ms=500))
    await asyncio.sleep_ms(10)
    task.cancel()
    try:
        await task
        raise AssertionError("not cancelled")
    except asyncio.CancelledError:
        pass
    eq(vm.state(), mpbasic.STOPPED)
    await asyncio.sleep_ms(80)
    eq((acted, out), ([], []))


async def test_stop_then_cancel_whatever_the_words_do():
    # After stop() the program does nothing more, and cancelling the task ends
    # the program and the word it was waiting for. Each of the two, and both,
    # end a program even if that word takes no notice of being cancelled and
    # returns a result, which once sent the task, and the program, on to the
    # next statement.
    written = []

    async def stubborn():
        try:
            await asyncio.sleep_ms(500)
        except asyncio.CancelledError:
            pass
        return 1

    for how in ("stop cancel", "cancel", "stop"):
        for src in ("X = REQUEST()\n@OUTPUT = X\n", "REQUEST\n@OUTPUT = RESULT\n", "INPUT X\n@OUTPUT = X\n"):
            vm = mpbasic.Basic(src, write=lambda *a: written.append(a), input=lambda prompt: stubborn(),
                               modules={"REQUEST": stubborn})
            task = asyncio.create_task(mpbasic.run(vm, poll_ms=20))
            await asyncio.sleep_ms(20)
            eq(vm.state(), mpbasic.AWAITING)
            t0 = time.ticks_ms()
            if "stop" in how:
                vm.stop()
            if "cancel" in how:
                task.cancel()
            try:
                await task
                ended = "returned"
            except asyncio.CancelledError:
                ended = "cancelled"
            assert time.ticks_diff(time.ticks_ms(), t0) < 200, (how, src)
            await asyncio.sleep_ms(30)
            eq((how, src, ended, written, vm.state()),
               (how, src, "cancelled" if "cancel" in how else "returned", [], mpbasic.STOPPED))

    # stop() from inside a callback of the program itself, under the runner:
    # the relay that the next statement would switch stays as it is.
    box = {}

    def read(name):
        box["vm"].stop()
        return 0.01

    vm = box["vm"] = mpbasic.Basic("WAIT @DELAY\n@RELAY = 1\n", read=read, write=lambda *a: written.append(a))
    await asyncio.wait_for(mpbasic.run(vm, poll_ms=20), 2)
    await asyncio.sleep_ms(60)
    eq((written, vm.state()), ([], mpbasic.STOPPED))


async def test_a_word_is_cancelled_once():
    # A word that has something to await when it is cancelled, as a driver
    # that must give a bus back. However the program comes to its end, the
    # word is told once: the runner used to cancel it again when it found the
    # program stopped, in the middle of what the word was doing about the
    # first cancellation. And the task is over only when the word is.
    log = {"told": 0, "begun": 0, "ended": 0}
    written = []

    async def request():
        try:
            await asyncio.sleep_ms(500)
        except asyncio.CancelledError:
            log["told"] += 1
            raise
        finally:
            log["begun"] += 1
            try:
                await asyncio.sleep_ms(25)
            except asyncio.CancelledError:
                log["told"] += 1
                raise
            log["ended"] += 1
        return 1

    def write(name, value):
        if name == "BAD":
            raise OSError("no such output")
        written.append((name, value))

    sensor = {"ok": True}

    def read(name):
        if not sensor["ok"]:
            raise OSError("sensor gone")
        return 0

    plain = "@RELAY = REQUEST()\n"
    runs = 0
    for how, src, ends in (
        ("stop cancel", plain, "cancelled"),
        ("stop 15 cancel", plain, "cancelled"),         # the runner has seen the stop by then
        ("cancel", plain, "cancelled"),
        ("stop", plain, "returned"),
        ("cancel cancel", plain, "cancelled"),
        ("cancel 10 cancel", plain, "cancelled"),       # cancelled again while the word finishes
        ("stop 15 cancel 5 cancel", plain, "cancelled"),
        ("", "@BAD = 1 AFTER 0.03\n" + plain, "no such output"),    # an AFTER fails meanwhile
        ("fail", plain + "END\nWHEN @SENSOR THEN X = 1\n", "sensor gone"),    # a gate can not be read
    ):
        for _ in range(4):
            sensor["ok"] = True
            vm = mpbasic.Basic(src, read=read, write=write, modules={"REQUEST": request})
            task = asyncio.create_task(mpbasic.run(vm, poll_ms=10))
            await asyncio.sleep_ms(20)
            for step in how.split():
                if step == "stop":
                    vm.stop()
                elif step == "cancel":
                    task.cancel()
                elif step == "fail":
                    sensor["ok"] = False
                else:
                    await asyncio.sleep_ms(int(step))
            try:
                await task
                ended = "returned"
            except asyncio.CancelledError:
                ended = "cancelled"
            except mpbasic.BasicError as e:
                ended = e.args[0]
            runs += 1
            # Counted as the task ends, with no time given: the word is over.
            eq((how, ended, log, written, vm.state()),
               (how, ends, {"told": runs, "begun": runs, "ended": runs}, [], mpbasic.STOPPED))
    await asyncio.sleep_ms(60)
    eq((log, written), ({"told": runs, "begun": runs, "ended": runs}, []))


async def test_a_stopped_program_s_word_goes_no_further():
    # The word is a task of its own, and hears that its program is over a turn
    # of the event loop later. In that turn a word that was just called would
    # begin, and one whose wait was over would go on to what it does next: it
    # would act after the stop. It does neither, and is still told only once.
    log = {"begun": 0, "acted": 0, "told": 0, "cleaned": 0}

    async def act():
        log["begun"] += 1
        try:
            await asyncio.sleep_ms(20)
            log["acted"] += 1           # what must not happen once the program is over
            await asyncio.sleep_ms(20)
            log["acted"] += 1
        except asyncio.CancelledError:
            log["told"] += 1
            raise
        finally:
            await asyncio.sleep_ms(15)
            log["cleaned"] += 1
        return 1

    def clear():
        for k in log:
            log[k] = 0

    async def once(so):
        # How long a board takes to get there is its own business.
        for _ in range(2000):
            if so():
                return
            await asyncio.sleep_ms(1)
        raise AssertionError("it did not happen")

    async def end(task, vm, how):
        if "stop" in how:
            vm.stop()
        if "cancel" in how:
            task.cancel()
        try:
            await task
            return "returned"
        except asyncio.CancelledError:
            return "cancelled"

    for how, ends in (("stop", "returned"), ("stop cancel", "cancelled")):
        # Stopped when the word has been called and has not begun: the program
        # was waiting for it, and it never begins.
        clear()
        vm = mpbasic.Basic("X = ACT()\n", modules={"ACT": act})
        task = asyncio.create_task(mpbasic.run(vm, poll_ms=10))
        await asyncio.sleep_ms(0)
        eq((how, vm.state(), log["begun"]), (how, mpbasic.AWAITING, 0))
        eq((how, await end(task, vm, how), log), (how, ends, {"begun": 0, "acted": 0, "told": 0, "cleaned": 0}))

        # Stopped when the word's wait is over and the word has not gone on:
        # something held the event loop meanwhile. It is told where it stands,
        # and cleans up.
        for held in (25, 45):
            clear()
            vm = mpbasic.Basic("X = ACT()\n", modules={"ACT": act})
            task = asyncio.create_task(mpbasic.run(vm, poll_ms=10))
            await once(lambda: log["begun"])
            time.sleep_ms(held)
            eq((how, held, log), (how, held, {"begun": 1, "acted": 0, "told": 0, "cleaned": 0}))
            eq((how, held, await end(task, vm, how), log),
               (how, held, ends, {"begun": 1, "acted": 0, "told": 1, "cleaned": 1}))

        # Stopped by a timer that is due in the very turn the word's is: with
        # round numbers that is what happens, and who goes first is not ours
        # to say. Whoever does, the word does not act after the stop.
        for _ in range(5):
            clear()
            acted_at_stop = []
            vm = mpbasic.Basic("X = ACT()\n", modules={"ACT": act})
            task = asyncio.create_task(mpbasic.run(vm, poll_ms=10))

            async def later():
                await asyncio.sleep_ms(20)
                acted_at_stop.append(log["acted"])
                return await end(task, vm, how)

            eq((how, await later()), (how, ends))
            eq((how, log["acted"], log["told"], log["cleaned"]), (how, acted_at_stop[0], 1, 1))

    # The task cancelled and the program not stopped: asyncio tells a task of
    # its cancellation at its next turn, and until then the program is not
    # over. What the word had to do in that turn it may do; it is told once,
    # and it is over when the task is.
    for held in (0, 25):
        clear()
        vm = mpbasic.Basic("X = ACT()\n", modules={"ACT": act})
        task = asyncio.create_task(mpbasic.run(vm, poll_ms=10))
        await once(lambda: log["begun"])
        time.sleep_ms(held)
        eq((held, await end(task, vm, "cancel"), vm.state()), (held, "cancelled", mpbasic.STOPPED))
        acted = log["acted"]
        assert acted <= 1, log
        eq((held, log), (held, {"begun": 1, "acted": acted, "told": 1, "cleaned": 1}))
        await asyncio.sleep_ms(60)
        eq((held, log), (held, {"begun": 1, "acted": acted, "told": 1, "cleaned": 1}))

    # asyncio.wait_for() tells the task that waits that the wait is over by
    # cancelling it, and catches that cancellation itself: it is not ours to
    # touch. A word that is in one, with its answer there in the turn in which
    # the program is stopped, may be given the answer or not: but it is told
    # that the program is over, once, and does not go on to act.
    seen = {"asked": 0, "answers": 0, "acted": 0, "told": 0, "cleaned": 0}

    async def answer():
        seen["asked"] += 1
        await asyncio.sleep_ms(20)
        return 3

    async def ask():
        try:
            seen["answers"] += await asyncio.wait_for(answer(), 1)
            await asyncio.sleep_ms(30)
            seen["acted"] += 1
        except asyncio.CancelledError:
            seen["told"] += 1
            raise
        finally:
            await asyncio.sleep_ms(15)
            seen["cleaned"] += 1

    for how, ends in (("stop", "returned"), ("stop cancel", "cancelled")):
        for k in seen:
            seen[k] = 0
        vm = mpbasic.Basic("X = ASK()\n", modules={"ASK": ask})
        task = asyncio.create_task(mpbasic.run(vm, poll_ms=10))
        # The answer has to be there, not on its way: a wait_for() that is
        # cancelled with its answer still pending cancels its task a second
        # time a moment later, in MicroPython, mpBASIC or no mpBASIC.
        await once(lambda: seen["asked"])
        time.sleep_ms(30)
        eq((how, await end(task, vm, how)), (how, ends))
        assert seen["answers"] in (0, 3), seen
        eq((how, seen["acted"], seen["told"], seen["cleaned"]), (how, 0, 1, 1))
        await asyncio.sleep_ms(60)
        eq((how, seen["acted"], seen["told"], seen["cleaned"]), (how, 0, 1, 1))

    # A word that is not a coroutine but something else that can be awaited is
    # stepped all the same, and so is one that gives its answer at once.
    class Later:
        def __init__(self, ms):
            self.ms = ms

        def __await__(self):
            yield from asyncio.sleep_ms(self.ms)
            return 7

        __iter__ = __await__

    async def now():
        return 5

    out = []
    vm = mpbasic.Basic("X = LATER()\nY = NOW()\nPRINT X, Y\n", out=out.append,
                       modules={"LATER": lambda: Later(10), "NOW": now})
    await asyncio.wait_for(mpbasic.run(vm), 5)
    eq("".join(out), "75")
    vm = mpbasic.Basic("X = LATER()\n", modules={"LATER": lambda: Later(500)})
    task = asyncio.create_task(mpbasic.run(vm, poll_ms=10))
    await asyncio.sleep_ms(20)
    t0 = time.ticks_ms()
    eq(await end(task, vm, "stop cancel"), "cancelled")
    assert time.ticks_diff(time.ticks_ms(), t0) < 200


async def test_gates_are_read_while_a_word_is_awaited():
    # While the program waits for a word the runner still reads the gates of
    # its WHEN lines, every poll_ms: they used to be left alone until the word
    # was over. The line itself runs when the program reaches its END, as ever.
    t0 = time.ticks_ms()
    reads = []
    written = []
    plant = {"ALARM": 0}

    def since():
        return time.ticks_diff(time.ticks_ms(), t0)

    async def request():
        await asyncio.sleep_ms(180)
        return 1

    def read(name):
        reads.append(since())
        if reads[-1] >= 50:
            plant["ALARM"] = 1
        return plant[name]

    src = "@RELAY = REQUEST()\nEND\nWHEN @ALARM THEN\n@TRIP = 1\nEND\n"
    vm = mpbasic.Basic(src, read=read, write=lambda *a: written.append(a), modules={"REQUEST": request})
    task = asyncio.create_task(mpbasic.run(vm, poll_ms=10))
    await asyncio.sleep_ms(260)
    vm.stop()
    await task
    during = [r for r in reads if r < 170]
    assert during and during[0] < 60 and len(during) >= 6, reads
    eq(written, [("RELAY", 1), ("TRIP", 1)])

    # A sensor that can no longer be read stops the program when that is
    # found, not when the word is over: the word is cancelled, and the relay
    # it would have switched stays as it was.
    t0 = time.ticks_ms()
    written = []
    word = []

    async def request2():
        try:
            await asyncio.sleep_ms(180)
        except asyncio.CancelledError:
            word.append(since())
            raise
        return 1

    def read2(name):
        if since() >= 30:
            raise OSError("sensor gone")
        return 0

    vm = mpbasic.Basic(src, read=read2, write=lambda *a: written.append(a), modules={"REQUEST": request2})
    try:
        await mpbasic.run(vm, poll_ms=10)
        raise AssertionError("no error")
    except mpbasic.BasicError as e:
        eq((e.args[0], e.args[1]), ("sensor gone", 3))
    assert len(word) == 1 and word[0] < 120 and since() < 120, (word, since())
    await asyncio.sleep_ms(200)
    eq((written, vm.state()), ([], mpbasic.STOPPED))

    # The same for a program that waits, under run_sync(): it used to sleep
    # the whole WAIT in one go.
    t0 = time.ticks_ms()
    reads = []
    vm = mpbasic.Basic("WAIT 0.18\nEXIT\nWHEN @ALARM THEN X = 1\n", read=lambda name: reads.append(since()) or 0)
    mpbasic.run_sync(vm, poll_ms=10)
    assert reads[0] < 60 and len(reads) >= 6, reads

    # Every poll_ms means every poll_ms, also when the program has waits of
    # its own that end at other moments: with waits of 70 ms the gates were
    # read every 140.
    for runner in ("run", "run_sync"):
        t0 = time.ticks_ms()
        reads = []

        def read3(name):
            reads.append(since())
            if reads[-1] >= 1500:
                vm.stop()
            return 0

        vm = mpbasic.Basic("10 WAIT 0.07\nGOTO 10\nWHEN @ALARM THEN X = 1\n", read=read3)
        if runner == "run":
            await mpbasic.run(vm, poll_ms=100)
        else:
            mpbasic.run_sync(vm, poll_ms=100)
        assert len(reads) >= 12, (runner, reads)


async def test_gates_are_read_while_busy():
    # The runner reads the gates of WHEN lines by the clock, every poll_ms.
    # A line that the host wakes again each time it ends leaves the program
    # no moment of rest: the alarm that only a read can show must be seen all
    # the same.
    plant = {"KW": 0, "ALARM": 0}
    seen = {}
    t0 = time.ticks_ms()

    def write(name, value):
        seen[name] = time.ticks_diff(time.ticks_ms(), t0)

    vm = mpbasic.Basic("WHEN @KW > 0 THEN\nN = N + 1\nWAIT 0.02\nEND\nWHEN @ALARM THEN\n@TRIP = 1\nEND\n",
                       read=plant.get, write=write)
    task = asyncio.create_task(mpbasic.run(vm, poll_ms=40))
    raised = None
    for i in range(1, 60):
        plant["KW"] = i
        vm.update("KW", i)
        if i == 10:
            plant["ALARM"] = 1
            raised = time.ticks_diff(time.ticks_ms(), t0)
        await asyncio.sleep_ms(10)
    vm.stop()
    await task
    assert "TRIP" in seen, "the alarm was never seen"
    assert seen["TRIP"] - raised < 250, seen["TRIP"] - raised
    assert vm.get("N") > 5, vm.get("N")


async def test_runner_timeout():
    vm, out = make("WAIT 30\n")
    try:
        await asyncio.wait_for(mpbasic.run(vm), 0.05)
        raise AssertionError("no timeout")
    except asyncio.TimeoutError:
        pass
    eq(vm.state(), mpbasic.STOPPED)


async def test_runner_events():
    p = Plant(BUTTON=0, LED=0)
    vm, out = make(
        'END\n'
        'WHEN @BUTTON = 1 THEN\n@LED = 1\n@LED = 0 AFTER 0.03\nEND\n'
        'WHEN @LED = 0 AND @BUTTON = 1 THEN\nPRINT "done"\nEXIT\n', p)
    task = asyncio.create_task(mpbasic.run(vm, poll_ms=5))
    await asyncio.sleep_ms(20)
    eq(p.written, [])
    p.values["BUTTON"] = 1
    await asyncio.wait_for(task, 2)
    eq(p.written, [("LED", 1), ("LED", 0)])
    eq(out, ["done"])


async def test_two_programs():
    log = []
    a = mpbasic.Basic('FOR I = 1 TO 3\nPRINT "a"\nWAIT 0.01\nNEXT\n', out=log.append)
    b = mpbasic.Basic('FOR I = 1 TO 3\nPRINT "b"\nWAIT 0.01\nNEXT\n', out=log.append)
    await asyncio.gather(mpbasic.run(a), mpbasic.run(b))
    eq(sorted(log), ["a", "a", "a", "b", "b", "b"])
    assert log != sorted(log), log
