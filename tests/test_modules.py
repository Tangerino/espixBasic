"""The gpio, uart and net word modules.

They run here against stand-ins: a `machine` module made of fakes, a UART that
is a buffer and a TCP server on this computer.
"""

import asyncio
import sys
import time

import mpbasic
from helpers import eq


class FakePin:
    IN = "IN"
    OUT = "OUT"
    OPEN_DRAIN = "OD"
    PULL_UP = "UP"
    PULL_DOWN = "DOWN"
    log = []
    level = {}

    def __init__(self, n, mode=None, pull=None):
        self.n = n
        FakePin.log.append(("pin", n, mode, pull))

    def value(self, v=None):
        if v is None:
            return FakePin.level.get(self.n, 0)
        FakePin.level[self.n] = v
        FakePin.log.append(("set", self.n, v))


class FakeADC:
    def __init__(self, pin):
        self.n = pin.n

    def read_u16(self):
        return 1000 + self.n


class FakePWM:
    def __init__(self, pin, freq=0, duty_u16=0):
        self.n = pin.n
        FakePin.log.append(("pwm", self.n, freq, duty_u16))

    def freq(self, f):
        FakePin.log.append(("freq", self.n, f))

    def duty_u16(self, d):
        FakePin.log.append(("duty", self.n, d))

    def deinit(self):
        FakePin.log.append(("deinit", self.n))


class FakeMachine:
    Pin = FakePin
    ADC = FakeADC
    PWM = FakePWM


def gpio_words(**kw):
    real = sys.modules.get("machine")
    sys.modules["machine"] = FakeMachine
    sys.modules.pop("mpbasic.gpio", None)
    try:
        from mpbasic import gpio

        return gpio.words(**kw)
    finally:
        if real is None:
            del sys.modules["machine"]
        else:
            sys.modules["machine"] = real


def run(src, words, **options):
    out = []
    vm = mpbasic.Basic(src, out=out.append, modules=words, **options)
    mpbasic.run_sync(vm, poll_ms=5)
    return "".join(out)


def failure(src, words):
    try:
        run(src, words)
    except mpbasic.BasicError as e:
        return e.args[0]
    raise AssertionError("no error")


_sockets = []


def keep(words):
    # Socket words whose programs may leave sockets open: see close_sockets().
    _sockets.append(words)
    return words


def sockets(*args, **kw):
    from mpbasic import net

    return keep(net.words(*args, **kw))


async def close_sockets():
    # A program that fails or is stopped leaves its sockets open, and they
    # stay open: on a board there are few (ten, on an ESP32-P4) and they are
    # not given back when the words are garbage. So every test closes what
    # its programs opened, as an application must.
    from mpbasic import net

    while _sockets:
        await net.close_all(_sockets.pop())
    # The other side learns of it, and closes too.
    await asyncio.sleep_ms(50)


