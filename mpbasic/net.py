"""TCP socket words for mpBASIC (client side).

    from mpbasic import net
    vm = mpbasic.Basic(program, modules=net.words(hosts=["example.com:80"]))
    asyncio.run(mpbasic.run(vm))

====================================  =====================================
``S = SOCKOPEN(host, port[, t])``      connect; the socket number, or 0 if
                                       the connection could not be made
``SOCKWRITE s, a, b, ...``             send the text of the values;
                                       ``RESULT`` is the number of bytes,
                                       -1 if the connection is lost
``$L = SOCKLINE(s[, t])``              the next line, without its end (*)
``$D = SOCKREAD(s[, max[, t]])``       up to ``max`` bytes of what arrives
``SOCKEOF(s)``                         1 once the other side has closed
``SOCKCLOSE [s]``                      close the socket; all the sockets
                                       if the number is left out
====================================  =====================================

``t`` is a timeout in seconds (10 if left out). A read that times out, or that
finds the connection closed, gives ``""``; ``SOCKEOF`` tells the two apart.

(*) A string holds 255 bytes, and no more than that is ever taken from the
network for one: a longer line comes in pieces of up to 255 bytes, one for
each ``SOCKLINE``. A line that has not fully arrived when the time is up stays
where it is, and the next ``SOCKLINE`` goes on with it. Neither word cuts a
UTF-8 character in two: one that does not fit, or has not all arrived, is
left for the next read.

All but ``SOCKEOF`` are async words: the program waits, the rest of the
application keeps running. They need the ``mpbasic.run()`` runner, and are
used as a statement or as all that is assigned, as shown above.

The network itself (Wi-Fi, Ethernet) is brought up by the host.
"""

import asyncio
import errno
import select
import socket
import time

from . import _whole

_MAX = 255  # the longest string of the language

# What a socket that is connected answers when it is asked to connect again:
# "is connected", an error for which MicroPython has no name. It is 127 on an
# ESP32, 106 on Linux and 56 on macOS. Any other answer is the reason why the
# first try failed, whatever it is.
_CONNECTED = (127, 106, 56)


async def _connect(host, port, ms):
    """A connection to ``host``, as a stream; ``OSError`` if it is not made.

    What ``asyncio.open_connection()`` does, with two differences that matter
    on a board. The socket is closed if the connection is not made, whether it
    is refused, time runs out or the program is stopped meanwhile: left open,
    it is only given back when the garbage collector finds it, and a board has
    few (an ESP32 has ten in all). And nothing is imported here: an import
    inside a function searches the file system at every call, which holds the
    event loop for some 10 ms each time.

    The name is still looked up with ``getaddrinfo``, which does not return
    until it has an answer: a numeric address costs nothing, a name may. That
    time is part of ``ms``: if finding the name took more than all of it, no
    connection is tried. And a connection that is only found to be made when
    ``ms`` are over is not taken.
    """
    end = time.ticks_add(time.ticks_ms(), ms)
    ai = socket.getaddrinfo(host, port, 0, socket.SOCK_STREAM)[0]
    if time.ticks_diff(end, time.ticks_ms()) < 0:
        raise OSError(errno.ETIMEDOUT)
    s = socket.socket(ai[0], ai[1], ai[2])
    try:
        s.setblocking(False)
        try:
            s.connect(ai[-1])
        except OSError as e:
            if e.errno != errno.EINPROGRESS:
                raise
        poller = select.poll()
        poller.register(s, select.POLLOUT)
        while True:
            ready = poller.poll(0)
            left = time.ticks_diff(end, time.ticks_ms())
            # An answer found after the time ran out comes too late, even if
            # it is a good one: other tasks may have held the loop for long.
            if ready and left >= 0:
                break
            if left <= 0:
                raise OSError(errno.ETIMEDOUT)
            await asyncio.sleep_ms(5)
        # It is over, well or badly, and systems differ in how they tell. A
        # computer says that a connection was refused in what the poll finds.
        # An ESP32 says "ready" either way, and tells the two apart when the
        # socket is asked to connect again.
        if ready[0][1] & (select.POLLERR | select.POLLHUP):
            raise OSError(errno.ECONNREFUSED)
        try:
            s.connect(ai[-1])
        except OSError as e:
            if e.errno not in _CONNECTED:
                raise
    except BaseException:
        s.close()
        raise
    return asyncio.StreamReader(s)

ANY = "*"  # for ``hosts``: any host, any port


async def close_all(words):
    """Close the sockets that programs have left open.

    ``words`` is what ``words()`` returned. The sockets belong to it, not to
    the program that opened them: one that ends, fails or is stopped without
    its ``SOCKCLOSE`` leaves them open, and they go on counting towards
    ``max_sockets`` for the next program that is given the same words. Call
    this when a program is over: when ``mpbasic.run()`` has returned or raised.
    Until then a word of the program may still be finishing. A connection that
    is being made at this moment is not left behind for all that: it is closed
    as soon as it is made.
    """
    await words["SOCKCLOSE"]()


