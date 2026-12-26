"""Permissions from a file: the hardware a program may use.

The bundled word modules take the pins, ports and hosts a program may use as
arguments. A manifest keeps those lists in a JSON file instead, which can be
changed and read again while programs run:

    from mpbasic import manifest

    m = manifest.Manifest("mpbasic_manifest.json")
    vm = mpbasic.Basic(program, modules=[m.gpio(), m.uart({1: uart1}), m.net()])
    ...
    m.reload()      # the file changed: programs see it at their next word

The file::

    {
        "gpio": {"pins": [2, 4, 5]},
        "uart": {"ports": [1]},
        "net": {"hosts": ["example.com:80", "10.0.0.7"], "max_sockets": 2}
    }

What is not listed is not allowed: a program that names it fails with
``BasicError``. A section that is left out allows nothing, and ``"*"`` in the
place of a list allows everything of that kind.

Sections with other names are for your own words: see ``Manifest.allowed``.

The manifest is the host's: a program can neither read nor change it. Whoever
can write the file decides what programs can do, so it must not arrive by the
same way as the programs it limits.
"""

import json

ANY = "*"  # in the place of a list: everything

# The sections of the bundled modules, and the keys each may have. A key that
# is not here is a mistake in the file, most likely a misspelling, and a
# misspelled permission must not pass in silence.
_KEYS = {
    "gpio": ("pins",),
    "uart": ("ports",),
    "net": ("hosts", "max_sockets"),
}


def _numbers(where, v):
    if v != ANY and not (isinstance(v, list) and all(type(n) is int for n in v)):
        raise ValueError('manifest: %s must be a list of numbers, or "*"' % where)
    return v


def _check(data):
    # The content of a manifest file, checked and made ready for use.
    if not isinstance(data, dict):
        raise ValueError("manifest: the file must hold an object")
    for name, section in data.items():
        if not isinstance(section, dict):
            raise ValueError('manifest: "%s" must be an object' % name)
        for key in section:
            if name in _KEYS and key not in _KEYS[name]:
                raise ValueError('manifest: unknown key "%s" in "%s"' % (key, name))
    gpio = data.get("gpio", {})
    if "pins" in gpio:
        _numbers("gpio.pins", gpio["pins"])
    uart = data.get("uart", {})
    if "ports" in uart:
        _numbers("uart.ports", uart["ports"])
    net = data.get("net", {})
    if "hosts" in net:
        hosts = net["hosts"]
        if hosts != ANY:
            if not (isinstance(hosts, list) and all(isinstance(h, str) for h in hosts)):
                raise ValueError('manifest: net.hosts must be a list of hosts, or "*"')
            net["hosts"] = [h.lower() for h in hosts]
    if "max_sockets" in net:
        n = net["max_sockets"]
        if type(n) is not int or n < 0:
            raise ValueError("manifest: net.max_sockets must be a number, 0 or more")
    return data


class _Allowed:
    # What one list of the manifest allows. It is asked each time, so it
    # follows the file when the manifest is read again.

    def __init__(self, manifest, section, key):
        self.manifest = manifest
        self.section = section
        self.key = key

    def __contains__(self, item):
        v = self.manifest.get(self.section, self.key)
        return v == ANY or (isinstance(v, list) and item in v)


class _Ports:
    # The serial ports of the host that the manifest lists, in the form
    # uart.words() takes them.

    def __init__(self, allowed, ports):
        self.allowed = allowed
        self.ports = ports

    def __getitem__(self, n):
        if n not in self.allowed:
            raise KeyError(n)
        return self.ports[n]


class Manifest:
    """The permissions in a JSON file.

    Raises ``OSError`` if the file can not be read and ``ValueError`` if what
    it holds is not a manifest.
    """

    def __init__(self, path="mpbasic_manifest.json"):
        self.path = path
        self.data = {}
        self.reload()

    def reload(self):
        """Read the file again.

        Programs that are running go by the new content from their next word
        on. If the file can not be read, or is not a manifest, the exception
        says so and the permissions stay as they were.
        """
        with open(self.path) as f:
            data = json.load(f)
        self.data = _check(data)

    def get(self, section, key, default=None):
        """The value of a key of a section as it is now, or ``default``."""
        return self.data.get(section, {}).get(key, default)

    def allowed(self, section, key):
        """What a list of the manifest allows, to test with ``in``.

        For your own words::

            relays = m.allowed("relay", "outputs")

            def relay(n, on):
                if n not in relays:
                    raise ValueError("relay %d is not available" % n)
                ...

        with ``"relay": {"outputs": [1, 2]}`` in the file. The answer follows
        the file: it is the list as it is when asked, everything if the file
        says ``"*"`` and nothing if the key is not there.
        """
        return _Allowed(self, section, key)

    def gpio(self):
        """The GPIO words, for the pins in ``"gpio": {"pins": [...]}``."""
        from . import gpio

        return gpio.words(self.allowed("gpio", "pins"))

    def uart(self, ports):
        """The serial words, for the ports in ``"uart": {"ports": [...]}``.

        ``ports`` maps port numbers to the UART objects the host has opened
        and configured, as for ``uart.words()``: the manifest says which of
        them a program may use, not how they are set up.
        """
        from . import uart

        return uart.words(_Ports(self.allowed("uart", "ports"), ports))

    def net(self):
        """The socket words, for the hosts in ``"net": {"hosts": [...]}``.

        ``"max_sockets"`` in the same section is how many sockets a program
        may hold open at once, 4 if it is left out.
        """
        from . import net

        return net.words(self.allowed("net", "hosts"), lambda: self.get("net", "max_sockets", 4))