async def until(so, ms=5000):
    # Wait for something to be so. How long a connection takes is the
    # machine's business: a board is not as quick as a computer.
    for i in range(ms // 5):
        if so():
            return
        await asyncio.sleep_ms(5)
    raise AssertionError("it did not happen in %d ms" % ms)


def test_gpio_pins():
    FakePin.log.clear()
    FakePin.level.clear()
    w = gpio_words(pins=[2, 4, 5])
    FakePin.level[4] = 1
    eq(run('PINMODE 2, "out"\nPINSET 2, 1\nPINTOGGLE 2\nPINMODE 4, "IN", "UP"\nPRINT PIN(4), PIN(2)', w), "10")
    eq(FakePin.log, [
        ("pin", 2, "OUT", None), ("set", 2, 1), ("set", 2, 0), ("pin", 4, "IN", "UP"),
    ])
    # Without PINMODE a pin becomes what its first use needs.
    FakePin.log.clear()
    eq(run("PINSET 5, 7\nPRINT PIN(5)", gpio_words(pins=[5])), "1")
    eq(FakePin.log, [("pin", 5, "OUT", None), ("set", 5, 1)])
    # A pin that was read first is driven when it is set: it used to stay an
    # input, and the PINSET did nothing, without a word.
    for src in ("IF PIN(5) = 0 THEN PINSET 5, 1\nPRINT PIN(5)", "X = PIN(5)\nPINTOGGLE 5\nPRINT PIN(5)"):
        FakePin.log.clear()
        FakePin.level.clear()
        eq(run(src, gpio_words(pins=[5])), "1")
        eq(FakePin.log, [("pin", 5, "IN", None), ("pin", 5, "OUT", None), ("set", 5, 1)])
    # What PINMODE said stays: reading does not release an output, and
    # setting does not turn an input that was asked for into an output.
    FakePin.log.clear()
    run('PINMODE 5, "IN", "UP"\nX = PIN(5)\nPINSET 5, 1\nX = PIN(5)', gpio_words(pins=[5]))
    eq(FakePin.log, [("pin", 5, "IN", "UP"), ("set", 5, 1)])
    eq(failure("PINSET 9, 1", w), "pin 9 is not available")
    eq(failure("PRINT PIN(3)", w), "pin 3 is not available")
    eq(failure('PINMODE 2, "FAST"', w), 'mode must be "IN", "OUT" or "OD"')
    eq(failure('PINMODE 2, "IN", "SIDE"', w), 'pull must be "UP", "DOWN" or ""')
    # Every pin, if that is what the host says. Saying nothing is an error.
    run("PINSET 33, 1", gpio_words(pins="*"))
    for kw, error in (({}, TypeError), ({"pins": None}, ValueError), ({"pins": "2"}, ValueError)):
        try:
            gpio_words(**kw)
            raise AssertionError("no %s" % error.__name__)
        except error:
            pass
    eq(failure("PINSET 2, 1", gpio_words(pins=[])), "pin 2 is not available")


def test_gpio_adc_pwm():
    FakePin.log.clear()
    w = gpio_words(pins=[1, 2])
    eq(run("PRINT ADC(1), \" \", ADC(1)", w), "1001 1001")
    eq(failure("PRINT ADC(7)", w), "pin 7 is not available")
    FakePin.log.clear()
    run("PWM 2, 1000, 50\nPWM 2, 2000, 150\nPWMOFF 2\nPWMOFF 2", w)
    eq(FakePin.log, [
        ("pin", 2, None, None), ("pwm", 2, 1000, 32767), ("freq", 2, 2000), ("duty", 2, 65535), ("deinit", 2),
    ])


class FakeUART:
    def __init__(self, rx=b""):
        self.rx = rx
        self.tx = b""

    def any(self):
        return len(self.rx)

    def read(self, n):
        data, self.rx = self.rx[:n], self.rx[n:]
        return data

    def write(self, data):
        if isinstance(data, str):
            data = data.encode()
        self.tx += data
        return len(data)


def test_uart():
    from mpbasic import uart

    u = FakeUART(b"hello\xff\x01")
    w = uart.words({1: u})
    eq(run('UARTWRITE 1, "AT+", 5, "\\r\\n"\nPRINT RESULT\nUARTPUT 1, 0, 255, 0x41', w), "6")
    eq(u.tx, b"AT+5\r\n\x00\xffA")
    eq(run('PRINT UARTANY(1), " ", UARTREAD(1, 3), " ", UARTGET(1), " ", UARTREAD(1), " ", UARTGET(1)', w),
       "7 hel 108 o?\x01 -1")
    eq(run('PRINT "[", UARTREAD(1), "]"', w), "[]")
    eq(failure("UARTWRITE 2, 1", w), "serial port 2 is not available")


def test_whole_characters():
    # Where the readers may cut text: between characters, never inside one.
    w = mpbasic._whole
    e, euro, face = "\u00e9".encode(), "\u20ac".encode(), "\U0001f642".encode()
    eq((len(e), len(euro), len(face)), (2, 3, 4))
    eq([w(b"abc", n) for n in range(4)], [0, 1, 2, 3])
    eq([w(b"ab" + e, n) for n in (2, 3, 4)], [2, 2, 4])
    eq([w(euro, n) for n in (1, 2, 3)], [0, 0, 3])
    eq([w(b"a" + face, n) for n in (1, 2, 3, 4, 5)], [1, 1, 1, 1, 5])
    eq(w(e + euro + face, 9), 9)
    # What is not UTF-8 is taken as it is.
    eq(w(b"a\xff", 2), 2)
    eq(w(b"\x80\x80\x80\x80\x80", 5), 5)
    eq(w(b"ab\xc3\xa9\xa9", 5), 5)


def test_uart_text():
    # UARTREAD does not give half of a character: the half that has arrived
    # waits for the other.
    from mpbasic import uart

    e = "\u00e9".encode()
    u = FakeUART(b"a" + e[:1])
    w = uart.words({1: u})
    eq(run('PRINT "[", UARTREAD(1), "]", UARTANY(1)', w), "[a]0")
    u.rx += e[1:] + b"b"
    eq(run('PRINT "[", UARTREAD(1), "]"', w), "[\u00e9b]")
    # It waits for one read: if nothing more has come it goes as it is, so
    # that a byte that is not text can not stay there for ever.
    u.rx += b"c" + e[:1]
    eq(run('PRINT "[", UARTREAD(1), "][", UARTREAD(1), "][", UARTREAD(1), "]"', w), "[c][?][]")
    # UARTGET takes what was kept first: no byte is lost between the two.
    u.rx += e[:1]
    eq(run('PRINT "[", UARTREAD(1), "]", UARTGET(1), " ", UARTGET(1)', w), "[]195 -1")
    # A read too short for a character can not wait for it.
    u.rx += e
    eq(run('PRINT "[", UARTREAD(1, 1), UARTREAD(1, 1), UARTREAD(1, 1), UARTREAD(1, 1), "]"', w), "[??]")
    eq(run('PRINT "[", UARTREAD(1, 0), "]"', w), "[]")


async def test_uart_line():
    from mpbasic import uart

    u = FakeUART(b"first\r\nsecond\nrest")
    out = []
    vm = mpbasic.Basic(
        '$A = UARTLINE(1)\n$B = UARTLINE(1)\n$C = UARTLINE(1, 0.05)\n$D = UARTLINE(1, 0.2)\n'
        'PRINT $A, "|", $B, "|", $C, "|", $D\n',
        out=out.append, modules=uart.words({1: u}))

    async def feed():
        await asyncio.sleep_ms(120)
        u.rx += b"late\n"

    await asyncio.gather(mpbasic.run(vm), feed())
    eq(out, ["first|second|rest|late"])

    # A line longer than a string is cut between characters.
    u = FakeUART(b"a" * 254 + "\u00e9\u00e9\n".encode())
    out = []
    vm = mpbasic.Basic(
        '$A = UARTLINE(1)\n$B = UARTLINE(1)\nSTRLEN N, $A\nPRINT N, $B\n',
        out=out.append, modules=uart.words({1: u}))
    await mpbasic.run(vm)
    eq(out, ["254\u00e9\u00e9"])


async def test_net():
    from mpbasic import net

    async def serve(reader, writer):
        while True:
            line = await reader.readline()
            if not line or line == b"quit\n":
                break
            writer.write(b"echo " + line)
            await writer.drain()
        writer.close()
        await writer.wait_closed()

    port = 18765
    server = await asyncio.start_server(serve, "127.0.0.1", port)
    try:
        out = []
        vm = mpbasic.Basic(
            'S = SOCKOPEN("127.0.0.1", %d)\n'
            'SOCKWRITE S, "hello ", 42, "\\n"\n'
            'N = RESULT\n'
            '$A = SOCKLINE(S)\n'
            'SOCKWRITE S, "abc\\n"\n'
            '$B = SOCKREAD(S, 6)\n'
            '$C = SOCKLINE(S)\n'
            '$D = SOCKLINE(S, 0.05)\n'
            'E1 = SOCKEOF(S)\n'
            'SOCKWRITE S, "quit\\n"\n'
            '$F = SOCKLINE(S)\n'
            'PRINT S, "|", N, "|", $A, "|", $B, "|", $C, "|", $D, "|", E1, SOCKEOF(S), "|", $F\n'
            'SOCKCLOSE S\n'
            'REM Nothing listens on port 1. MicroPython may notice only on the first read.\n'
            'T = SOCKOPEN("127.0.0.1", 1, 2)\n'
            'IF T > 0 THEN\n'
            '$G = SOCKLINE(T, 2)\n'
            'IF $G = "" AND SOCKEOF(T) THEN\n'
            'T = 0\n'
            'ENDIF\n'
            'ENDIF\n'
            'PRINT "|", T\n' % port,
            out=out.append, modules=sockets(hosts=["127.0.0.1"]))
        await asyncio.wait_for(mpbasic.run(vm), 10)
        eq("".join(out), "1|9|echo hello 42|echo a|bc||01||0")
    finally:
        await close_sockets()
        server.close()
        await server.wait_closed()


async def test_net_lines():
    # No more than a string is ever taken from the network for a string: a
    # long line comes in pieces, whatever the other side sends.
    from mpbasic import net

    data = b"A" * 3000 + b"\n" + b"short\r\n" + b"B" * 255 + b"\r\n" + b"\n" + b"C" * 256 + b"\n" + b"tail"

    async def serve(reader, writer):
        await reader.readline()
        # In pieces of odd sizes, so that lines and packets do not coincide.
        for i in range(0, len(data), 97):
            writer.write(data[i:i + 97])
            await writer.drain()
            if i % 5 == 0:
                await asyncio.sleep_ms(2)
        writer.close()
        await writer.wait_closed()

    port = 18767
    server = await asyncio.start_server(serve, "127.0.0.1", port)
    try:
        out = []
        vm = mpbasic.Basic(
            'S = SOCKOPEN("127.0.0.1", %d)\n'
            'SOCKWRITE S, "go\\n"\n'
            '10 $L = SOCKLINE(S, 2)\n'
            'E = SOCKEOF(S)\n'
            'STRLEN N, $L\n'
            'MID $F, $L, 1, 1\n'
            'PRINT $F, N, ":", E, " "\n'
            'IF E = 0 THEN GOTO 10\n'
            'SOCKCLOSE S\n' % port,
            out=out.append, modules=sockets(hosts=net.ANY))
        await asyncio.wait_for(mpbasic.run(vm), 20)
        eq("".join(out), "A255:0 " * 11 + "A195:0 s5:0 B255:0 0:0 C255:0 C1:0 t4:0 0:1 ")
    finally:
        await close_sockets()
        server.close()
        await server.wait_closed()

    # A line that is late is not lost: the next SOCKLINE goes on with it. And
    # SOCKREAD takes what SOCKLINE left.
    async def slow(reader, writer):
        await reader.readline()
        writer.write(b"par")
        await writer.drain()
        await asyncio.sleep_ms(300)
        writer.write(b"tial\nrest of it\n")
        await writer.drain()
        await reader.readline()
        writer.close()
        await writer.wait_closed()

    port = 18768
    server = await asyncio.start_server(slow, "127.0.0.1", port)
    try:
        out = []
        vm = mpbasic.Basic(
            'S = SOCKOPEN("127.0.0.1", %d)\n'
            'SOCKWRITE S, "go\\n"\n'
            '$A = SOCKLINE(S, 0.1)\n'
            '$B = SOCKLINE(S, 2)\n'
            '$C = SOCKREAD(S, 4)\n'
            '$D = SOCKLINE(S, 2)\n'
            'PRINT "[", $A, "|", $B, "|", $C, "|", $D, "]", SOCKEOF(S)\n'
            'SOCKCLOSE S\n' % port,
            out=out.append, modules=sockets(hosts=["127.0.0.1"]))
        await asyncio.wait_for(mpbasic.run(vm), 20)
        eq("".join(out), "[|partial|rest| of it]0")
    finally:
        await close_sockets()
        server.close()
        await server.wait_closed()


async def test_net_text():
    # Text from the network is cut between characters, never inside one,
    # whether a long line is given in pieces or SOCKREAD takes it by size.
    from mpbasic import net

    text = "a" * 254 + "\u00e9\u00e9\u00e9\n" + "\u20ac" * 200 + "\n" + "\U0001f642" * 100 + "\nend\n"

    async def serve(reader, writer):
        await reader.readline()
        data = text.encode()
        # In pieces that end inside characters.
        for i in range(0, len(data), 97):
            writer.write(data[i:i + 97])
            await writer.drain()
            if i % 5 == 0:
                await asyncio.sleep_ms(2)
        writer.close()
        await writer.wait_closed()

    port = 18769
    server = await asyncio.start_server(serve, "127.0.0.1", port)
    try:
        for read, limit, want in (("SOCKLINE(S, 2)", 255, text.replace("\n", "")), ("SOCKREAD(S, 100, 2)", 100, text),
                                  ("SOCKREAD(S, 7, 2)", 7, text)):
            got = []
            vm = mpbasic.Basic(
                'S = SOCKOPEN("127.0.0.1", %d)\n'
                'SOCKWRITE S, "go\\n"\n'
                '10 $L = %s\n'
                'KEEP $L\n'
                'IF SOCKEOF(S) = 0 THEN GOTO 10\n'
                'SOCKCLOSE S\n' % (port, read),
                modules=[sockets(hosts=net.ANY), {"KEEP": got.append}])
            await asyncio.wait_for(mpbasic.run(vm), 20)
            eq("".join(got), want)
            assert max(len(piece.encode()) for piece in got) <= limit, read
            # The long line came in more than one piece, and none is short
            # of more than a character.
            if limit == 255:
                eq([len(piece.encode()) for piece in got[:2]], [254, 6])
    finally:
        await close_sockets()
        server.close()
        await server.wait_closed()

    # A read too short for a character gives its bytes as they are.
    async def one(reader, writer):
        writer.write("\u00e9".encode())
        await writer.drain()
        writer.close()
        await writer.wait_closed()

    port = 18770
    server = await asyncio.start_server(one, "127.0.0.1", port)
    try:
        out = []
        vm = mpbasic.Basic(
            'S = SOCKOPEN("127.0.0.1", %d)\n'
            '$A = SOCKREAD(S, 1, 2)\n$B = SOCKREAD(S, 1, 2)\n$C = SOCKREAD(S, 1, 2)\n'
            'PRINT "[", $A, $B, $C, "]", SOCKEOF(S)\n'
            'SOCKCLOSE S\n' % port,
            out=out.append, modules=sockets(hosts=net.ANY))
        await asyncio.wait_for(mpbasic.run(vm), 20)
        eq("".join(out), "[??]1")
    finally:
        await close_sockets()
        server.close()
        await server.wait_closed()


def test_net_hosts():
    # Where a program may connect is said by the host: there is no default.
    from mpbasic import net

    for args, error in (((), TypeError), ((None,), ValueError), (("example.com",), ValueError)):
        try:
            net.words(*args)
            raise AssertionError("no %s" % error.__name__)
        except error:
            pass
    eq(net.ANY, "*")
    net.words(net.ANY)
    net.words([])


async def test_net_limits():
    from mpbasic import net

    async def serve(reader, writer):
        await reader.read(1)
        writer.close()
        await writer.wait_closed()

    port = 18766
    server = await asyncio.start_server(serve, "127.0.0.1", port)

    async def failure(src, words):
        vm = mpbasic.Basic(src, modules=words)
        try:
            await asyncio.wait_for(mpbasic.run(vm), 10)
        except mpbasic.BasicError as e:
            return e.args[0]
        raise AssertionError("no error")

    try:
        w = sockets(hosts=["127.0.0.1:%d" % port, "Example.com"], max_sockets=2)
        eq(await failure('S = SOCKOPEN("127.0.0.1", 81)', w), "connection to 127.0.0.1:81 is not allowed")
        eq(await failure('S = SOCKOPEN("10.0.0.1", %d)' % port, w), "connection to 10.0.0.1:%d is not allowed" % port)
        eq(await failure("SOCKWRITE 3, 1", w), "socket 3 is not open")
        src = 'A = SOCKOPEN("127.0.0.1", %d)\nB = SOCKOPEN("127.0.0.1", %d)\nC = SOCKOPEN("127.0.0.1", %d)\n' % (
            port, port, port)
        eq(await failure(src, w), "too many open sockets")
    finally:
        await close_sockets()
        server.close()
        await server.wait_closed()


MANIFEST = "_mpbasic_test_manifest.json"


def put_manifest(text):
    with open(MANIFEST, "w") as f:
        f.write(text)


def manifest_gpio(m):
    real = sys.modules.get("machine")
    sys.modules["machine"] = FakeMachine
    sys.modules.pop("mpbasic.gpio", None)
    try:
        return m.gpio()
    finally:
        if real is None:
            del sys.modules["machine"]
        else:
            sys.modules["machine"] = real


def test_manifest():
    # What a program may use, kept in a file that can be read again while
    # the program runs.
    import os
    from mpbasic import manifest

    try:
        put_manifest('{"gpio": {"pins": [2, 4]}, "uart": {"ports": [1]}, "relay": {"outputs": [1, 2]}}')
        m = manifest.Manifest(MANIFEST)
        eq((m.get("gpio", "pins"), m.get("net", "hosts"), m.get("net", "max_sockets", 4)), ([2, 4], None, 4))

        g = manifest_gpio(m)
        FakePin.level.clear()
        eq(run("PINSET 2, 1\nPRINT PIN(4)", g), "0")
        eq(failure("PINSET 5, 1", g), "pin 5 is not available")

        # The host has two ports open; the file lists one of them.
        w = m.uart({1: FakeUART(b"one"), 2: FakeUART(b"two")})
        eq(run("PRINT UARTREAD(1)", w), "one")
        eq(failure("PRINT UARTREAD(2)", w), "serial port 2 is not available")
        eq(failure("PRINT UARTREAD(3)", w), "serial port 3 is not available")

        # A section of one's own, for one's own words.
        relays = m.allowed("relay", "outputs")
        eq((1 in relays, 3 in relays), (True, False))
        eq((3 in m.allowed("relay", "nothing"), 3 in m.allowed("nowhere", "nothing")), (False, False))

        # A program that is running goes by the file as it was last read.
        out = []
        vm = mpbasic.Basic('PINSET 2, 1\nPRINT "a"\nPINSET 5, 1\nPRINT "b"\nPINSET 2, 0\nPRINT "c"\n',
                           out=out.append, modules=g)
        vm.run(2)
        put_manifest('{"gpio": {"pins": [5]}}')
        m.reload()
        vm.run(2)
        eq(out, ["a", "b"])
        try:
            vm.run(2)
            raise AssertionError("no error")
        except mpbasic.BasicError as e:
            eq((e.args[0], e.args[1]), ("pin 2 is not available", 5))
        # A section that is no longer there allows nothing.
        eq(failure("PRINT UARTREAD(1)", w), "serial port 1 is not available")
        eq(1 in relays, False)

        # "*" is everything of its kind: every pin, every port the host has.
        put_manifest('{"gpio": {"pins": "*"}, "uart": {"ports": "*"}, "relay": {"outputs": "*"}}')
        m.reload()
        eq(run("PINSET 33, 1\nPRINT PIN(34)", g), "0")
        eq(run("PRINT UARTREAD(2)", w), "two")
        eq(failure("PRINT UARTREAD(3)", w), "serial port 3 is not available")
        eq(99 in relays, True)

        # A file that is not a manifest changes nothing, and says why.
        for text, message in (
            ('{"gpio": {"pin": [1]}}', 'manifest: unknown key "pin" in "gpio"'),
            ('{"gpio": [1]}', 'manifest: "gpio" must be an object'),
            ("[1]", "manifest: the file must hold an object"),
            ('{"gpio": {"pins": [1, "2"]}}', 'manifest: gpio.pins must be a list of numbers, or "*"'),
            ('{"gpio": {"pins": [true]}}', 'manifest: gpio.pins must be a list of numbers, or "*"'),
            ('{"uart": {"ports": 1}}', 'manifest: uart.ports must be a list of numbers, or "*"'),
            ('{"net": {"hosts": "example.com"}}', 'manifest: net.hosts must be a list of hosts, or "*"'),
            ('{"net": {"hosts": [80]}}', 'manifest: net.hosts must be a list of hosts, or "*"'),
            ('{"net": {"max_sockets": -1}}', "manifest: net.max_sockets must be a number, 0 or more"),
            ('{"net": {"max_sockets": "2"}}', "manifest: net.max_sockets must be a number, 0 or more"),
            ('{"gpio": ', None),
        ):
            put_manifest(text)
            try:
                m.reload()
                raise AssertionError("no error: " + text)
            except ValueError as e:
                if message is not None:
                    eq(e.args[0], message)
            eq(m.get("gpio", "pins"), "*")
        os.remove(MANIFEST)
        for load in (m.reload, lambda: manifest.Manifest(MANIFEST)):
            try:
                load()
                raise AssertionError("no error")
            except OSError:
                pass
        eq(m.get("gpio", "pins"), "*")

        # Host names are compared in lower case, as the socket words do.
        put_manifest('{"net": {"hosts": ["Example.COM:80"], "max_sockets": 0}}')
        m.reload()
        eq((m.get("net", "hosts"), m.get("net", "max_sockets", 4)), (["example.com:80"], 0))
    finally:
        try:
            os.remove(MANIFEST)
        except OSError:
            pass


async def test_manifest_net():
    # The hosts and the number of sockets come from the file, and a socket
    # that is open to a host that is allowed no more can not be used.
    import os
    from mpbasic import manifest

    async def serve(reader, writer):
        while await reader.readline():
            pass
        writer.close()
        await writer.wait_closed()

    async def failure(src, words):
        vm = mpbasic.Basic(src, modules=words)
        try:
            await asyncio.wait_for(mpbasic.run(vm), 10)
        except mpbasic.BasicError as e:
            return e.args[0], e.args[1]
        raise AssertionError("no error")

    port = 18771
    here = "127.0.0.1:%d" % port
    server = await asyncio.start_server(serve, "127.0.0.1", port)
    try:
        put_manifest('{"net": {"hosts": ["%s"], "max_sockets": 1}}' % here)
        m = manifest.Manifest(MANIFEST)
        eq(await failure('S = SOCKOPEN("127.0.0.1", 81)\n', keep(m.net())), ("connection to 127.0.0.1:81 is not allowed", 1))
        src = 'A = SOCKOPEN("127.0.0.1", %d)\nB = SOCKOPEN("127.0.0.1", %d)\n' % (port, port)
        eq(await failure(src, keep(m.net())), ("too many open sockets", 2))

        put_manifest('{"net": {"hosts": ["%s"], "max_sockets": 2}}' % here)
        m.reload()
        out = []
        go = asyncio.Event()
        vm = mpbasic.Basic(
            src + 'SOCKWRITE A, "one\\n"\nPRINT A, B, RESULT, ";"\nPAUSE\nSOCKWRITE B, "two\\n"\nPRINT "not here"\n',
            out=out.append, modules=[keep(m.net()), {"PAUSE": go.wait}])
        task = asyncio.create_task(mpbasic.run(vm))
        await until(lambda: out)
        eq(out, ["124;"])
        # Taken away while the program holds the sockets.
        put_manifest('{"net": {"hosts": []}}')
        m.reload()
        go.set()
        try:
            await asyncio.wait_for(task, 10)
            raise AssertionError("no error")
        except mpbasic.BasicError as e:
            eq((e.args[0], e.args[1]), ("connection to %s is not allowed" % here, 6))
        eq(out, ["124;"])
    finally:
        await close_sockets()
        server.close()
        await server.wait_closed()
        try:
            os.remove(MANIFEST)
        except OSError:
            pass


async def test_net_close_all():
    # The sockets belong to the words, not to the program that opened them: a
    # program that is over without its SOCKCLOSE leaves them open, and they
    # count for the next program that is given the same words.
    from mpbasic import net

    closed = [0]

    async def serve(reader, writer):
        while await reader.readline():
            pass
        closed[0] += 1
        writer.close()
        await writer.wait_closed()

    async def program(src, words, stop=False):
        out = []
        vm = mpbasic.Basic(src, out=out.append, modules=words)
        task = asyncio.create_task(mpbasic.run(vm, poll_ms=10))
        if stop:
            # Once it has said what it opened.
            await until(lambda: out)
            vm.stop()
        try:
            await asyncio.wait_for(task, 10)
        except mpbasic.BasicError as e:
            return e.args[0]
        return "".join(out)

    port = 18772
    opens = 'A = SOCKOPEN("127.0.0.1", %d)\nB = SOCKOPEN("127.0.0.1", %d)\n' % (port, port)
    server = await asyncio.start_server(serve, "127.0.0.1", port)
    try:
        words = sockets(["127.0.0.1"], max_sockets=2)
        # Stopped with two sockets open.
        eq(await program(opens + 'PRINT A, B\nWAIT 60\n', words, True), "12")
        eq(await program(opens + 'PRINT A, B\n', words), "too many open sockets")
        await net.close_all(words)
        await until(lambda: closed[0] == 2)
        # Nothing is open: the next program has all of them, and its numbers
        # start again.
        eq(await program(opens + 'PRINT A, B\n', words), "12")
        await net.close_all(words)
        await net.close_all(words)

        # SOCKCLOSE without a number closes all that the program holds.
        eq(await program(opens + 'SOCKCLOSE\n' + opens + 'PRINT A, B, SOCKEOF(A)\nSOCKCLOSE A\nSOCKCLOSE B\n', words), "120")
        await until(lambda: closed[0] == 8)
    finally:
        await close_sockets()
        server.close()
        await server.wait_closed()


class FakeSocket:
    # What the sockets below go by, and the ones that were made.
    made = []
    fate = "waiting"  # or "made", "refused", or the error of a second connect()
    lookup_ms = 0     # how long a name takes to be found


def fake_socket_module():
    # A socket module whose connections are made, refused or left waiting,
    # as FakeSocket.fate tells.
    import errno
    import io
    import select

    class Socket(io.IOBase):
        def __init__(self, *args):
            self.closed = False
            self.asked = 0
            FakeSocket.made.append(self)

        def setblocking(self, flag):
            pass

        def connect(self, address):
            self.asked += 1
            if self.asked == 1 or FakeSocket.fate == "waiting":
                raise OSError(errno.EINPROGRESS)
            if FakeSocket.fate == "refused":
                raise OSError(errno.ECONNREFUSED)
            if FakeSocket.fate != "made":
                raise OSError(FakeSocket.fate)
            # "Already connected": 56, 106 or 127, as the system has it.
            raise OSError(127)

        def ioctl(self, request, arg):
            # 3 is the request to poll. To any other the answer is "no such
            # thing" (EINVAL): this is not a file of the system, and must
            # not be taken for one.
            if request != 3:
                return -22
            # As an ESP32 has it: ready, whether made or refused.
            return 0 if FakeSocket.fate == "waiting" else select.POLLOUT

        def close(self):
            self.closed = True

    class Module:
        SOCK_STREAM = 1
        socket = Socket

        @staticmethod
        def getaddrinfo(host, port, *args):
            time.sleep_ms(FakeSocket.lookup_ms)
            return [(2, 1, 0, "", (host, port))]

    return Module


async def test_net_connecting():
    # A board has few sockets. One whose connection is not made is closed
    # there and then, whatever the reason: it is not left for the garbage
    # collector to find.
    from mpbasic import net

    real = net.socket
    net.socket = fake_socket_module()
    try:
        words = net.words(["host"], max_sockets=2)

        async def opened(src):
            del FakeSocket.made[:]
            out = []
            vm = mpbasic.Basic(src, out=out.append, modules=words)
            await asyncio.wait_for(mpbasic.run(vm), 5)
            return "".join(out), [s.closed for s in FakeSocket.made]

        # Time runs out.
        FakeSocket.fate = "waiting"
        t0 = time.ticks_ms()
        eq(await opened('S = SOCKOPEN("host", 80, 0.05)\nPRINT S\n'), ("0", [True]))
        assert 40 <= time.ticks_diff(time.ticks_ms(), t0) < 1000
        # It is refused.
        FakeSocket.fate = "refused"
        eq(await opened('S = SOCKOPEN("host", 80)\nPRINT S\n'), ("0", [True]))
        # It fails for a reason nobody thought of: no buffers, an error of the
        # interface, a number that means nothing. Only "already connected" is
        # a connection.
        for reason in (errno.ENOBUFS, errno.EIO, errno.ENOMEM, 9999):
            FakeSocket.fate = reason
            eq((reason, await opened('S = SOCKOPEN("host", 80)\nPRINT S\n')), (reason, ("0", [True])))
        # The name takes longer to be found than the program is willing to
        # wait: there is no time left to connect, and no socket is spent.
        FakeSocket.fate = "made"
        FakeSocket.lookup_ms = 60
        try:
            eq(await opened('S = SOCKOPEN("host", 80, 0.02)\nPRINT S\n'), ("0", []))
        finally:
            FakeSocket.lookup_ms = 0

        # The connection is made, but only when the time is over: something
        # else held the event loop while it ran out. What comes too late is
        # not taken, and the socket is given back.
        FakeSocket.fate = "waiting"

        async def hold_the_loop():
            await asyncio.sleep_ms(15)
            time.sleep_ms(80)
            FakeSocket.fate = "made"

        holder = asyncio.create_task(hold_the_loop())
        eq(await opened('S = SOCKOPEN("host", 80, 0.05)\nPRINT S\n'), ("0", [True]))
        await holder

        # The program is stopped, or its task cancelled, while it connects.
        FakeSocket.fate = "waiting"
        for how in ("stop", "cancel"):
            del FakeSocket.made[:]
            vm = mpbasic.Basic('S = SOCKOPEN("host", 80, 30)\n', modules=words)
            task = asyncio.create_task(mpbasic.run(vm, poll_ms=10))
            await asyncio.sleep_ms(30)
            eq([s.closed for s in FakeSocket.made], [False])
            if how == "stop":
                vm.stop()
                await asyncio.wait_for(task, 5)
            else:
                task.cancel()
                try:
                    await task
                except asyncio.CancelledError:
                    pass
            eq((how, [s.closed for s in FakeSocket.made]), (how, [True]))

        # The connection is made in the very turn of the event loop in which
        # the program is ended: the word was a step from done, and it takes
        # that step before it hears of anything. Whether the host cleans up
        # after the task is over, as it should, or a moment too soon, the
        # socket is not left open.
        for how in ("cancel", "stop", "stop cancel"):
            for when in ("after the task", "at once"):
                FakeSocket.fate = "waiting"
                del FakeSocket.made[:]
                vm = mpbasic.Basic('S = SOCKOPEN("host", 80, 30)\nWAIT 60\n', modules=words)
                task = asyncio.create_task(mpbasic.run(vm, poll_ms=10))
                await asyncio.sleep_ms(30)
                eq([s.closed for s in FakeSocket.made], [False])
                FakeSocket.fate = "made"
                time.sleep_ms(15)  # the word's wait is over, and it has not run yet
                if "stop" in how:
                    vm.stop()
                if "cancel" in how:
                    task.cancel()
                if when == "at once":
                    await net.close_all(words)
                try:
                    await asyncio.wait_for(task, 5)
                except asyncio.CancelledError:
                    pass
                if when == "after the task":
                    await net.close_all(words)
                left = [s.closed for s in FakeSocket.made]
                await net.close_all(words)
                eq((how, when, left, vm.get("S")), (how, when, [True], 0))
        # The same, with a word that has been called and has not begun: it
        # begins in the turn in which its program is ended.
        FakeSocket.fate = "made"
        for how in ("cancel", "stop", "stop cancel"):
            del FakeSocket.made[:]
            vm = mpbasic.Basic('S = SOCKOPEN("host", 80, 30)\nWAIT 60\n', modules=words)
            task = asyncio.create_task(mpbasic.run(vm, poll_ms=10))
            await asyncio.sleep_ms(0)
            eq((how, vm.state(), FakeSocket.made), (how, mpbasic.AWAITING, []))
            if "stop" in how:
                vm.stop()
            if "cancel" in how:
                task.cancel()
            await net.close_all(words)
            try:
                await asyncio.wait_for(task, 5)
            except asyncio.CancelledError:
                pass
            left = [s.closed for s in FakeSocket.made]
            await net.close_all(words)
            # Stopped, it never began. Only cancelled, it may have: and then
            # what it opened was closed.
            assert left in ([], [True]) and (left == [] or how == "cancel"), (how, left)
            eq((how, vm.get("S")), (how, 0))

        # Closing all the sockets closes one that is being opened, too, for
        # the program that goes on: it is told that there is no connection.
        FakeSocket.fate = "waiting"
        del FakeSocket.made[:]
        out = []
        vm = mpbasic.Basic('S = SOCKOPEN("host", 80, 30)\nPRINT S\n', out=out.append, modules=words)
        task = asyncio.create_task(mpbasic.run(vm))
        await asyncio.sleep_ms(30)
        await net.close_all(words)
        FakeSocket.fate = "made"
        await asyncio.wait_for(task, 5)
        eq(("".join(out), [s.closed for s in FakeSocket.made]), ("0", [True]))

        # It is made: the socket is the program's until it is closed.
        FakeSocket.fate = "made"
        eq(await opened('S = SOCKOPEN("host", 80)\nPRINT S\n'), ("1", [False]))
        made = FakeSocket.made[0]
        await net.close_all(words)
        eq(made.closed, True)
    finally:
        net.socket = real

    # And with a real socket: nobody listens there.
    words = sockets(["127.0.0.1"])
    try:
        out = []
        vm = mpbasic.Basic('S = SOCKOPEN("127.0.0.1", 18773, 5)\nPRINT S\n', out=out.append, modules=words)
        t0 = time.ticks_ms()
        await asyncio.wait_for(mpbasic.run(vm), 10)
        eq(out, ["0"])
        assert time.ticks_diff(time.ticks_ms(), t0) < 3000
    finally:
        await close_sockets()

