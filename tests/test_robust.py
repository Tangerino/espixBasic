"""Hard on purpose: every limit at its edge, programs and hosts that misbehave,
memory that runs out, a clock that starts again.

The interpreter runs programs written by people who are not trusted, in
devices nobody is watching. Whatever it is given, there are two things it may
do: run it, or stop it with an error that says what is wrong. These tests look
for a third.
"""

import gc
import sys
import time

import mpbasic
from helpers import check_errors, check_table, eq, error_of, out_of


def ok(src, want, **options):
    got = out_of(src, **options)
    if got != want:
        raise AssertionError("%r... printed %r, want %r" % (src[:60], got[:60], want))


def fails(src, message, line=None, **options):
    got = error_of(src, **options)
    if got[0] != message or (line is not None and got[1] != line):
        raise AssertionError("%r... failed with %r, want %r" % (src[:60], got, (message, line)))


def harmless(src, steps=300, **options):
    """Whatever `src` is, it runs or it is refused: nothing else."""
    try:
        mpbasic.Basic(src, out=lambda text: None, **options).run(steps)
    except mpbasic.BasicError:
        pass


# -----------------------------------------------------------------------------
# Limits: what is allowed works, and one more is an error.


def test_limit_names_and_text():
    # A name: 47 bytes, with its $ or @.
    ok("%s = 7\nPRINT %s" % ("N" * 47, "N" * 47), "7")
    fails("%s = 7" % ("N" * 48), "Name too big (%s)" % ("N" * 47), 1)
    fails("%s = 7" % ("N" * 5000), "Name too big (%s)" % ("N" * 47), 1)
    ok('$%s = "x"\nPRINT $%s' % ("N" * 46, "N" * 46), "x")
    fails('$%s = "x"' % ("N" * 47), "Name too big ($%s)" % ("N" * 46), 1)
    # In bytes: 23 characters of two bytes and one of one, and no more.
    ok("%sN = 7\nPRINT %sn" % ("É" * 23, "é" * 23), "7")
    assert error_of("%s = 7" % ("É" * 24))[0].startswith("Name too big ("), error_of("%s = 7" % ("É" * 24))
    ok("PRINT @%s" % ("G" * 46), "46", read=lambda name: len(name))
    fails("PRINT @%s" % ("G" * 47), "Name too big (@%s)" % ("G" * 46), 1, read=lambda name: 0)
    # A string between quotes, a number: 127 bytes.
    ok('$S = "%s"\nSTRLEN N, $S\nPRINT N' % ("a" * 127), "127")
    fails('$S = "%s"' % ("a" * 128), "String too big", 1)
    fails('$S = "%s' % ("a" * 5000), "String too big", 1)
    ok("PRINT 1%s > 0" % ("0" * 126), "1")
    fails("PRINT 1%s" % ("0" * 127), "Number too big", 1)
    fails("PRINT %s" % ("9" * 5000), "Number too big", 1)
    # What is not looked at can be of any size.
    ok("REM %s\nPRINT 1" % ("x" * 70000), "1")
    ok("PRINT 1%s+ 1" % (" " * 70000), "2")
    ok("\n" * 30000 + "PRINT 1", "1")


def test_limit_strings():
    # A string value: 255 bytes, however it is put together.
    a, b = "a" * 127, "b" * 127
    ok('$S = "%s" + "%s" + "c"\nSTRLEN N, $S\nPRINT N' % (a, b), "255")
    fails('$S = "%s" + "%s" + "cc"' % (a, b), "String too big", 1)
    ok('$S = "%s"\nSTRCAT $S, "%s", "c"\nSTRLEN N, $S\nPRINT N' % (a, b), "255")
    fails('$S = "%s"\nSTRCAT $S, "%s", "cc"' % (a, b), "String too big", 2)
    ok('PRINT "%s", "%s", "c"' % (a, b), a + b + "c")
    fails('PRINT "%s", "%s", "cc"' % (a, b), "String too big", 1)
    # The limit is in bytes: 127 two-byte characters fit, 128 do not.
    ok('$S = "%s" + "%s" + "é"\nSTRLEN N, $S\nPRINT N' % ("é" * 63, "é" * 63), "127")
    fails('$S = "%s" + "%s" + "éé"' % ("é" * 63, "é" * 63), "String too big", 1)
    # From outside: a gate, a word, the host.
    refused = "Value from Python is not a number or a string of up to 255 bytes"
    ok("STRLEN N, @G\nPRINT N", "255", read=lambda name: "x" * 255)
    fails("STRLEN N, @G", refused, 1, read=lambda name: "x" * 256)
    ok("$S = W()\nSTRLEN N, $S\nPRINT N", "255", modules={"W": lambda: "x" * 255})
    fails("$S = W()", refused, 1, modules={"W": lambda: "x" * 256})
    fails("$S = W()", refused, 1, modules={"W": lambda: b"x" * 256})
    vm = mpbasic.Basic('PRINT $S')
    vm.set("$S", "x" * 255)
    try:
        vm.set("$S", "x" * 256)
        raise AssertionError("256 bytes were taken")
    except TypeError:
        pass
    eq(len(vm.get("$S")), 255)


def test_limit_nesting():
    # An expression: 23 levels.
    for inside in ("(%s)", "-%s", "NOT %s", "~%s", "ABS(%s)", "W(%s)", "A(%s)"):
        def nested(n):
            text = "1"
            for _ in range(n):
                text = inside % text
            return "DIM A(3)\nPRINT %s" % text
        words = {"W": lambda x: x}
        out_of(nested(23), modules=words)
        fails(nested(24), "Expression too complex", 2, modules=words)
        fails(nested(3000), "Expression too complex", 2, modules=words)
    fails("X = %s1" % ("(" * 3000), "Unbalanced parentheses", 1)
    # What follows one another is not nested, and has no limit.
    ok("PRINT 1%s" % (" + 1" * 3000), "3001")
    ok("PRINT 1%s" % (" AND 1" * 3000), "1")
    ok("%sPRINT 1" % ("IF 1 THEN " * 3000), "1")
    ok("%sPRINT 1" % ("IF 0 THEN PRINT 0 ELSE " * 3000), "1")
    ok("IF 0 THEN\n" + "ELSEIF 0 THEN\n" * 3000 + "ELSE\nPRINT 1\nENDIF", "1")
    # FOR: 25 loops.
    def loops(n):
        return "".join(["FOR I%d = 1 TO 1\n" % i for i in range(n)]) + "X = X + 1\n" + "NEXT\n" * n + "PRINT X"
    ok(loops(25), "1")
    fails(loops(26), "Too many nested FOR loops", 26)
    # GOSUB: 25 calls.
    def calls(n):
        return "N = %d\nGOSUB 10\nPRINT D\nEND\n10 D = D + 1\nIF D < N THEN GOSUB 10\nRETURN" % n
    ok(calls(25), "25")
    fails(calls(26), "Too many nested GOSUBs", 6)
    fails("10 GOSUB 10", "Too many nested GOSUBs", 1)
    # IF blocks: 32.
    def blocks(n):
        return "IF 1 THEN\n" * n + "PRINT 1\n" + "ENDIF\n" * n
    ok(blocks(32), "1")
    fails(blocks(33), "Too many nested IF blocks", 33)
    # PUSH: 64 values.
    ok("FOR I = 1 TO 64\nPUSH I\nNEXT\nPOP X\nPRINT X", "64")
    fails("FOR I = 1 TO 65\nPUSH I\nNEXT", "Program stack overflow", 2)
    # AFTER: 8 assignments waiting, and one variable waits only once.
    def timers(n):
        # EXIT, as an assignment that waits keeps a program alive after END.
        return "".join(["V%d = 1 AFTER 100\n" % i for i in range(n)]) + "PRINT 1\nEXIT"
    ok(timers(8), "1")
    fails(timers(9), "Too many AFTER timers", 9)
    ok("V = 1 AFTER 100\n" * 500 + "PRINT 1\nEXIT", "1")
    # A word: 8 arguments.
    words = {"W": lambda *args: len(args)}
    ok("PRINT W(1, 2, 3, 4, 5, 6, 7, 8)", "8", modules=words)
    fails("PRINT W(1, 2, 3, 4, 5, 6, 7, 8, 9)", "Too many arguments", 1, modules=words)
    fails("W %s" % ", ".join(["1"] * 3000), "Too many arguments", 1, modules=words)


