"""Throw programs that make no sense at the interpreter.

    micropython tests/fuzz.py [SEED [COUNT]]

Half of the programs are random sequences of keywords, operators, names and
values; the other half are working programs with pieces removed, repeated,
swapped or replaced. Whatever the text, the interpreter must either run it or
raise BasicError: any other exception, and of course a crash, is a bug.

One program in four is run by a host that stops it from inside one of the
calls the program makes to it: a callback (the clock and the calendar among
them) or a word, picked at random. From that call on the program must be
STOPPED and call nothing more.

With a third number N, one program in N runs with the garbage collector
called at every allocation, as tests/run.py does when given `gc`: what the
interpreter holds by something the collector does not take for a reference is
then given back while in use. Here that shows only if the interpreter fails
for it; a text that comes out wrong is for the tests to see. tools/check.sh
asks for one in twenty. It costs one collection for each object made, the
host's included: little on a computer, seconds for each such program on a
board.

Not part of tests/run.py: it is meant to run for as long as you let it.
With the unix port built by tools/test.sh:

    MICROPYPATH=".frozen:." build/unix/micropython tests/fuzz.py 1 100000
    MICROPYPATH=".frozen:." build/unix/micropython tests/fuzz.py 1 100000 3

On a board there is no command line, so they are given as globals (an
ESP32-P4 goes through some 1000 programs a second):

    mpremote mount tests exec "SEED = 1; COUNT = 20000" run tests/fuzz.py
    mpremote mount tests exec "SEED = 1; COUNT = 2000; GC = 20" run tests/fuzz.py
"""

import gc
import random
import sys
import time

import mpbasic

KEYWORDS = (
    "ABS AFTER AND CLOCK COS DAY DECIMALPOINT DIM ELSE ELSEIF END ENDIF EXIT EXITFOR FLOOR FOR "
    "GOSUB GOTO HOUR IF INPUT LCASE LN LOG MAX MID MIN MINUTE MONTH NEXT NOAFTER NOT NOTRACE OR "
    "POP PRINT PUSH READGATE REM RESETBIT RETURN SECOND SETBIT SIN SQRT STEP STR STRCAT STRCMP "
    "STRCPY STRLEN THEN TO TOGGLEBIT TRACEALL UBOUND UCASE VAL WAIT WHEN XOR YEAR"
).split()
OPERATORS = "+ - * / % ^ ( ) , ; = < > <= >= <> << >> & | ~".split()
ATOMS = [
    "0", "1", "2", "10", "20", "255", "0x10", "1.5", "1e3", "1e-3", "1e99", "99999999999", "-1",
    "99999999999999999999", '"a"', '"hello"', '""', '"%s"' % ("x" * 120), '"ação 日本 🙂"',
    '"%s"' % ("ç" * 60), "X", "Y", "I", "$A", "$B", "@G", "@H", "$TIME", "$DATE", "RESULT",
    "$RESULT", "Pressão", "$Região", "@Nível", "温度", "W0", "W1", "AW", "WS", "WB", "\n", "\n",
    "\n", "\n10 ", "\n20 ", "10", "20", "100", "200", "\x1a", "#", ".", "\r", "\\", '"',
    "T(1)", "T(I)", "$L(0)", "$L(X)", "T(", "$L(", "\nDIM T(9), $L(3)\n", "UBOUND(T)", "T", "$L",
    "THEN\n", "\nELSE\n", "\nENDIF\n",
    # Where numbers stop fitting: 32 bits, 64 bits, floating point.
    "31", "32", "33", "2147483647", "2147483648", "-2147483648", "4294967295", "4294967296", "4294967297",
    "9223372036854775807", "1e308", "(1e308 * 10)", "(1e308 * 10 - 1e308 * 10)", "0x7fffffff", "0xffffffff",
]
POOL = KEYWORDS + OPERATORS * 2 + ATOMS * 3

