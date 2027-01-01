"""Representative mpBASIC dialect cases against the native executable."""

import json
from pathlib import Path
import subprocess
import sys
import tempfile


CASES = [
    ('$S = "Hello World 1"\nUCASE $S\nPRINT $S\nLCASE $S\nPRINT $S',
     'HELLO WORLD 1hello world 1'),
    ('$S = "Ação é Ñandú ÿ ß 日本 🙂"\nUCASE $S\nPRINT $S', 'AÇÃO É ÑANDÚ ÿ ß 日本 🙂'),
    ('$S = "AÇÃO É ÑANDÚ × ÷"\nLCASE $S\nPRINT $S', 'ação é ñandú × ÷'),
    ('UCASE $new\nLCASE $new\nPRINT "[", $new, "]"', '[]'),
    ('$S = "MiXeD"\n$copy = $S\nIF 0 THEN UCASE $S ELSE lcase $s\n'
     'PRINT $S, $copy\nIF 1 THEN ucase $s ELSE LCASE $s\nPRINT $s', 'mixedMiXeDMIXED'),
    ('REM no output', ''),
    ('PRINT "a";1,"b"', 'a1b'),
    ('PRINT 2 + 3 * 4', '14'),
    ('PRINT (2 + 3) * 4', '20'),
    ('total = 2\nPRINT ToTaL + 1', '3'),
    ('$N = "Água"\nPRINT $N', 'Água'),
    ('PRINT 9007199254740993', '9007199254740993'),
    ('FOR I = 3 TO 1 STEP -1\nPRINT I\nNEXT', '321'),
    ('FOR A = 1 TO 2\nFOR B = 1 TO 2\nPRINT A, B, " "\nNEXT\nNEXT', '11 12 21 22 '),
    ('FOR I = 4 TO 2\nPRINT I\nNEXT\nPRINT "ok"', 'ok'),
    ('IF 0 THEN PRINT 9\nPRINT 2', '2'),
    ('IF 2 > 3 THEN\nPRINT "wrong"\nELSEIF 2 = 2 THEN\nPRINT "right"\nELSE\nPRINT "wrong"\nENDIF', 'right'),
    ('GOTO 20\n10 PRINT "a"\nEND\n20 PRINT "b"\nGOTO 10', 'ba'),
    ('GOSUB 100\nPRINT "back"\nEND\n100 PRINT "sub "\nRETURN', 'sub back'),
    ('PRINT 1 REM inline\nPRINT "\\n"', '1\n'),
]


def check_case_statements(binary, program):
    # INPUT can fill the full 255-byte string with multi-byte text.
    program.write_text('INPUT $s\nUCASE $s\nPRINT $s\nLCASE $s\nPRINT $s', encoding='utf-8')
    p = subprocess.run([binary, program], input=('ç' * 127 + 'z\n').encode(),
                       capture_output=True, timeout=8)
    expected = ('Ç' * 127 + 'Z' + 'ç' * 127 + 'z').encode()
    assert (p.returncode, p.stdout, p.stderr) == (0, expected, b''), p

    for source in ['UCASE X', 'LCASE 42', 'UCASE "a"', 'LCASE', 'UCASE ($s)', 'LCASE $s(1)']:
        program.write_text('REM Commands require a string scalar\n' + source, encoding='utf-8')
        p = subprocess.run([binary, program], capture_output=True, timeout=8)
        assert p.returncode != 0 and b'line 2: string variable expected' in p.stderr.lower(), (source, p)

    # Immediate statements share variables; a fresh RUN starts over.
    commands = b'$s="MiXeD"\nUCASE $s\nPRINT $s\nEDIT\nLCASE $s\nPRINT "[",$s,"]"\n.END\nRUN\n'
    p = subprocess.run([binary], input=commands, capture_output=True, timeout=8)
    assert (p.returncode, p.stdout, p.stderr) == (0, b'MIXED[]', b''), p


def main():
    binary = Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory() as directory:
        program = Path(directory) / 'example.bas'
        upstream = json.loads((Path(__file__).with_name('upstream_cases.json')).read_text(encoding='utf-8'))
        reference_cases = [case for group in upstream.values() for case in group]
        check_case_statements(binary, program)
        for source, expected in [*CASES, *reference_cases]:
            program.write_text(source, encoding='utf-8')
            p = subprocess.run([binary, program], capture_output=True, timeout=8)
            assert p.returncode == 0 and p.stdout == expected.encode(), (source, p.stdout, p.stderr)
        for source in ['GOTO 123', 'RETURN', 'FOR X=1 TO 2 STEP 0\nNEXT', 'PRINT "unterminated', '5 PRINT 1\n5 PRINT 2', 'PRINT $TIME']:
            program.write_text(source, encoding='utf-8')
            p = subprocess.run([binary, program], capture_output=True, timeout=8)
            assert p.returncode != 0 and p.stderr, source
        check_mid(binary, program)
    print(f'{len(reference_cases)} upstream examples, {len(CASES)} native examples and six error paths passed')


def check_mid(binary, program):
    def run(source, stdin=b''):
        program.write_text(source, encoding='utf-8')
        return subprocess.run([binary, program], input=stdin, capture_output=True, timeout=8)

    # Reuse the destination as the source, also with a temporary expression.
    for source, expected in [
        ('MID $B, "abcdef", 2, 3', 'bcd'),
        ('MID $B, "ação é 🙂!", 2, 3', 'ção'),
        ('MID $B, "日本語🙂x", 3, 2', '語🙂'),
        ('MID $B, "ação", 4, 9', 'o'),
        ('MID $B, "ação", 5, 1', ''),
        ('MID $B, "", 1, 1', ''),
        ('MID $B, 12345, 2.9, 2.1', '23'),
        ('MID $B, "abc", 1E100, 1', ''),
        ('MID $B, "🙂abc", 2, 1E100', 'abc'),
        ('$B = "ação"\nMID $B, $B + "!", 2, 1 + 3', 'ção!'),
    ]:
        p = run(source + '\nPRINT "[", $B, "]"')
        assert (p.returncode, p.stdout, p.stderr) == (0, f'[{expected}]'.encode(), b''), (source, p)

    # A bad byte counts as one character; the following valid UTF-8 keeps its boundary.
    for damaged in (b'\x80', b'\xc3', b'\xff', b'\xe0\x80\x80', b'\xed\xa0\x80',
                    b'\xf0\x80\x80\x80', b'\xf4\x90\x80\x80'):
        payload = b'A' + damaged + '🙂B'.encode()
        p = run('INPUT $B\nMID $B, $B, 2, 250\nPRINT $B', payload + b'\n')
        assert (p.returncode, p.stdout, p.stderr) == (0, b'?' * len(damaged) + '🙂B'.encode(), b''), p

    for source in ('MID N, "a", 1, 1', 'MID $S(1), "a", 1, 1', 'MID $S, "a", 1, 0',
                   'MID $S, "a", -1, 1', 'MID $S, "a", 0.9, 1', 'MID $S, "a", "1", 1',
                   'MID $S, "a", 1', 'MID $S "a", 1, 1'):
        p = run(source)
        assert p.returncode and p.stderr and not p.stdout, (source, p)


if __name__ == '__main__':
    main()