def test_limit_tables():
    # Variables: 1024.
    def variables(n):
        return "".join(["V%d = %d\n" % (i, i) for i in range(n)]) + "PRINT V%d" % (n - 1)
    ok(variables(1024), "1023")
    fails(variables(1025), "Too many variables", 1025)
    # Labels: 1024.
    def labels(n):
        return "".join(["%d X = X + 1\n" % (i + 1) for i in range(n)]) + "PRINT X"
    ok(labels(1024), "1024")
    fails(labels(1025), "Too many labels", 1025)
    # WHEN lines: 255.
    def whens(n):
        return "".join(["WHEN @G%d > 0 THEN X = %d\n" % (i % 40, i) for i in range(n)])
    eq(len(mpbasic.Basic(whens(255)).gates()), 40)
    fails(whens(256), "Too many WHEN lines", 256)
    # Gates named by WHEN lines: 2048 in all.
    def watched(last):
        many = " + ".join(["@G%d" % i for i in range(1000)])
        few = " + ".join(["@G%d" % i for i in range(last)])
        return "WHEN %s > 0 THEN END\nWHEN %s > 0 THEN END\nWHEN %s > 0 THEN END\n" % (many, many, few)
    eq(len(mpbasic.Basic(watched(48)).gates()), 1000)
    fails(watched(49), "Too many gates in WHEN lines", 3)
    # Words: 255.
    def words(n):
        return dict([("W%d" % i, lambda i=i: i) for i in range(n)])
    ok("PRINT W254()", "254", modules=words(255))
    try:
        mpbasic.Basic("PRINT 1", modules=words(256))
        raise AssertionError("256 words were taken")
    except ValueError:
        pass
    # Elements of arrays: what the host says, 1000 if it says nothing.
    ok("DIM A(499), B(499)\nA(499) = 7\nPRINT A(499) + B(499)", "7")
    fails("DIM A(499), B(499)\nDIM C(0)", "Too many array elements (C)", 2)


# -----------------------------------------------------------------------------
# Numbers


def test_numbers_at_the_edge():
    check_table([
        # Integers are exact up to 64 bits, and floating point beyond.
        ("PRINT 9223372036854775807", "9223372036854775807"),
        ("PRINT 9223372036854775807 + 1", "9.22337e+18"),
        ("PRINT -9223372036854775807 - 2", "-9.22337e+18"),
        ("PRINT 9223372036854775807 * 9223372036854775807", "8.50706e+37"),
        ("PRINT ABS(-9223372036854775807 - 1)", "9.22337e+18"),
        ("X = -9223372036854775807 - 1\nPRINT -X", "9.22337e+18"),
        ("PRINT 2 ^ 62, 2 ^ 63 > 0, 2 ^ 64 > 0", "461168601842738790411"),
        # % takes the whole parts, whatever their size.
        ("PRINT 7 % 3, -7 % 3, 7 % -3, -7 % -3", "1-11-1"),
        ("PRINT 7.9 % 2.9, -7.9 % 2", "1-1"),
        ("PRINT 2147483647 % 10, 2147483648 % 10, 4294967296 % 10", "786"),
        ("PRINT 1700000000123 % 1000, 9223372036854775807 % 1000", "123807"),
        ("PRINT -1700000000123 % 1000, -2147483648 % -1", "-1230"),
        # The bit operators work on 32 bits.
        ("PRINT 4294967295 & 255, 4294967296 & 255, ~0, ~-1", "2550-10"),
        ("PRINT 1 << 31, 1 << 30, -1 >> 31, -8 >> 1", "-21474836481073741824-1-4"),
        # A number of bits that is not one of the 32 shifts everything out.
        ("PRINT 1 << 32, 1 << 64, 1 << 4294967297, 1 << 1e30, 1 << -1", "00000"),
        ("PRINT 8 >> 32, -8 >> 32, -8 >> 4294967297, 8 >> -1", "0-1-18"),
        # A bit that is not one of the 32 is no bit: nothing changes.
        ("X = 5\nSETBIT X, 31\nPRINT X", "-2147483643"),
        ("X = 5\nSETBIT X, 32\nRESETBIT X, -1\nTOGGLEBIT X, 4294967296\nSETBIT X, 1e30\nPRINT X", "5"),
        # Floating point runs out too. (What is expected here holds with the
        # 32-bit floats of an ESP32 as with the 64-bit ones of a computer.)
        ("PRINT 1e308 * 10, -1e308 * 10", "inf-inf"),
        ("PRINT 1e400, 1e-400", "inf0"),
        ("X = 1e308 * 10\nX = X - X\nIF X = X THEN PRINT 1 ELSE PRINT 0", "0"),
        # STR and VAL.
        ("STR $S, 10, 9223372036854775807\nPRINT $S", "9223372036854775807"),
        ("STR $S, 10, 1152921504606846976 + 0.5\nPRINT $S", "1152921504606846976"),
        ("STR $S, 10, 1e30\nPRINT $S", "1e+30"),
        ("STR $S, 10, -12.9\nPRINT $S", "-12"),
        ("STR $S, 16, -1\nPRINT $S", "ffffffff"),
        ("STR $S, 8, 4294967295\nPRINT $S", "37777777777"),
        ("STR $S, 4294967312, 255\nPRINT $S", "255"),
        ('VAL N, 16, "ffffffff"\nPRINT N', "-1"),
        ('VAL N, 16, "%s"\nPRINT N' % ("f" * 100), "-1"),
        ('VAL N, 10, "%s"\nPRINT N > 1e29' % ("9" * 30), "1"),
        ('VAL N, 10, "1e999"\nPRINT N', "inf"),
        ('VAL N, 4294967312, "ff"\nPRINT N', "0"),
        # MID.
        ('MID $S, "hello", 5, 1\nPRINT $S', "o"),
        ('MID $S, "hello", 6, 1\nPRINT "[", $S, "]"', "[]"),
        ('MID $S, "hello", 2, 1000000\nPRINT $S', "ello"),
        ('MID $S, "hello", 2, 4294967297\nPRINT $S', "ello"),
        ('MID $S, "hello", 4294967297, 2\nPRINT "[", $S, "]"', "[]"),
        ('MID $S, "hello", 1e30, 1e30\nPRINT "[", $S, "]"', "[]"),
        # A loop whose end can not be reached does not hang the program.
        ("FOR I = 1 TO 1e308 * 10\nIF I = 3 THEN EXITFOR\nNEXT\nPRINT I", "3"),
        ("FOR I = 3 TO 1 STEP 1e308 * 10\nNEXT\nPRINT I", "3"),
        # Times: what makes no sense is taken as no time, or as the longest.
        ("WAIT -5\nPRINT 1", "1"),
        ("X = 1 AFTER -5\nWAIT 0.01\nPRINT X", "1"),
    ])
    check_errors([
        ("PRINT 1 % 0", "Division by zero", 1),
        ("PRINT 1 % 0.9", "Division by zero", 1),
        ("PRINT 1 / (2147483648 % 2147483648)", "Division by zero", 1),
        ("PRINT (1e308 * 10) % 2", "can't convert inf to int", 1),
        ("PRINT FLOOR(1e308 * 10)", "can't convert inf to int", 1),
        ("STR $S, 10, 1e308 * 10", "can't convert inf to int", 1),
        ("PRINT 1 << (1e308 * 10)", "can't convert inf to int", 1),
        ("DIM A(1e308 * 10)", "can't convert inf to int", 1),
        ("PRINT SQRT(-1)", "math domain error", 1),
        ("PRINT LN(0)", "math domain error", 1),
        ('MID $S, "hello", 0, 1', "Parameter should be greater than 0", 1),
        ('MID $S, "hello", 1, 0', "Parameter should be greater than 0", 1),
        ('MID $S, "hello", -4294967295, 1', "Parameter should be greater than 0", 1),
        ('MID $S, "hello", 1, -4294967295', "Parameter should be greater than 0", 1),
        ("FOR I = 1 TO 3 STEP 0\nNEXT", "STEP value can not be zero", 1),
        ("DIM A(3)\nA(4294967296) = 1", "Index out of range (A)", 2),
        ("DIM A(3)\nA(-4294967295) = 1", "Index out of range (A)", 2),
        ("DIM A(3)\nPRINT A(1e30)", "Index out of range (A)", 2),
        ("DIM A(4294967296)", "Too many array elements (A)", 1),
        ("PRINT 0x%s" % ("f" * 17), "Invalid number (0x%s)" % ("f" * 17), 1),
    ])
    # A negative number to a power that is not whole has no result among the
    # numbers of the language: it is an error, the same one wherever it is
    # used, and not a value of a kind the program can do nothing with.
    for src in ("PRINT -8 ^ 0.5", "X = -8 ^ 0.5", "X = -8 ^ 0.5 + 1", "IF -8 ^ 0.5 > 1 THEN PRINT 1", "$S = \"a\"\nX = -8 ^ 0.5",
                "X = -2\nY = X ^ -0.5", "PRINT -1e30 ^ 1.5", "PUSH -8 ^ 0.5", "@G = -8 ^ 0.5", "X = W(-8 ^ 0.5)"):
        fails(src, "Negative number to a power that is not whole", src.count("\n") + 1,
              modules={"W": lambda v: 1}, write=lambda name, v: None)
    check_table([
        ("PRINT -8 ^ 2, \" \", -8 ^ 3, \" \", -8 ^ -1, \" \", -8 ^ 2.0, \" \", -8 ^ 0", "64 -512 -0.125 64 1"),
        ("PRINT 0 ^ 0.5, \" \", 8 ^ (1 / 3), \" \", -0.5 ^ 2", "0 2 0.25"),
    ])
    # No WAIT and no AFTER is longer than two days, whatever is asked for.
    for src in ("WAIT 1e30", "WAIT 1e308 * 10", "X = 1 AFTER 1e30\nEND"):
        vm = mpbasic.Basic(src)
        ms = vm.run()
        assert 172790000 < ms <= 172800000, (src, ms)


