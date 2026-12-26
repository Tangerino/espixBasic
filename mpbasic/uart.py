"""Serial port words for mpBASIC.

The host opens and configures the ports; the program names them by number:

    from machine import UART
    from mpbasic import uart
    ports = {1: UART(1, 9600, tx=17, rx=16)}
    vm = mpbasic.Basic(program, modules=uart.words(ports))

=============================  ============================================
``UARTWRITE port, a, b, ...``   send the text of the values, one after the
                                other; ``RESULT`` is the number of bytes
``UARTPUT port, b1, b2, ...``   send bytes given as numbers from 0 to 255
``UARTANY(port)``               the number of bytes waiting to be read
``UARTGET(port)``               the next byte as a number, -1 if none waits
``UARTREAD(port[, max])``       the text that is waiting, ``""`` if none
``UARTLINE(port[, timeout])``   the next line, without its end. Async:
                                waits up to ``timeout`` seconds (5) and gives
                                what has arrived if the line is not complete
=============================  ============================================

Text is up to 255 bytes. Bytes that are not text (not UTF-8) are read as
``?``: use ``UARTGET`` and ``UARTPUT`` for binary protocols. ``UARTREAD`` and
``UARTLINE`` do not cut a UTF-8 character in two: one that has not all
arrived, or does not fit, is left for the next read.

Any object with ``write``, ``read`` and ``any`` methods serves as a port.
"""

import time

from . import _whole

_MAX = 255  # the longest string of the language


def words(ports):
    """The serial words, for the ``modules`` argument of ``Basic``.

    ``ports`` maps the numbers the program uses to UART objects.
    """

    # port number -> the bytes read from it that were the start of a
    # character, kept for the next read
    kept = {}

    def get(n):
        try:
            return ports[int(n)]
        except KeyError:
            raise ValueError("serial port %d is not available" % n)

    def text(n, data, fresh):
        # The whole characters of what was read. The start of a character
        # that has not all arrived is kept for the next read, and only for
        # that one: if nothing more has come by then, it goes as it is.
        k = _whole(data, len(data)) if fresh else len(data)
        if k < len(data):
            kept[int(n)] = data[k:]
        return data[:k]

    def uartwrite(n, *values):
        return get(n).write("".join([str(v) for v in values]))

    def uartput(n, *values):
        return get(n).write(bytes([int(v) & 0xFF for v in values]))

    def uartany(n):
        return get(n).any()

    def uartget(n):
        u = get(n)
        held = kept.pop(int(n), b"")
        if held:
            if len(held) > 1:
                kept[int(n)] = held[1:]
            return held[0]
        if u.any():
            c = u.read(1)
            if c:
                return c[0]
        return -1

    def uartread(n, size=_MAX):
        u = get(n)
        size = min(int(size), _MAX)
        data = kept.pop(int(n), b"")
        if size <= len(data):
            # No more is asked for than was kept (or nothing at all).
            if data[max(size, 0):]:
                kept[int(n)] = data[max(size, 0):]
            return data[:max(size, 0)]
        new = u.read(min(size - len(data), u.any())) if u.any() else None
        return text(n, data + (new or b""), bool(new))

    async def uartline(n, timeout=5):
        import asyncio

        u = get(n)
        line = kept.pop(int(n), b"")
        fresh = False
        end = time.ticks_add(time.ticks_ms(), int(timeout * 1000))
        while True:
            while u.any():
                c = u.read(1)
                if not c:
                    break
                if c == b"\n":
                    return line.rstrip(b"\r")
                line += c
                fresh = True
                if len(line) >= _MAX:
                    return text(n, line, True)
            if time.ticks_diff(end, time.ticks_ms()) <= 0:
                return text(n, line, fresh)
            await asyncio.sleep_ms(10)

    return {
        "UARTWRITE": uartwrite,
        "UARTPUT": uartput,
        "UARTANY": uartany,
        "UARTGET": uartget,
        "UARTREAD": uartread,
        "UARTLINE": uartline,
    }
