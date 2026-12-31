"""Exercise the executable through its public REPL and .bas file interfaces."""

from pathlib import Path
import os
import subprocess
import sys
import tempfile


BASIC = str(Path(sys.argv[1]).resolve())
COUNT = Path(__file__).resolve().parents[1] / "examples" / "count.bas"


def run(args=(), data=b"", expect=0, output=None, cwd=None):
    p = subprocess.run([BASIC, *args], input=data, cwd=cwd, capture_output=True, timeout=8)
    assert (p.returncode == 0) == (expect == 0), (args, p.returncode, p.stdout, p.stderr)
    if output is not None:
        assert p.stdout == output, (args, p.stdout, output, p.stderr)
    return p


run([COUNT], output=b"tick 1\ntick 2\ntick 3\ndone\n")

# Play both stations, each loss condition, and a help/retry without spending a turn.
game = COUNT.with_name("frost_watch.bas")
for choices, ending, hours in [
    (b"1\n5\n5\n9\n9\n5\n5\n", b"Battery at dawn: 1/3.", 6),
    (b"2\n5\n9\n5\n5\n5\n9\n", b"Battery at dawn: 0/3.", 6),
    (b"1\n5\n5\n5\n", b"TOO COLD!", 3),
    (b"1\n9\n", b"TOO HOT!", 1),
    (b"1\n?\nx\n0\n", b"Shift ended.", 0),
]:
    p = run([game], choices)
    assert ending in p.stdout and not p.stderr, (choices, p)
    assert p.stdout.count(b"Hour ends at ") == hours, choices
    if b"?\n" in choices:
        prompt = b"Set [5/9] (? help, 0 quit): "
        repeated_help = p.stdout.split(prompt)[1]
        assert b"Heating adds 4 C and uses one charge." in repeated_help, choices
        assert p.stdout.count(b"Choose 5 or 9 degrees.\n") == 1, choices

run(data=b'20 PRINT "stale"\n10 PRINT "hello"\n20 PRINT " !\\n"\n30 END\n30\nLIST\nRUN\nQUIT\n',
    output=b'20 PRINT " !\\n"\n10 PRINT "hello"\n !\nhello')
run(data=b'50 PRINT X\nX = 9\nPRINT X\nRUN\nNEW\nLIST\nRUN\n', output=b'90')
run(data=b'10 INPUT $A\r\n20 PRINT $A,"\\n"\r\nRUN\r\nTangerino\r\nQUIT\r\n',
    output=b'Tangerino\n')
run(data=b'PRINT "aZ\x7fb"\rPRINT "c"\r', output=b'abc')
run(data=b'x' * 1025 + b'\nPRINT "alive"\n', expect=1, output=b'alive')
run(data=b'PRINT "x"\x00junk\nPRINT "ok"\n', expect=1, output=b'ok')
run(data='PRINT "café\x7fA"\n'.encode(), output=b'cafA')
# The greeting appears once per interactive session. RUN and NEW only show prompts.
version = b'ESPiXBasic 0.1.1'
greetings = {
    'classic': version + b'\nType HELP for commands.\n',
    'compact': version + b'\n',
    'friendly': b'Welcome to ' + version + b'!\nTry PRINT 6 * 7, "\\n"\n',
    'phosphor': (b'##########\n'
                 b'###     ###\n'
                 b'###     ###\n'
                 b'##########\n'
                 b'### ##  ###\n'
                 b'###     ###\n'
                 b'##########\n' + version + b'\n'),
    'off': b'',
}
interactive_input = b'RUN\nNEW\nQUIT\n'
prompts = b'READY> ' * 3
run(['-i'], interactive_input, output=greetings['phosphor'] + prompts)
assert b'LIST  display the stored program\n' in run(['-i'], b'HELP\nQUIT\n').stdout
for style, greeting in greetings.items():
    run(['--greeting', style, '-i'], interactive_input, output=greeting + prompts)
    run(['-i', '--greeting=' + style], b'QUIT\n', output=greeting + b'READY> ')
    run(['--greeting', style], b'PRINT 6 * 7\n', output=b'42')
    run(['--greeting', style, COUNT], output=b'tick 1\ntick 2\ntick 3\ndone\n')

# A real TTY selects interactive mode without -i.
if hasattr(os, 'openpty'):
    sessions = [([], greetings['phosphor'])]
    sessions.extend((['--greeting', style], greeting) for style, greeting in greetings.items())
    for args, greeting in sessions:
        master, slave = os.openpty()
        try:
            os.write(master, b'QUIT\n')
            p = subprocess.run([BASIC, *args], stdin=slave, capture_output=True, timeout=8)
            assert (p.returncode, p.stdout, p.stderr) == (0, greeting + b'READY> ', b''), args
        finally:
            os.close(slave)
            os.close(master)

run(['-i', '--greeting', 'friendly'], b'PRINT 6 * 7, "\\n"\nQUIT\n',
    output=greetings['friendly'] + b'READY> 42\nREADY> ')
for args in (['--greeting'], ['--greeting='], ['--greeting', 'unknown'], ['--greeting', 'unknown', COUNT]):
    failure = run(args, expect=2, output=b'')
    assert failure.returncode == 2 and b'--greeting' in failure.stderr, (args, failure)
help_text = run(['--help']).stdout
assert b'phosphor (default)' in help_text
assert b'--greeting' in help_text and all(name.encode() in help_text for name in greetings)

with tempfile.TemporaryDirectory() as directory:
    option_name = Path(directory) / '--greeting=classic'
    option_name.write_text('PRINT "from file"\n', encoding='utf-8')
    run(['--', option_name.name], cwd=directory, output=b'from file')
    run(['--greeting', 'off', '--', option_name.name], cwd=directory, output=b'from file')
    source = Path(directory) / 'program.bas'
    source.write_bytes(b'GOSUB 10\r\nEND\r\n10 PRINT "ok"\r\nRETURN\r\n')
    run([source], output=b'ok')
    source.write_text('INPUT "Name? ", $A\nPRINT $A\n', encoding='utf-8')
    run([source], b'Ada\n', output=b'Name? Ada')
    source.write_bytes(b'PRINT "oops"\x00')
    run([source], expect=1)
    source.write_bytes(b' ' * 32769)
    run([source], expect=1)
    run([Path(directory) / 'absent.bas'], expect=1)
print('Terminal and file tests passed')