# -----------------------------------------------------------------------------
# Text that is not a program


CORPUS = [
    'REM As the README starts\nWHEN @MOISTURE < 30 THEN\n    W 5, 1\n    PRINT $TIME, " watering\\n"\n    WAIT 10\n    @PUMP = 0 AFTER 0.5\n    WAIT 60\nEND\n',
    'DIM A(9), $N(3)\nFOR I = 0 TO 9 STEP 2\nA(I) = I * 1.5 + 0x1F\nNEXT\n$N(1) = "é🙂" + "x"\nPRINT A(4), UBOUND(A), $N(1)\n',
    '10 X = X + 1\nIF X < 5 THEN GOTO 10 ELSE PRINT "done ", X\nGOSUB 90\nEND\n90 PUSH X\nPOP Y\nRETURN\n',
    'IF @A > 1 AND NOT @B = 2 THEN\nPRINT 1\nELSEIF MAX(@A, 3) >= 3 OR ~X << 2 THEN\nPRINT 2\nELSE\nPRINT 3\nENDIF\n',
    '$S = "abc"\nSTRCAT $S, "def", 5\nMID $M, $S, 2, 3\nUCASE $M\nSTRLEN N, $M\nSTR $H, 16, 255\nVAL V, 10, "2.5"\nSTRCMP C, $M, $S\nPRINT $M, N, $H, V, C\n',
    'X = W(1, "two", 3.5)\nW 1, 2\n$T = $RESULT\nSETBIT X, 3\nTOGGLEBIT @G, 1\nREADGATE @G\nNOAFTER X\nPRINT $TIME, $DATE, CLOCK, YEAR\n',
]


def test_cut_anywhere():
    # A program that stops in the middle of anything, or that lost a piece,
    # is a program with a mistake: it is told so, or it runs.
    words = {"W": lambda *args: len(args)}
    gates = {"read": lambda name: 3, "write": lambda name, value: None}
    for src in CORPUS:
        # As it is, it is a good program.
        mpbasic.Basic(src, out=lambda text: None, modules=words, **gates).run(300)
        data = src.encode()
        for i in range(len(data)):
            harmless(data[:i], modules=words, **gates)
            harmless(data[:i] + data[i + 1:], modules=words, **gates)
            harmless(data[:i] + b'"' + data[i:], modules=words, **gates)
            harmless(data[:i] + b"(" + data[i:], modules=words, **gates)
            harmless(data[:i] + b"\x00" + data[i:], modules=words, **gates)
            harmless(data[:i] + b"\xf0" + data[i:], modules=words, **gates)


def test_bytes_that_are_not_text():
    ok("", "")
    ok("\x00PRINT 1", "")
    ok("PRINT 1\n\x00PRINT 2", "1")
    ok(" \t \r\n\r\r", "")
    ok("PRINT 1\rPRINT 2\r\nPRINT 3", "123")
    ok("\ufeffPRINT 1", "1")
    ok("PRINT 1\x1aPRINT 2", "1")
    fails('PRINT "a\x00b"', 'Missing string termination character (")', 1)
    for data in (bytes(range(1, 256)), bytes(range(255, 0, -1)), b"\xff\xfe\xfd", b"\xc0\x80\xe0\x80\x80\xf0\x80\x80\x80",
                 b"\xed\xa0\x80\xf4\x90\x80\x80", b"PRINT 1\n\xf0", b'PRINT "\xc3', b"@\xff = 1", b"$\xe2\x82 = 1", b"\xe2\x82\xac"):
        harmless(data)
        for i in range(len(data)):
            harmless(data[i:])
            harmless(b'$S = "' + data[i:i + 9] + b'"\nSTRLEN N, $S\nMID $M, $S, 2, 3\nUCASE $S\nPRINT $S, $M, N')
    # Bytes that are no character count as one each, and come out as "?".
    ok(b'$S = "a\xff\xfeb"\nSTRLEN N, $S\nPRINT N, $S', "4a??b")
    ok(b'$S = "a\xf0\x9f"\nSTRLEN N, $S\nPRINT N', "3")
    # A string may hold any character, the one of code zero too.
    words = {"W": lambda: "a\x00bc"}
    ok('$S = W()\nSTRLEN N, $S\nMID $M, $S, 3, 2\nPRINT N, $M, $S = "a"', "4bc0", modules=words)


# -----------------------------------------------------------------------------
# A host that misbehaves


def raises(kind, f, *args):
    try:
        f(*args)
    except kind as e:
        return e
    raise AssertionError("%s was not raised" % kind.__name__)


