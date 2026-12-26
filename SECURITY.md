# Security

mpBASIC exists to run text written by someone the owner of the device does not
fully trust. A way for such a program to get out of what it was given is the
most serious defect this project can have, and is treated as one.

## Reporting a vulnerability

Please do not open a public issue. Report it in private, with
**[Security → Report a vulnerability](https://github.com/Tangerino/mpBASIC/security/advisories/new)**
on this repository: it reaches the maintainer and nobody else.

What helps most:

- the BASIC program, as small as you can make it, and the Python that ran it:
  the keywords given to `Basic`, the words and the gates;
- what happened, and what you expected;
- the version of mpBASIC (`mpbasic.__version__`), the version of MicroPython,
  and the board or the port.

There is no bounty. Reports are answered as soon as the maintainer can, and you
are credited in the release notes unless you would rather not be.

## What counts

The promises are written down in
[What a program can and cannot do](docs/python-api.md#what-a-program-can-and-cannot-do).
A BASIC program, made of any text at all, that breaks one of them is a
vulnerability. For example, a program that:

- crashes or corrupts the MicroPython runtime, or reads or writes memory that
  is not its own;
- reaches a Python object, a word, a gate, a pin, a port or a host that it was
  not given, or gets past an allow-list of the bundled `gpio`, `uart`, `net`
  and `manifest` modules;
- takes more memory than its limits allow, or keeps the interpreter past its
  budget of statements;
- goes on doing anything after it was stopped.

So is a defect in the interpreter that the callbacks of the host can set off
by doing what the documentation says they may do.

## What does not

- What the words you wrote let a program do.
  [Words are the attack surface](docs/modules.md#keeping-the-fence-up), and
  checking their arguments is the part of the application.
- A host that hands a program more than it should: a word that runs text as
  Python, an allow-list with everything in it.
- A program that is merely wrong or slow, or that uses all of the memory and
  the time it is allowed.
- Physical access to the device, and defects of MicroPython itself, which go
  to [MicroPython](https://github.com/micropython/micropython).

Not sure which side something falls on? Report it in private all the same.

## Supported versions

Fixes go into the latest release. mpBASIC is at 0.x, and there are no
maintenance branches yet.

## Where it stands

On every push the interpreter goes through static analysis, and through its
tests and a fuzzer under the address and undefined-behaviour sanitizers; it
has also been run on three ESP32 boards ([the details](README.md#status)). It
has had **no independent security review**. Treat it as a strong fence, not a
vault, and keep in your own code the limits that must hold whatever a program
does.
