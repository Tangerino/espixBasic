# Contributing to mpBASIC

Thank you for being here. mpBASIC is small on purpose, and the contributions
that help it most are the ones that keep it small and make it harder to break:
a bug report with the program that shows it, a test for an edge nobody thought
of, a board it has not been tried on, a sentence of the documentation that was
wrong.

Everyone who takes part is expected to follow the
[code of conduct](CODE_OF_CONDUCT.md).

- [Found a way out of the sandbox?](#found-a-way-out-of-the-sandbox)
- [Reporting a bug](#reporting-a-bug)
- [Telling how it ran on a board](#telling-how-it-ran-on-a-board)
- [Proposing a change](#proposing-a-change)
- [Sending a pull request](#sending-a-pull-request)

## Found a way out of the sandbox?

Do not open an issue: [SECURITY.md](SECURITY.md) says how to report it in
private. That goes for anything a BASIC program should not be able to do: a
crash of MicroPython, memory that is not its own, a pin or a host it was not
given.

## Reporting a bug

[Open an issue](https://github.com/Tangerino/mpBASIC/issues/new/choose) with:

- the BASIC program, cut down to the lines that show the problem;
- the Python that runs it: the keywords given to `Basic`, the words, the gates;
- what it did and what you expected, with the text of the error and its line;
- `mpbasic.__version__`, the version of MicroPython, and the board or the port.

A mistake in the documentation is a bug too. Every `basic` and `python` block
of the README and of `docs/` is run by the tests, so an example that does not
work is a test that should have failed.

## Telling how it ran on a board

mpBASIC has been run on an ESP32, an ESP32-S3 and an ESP32-P4. If you have an
ESP32-S2, a C3 or a C6, running the tests there is a contribution, whether
they pass or fail:

```sh
mpremote mip install github:Tangerino/mpBASIC
git clone https://github.com/Tangerino/mpBASIC && cd mpBASIC
mpremote mount tests run tests/run.py
```

The tests touch no real pin: the hardware words run against a fake `machine`,
and the sockets talk to a server on the board itself. Open an issue with the
last line they print, the board and the version of MicroPython.
[Building and testing](docs/building.md#on-a-board) has the fuzzer, the
benchmark and the soak, for whoever wants to go further.

The `gpio` and `uart` words on real pins and ports are the other thing nobody
has reported yet.

## Proposing a change

The language and the words that come with it are kept small on purpose. The
main program of a device is Python; BASIC is there for the small piece of
logic that someone else writes. Every statement and every word has to be
documented, tested and kept working on every board, so most of what could be
added is better left out.

So before you write the code of a new statement, function or word module,
[open an issue](https://github.com/Tangerino/mpBASIC/issues/new/choose) and
say what you are trying to do. Often the answer is a
[word of your own](docs/modules.md#writing-your-own-words): a Python function
in a dict, in your application, with no change to mpBASIC at all. What only
one product or one board needs belongs there, or in a fork.

Fixes, tests, documentation and more boards need no such conversation.

## Sending a pull request

You need a MicroPython source tree, v1.29 or later.
[Building and testing](docs/building.md) has the details; in short:

```sh
tools/test.sh /path/to/micropython          # the tests, on the unix port
tools/check.sh /path/to/micropython         # static analysis, the sanitizers, the fuzzer
tools/test-native.sh /path/to/micropython   # the native module (x86-64 Linux)
```

The CI runs the three on every push and on every pull request. What a pull
request needs:

- **One thing.** A fix, or a feature, or a clean-up: not the three together.
- **A test that fails without it.** The tests are plain MicroPython files in
  `tests/`, with no framework: a function called `test_*` is a test. A fix
  comes with the program that showed the bug. A limit comes with a test at its
  edge and one past it, in `tests/test_robust.py`.
- **The documentation in the same change.** What a program can say is in
  `docs/language.md`, what Python can do with it in `docs/python-api.md`, the
  words in `docs/modules.md`. The tests run their examples.
- **The three scripts with nothing to say.** Some mistakes only show in the
  native module, and some only under the sanitizers. If you change the C code,
  read the [notes for whoever changes it](docs/building.md#notes-for-whoever-changes-the-c-code)
  first: a native module has no libc, no floating point in C and one source
  file.
- **No `dist/`.** `dist/mpbasic` holds compiled code, which nobody can review.
  Leave it out: it is built again from the source when the change is merged.
- **English** everywhere: code, comments, documentation, commit messages.
  A comment says why, not what.

The folder `legacy/` holds the sources of 1996. They are kept to be read, and
are not changed.

## License

mpBASIC is under the [MIT license](LICENSE). By contributing you agree that
your contribution is published under it.