def test_host_changes_what_a_statement_uses():
    box = {}

    def program(src, **words):
        box["vm"] = mpbasic.Basic(src, out=lambda text: None, modules=words)
        return box["vm"]

    def shrink():
        box["vm"].set("A", [1])
        return 7

    def number():
        box["vm"].set("A", 3)
        return 7

    def grow():
        box["vm"].set("A", list(range(900)))
        return 7

    # The place of a value is looked for when the value is known, not before.
    eq(raises(mpbasic.BasicError, program("DIM A(9)\nA(5) = W()", W=shrink).run).args[:2], ("Index out of range (A)", 2))
    eq(raises(mpbasic.BasicError, program("DIM A(9)\nA(5) = W()", W=number).run).args[:2], ("(A) is not an array", 2))
    eq(raises(mpbasic.BasicError, program("DIM A(9)\nX = W() + A(5)", W=shrink).run).args[:2], ("Index out of range (A)", 2))
    vm = program("DIM A(9)\nA(5) = W()\nA(899) = A(5) + 1", W=grow)
    vm.run()
    eq((vm.get("A")[5], vm.get("A")[899]), (7, 8))
    # An async word: the array changes while its result is awaited.
    async def later():
        return 7

    vm = program("DIM A(9)\nA(5) = W()\nPRINT 1", W=later)
    vm.run()
    vm.set("A", [1])
    eq(raises(mpbasic.BasicError, vm.resume, 7).args[:2], ("Index out of range (A)", 2))
    eq(vm.state(), mpbasic.STOPPED)
    # The variable of a FOR loop.
    vm = program("FOR I = 1 TO 3\nW\nNEXT", W=lambda: box["vm"].set("I", [1, 2]))
    eq(raises(mpbasic.BasicError, vm.run).args[:2], ("(I) is an array: it needs an index", 3))
    # What set() does not take.
    vm = program('DIM A(9), $T(2)\n$S = ""\nX = 1\nPRINT @G, $TIME')
    vm.run()
    raises(ValueError, vm.set, "A", list(range(1001)))
    raises(TypeError, vm.set, "A", [[1]])
    raises(TypeError, vm.set, "A", ["a"])
    raises(TypeError, vm.set, "$T", ["a", 1])
    raises(TypeError, vm.set, "X", "a")
    raises(TypeError, vm.set, "$S", 1)
    raises(TypeError, vm.set, "$S", "a" * 256)
    raises(TypeError, vm.set, "X", {})
    raises(ValueError, vm.set, "@G", 1)
    raises(ValueError, vm.set, "$TIME", "x")
    raises(KeyError, vm.set, "N" * 300, 1)
    raises(KeyError, vm.set, "", 1)
    raises(KeyError, vm.get, "N" * 300)
    raises(TypeError, vm.set, 5, 1)
    eq(vm.update("N" * 300, 1), False)
    eq(len(vm.get("A")), 10)
    # Names as long as they can be, in the dict of all the variables.
    vm = program("%s = 1\n$%s = \"a\"\nPRINT @%s" % ("N" * 47, "N" * 46, "G" * 46))
    eq(sorted([len(name) for name in vm.vars()]), [47, 47, 47])


def test_host_calls_back_in():
    box = {}

    def program(src, **options):
        box["vm"] = mpbasic.Basic(src, **options)
        return box["vm"]

    def inner(method, *args):
        return lambda *ignored: getattr(box["vm"], method)(*args)

    busy = "program is already running"
    # run() and tick() do not start again from inside what they called.
    for method in ("run", "tick"):
        eq(error_of_vm(program("W", modules={"W": inner(method)})), (busy, 1))
        eq(error_of_vm(program("PRINT @G", read=inner(method))), (busy, 1))
        eq(error_of_vm(program("@G = 1", write=inner(method))), (busy, 1))
        eq(error_of_vm(program("PRINT 1", out=inner(method))), (busy, 1))
        eq(error_of_vm(program("PRINT $TIME", localtime=inner(method))), (busy, 1))
        eq(error_of_vm(program("INPUT X", input=inner(method))), (busy, 1))
    eq(error_of_vm(program("W", modules={"W": inner("resume", 1)})), ("program is not waiting for a result", 1))
    # stop() from inside: the statement in progress is left as it is, and no
    # other runs. test_stop_is_final has the rest.
    out = []
    vm = program("DIM A(3)\nA(1) = W() + W() * 2\nPRINT 5", out=out.append, modules={"W": lambda: box["vm"].stop() or 1})
    eq((vm.run(), vm.state(), vm.get("A")[1], out), (None, mpbasic.STOPPED, 0, []))
    # The calls that only look, or tell, are welcome.
    def look():
        vm = box["vm"]
        return len(vm.vars()) + vm.get("X") + len(vm.gates()) + vm.line() + vm.state() + vm.update("G", 5) + vm.poll()

    vm = program("X = 1\nX = X + W()\nWHEN @G > 0 THEN X = X + 100", read=lambda name: 5, modules={"W": look})
    vm.run()
    assert vm.get("X") > 100, vm.get("X")
    # A read that fails inside a poll() the word hides: the program is over.
    def read(name):
        raise ValueError("no")

    def hide():
        try:
            box["vm"].poll()
        except mpbasic.BasicError:
            return 1

    written = []
    vm = program("@OUT = W()\nY = 1\nWHEN @G > 0 THEN X = 1", read=read, write=lambda *a: written.append(a),
                 modules={"W": hide})
    eq((vm.run(), vm.state(), vm.get("Y"), written), (None, mpbasic.STOPPED, 0, []))
    # And the run() it was called from is still the one that is running.
    def hide_and_run():
        hide()
        return box["vm"].run()

    vm = program("Y = W()\nWHEN @G > 0 THEN X = 1", read=read, modules={"W": hide_and_run})
    eq(error_of_vm(vm), (busy, 1))
    # Calls at the wrong moment.
    vm = program("PRINT 1", out=lambda text: None)
    raises(RuntimeError, vm.resume, 1)
    vm.run()
    raises(RuntimeError, vm.resume, 1)
    eq((vm.run(), vm.tick(), vm.poll(), vm.update("G", 1), vm.state()), (None, None, False, False, mpbasic.STOPPED))

    async def later():
        return 1

    vm = program("X = W()\nPRINT X", out=lambda text: None, modules={"W": later})
    first = vm.run()
    assert vm.run() is first and vm.tick() is None and vm.state() == mpbasic.AWAITING
    vm.stop()
    raises(RuntimeError, vm.resume, 1)
    vm = program("X = W()\nPRINT X", out=lambda text: None, modules={"W": later})
    vm.run()
    eq(raises(mpbasic.BasicError, vm.resume, [1]).args[1], 1)
    eq(vm.state(), mpbasic.STOPPED)