def words(hosts, max_sockets=4):
    """The socket words, for the ``modules`` argument of ``Basic``.

    ``hosts`` lists where the program may connect, as ``"host"`` (any port) or
    ``"host:port"``. There is no default: say where, or say ``net.ANY`` if the
    program really may connect anywhere. ``max_sockets`` is how many sockets
    the program may hold open at once.

    An object of your own that answers ``in`` (with host names in lower case)
    is asked at each call, and ``max_sockets`` may be a function that gives
    the number: what is allowed may then change while programs run, and a
    socket that is open to a host that is allowed no more can not be used.
    ``manifest.py`` uses that.
    """
    if hosts is None or isinstance(hosts, str):
        if hosts != ANY:
            raise ValueError("hosts must be a list of hosts, or net.ANY")
        allowed = None
    elif hasattr(hosts, "__contains__") and not isinstance(hosts, (list, tuple, set, dict)):
        allowed = hosts
    else:
        allowed = set(h.lower() for h in hosts)
    # socket number -> [reader, writer, eof, what was read and not yet given,
    # the other side has closed, host, "host:port"]
    socks = {}
    swept = [0]  # how many times all the sockets were closed: see sockopen()

    def permitted(host, where):
        return allowed is None or host in allowed or where in allowed

    def get(s):
        try:
            e = socks[int(s)]
        except KeyError:
            raise ValueError("socket %d is not open" % s)
        if not permitted(e[5], e[6]):
            raise ValueError("connection to %s is not allowed" % e[6])
        return e

    def sockopen(host, port, timeout=10):
        # What has been closed so far is noted as the program calls the word,
        # not as the word begins, which may be a turn of the event loop later.
        return opening(swept[0], host, port, timeout)

    async def opening(before, host, port, timeout):
        host = str(host).lower()
        where = "%s:%d" % (host, int(port))
        port = int(port)
        if not permitted(host, where):
            raise ValueError("connection to %s is not allowed" % where)
        if len(socks) >= (max_sockets() if callable(max_sockets) else max_sockets):
            raise ValueError("too many open sockets")
        try:
            stream = await _connect(host, port, int(timeout * 1000))
        except OSError:
            return 0
        if swept[0] != before:
            # All the sockets were closed since the program asked for this
            # one, and that goes for this one too. The host that cleans up
            # after a program it has just cancelled may do so a moment before
            # the program's last word is over: a connection made in that
            # moment would be open for good, with nobody left to close it.
            await shut(stream)
            return 0
        s = 1
        while s in socks:
            s += 1
        socks[s] = [stream, stream, False, b"", False, host, where]
        return s

    async def sockwrite(s, *values):
        e = get(s)
        data = "".join([str(v) for v in values]).encode()
        try:
            e[1].write(data)
            await e[1].drain()
        except OSError:
            e[2] = True
            return -1
        return len(data)

    async def more(e, size, end):
        # Up to `size` more bytes from the network, added to what is held.
        # False if time ran out first.
        ms = time.ticks_diff(end, time.ticks_ms())
        if ms <= 0:
            return False
        try:
            data = await asyncio.wait_for_ms(e[0].read(size), ms)
        except asyncio.TimeoutError:
            return False
        except OSError:
            data = b""
        if data:
            e[3] += data
        else:
            e[4] = True
        return True

    def deadline(timeout):
        return time.ticks_add(time.ticks_ms(), int(timeout * 1000))

    async def sockline(s, timeout=10):
        e = get(s)
        end = deadline(timeout)
        while True:
            held = e[3]
            i = held.find(b"\n")
            if i >= 0:
                line = held[:i].rstrip(b"\r")
                if len(line) <= _MAX:
                    e[3] = held[i + 1:]
                    return line
            if len(held) >= _MAX + 2 or (e[4] and len(held) > _MAX):
                # Longer than a string can be: give it in pieces, each of
                # whole characters.
                k = _whole(held, _MAX) or _MAX
                e[3] = held[k:]
                return held[:k]
            if e[4]:
                # Closed: what is left is the last line.
                e[3] = b""
                if not held:
                    e[2] = True
                return held
            # Never hold more than one string and the end of its line.
            if not await more(e, _MAX + 2 - len(held), end):
                return b""

    async def sockread(s, size=_MAX, timeout=10):
        e = get(s)
        size = min(max(int(size), 1), _MAX)
        end = deadline(timeout)
        while True:
            held = e[3]
            n = min(size, len(held))
            k = _whole(held, n)
            if k or e[4] or n == size:
                break
            # Nothing yet, or only the start of a character: wait for more.
            if not await more(e, size - n, end):
                break
        if k == 0 and (e[4] or n == size):
            # Closed, or a character that does not fit in `size`: as it is.
            k = n
        e[3] = held[k:]
        if k == 0 and e[4]:
            e[2] = True
        return held[:k]

    def sockeof(s):
        return 1 if get(s)[2] else 0

    async def shut(stream):
        try:
            stream.close()
            await stream.wait_closed()
        except OSError:
            pass

    async def sockclose(s=None):
        # Without a number: every socket, and what is being opened as well.
        # That is also how close_all() works.
        if s is None:
            swept[0] += 1
        for n in list(socks) if s is None else [int(s)]:
            e = socks.pop(n, None)
            if e:
                await shut(e[1])

    return {
        "SOCKOPEN": sockopen,
        "SOCKWRITE": sockwrite,
        "SOCKLINE": sockline,
        "SOCKREAD": sockread,
        "SOCKEOF": sockeof,
        "SOCKCLOSE": sockclose,
    }
