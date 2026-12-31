"""Large programs through the file loader, editor, lexer and branch linker."""

from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

BASIC = str(Path(sys.argv.pop(1)).resolve())


class ProgramSize(unittest.TestCase):
    def execute(self, args=(), data=b""):
        return subprocess.run([BASIC, *args], input=data, capture_output=True, timeout=15)

    def file(self, source):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "large.bas"
            path.write_bytes(source)
            return self.execute([path])

    def check_result(self, run, output):
        self.assertEqual((run.returncode, run.stderr), (0, b""))
        self.assertEqual(run.stdout, output)

    def test_long_file_comment_single_line_and_final_unterminated_line(self):
        source = b"REM " + b"x" * 100_000 + b'\r\nPRINT "file"'
        self.check_result(self.file(source), b"file")

    def test_large_editor_listing_label_replacement_and_cancel(self):
        body = (b"REM " + b"." * 850 + b"\n") * 180
        old = b'020 PRINT "old"\n'
        new = b'020 PRINT "replacement"\n'
        source = b"10 GOTO 020\n" + body + old
        commands = b"EDIT\n" + source + b".END\n" + new
        commands += b'EDIT\nPRINT "discard"\n.CANCEL\nLIST\nRUN\n020\nLIST\n'
        prefix = source[:-len(old)]
        self.check_result(self.execute(data=commands), prefix + new + b"replacement" + prefix)

    def test_dense_code_exceeds_old_token_table(self):
        # Six tokens per assignment, including its EOL. The last call/return
        # and IF jump therefore reference positions beyond 16-bit indices.
        lines = 11_000
        source = b"X=X+1\n" * lines + b'GOSUB 77\nEND\n77 IF X>0 THEN PRINT X\nRETURN\n'
        self.check_result(self.file(source), str(lines).encode())
        self.check_result(self.execute(data=b"EDIT\n" + source + b".END\nRUN\n"), str(lines).encode())

    def test_label_count_and_first_duplicate(self):
        labels = 3600
        source = b"".join(f"{i} GOTO {i + 1}\n".encode() for i in range(1, labels))
        source += f'{labels} PRINT "arrived"\n'.encode()
        self.check_result(self.file(source), b"arrived")
        self.check_result(self.execute(data=b"EDIT\n" + source + b".END\nRUN\n"), b"arrived")
        failure = self.file(source + b"2200\n100\n")
        self.assertNotEqual(failure.returncode, 0)
        self.assertIn(f"line {labels + 1}: duplicate label".encode(), failure.stderr)
        self.assertEqual(failure.stdout, b"")

    def test_blank_lines_keep_physical_line_numbers(self):
        source = b'\xef\xbb\xbf\r\n' + b'REM\r\n\n' * 33_000 + b'GOTO 99999'
        failure = self.file(source)
        self.assertNotEqual(failure.returncode, 0)
        self.assertIn(b"line 66002: unknown label", failure.stderr)

    def test_nul_past_old_limit_still_rejected(self):
        source = b'REM ' + b'x' * 65_536 + b'\nPRINT 42\x00\n'
        failure = self.file(source)
        self.assertNotEqual(failure.returncode, 0)
        self.assertIn(b"NUL in BASIC source", failure.stderr)
        self.assertEqual(failure.stdout, b"")


if __name__ == "__main__":
    unittest.main()