def test_stop_is_final():
    # stop() may be called from inside what the program called: a callback, a
    # word. From then on the program does nothing: it does not finish the
    # statement that made the call, which would write what it had worked out,
    # call the next word or go on to wait, and nothing takes it out of
    # STOPPED. Each line: the program, the callback that stops it the first
    # time it is called, and what the host does around the program.
    box = {}

    def play(src, stop_in, updates=(), reads={}, poll=False):
        written, called = [], []
        ticks = Counter(0)
        stopped = [False]

        def stop_here(where):
            if where == stop_in and not stopped[0]:
                stopped[0] = True
                box["vm"].stop()

        def read(gate):
            stop_here("read")
            return reads.get(gate, 0.01)

        def write(gate, value):
            written.append((gate, stopped[0]))
            stop_here("write")

        async def answer():
            return 1

        def ask(prompt=None):
            stop_here("ask")
            return answer()

        def word():
            called.append(stopped[0])
            stop_here("word")
            return 1

        vm = box["vm"] = mpbasic.Basic(src, read=read, write=write, out=lambda text: stop_here("out"), input=ask,
                                       ticks_ms=ticks, modules={"W": word, "ASK": ask})
        for gate, value in updates:
            vm.run()
            vm.update(gate, value)
        states = []
        for _ in range(6):
            r = vm.run()
            if hasattr(r, "close"):
                r.close()
            if stopped[0]:
                states.append((r, vm.state()))
            ticks.step(40)
            if vm.state() != mpbasic.READY:
                vm.tick()
            if poll:
                vm.poll()
        assert stopped[0], src
        late = [gate for gate, after in written if after] + [after for after in called if after]
        eq((src, late, [s for s in states if s != (None, mpbasic.STOPPED)]), (src, [], []))
        # And what is said to a program that is stopped is not heard.
        eq((vm.update("A", 5), vm.poll(), vm.tick(), vm.run(), vm.state()), (False, False, None, None, mpbasic.STOPPED))
        raises(RuntimeError, vm.resume, 1)

    two_whens = "END\nWHEN @A > 0 THEN @X = 1\nWHEN @B > 0 THEN @Y = 1\n"
    play("WAIT @DELAY\n@RELAY = 1\n", "read")
    play("@RELAY = 1 AFTER @DELAY\nWAIT 1\n", "read")
    play("@RELAY = @DELAY\n", "read")
    play(two_whens, "read", updates=[("A", 1), ("B", 1)], reads={"A": 1, "B": 1})
    play(two_whens, "read", updates=[("A", 1), ("B", 1)], reads={"A": 0, "B": 1})
    play("END\nWHEN @A > 0 THEN @X = 1\n", "read", reads={"A": 1}, poll=True)
    play("INPUT X\n@RELAY = 1\n", "ask")
    play("INPUT @RELAY\n", "ask")
    play("X = ASK()\n@RELAY = 1\n", "ask")
    play("ASK\n@RELAY = 1\n", "ask")
    play("X = W()\n@RELAY = 1\n", "word")
    play("@RELAY = W()\n", "word")
    play("X = W() + W()\n", "word")
    play("W\nW\n", "word")
    play("IF W() THEN @RELAY = 1\n", "word")
    play("FOR I = 1 TO W() + 3\n@RELAY = I\nNEXT\n", "word")
    play("X = W()\nEND\nWHEN @A > 0 THEN @X = 1\n", "word", updates=[("A", 1)], reads={"A": 1})
    play("PRINT 1\n@RELAY = 1\n", "out")
    play("PRINT 1, W()\n", "out")
    play("@A = 1\n@B = 1\n", "write")
    play("@B = 1 AFTER 0.01\n@A = 1\nWAIT 1\n", "write")
    play("@A = 1 AFTER 0.01\n@B = 1 AFTER 0.01\nWAIT 1\n@C = 1\n", "write")

    # A callback that stops the program and then fails: the failure is told.
    def stop_and_fail(name):
        box["vm"].stop()
        raise ValueError("sensor gone")

    vm = box["vm"] = mpbasic.Basic("X = @T\n", read=stop_and_fail)
    eq((error_of_vm(vm), vm.state()), (("sensor gone", 1), mpbasic.STOPPED))

    # Even the two callbacks no program is expected to be stopped from, the
    # clock and the calendar, leave it stopped: it does not go on to wait.
    written = []
    ticks = Counter(0)

    def clock():
        if ticks.now:
            box["vm"].stop()
        return ticks()

    vm = box["vm"] = mpbasic.Basic("WAIT 0.01\n@RELAY = 1\n", ticks_ms=clock, write=lambda *a: written.append(a))
    ticks.step(5)
    eq((vm.run(), vm.state()), (None, mpbasic.STOPPED))
    ticks.step(50)
    eq((vm.run(), vm.tick(), vm.state(), written), (None, None, mpbasic.STOPPED, []))

    def calendar():
        box["vm"].stop()
        return (2026, 12, 25, 10, 0, 0, 4, 359)

    for src in ("X = YEAR\n@RELAY = X\n", "@RELAY = 1 AFTER YEAR - 2025\nWAIT 2\n", "WAIT YEAR - 2025\n@RELAY = 1\n"):
        ticks = Counter(0)
        vm = box["vm"] = mpbasic.Basic(src, localtime=calendar, ticks_ms=ticks, write=lambda *a: written.append(a))
        eq((src, vm.run(), vm.state()), (src, None, mpbasic.STOPPED))
        ticks.step(5000)
        eq((src, vm.run(), vm.tick(), vm.state(), written), (src, None, None, mpbasic.STOPPED, []))

    # And the statement that asked is left there, as with any other callback:
    # what it had worked out is not stored, and it does not ask again.
    asked = []

    def calendar_once():
        asked.append(1)
        if len(asked) == 1:
            box["vm"].stop()
        return (2026, 12, 25, 10, 30, 0, 4, 359)

    for src, name, kept in (("X = YEAR + MONTH\n@RELAY = 1\n", "X", 0),
                            ("$S = $TIME + $DATE\n@RELAY = 1\n", "$S", ""),
                            ("X = 7\nIF HOUR = 10 AND MINUTE = 30 THEN X = 8\n@RELAY = 1\n", "X", 7)):
        del asked[:]
        vm = box["vm"] = mpbasic.Basic(src, localtime=calendar_once, write=lambda *a: written.append(a))
        eq((src, vm.run(), len(asked), vm.state(), written), (src, None, 1, mpbasic.STOPPED, []))
        eq((src, vm.get(name), len(asked)), (src, kept, 1))
    # The host itself may still ask a stopped program for the time it shows.
    vm = box["vm"] = mpbasic.Basic("$S = $TIME\n", localtime=calendar_once)
    del asked[:]
    eq((vm.run(), vm.state(), vm.get("$S"), vm.get("$TIME"), len(asked)), (None, mpbasic.STOPPED, "", "10:30:00", 2))

    def clock_thrice():
        asked.append(1)
        if len(asked) == 3:
            box["vm"].stop()
        return len(asked)

    del asked[:]
    vm = box["vm"] = mpbasic.Basic("X = CLOCK + CLOCK\n@RELAY = 1\n", ticks_ms=clock_thrice,
                                   write=lambda *a: written.append(a))
    eq(len(asked), 1)   # when the program is loaded
    eq((vm.run(), vm.get("X"), len(asked), vm.state(), written), (None, 0, 3, mpbasic.STOPPED, []))
    # A stopped program does not ask the host what time it is either.
    eq((vm.run(), vm.tick(), vm.poll(), len(asked)), (None, None, False, 3))


def error_of_vm(vm):
    try:
        vm.run()
    except mpbasic.BasicError as e:
        return e.args[0], e.args[1]
    raise AssertionError("no error")


def test_host_gives_nonsense():
    refused = "Value from Python is not a number or a string of up to 255 bytes"

    class Odd(int):
        def __eq__(self, other):
            raise KeyError("odd")

    class Silent(Exception):
        def __str__(self):
            raise ValueError("no text")

    def silent():
        raise Silent()

    for value in ([1], (1, 2), {}, object(), Odd(5), "x" * 256, b"x" * 256, lambda: 1, mpbasic):
        fails("X = W()", refused, 1, modules={"W": lambda value=value: value})
        fails("PRINT @G", refused, 1, read=lambda name, value=value: value)
        fails("INPUT X", refused, 1, input=lambda prompt, value=value: value)
        vm = mpbasic.Basic("WHEN @G > 0 THEN X = 1")
        raises(TypeError, vm.update, "G", value)
    # What is taken: None and False are 0, True is 1, bytes are text.
    ok("X = W()\nPRINT X", "0", modules={"W": lambda: None})
    ok("X = W()\nPRINT X + 1", "2", modules={"W": lambda: True})
    ok("$S = W()\nPRINT $S", "a?b", modules={"W": lambda: b"a\xffb"})
    ok("X = W()\nPRINT X > 1e29", "1", modules={"W": lambda: 10 ** 30})
    # An exception of the host's that can not even say what it is.
    e = raises(mpbasic.BasicError, mpbasic.Basic("X = 1\nW", modules={"W": silent}).run)
    eq((e.args[0], e.args[1], type(e.args[2])), ("Silent", 2, Silent))
    # Callbacks that are not functions, or give what makes no sense.
    for options in ({"read": 5}, {"out": 5}, {"localtime": 5}, {"localtime": lambda: 5}, {"localtime": lambda: (1, 2)},
                    {"localtime": lambda: ("a",) * 8}, {"localtime": lambda: (10 ** 30,) * 8}, {"ticks_ms": 5},
                    {"ticks_ms": lambda: "a"}, {"ticks_ms": lambda: 1.5}, {"ticks_ms": lambda: 10 ** 30}):
        try:
            if "out" not in options:
                options["out"] = lambda text: None
            mpbasic.Basic("PRINT @G, $TIME, $DATE, YEAR\nWAIT 0.01\nX = 1 AFTER 1", **options).run()
            raise AssertionError("no error with %r" % options)
        except (mpbasic.BasicError, TypeError):
            pass
    fails("W", "'int' object isn't callable", 1, modules={"W": 5})
    # A field of the calendar is a whole number or it is refused, wherever the
    # program asks for it: as a number as well, where it would otherwise get
    # into the program as it came, a string of any length included.
    whole = "a whole number is needed"
    for value in ("x" * 300, "x" * 3000, "a", 1.5, [1], None, 10 ** 30):
        calendar = {"localtime": lambda value=value: (value,) * 8, "write": lambda name, v: None}
        for word in ("YEAR", "MONTH", "DAY", "HOUR", "MINUTE", "SECOND"):
            fails("X = %s" % word, whole, 1, **calendar)
            fails("PUSH %s\nPOP $S\nUCASE $S" % word, whole, 1, **calendar)
            fails("@G = %s" % word, whole, 1, **calendar)
            fails("PRINT %s(0) + 1" % word, whole, 1, **calendar)
            fails("PRINT $%s" % word, whole, 1, **calendar)
    # A number too big for the place it is given for is refused, not cut: in
    # a native module as in a firmware.
    vm = mpbasic.Basic("X = 1")
    for steps in (10 ** 30, 1.5, "9", None):
        raises(TypeError, vm.run, steps)
    for elements in (10 ** 30, 1.5, "9"):
        raises(TypeError, lambda: mpbasic.Basic("X = 1", elements=elements))
    eq((vm.run(), vm.get("X")), (None, 1))
    # What Basic() itself refuses.
    for program in (5, None, bytearray(b"PRINT 1"), memoryview(b"PRINT 1"), ["PRINT 1"]):
        raises(TypeError, mpbasic.Basic, program)
    class Pairs:
        # What stands for a dict of words, with items that are not pairs.
        def __init__(self, *pairs):
            self.pairs = pairs

        def items(self):
            return list(self.pairs)

    for options in ({"elements": -1}, {"elements": 10 ** 9}, {"modules": {"PRINT": len}}, {"modules": {"": len}},
                    {"modules": {"W" * 48: len}}, {"modules": {"A B": len}}, {"modules": {5: len}}, {"modules": 5},
                    {"modules": Pairs(())}, {"modules": Pairs(("A",))}, {"modules": Pairs(("A", len, 1))},
                    {"modules": Pairs(("A", len), ("B",))}, {"modules": Pairs("A")}, {"modules": Pairs(5)},
                    {"nonsense": 1}):
        try:
            mpbasic.Basic("PRINT 1", **options)
            raise AssertionError("taken: %r" % options)
        except (TypeError, ValueError):
            pass
    # The interpreter keeps the text of the program, so the host need not.
    vm = mpbasic.Basic("".join(["X", " = ", "X + 1\n"] * 40))
    gc.collect()
    spare = [bytearray(64) for _ in range(300)]
    vm.run()
    eq((vm.get("X"), len(spare)), (40, 300))
    # A pair that is one keeps working.
    ok("X = A(3)\nPRINT X", "6", modules=Pairs(("A", lambda n: n * 2)))