PROGRAMS = [
    'N = 0\n10 FOR I = 1 TO 3\nN = N + 1\nIF N < 60 THEN\nGOTO 10\nENDIF\nNEXT\nPRINT N\n',
    'GOSUB 100\nGOSUB 100\nEND\n100 GOSUB 200\nRETURN\n200 PRINT "x"\nRETURN\n',
    'IF 0 THEN\nIF 1 THEN\nPRINT "a"\nELSE\nPRINT "b"\nENDIF\nELSE\nPRINT "c"\nENDIF\n',
    '$A = "Hello ação"\nSTRCAT $A, " ", 1, 2.5\nUCASE $A\nMID $B, $A, 2, 3\nSTRLEN N, $B\n'
    'STRCMP R, $A, $B\nSTR $S, 16, N\nVAL V, 10, $S\nLCASE $B\nPRINT $A; $B, N, R, $S, V\n',
    'PUSH 1\nPUSH "t"\nPOP $S\nPOP X\nSETBIT X, 3\nTOGGLEBIT X, 1\nRESETBIT X, 0\n'
    'PRINT X << 2 | 1 & 3 XOR 5 >> 1, ~X, X MIN 3 MAX 9\n',
    '@G = 1\n@H = @G * 2 AFTER 0.001\nNOAFTER @H\nREADGATE @G\nEND\n'
    'WHEN @G > 0 AND @H = 0 THEN\n@H = 5\nPRINT "w"\nEND\nWHEN @H THEN EXIT\n',
    'X = W0(1, 2, W1()) + ABS(-3) ^ 2 / SQRT(16) % 3\nW0 X, "a"\n$R = WS\nY = AW(1)\nAW 2\n'
    'PRINT RESULT, $RESULT, X, Y, HOUR(0), MINUTE, YEAR, $TIME, CLOCK > 0, WB\n',
    'FOR I = 10 TO 1 STEP -3\nFOR J = 0 TO 1 STEP 0.5\nIF J = 0.5 THEN\nEXITFOR\nENDIF\n'
    'PRINT I, J, " "\nNEXT\nNEXT\nWAIT 0\nINPUT "p", X\nINPUT $A\nDECIMALPOINT ","\n'
    'PRINT X / 3, LOG(100), LN(2), SIN(1), COS(1), FLOOR(2.5)\nTRACEALL\nX = NOT X = 2 OR 1\n'
    'NOTRACE\nREM done\n',
    'Pressão = 3\n$Região = "sul 日本"\n@Nível = PRESSÃO * 2\nMID $R, $REGIÃO, 5, 2\n'
    'STRLEN N, $R\nPRINT $R, N, @NÍVEL\n',
    'DIM T(9), $L(3)\nFOR I = 0 TO UBOUND(T)\nT(I) = I * 1.5\n$L(I % 4) = "n", T(I)\nNEXT\n'
    'PUSH T(2)\nPOP T(T(2))\nSETBIT T(1), 2\nSTRCAT $L(1), "x"\nMID $L(2), $L(1), 1, 2\n'
    'STRLEN T(9), $L(2)\nINPUT T(0)\nT(4) = AW(1)\n$L(0) = WS\nDIM T(T(9))\n'
    'PRINT T(0), $L(0), UBOUND(T), UBOUND($L)\n',
    'X = 7\nIF X > 9 THEN\nPRINT "a"\nELSEIF X > 5 THEN\nIF X = 7 THEN PRINT "b" ELSE PRINT "c"\n'
    'ELSEIF X > 1 THEN PRINT "d"\nELSE\nPRINT "e"\nENDIF\n'
    '10 IF X THEN X = X - 1 GOTO 10 ELSE PRINT "f"\nIF X THEN IF 0 THEN PRINT 1 ELSE PRINT 2 ELSE PRINT 3\n'
    'IF 1 THEN REM block\nPRINT "g"\n20 ELSE\nPRINT "h"\n30 ENDIF\n',
]
PIECES = (
    "ABS AFTER AND ELSE ELSEIF END ENDIF EXIT EXITFOR FOR GOSUB GOTO IF NEXT NOT OR POP PRINT PUSH RETURN "
    'STEP THEN TO WAIT WHEN STRCAT MID STRCPY DIM UBOUND T( $L( T 10 100 200 ( ) , = " $A @G X 0 1e99 -1 '
    "99999999999999999999 W0 AW ç 日 🙂 \xff \n"
).split(" ")


async def _aw(*a):
    return 1


WORDS = {
    "W0": lambda *a: len(a),
    "W1": lambda *a: 2.5,
    "AW": _aw,
    "WS": lambda *a: "s" * 200,
    "WB": lambda *a: b"\xc3\xa7\xff\xe6",
}
gates = {}


def random_program():
    return " ".join([random.choice(POOL) for _ in range(random.randint(1, 40))])


def mutated_program():
    s = random.choice(PROGRAMS)
    for _ in range(random.randint(1, 4)):
        how = random.randint(0, 5)
        i = random.randint(0, len(s))
        j = min(len(s), i + random.randint(1, 12))
        if how == 0:
            s = s[:i] + s[j:]
        elif how == 1:
            s = s[:i] + s[i:j] * random.randint(2, 30) + s[j:]
        elif how == 2:
            s = s[:i] + random.choice(PIECES) + " " + s[i:]
        elif how == 3:
            lines = s.split("\n")
            a = random.randint(0, len(lines) - 1)
            b = random.randint(0, len(lines) - 1)
            lines[a], lines[b] = lines[b], lines[a]
            s = "\n".join(lines)
        elif how == 4:
            s = s[:i] + random.choice(PIECES) + s[j:]
        else:
            s = s[:i] + "(" * random.randint(1, 40) + s[i:]
    return s


