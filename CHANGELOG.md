# Changelog

What changed in each version of mpBASIC. The format is that of
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the versions
follow [Semantic Versioning](https://semver.org/spec/v2.0.0.html): while the
version is 0.x, a minor version may change the language or the Python API.

## [0.1.0] - 2026-12-26

The first public release, and a pre-release: for trying out, not yet for a
device that nobody watches. The BASIC interpreter that was written in 1996 for
an industrial SCADA system is now a native module for MicroPython.

### Added

- **The interpreter**: one C file, built as a native `.mpy` module for
  MicroPython v1.29 or later, for Xtensa (`xtensawin`: ESP32, S2, S3) and for
  RISC-V (`rv32imc`: C3, C6, P4), in 22 to 28 KB. No firmware rebuild. It also
  builds into the MicroPython unix port, on Linux and macOS.
- **Installation with `mip`**: `mpremote mip install github:Tangerino/mpBASIC`.
- **The language** ([reference](docs/language.md)): integers of 64 bits and
  floats, UTF-8 strings and names, arrays (`DIM`), `IF`/`ELSEIF`/`ELSE`/`ENDIF`
  and the `IF` of one line, `FOR`/`NEXT`/`EXITFOR`, `GOTO`/`GOSUB`/`RETURN`,
  `PUSH`/`POP`, string and bit functions, date and time, `WAIT`.
- **Events**: gates (`@NAME`), the named values that the host lets a program
  read and write; `WHEN ... THEN ... END` lines that wake when a gate of their
  condition changes; `AFTER`, for an assignment that is made later.
- **The Python API** ([reference](docs/python-api.md)): `mpbasic.Basic`, whose
  `run(steps)` executes a slice of the program and returns; `mpbasic.run()`
  for `asyncio`, `mpbasic.run_sync()` without it, `mpbasic.load()` for a file.
  Words (Python callables, `async def` among them) and gates are the only way
  out of a program.
- **Word modules** ([reference](docs/modules.md)), each held to an allow-list:
  `gpio` (pins, ADC, PWM), `uart` (serial ports), `net` (TCP sockets), and
  `manifest`, which keeps the allow-lists in a JSON file that can be read
  again while programs run.
- **Limits by construction**: strings of 255 bytes, stacks of a fixed depth, a
  cap on array elements that the host sets, a budget of statements for each
  call.
- **Tests**: 135 tests that run on the unix port and on a board, the examples
  of the documentation among them; a fuzzer; static analysis and the
  sanitizers on every push.

### Known limits

- The `gpio` and `uart` words are tested against a fake `machine`, and not yet
  with real pins and ports. The `net` words are tested against the real TCP
  stack.
- Run on an ESP32, an ESP32-S3 and an ESP32-P4. The S2, the C3 and the C6 have
  not been tried.
- No independent security review yet: see [SECURITY.md](SECURITY.md).

[0.1.0]: https://github.com/Tangerino/mpBASIC/releases/tag/v0.1.0