# -----------------------------------------------------------------------------
# The garbage collector, whenever it likes


def collecting(src, **options):
    """What `src` prints, or the message of its error, with the garbage
    collector run at every allocation the program makes."""
    buf = []
    vm = mpbasic.Basic(src, out=buf.append, **options)
    gc.collect()
    usual = gc.threshold()
    gc.threshold(0)
    try:
        vm.run(-1)
    except mpbasic.BasicError as e:
        buf = ["error: ", e.args[0]]
    finally:
        gc.threshold(usual)
    return "".join(buf)


def test_the_collector_may_run_at_any_allocation():
    # A string made on the way (a literal, two pieces joined, what a word or
    # INPUT gave) belongs to nobody but the statement that is using it, and
    # the collector takes only a pointer to the start of a block for a
    # reference to it. A new object made out of a piece of such a string,
    # with a pointer into its middle as all that is left of it, would be made
    # out of memory already given back: the piece is copied first.
    if not hasattr(gc, "threshold"):
        return
    text = "abcdefghijklmnopqrstuvwxyz0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ"
    for size in (8, 15, 16, 17, 31, 32, 40, 62):
        whole, half = text[:size], size // 2
        for first in (2, 3, 9, 17):
            for count in (1, 4, 16, 20):
                want = whole[first - 1:first - 1 + count]
                cut = "%d, %d\nPRINT $A" % (first, count)
                eq(collecting('MID $A, "%s", %s' % (whole, cut)), want)
                eq(collecting('MID $A, "%s" + "%s", %s' % (whole[:half], whole[half:], cut)), want)
                eq(collecting("MID $A, W(), %s" % cut, modules={"W": lambda: "".join((whole[:half], whole[half:]))}), want)

    def shown(number):
        # As PRINT shows it: an integer is exact up to 64 bits.
        return str(number) if isinstance(number, int) and -2 ** 63 <= number < 2 ** 63 else "%g" % number

    for lead in (" ", "   ", "-", " -", "  +", " " * 15, " " * 16 + "-", " " * 17):
        sign = -1 if "-" in lead else 1
        for digits in ("7", "12345678901", "12345678901234", "1234567890123456789012", "23.5", "3.25e10",
                       "0.000123456789"):
            number = sign * (float(digits) if "." in digits or "e" in digits else int(digits))
            want = shown(number)
            eq(collecting('VAL X, 10, "%s%s"\nPRINT X' % (lead, digits)), want)
            eq(collecting('VAL X, 10, "%s" + "%s"\nPRINT X' % (lead, digits)), want)
            eq(collecting("VAL X, 10, W()\nPRINT X", modules={"W": lambda: "".join((lead, digits))}), want)
            eq(collecting("INPUT X\nPRINT X", input=lambda prompt: "".join((lead, digits))), want)
            eq(collecting('VAL X, 16, "%s" + "%s"\nPRINT X' % (lead, "7f")), shown(sign * 127))
    # Bytes the host gives become text: a view of a part of them too, which
    # points into the middle of what it is a view of.
    words = {"W": lambda: memoryview(bytearray(text.encode()))[5:45]}
    for _ in range(20):
        eq(collecting("$S = W()\nPRINT $S", modules=words), text[5:45])
        eq(collecting('$S = "<" + W() + ">"\nPRINT $S', modules=words), "<" + text[5:45] + ">")
        eq(collecting("PRINT @G", read=lambda name: memoryview(bytearray(text.encode()))[7:27]), text[7:27])
    # The other commands that make a string out of strings, for good measure.
    for size in (9, 16, 33, 60):
        a, b = text[:size], text[size:size + 9]
        eq(collecting('$S = "%s"\nSTRCAT $S, "%s" + "", 12345678901\nUCASE $S\nPRINT $S' % (a, b)),
           (a + b + "12345678901").upper())
        eq(collecting('STRCPY $S, "%s" + "%s", 1.5\nLCASE $S\nSTRLEN N, $S + "!"\nPRINT $S, N' % (a, b)),
           (a + b + "1.5").lower() + str(len(a + b) + 4))
        eq(collecting('STRCMP N, "%s" + "a", "%s" + "b"\nSTR $S, 16, 255\nPRINT N, $S' % (a, a)), "-1ff")


# -----------------------------------------------------------------------------
# Memory that runs out


def test_out_of_memory():
    # Wherever the memory ends, loading or running, it ends in an exception;
    # and when there is memory again, everything works as before.
    src = ('DIM A(20), $T(3)\nFOR I = 0 TO 20\nA(I) = I * 1.5 + 0.25\n$T(I % 3) = $T(I % 3) + "ab"\nNEXT\n'
           'WHEN @G > 0 THEN X = X + @G\n@OUT = 5\n@OUT = 0 AFTER 0\nPUSH 2.5\nPOP Q\n'
           'STR $H, 16, 255\nY = W(1, 2.5, "three") + 9223372036854775807\nPRINT A(4), $T(1), $H, Y > 0')

    def work():
        out = []
        vm = mpbasic.Basic(src, out=out.append, read=lambda name: 3, write=lambda name, value: None,
                           modules={"W": lambda *args: len(args) * 1.5})
        vm.run(2000)
        vm.poll()
        vm.run(2000)
        vm.vars()
        return "".join(out)

    def heap():
        return gc.mem_alloc() + gc.mem_free()

    want = work()
    room = 12288
    gc.collect()
    size_of_heap = heap()
    spare = bytearray(room)
    hold = []
    seen = {}
    grows = False
    try:
        # All the memory there is, but for `spare`.
        size = 1 << 20
        while size >= 16 and not grows:
            try:
                while not grows:
                    hold.append(bytearray(size))
                    # (Counting the heap takes long where it is megabytes.)
                    if size >= 4096 or len(hold) % 64 == 0:
                        grows = heap() > size_of_heap + 4096
            except MemoryError:
                size >>= 2
        if grows or heap() > size_of_heap + 4096:
            # The heap of this board takes more from the system when it is
            # short, as that of an ESP32 does: it can not be filled, and what
            # it takes the system does not get back. The next test has the
            # other way of running out.
            return
        # Closer together where there is least: that is where it happens. (And
        # fewer where the heap is megabytes: a collection of it takes long.)
        points = 12 if len(hold) > 400 else 48
        for i in range(points):
            free = room * i * i // (points * points)
            spare = None
            gc.collect()
            spare = bytearray(room - free)
            try:
                got = work()
                assert got == want, got
                kind = "ran"
            except MemoryError:
                kind = "MemoryError"
            except mpbasic.BasicError as e:
                # (With too little left to say what it was, the message is
                # the name of the exception.)
                assert isinstance(e.args[2], MemoryError), e.args
                kind = "MemoryError"
            seen[kind] = seen.get(kind, 0) + 1
    finally:
        del hold
        spare = None
        gc.collect()
    assert seen.get("MemoryError", 0) > 1 and seen.get("ran", 0) > 0, seen
    eq(work(), want)


