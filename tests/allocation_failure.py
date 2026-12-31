"""Check observable behavior when the allocator refuses blocks over 64 KiB."""

from pathlib import Path
import subprocess
import sys
import tempfile


def main():
    binary = Path(sys.argv[1]).resolve()

    def run(*args, commands=b"", expected=b"", oom=False):
        result = subprocess.run([binary, *args], input=commands, capture_output=True, timeout=15)
        assert result.returncode == int(oom), (result.returncode, result.stderr)
        assert result.stdout == expected, (result.stdout[:200], expected[:200])
        if oom:
            assert b"out of memory" in result.stderr.lower(), result.stderr
        else:
            assert result.stderr == b"", result.stderr

    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory) / "memory.bas"
        prefix = b'PRINT "complete"\nREM '
        path.write_bytes(prefix.ljust(65535, b"x"))
        run(path, expected=b"complete")
        # One more byte now requires 65537 bytes including the string terminator.
        with path.open("ab") as stream:
            stream.write(b"x")
        run(path, oom=True)
        # Loading fits. Building tokens must fail before PRINT executes.
        path.write_bytes(b'PRINT "partial"\n' + b"X=1\n" * 3000)
        run(path, oom=True)

    padding = (b"REM " + b"x" * 1019 + b"\n") * 64
    run(commands=b'10 PRINT "kept"\nEDIT\n' + padding + b'.END\nRUN\nPRINT "!"\n',
        expected=b"kept!", oom=True)
    # A failed RUN must also release temporary allocations and return to the editor.
    run(commands=b'EDIT\nPRINT "partial"\n' + b"X=1\n" * 3000 +
        b'.END\nRUN\nNEW\n10 PRINT "recovered"\nRUN\n', expected=b"recovered", oom=True)


if __name__ == "__main__":
    main()