def run(src, stop_at=0):
    out = []
    # Calls to the host so far (-1: stopped), the interpreter, what went wrong,
    # and whether it is the host that is asking just now: get() and vars() show
    # the time strings of a program in any state, and call the calendar for it.
    seen = [0, None, False, False]
    ticks = [0]

    def clock():
        ticks[0] += 3
        return ticks[0]

    def host(f):
        # `f`, as a callback that stops the program during its stop_at-th call.
        def called(*a):
            if seen[0] < 0:
                if seen[3]:
                    return f(*a)
                seen[2] = "the program called the host after the host stopped it"
                return 0
            seen[0] += 1
            r = f(*a)
            if seen[0] == stop_at and seen[1] is not None:
                seen[0] = -1
                seen[1].stop()
            return r
        return called

    def stays_stopped(vm):
        if seen[0] < 0 and vm.state() != mpbasic.STOPPED:
            seen[2] = "the program left STOPPED (state %d)" % vm.state()
        if stop_at and vm.state() == mpbasic.STOPPED:
            # However it came to be stopped: an error, EXIT or stop().
            seen[0] = -1

    try:
        if stop_at:
            vm = mpbasic.Basic(
                src, out=host(out.append), read=host(lambda name: gates.get(name, 0)),
                write=host(gates.__setitem__), input=host(lambda prompt: "5"),
                ticks_ms=host(clock), localtime=host(time.localtime),
                modules={name: host(f) for name, f in WORDS.items()})
            seen[1] = vm
        else:
            vm = mpbasic.Basic(
                src, out=out.append, read=lambda name: gates.get(name, 0), write=gates.__setitem__,
                input=lambda prompt: "5", modules=WORDS)
        for _ in range(6):
            r = vm.run(400)
            stays_stopped(vm)
            if r is None:
                vm.update("G", len(out))
                vm.poll()
            elif not isinstance(r, int):
                r.close()
                vm.resume(1)
        seen[3] = True
        held = vm.vars()
        seen[3] = False
        for name, value in held.items():
            # Give the arrays back to the program, one element longer. That
            # may be one too many (ValueError); and a name with bytes that
            # are not UTF-8 is shown with "?" in their place, which is not a
            # name the program has (KeyError).
            if isinstance(value, list):
                try:
                    vm.set(name, value + value[:1])
                except (ValueError, KeyError):
                    pass
        vm.run(50)
        vm.gates()
        stays_stopped(vm)
        # A host that calls anything at any moment, with anything.
        for _ in range(random.randint(0, 6)):
            call = random.choice(CALLS)
            seen[3] = call in ASKS
            try:
                call(vm)
            except (mpbasic.BasicError, KeyError, ValueError, TypeError, RuntimeError):
                pass
            seen[3] = False
            stays_stopped(vm)
        vm.stop()
    except mpbasic.BasicError:
        pass
    if seen[2]:
        raise AssertionError(seen[2])


VALUES = (0, 1, -1, 2.5, 1e308 * 10, 2147483648, 10 ** 30, "", "x" * 255, "x" * 256, b"\xff", None, True, [1, "a"], [],
          [0] * 1001, (1, 2), {}, mpbasic)
NAMES = ("X", "$A", "@G", "G", "T", "$L", "I", "RESULT", "$TIME", "", "N" * 300, "Pressão", "$Região", 5, None)
CALLS = (
    lambda vm: vm.run(random.choice((0, 1, 7, 400))),
    lambda vm: vm.tick(),
    lambda vm: vm.poll(),
    lambda vm: vm.stop(),
    lambda vm: vm.resume(random.choice(VALUES)),
    lambda vm: vm.resume(ValueError("no")),
    lambda vm: vm.update(random.choice(NAMES), random.choice(VALUES)),
    lambda vm: vm.set(random.choice(NAMES), random.choice(VALUES)),
    lambda vm: vm.get(random.choice(NAMES)),
    lambda vm: (vm.vars(), vm.gates(), vm.line(), vm.state()),
)
ASKS = CALLS[-2:]   # those that ask the program what it holds, the time strings included


def main(seed, count, collect=0):
    random.seed(seed)
    usual = gc.threshold() if collect else None
    for src in PROGRAMS:
        # These must be valid, or the mutations start from nothing useful.
        mpbasic.Basic(src, modules=WORDS)
    for i in range(count):
        src = mutated_program() if i & 1 else random_program()
        if i & 2:
            # As bytes, which need not be valid UTF-8: break them now and then.
            src = src.encode()
            if i & 4 and src:
                k = random.randint(0, len(src) - 1)
                src = src[:k] + bytes([random.randint(128, 255)]) + src[k + 1:]
        try:
            if collect and i % collect == 0:
                gc.threshold(0)
            run(src, random.randint(1, 12) if i % 4 == 3 else 0)
        except Exception as e:
            print("BUG: %r from the program %r" % (e, src))
            sys.print_exception(e)
            return False
        finally:
            if collect:
                gc.threshold(usual)
        if i % 1000 == 0:
            gc.collect()
    how = ", one in %d collecting at every allocation" % collect if collect else ""
    print("seed %d: %d programs%s, nothing but BasicError" % (seed, count, how))
    return True


_argv = getattr(sys, "argv", [])
if not main(
    int(_argv[1]) if len(_argv) > 1 else globals().get("SEED", 1),
    int(_argv[2]) if len(_argv) > 2 else globals().get("COUNT", 20000),
    int(_argv[3]) if len(_argv) > 3 else globals().get("GC", 0),
):
    sys.exit(1)