def test_no_memory_from_any_moment_on():
    # The other way to run out: from one moment on, not a byte more. The
    # moment is each time the program calls the host, one after the other.
    try:
        from micropython import heap_lock, heap_unlock
    except ImportError:
        return
    src = ('DIM A(20), $T(3)\nFOR I = 0 TO 5\nA(I) = I * 1.5 + 0.25\n$T(I % 3) = $T(I % 3) + "ab"\n@OUT = I\nNEXT\n'
           'X = @G + 1\nPUSH 2.5\nPOP Q\nSTR $H, 16, 255\nY = W(1, 2.5, "three") + 9223372036854775807\n'
           'PRINT A(4), $T(1), $H, Y > 0\n@OUT = X\nZ = 1 AFTER 0\nWAIT 0\nWHEN @G > 0 THEN X = X + @G\n')
    state = {"calls": 0, "at": 0, "locked": False}
    out = []

    def touch():
        state["calls"] += 1
        if state["calls"] == state["at"]:
            state["locked"] = True
            heap_lock()

    def read(name):
        touch()
        return 3

    def write(name, value):
        touch()

    def word(*args):
        touch()
        return len(args) * 1.5

    def put(text):
        touch()
        out.append(text)

    def work(at):
        state["calls"] = 0
        state["at"] = at
        state["locked"] = False
        del out[:]
        try:
            vm = mpbasic.Basic(src, out=put, read=read, write=write, modules={"W": word})
            vm.run(2000)
            vm.poll()
            vm.run(2000)
            vm.tick()
            return "".join(out) + str(sorted(vm.vars().items()))
        finally:
            if state["locked"]:
                heap_unlock()

    want = work(0)
    calls = state["calls"]
    assert calls > 10, calls
    failed = 0
    for at in range(1, calls + 1):
        try:
            eq(work(at), want)
        except MemoryError:
            failed += 1
        except mpbasic.BasicError as e:
            # Whole, or not at all: and never one that holds itself, as the
            # one exception MicroPython keeps for this moment would.
            assert len(e.args) == 3 and e.args[2] is not e and isinstance(e.args[2], MemoryError), len(e.args)
            failed += 1
        # And with memory again, everything works as before.
        eq(work(0), want)
    assert failed == calls, (failed, calls)


# -----------------------------------------------------------------------------
# The C stack


def test_c_stack_is_bounded():
    # A program can not make the interpreter call itself without end: only an
    # expression nests, to a depth that is limited, and the rest is a loop.
    try:
        from micropython import stack_use
    except ImportError:
        return
    deepest = [0]

    def probe(*args):
        deepest[0] = max(deepest[0], stack_use())
        return 1

    def used(src):
        vm = mpbasic.Basic(src, modules={"W": probe})
        deepest[0] = 0
        vm.run(100000)
        assert deepest[0], src[:40]
        return deepest[0]

    flat = used("X = W()")
    # The deepest an expression goes, in the three ways there are.
    nested = max(used("X = %sW()%s" % ("(" * 23, ")" * 23)),
                 used("X = %s1%s" % ("W(" * 23, ")" * 23)),
                 used("DIM A(3)\nX = %sW()%s" % ("A(" * 22, ")" * 22)))
    # What counts is a 32-bit board, where a MicroPython task has 16 KB or so
    # in all. Measured, above what a plain statement takes: 3.2 KB on RISC-V
    # (ESP32-P4) and 4.2 KB on Xtensa (ESP32), whose way of calling a function
    # takes a third more. A computer has megabytes, and a build with
    # sanitizers uses several times as much: that is not what this is about.
    limit = 5120 if sys.maxsize < (1 << 32) else 65536
    assert nested - flat < limit, (flat, nested)
    # Everything else takes what one statement takes, however much there is.
    for src in ("%sX = W()" % ("IF 1 THEN " * 2000), "%sX = W()" % ("IF 0 THEN X = 0 ELSE " * 2000),
                "X = 1%s + W()" % (" + 1" * 2000), "X = W(%s)" % ", ".join(["1 + 1"] * 8),
                "N = 25\nGOSUB 10\nEND\n10 D = D + 1\nIF D < N THEN GOSUB 10\nIF D = N THEN X = W()\nRETURN",
                "".join(["FOR I%d = 1 TO 1\n" % i for i in range(25)]) + "X = W()\n" + "NEXT\n" * 25,
                "IF 1 THEN\n" * 32 + "X = W()\n" + "ENDIF\n" * 32):
        assert used(src) - flat < limit // 8, (src[:30], used(src) - flat)


# -----------------------------------------------------------------------------
# Time


def test_called_from_deep_inside_python():
    # MicroPython looks at the C stack when a Python function is called, and
    # the interpreter goes on from there as deep as an expression goes: so it
    # looks too. With no room left it refuses, as any call made that deep is
    # refused. A board used to restart here.
    n = 23
    kinds = (
        # Expressions as deep as they get, with and without a call in them.
        (True, "DIM A(3)\nX = X + 1\nY = %s\n" % ("A(" * n + "1" + ")" * n), {}),
        (True, "X = X + 1\nY = %s\n" % ("(" * n + "1" + ")" * n), {}),
        (True, "X = X + 1\nY = %s1\n" % ("-" * n), {}),
        (True, "X = X + 1\nY = %s\n" % ("W(" * n + "-1" + ")" * n), {"modules": {"W": abs}}),
        (True, "X = X + 1\nY = %s\n" % ("W(" * n + "-1" + ")" * n), {"modules": {"W": lambda x: x}}),
        # And what is not deep at all: it has only what the firmware keeps.
        (False, 'X = X + 1\n$A = "%s"\n$B = $A + "%s"\nSTRCAT $A, "x", 1.5, 7\nMID $C, $B, 3, 200\nUCASE $C\n'
                'STR $S, 2, 4294967295\nVAL V, 16, "FFFFFFFF"\nSTRCMP R, $A, $B\nSTRLEN L, $B\n' % ("é" * 60, "z" * 100), {}),
        (False, 'X = X + 1\nPRINT "%s", 1.5, 10 / 4, $TIME, $DATE, 99999999999, "%s"\n' % ("a" * 100, "b" * 100),
         {"out": [].append}),
        (False, "X = X + 1\n@G = @H + 1\nREADGATE @G\nY = 1 AFTER 0\nWAIT 0\nINPUT Z\nEND\nWHEN @G > 0 THEN Y = Y + 1\n",
         {"read": lambda name: 1, "write": lambda name, value: None, "input": lambda prompt: "5"}),
        (False, "X = X + 1\nFOR I = 1 TO 3\nGOSUB 10\nNEXT\nEND\n10 IF I > 1 THEN Y = Y + 1 ELSE Y = 0\n"
                "PUSH I\nPOP J\nRETURN\n", {}),
    )

    def at(depth, f):
        return f() if depth == 0 else at(depth - 1, f)

    # As deep as Python itself goes.
    top = 0
    try:
        while True:
            at(top, lambda: None)
            top += 1
    except RuntimeError:
        pass

    for deep, src, options in kinds:
        seen = {"ran": 0, "refused": 0, "stopped": 0}

        def go():
            vm = mpbasic.Basic(src, **options)
            try:
                for _ in range(4):
                    vm.run(50)
                    vm.update("G", 2)
                    vm.poll()
                    vm.tick()
                    vm.vars()
            except mpbasic.BasicError as e:
                # No room for a whole expression: the program says so, and stops.
                assert isinstance(e.args[2], RuntimeError), e.args
                eq(vm.state(), mpbasic.STOPPED)
                seen["stopped"] += 1
                return
            eq(vm.get("X"), 1)
            vm.stop()
            seen["ran"] += 1

        # From the top of the stack, and then from where there is less and
        # less of it, down to where there is none.
        go()
        eq(seen, {"ran": 1, "refused": 0, "stopped": 0})
        for depth in range(max(0, top - 30), top):
            try:
                at(depth, go)
            except RuntimeError as e:
                # Refused before anything was done: by Python or by the interpreter.
                assert "recursion" in str(e), e
                seen["refused"] += 1
        assert seen["refused"] > 0 and (seen["stopped"] > 0 or not deep), (src[:30], seen)


