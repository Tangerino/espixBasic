"""Verify mpBASIC numeric INPUT prefixes at the file/terminal entry point."""

from pathlib import Path
import subprocess
import sys
import tempfile


def cases():
    # Spellings libc accepts as numbers, but mpBASIC requires a leading digit.
    for text in ('NaN', 'nan', 'NAN(payload)', 'inf', 'Infinity', '-inf', '+inf',
                 '.5', '-.5', '+.5', ' .5', '-Infinity', '', 'word', '١٢'):
        yield text, '0'

    yield from [
        ('+42', '42'), ('  \t-42x', '-42'), ('- 1', '0'), ('+\t1', '0'),
        ('\v7', '0'), ('\f7', '0'), ('--7', '0'), ('+-7', '0'),
        ('12.25x', '12.25'), ('001.5.2', '1.5'), ('-1,5', '-1'), ('1_000', '1'),
        ('-0', '0'), ('-.', '0'), ('-0.', '-0'), ('0.125', '0.125'),
        ('1.e2!', '100'), ('12E+2x', '1200'), ('12e-2x', '0.12'),
        ('12e', '12'), ('12e-', '12'), ('12e+xx', '12'), ('12e++2', '12'),
        ('1e0e2', '1'), ('-123abc', '-123'), ('008', '8'),
        ('0x', '0'), ('0X-FF', '0'), ('0XABCz', '2748'), ('0x0x2', '0'),
        ('0x1p4', '1'), ('0x1.8p2', '1'), ('0b11', '0'), ('0o77', '0'),
        ('+0x80000000', '2147483648'), ('-0XFFFFFFFF', '-4294967295'),
        ('0x123456789ab', '305419896'), ('-0x123456789ab', '-305419896'),
        ('0x000000001', '0'), ('0xfeedBEEFxyz', '4276993775'),
        ('9007199254740993x', '9007199254740993'),  # Keep integer precision.
        ('9223372036854775807', '9223372036854775807'),
        # Upstream converts the unsigned magnitude before applying the sign.
        ('-9223372036854775808', '-9.22337e+18'), ('-1e-500', '-0'),
        ('0' * 254 + '8', '8'), (' ' * 252 + '+12', '12'),
    ]


def main():
    executable = Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory() as work:
        source = Path(work) / 'input.bas'
        source.write_text('INPUT N\nPRINT N\n', encoding='utf-8')
        count = 0
        for text, expected in cases():
            result = subprocess.run([executable, source], input=(text + '\n').encode(),
                                    capture_output=True, timeout=5)
            assert (result.returncode, result.stdout, result.stderr) == (
                0, expected.encode(), b''), (text, expected, result)
            count += 1
    print(f'{count} numeric INPUT cases passed')


if __name__ == '__main__':
    main()
