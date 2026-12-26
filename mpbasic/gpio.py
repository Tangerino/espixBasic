"""GPIO words for mpBASIC: digital pins, ADC and PWM.

    from mpbasic import gpio
    vm = mpbasic.Basic(program, modules=gpio.words(pins=[2, 4, 5]))

==========================  ===============================================
``PINMODE pin, mode[, pull]``  mode ``"IN"``, ``"OUT"`` or ``"OD"`` (open
                               drain); pull ``"UP"``, ``"DOWN"`` or ``""``
``PINSET pin, value``          drive the pin: 0 is low, anything else high
``PINTOGGLE pin``              invert the pin
``PIN(pin)``                   the level of the pin: 0 or 1
``ADC(pin)``                   analog reading, 0 to 65535
``PWM pin, freq, duty``        PWM at ``freq`` Hz, ``duty`` from 0 to 100 (%)
``PWMOFF pin``                 stop the PWM of the pin
==========================  ===============================================

``PINSET`` and ``PINTOGGLE`` make the pin an output if ``PINMODE`` was not
used, and ``PIN()`` makes it an input. Reading a pin is therefore not harmless
either: the list of pins covers every word.
"""

import machine

Pin = machine.Pin


ANY = "*"  # for ``pins``: every pin of the board


def words(pins):
    """The GPIO words, for the ``modules`` argument of ``Basic``.

    ``pins`` lists the pin numbers the program may use. A program that names
    another pin fails with ``BasicError``. There is no default: say which
    pins, or say ``gpio.ANY`` if the program really may use them all.

    An object of your own that answers ``in`` is asked at each call, so what
    it allows may change while programs run: ``manifest.py`` uses that.
    """
    if pins is None or isinstance(pins, str):
        if pins != ANY:
            raise ValueError("pins must be a list of pin numbers, or gpio.ANY")
        allowed = None
    elif hasattr(pins, "__contains__") and not isinstance(pins, (list, tuple, set, dict)):
        allowed = pins
    else:
        allowed = set(pins)
    made = {}  # pin number -> [Pin, True if it is an input only because PIN() read it]
    adcs = {}
    pwms = {}

    def check(n):
        n = int(n)
        if allowed is not None and n not in allowed:
            raise ValueError("pin %d is not available" % n)
        return n

    def release(n):
        p = pwms.pop(n, None)
        if p:
            p.deinit()
        adcs.pop(n, None)

    def get(n, output):
        n = check(n)
        e = made.get(n)
        if e is None or (output and e[1]):
            # A pin that PIN() read first is an input for want of anything
            # said about it, and the first PINSET makes it an output: or
            # `IF PIN(5) = 0 THEN PINSET 5, 1` would never drive the pin. An
            # output that PIN() reads stays an output, and what PINMODE said
            # is not changed by either.
            release(n)
            e = made[n] = [Pin(n, Pin.OUT if output else Pin.IN), not output]
        return e[0]

    def pinmode(n, mode, pull=""):
        n = check(n)
        mode = str(mode).upper()
        pull = str(pull).upper()
        if mode not in ("IN", "OUT", "OD"):
            raise ValueError('mode must be "IN", "OUT" or "OD"')
        if pull not in ("", "UP", "DOWN"):
            raise ValueError('pull must be "UP", "DOWN" or ""')
        release(n)
        m = {"IN": Pin.IN, "OUT": Pin.OUT, "OD": Pin.OPEN_DRAIN}[mode]
        p = {"": None, "UP": Pin.PULL_UP, "DOWN": Pin.PULL_DOWN}[pull]
        made[n] = [Pin(n, m, p), False]

    def pinset(n, value):
        get(n, True).value(1 if value else 0)

    def pintoggle(n):
        p = get(n, True)
        p.value(0 if p.value() else 1)

    def pin(n):
        return get(n, False).value()

    def adc(n):
        n = check(n)
        a = adcs.get(n)
        if a is None:
            made.pop(n, None)
            a = adcs[n] = machine.ADC(Pin(n))
        return a.read_u16()

    def pwm(n, freq, duty):
        n = check(n)
        duty = min(max(duty, 0), 100)
        u16 = int(duty * 65535 / 100)
        p = pwms.get(n)
        if p is None:
            made.pop(n, None)
            adcs.pop(n, None)
            pwms[n] = machine.PWM(Pin(n), freq=int(freq), duty_u16=u16)
        else:
            p.freq(int(freq))
            p.duty_u16(u16)

    def pwmoff(n):
        release(check(n))

    return {
        "PINMODE": pinmode,
        "PINSET": pinset,
        "PINTOGGLE": pintoggle,
        "PIN": pin,
        "ADC": adc,
        "PWM": pwm,
        "PWMOFF": pwmoff,
    }