class Counter:
    """A milliseconds counter like time.ticks_ms(), that the test moves."""

    period = time.ticks_add(0, -1) + 1

    def __init__(self, start):
        self.now = start

    def __call__(self):
        return self.now % self.period

    def step(self, ms):
        self.now += ms


def test_when_lines_take_turns():
    # A line that is woken again each time it runs must not keep the others
    # waiting: an alarm behind a reading that never rests has to be seen.
    ticks = Counter(0)
    seen = {}

    def write(name, value):
        seen[name] = value

    vm = mpbasic.Basic("WHEN @KW > 0 THEN\nN = N + 1\nWAIT 0.02\nEND\n"
                       "WHEN @ALARM THEN\n@TRIP = N\nEND\n", write=write, ticks_ms=ticks)
    vm.run()
    vm.update("KW", 1)
    vm.run()                    # the first line runs, and rests in its WAIT
    vm.update("ALARM", 1)
    for kw in range(2, 12):
        vm.update("KW", kw)     # woken again before it is over
        ticks.step(25)
        vm.run()
    eq((seen.get("TRIP"), vm.get("N")), (1, 11))

    # Lines that are all due all the time run one after the other, each as
    # often as any other: as many as a program can have.
    for count in (8, 255):
        ticks = Counter(0)
        src = "DIM C(%d)\nEND\n" % count + "".join(
            ["WHEN @G > 0 THEN\nC(%d) = C(%d) + 1\nWAIT 0.01\nEND\n" % (i, i) for i in range(count)])
        vm = mpbasic.Basic(src, ticks_ms=ticks)
        vm.run()
        for g in range(1, 2 * count + 1):
            vm.update("G", g)
            ticks.step(15)
            vm.run()
        eq(vm.get("C")[:count], [2] * count)

    # When nothing is due the turn goes back to the top: lines that are woken
    # together run in the order they are written, whatever ran before.
    order = []
    vm = mpbasic.Basic("WHEN @A THEN SAY 1\nWHEN @B THEN SAY 2\nWHEN @A + @C THEN SAY 3\n",
                       modules={"SAY": order.append})
    vm.run()
    vm.update("B", 1)
    vm.run()
    vm.update("A", 1)
    vm.run()
    eq(order, [2, 1, 3])


def test_an_error_names_the_line_that_asked():
    # What fails later than the statement that asked for it is still told as
    # that statement's: the assignment of an AFTER, whatever the program is
    # doing when its time comes...
    def refuse(name, value):
        raise ValueError("no such output")

    for how in ("run", "tick"):
        ticks = Counter(0)
        vm = mpbasic.Basic("X = 5\n@SW = 1 AFTER 0.01\nX = 6\nWAIT 1\n", write=refuse, ticks_ms=ticks)
        vm.run()
        eq(vm.line(), 4)
        ticks.step(20)
        try:
            vm.run() if how == "run" else vm.tick()
            raise AssertionError("no error")
        except mpbasic.BasicError as e:
            eq((how, e.args[0], e.args[1]), (how, "no such output", 2))

    # ...and a gate that poll() can not read, as the WHEN line that names it.
    def gone(name):
        raise ValueError("%s does not answer" % name)

    vm = mpbasic.Basic("X = 1\nWAIT 1\nEND\n\nWHEN @A > 0 THEN X = 2\nWHEN @T > 5 THEN X = 3\n", read=gone)
    vm.run()
    try:
        vm.poll()
        raise AssertionError("no error")
    except mpbasic.BasicError as e:
        eq((e.args[0], e.args[1]), ("A does not answer", 5))


def test_clock_never_goes_back():
    # The counter of the firmware starts again from zero every few days: 12 on
    # an ESP32. A program that has been running that long must not see it.
    for start in (0, 5, Counter.period - 300, Counter.period - 1, Counter.period // 2 - 150):
        ticks = Counter(start)
        out = []
        vm = mpbasic.Basic("T = CLOCK\nPRINT T\n10 WAIT 0.1\nPRINT \" \", CLOCK - T\nGOTO 10", out=out.append, ticks_ms=ticks)
        for _ in range(20):
            vm.run()
            ticks.step(50)
        eq("".join(out), "0 100 200 300 400 500 600 700 800 900")
    # It is run() and tick() that keep count, so that a program need not look
    # at the clock for it to go on: here a whole period goes by in steps that
    # are long, but not too long to be told.
    ticks = Counter(Counter.period - 5)
    vm = mpbasic.Basic("T = CLOCK\nWHEN @G > 0 THEN D = CLOCK - T", ticks_ms=ticks)
    vm.run()
    step = Counter.period // 3
    total = 0
    for i in range(7):
        ticks.step(step)
        total += step
        if i % 2:
            vm.run()
        else:
            vm.tick()
    vm.update("G", 1)
    vm.run()
    eq(vm.get("D"), total)
    # A counter that goes back, or a silence too long to measure: the clock
    # does not go back with it, and counts again from there.
    ticks = Counter(1000)
    vm = mpbasic.Basic("10 @C = CLOCK\nWAIT 0\nGOTO 10", write=lambda name, value: seen.append(value), ticks_ms=ticks)
    seen = []
    for move in (10, 10, -500, 10, Counter.period // 2 + 5, 10, 10):
        vm.run(3)
        ticks.step(move)
    vm.run(3)
    assert all([b >= a for a, b in zip(seen, seen[1:])]), seen
    eq((seen[0], seen[-1]), (0, 50))


def test_waits_across_the_counter_wrap():
    # WAIT and AFTER, with the counter starting again in the middle of them.
    for start in (Counter.period - 120, Counter.period - 1, Counter.period // 2 - 60, 0):
        ticks = Counter(start)
        marks = []
        vm = mpbasic.Basic("@A = 1\n@B = 1 AFTER 0.2\n@C = 1 AFTER 0.05\nWAIT 0.1\n@D = 1\nWAIT 0.3\n@E = 1",
                           write=lambda name, value: marks.append((name, ticks.now - start)), ticks_ms=ticks)
        for _ in range(60):
            r = vm.run()
            if r is None:
                break
            assert 0 <= r <= 300, r
            ticks.step(10)
        eq(marks, [("A", 0), ("C", 50), ("D", 100), ("B", 200), ("E", 400)])
    # The longest WAIT there is, two days, with the counter at any point.
    for start in (0, Counter.period - 1000, Counter.period // 2 - 1000):
        ticks = Counter(start)
        vm = mpbasic.Basic("WAIT 1e9\nX = 1", ticks_ms=ticks)
        eq(vm.run(), 172800000)
        ticks.step(172800000 - 1)
        eq((vm.run(), vm.get("X")), (1, 0))
        ticks.step(1)
        eq((vm.run(), vm.get("X")), (None, 1))
