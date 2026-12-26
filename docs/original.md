# From the 1996 original

mpBASIC began in 1996 as the scripting language of the Wizcon supervisory
(SCADA) system: small programs, written by the people who ran a plant, that
reacted to process values and drove the operator's screens. The original
sources are kept in [`legacy/`](../legacy): `script.c` is the Windows and OS/2
version that ran inside Wizcon, `basic.c` a later port to Linux with the Wizcon
interface stubbed out. They are there to be read, not built: the Wizcon header
they include is not part of this project.

Both files print the copyright notice of NOVA Sistemas, which was the author's
own company. The author publishes them here under the
[MIT license](../LICENSE), as the rest of this project.

The MicroPython version is a rewrite that keeps the language and changes what
is underneath. This page is for whoever knew the original, or wonders why the
language looks the way it does.

## What stayed

- **The language.** Statement by statement interpretation of the program
  text, numeric labels, `GOSUB`/`RETURN`, block `IF`, `FOR`/`NEXT` without a
  variable after `NEXT`, `PRINT` lists that add no new line, and the string
  statements that write into their first argument (`STRCPY`, `MID`, `STR`...).
- **Gates and events.** `@NAME` is still a value of the process, `WHEN` lines
  still wake when a gate they name changes and run to `END`, and
  `X = value AFTER seconds` still schedules an assignment.
- **Operator precedence**, including its peculiarities: bit operators and
  `MIN`/`MAX` sit between the comparisons and `+`, and a sign binds tighter
  than `^`.
- **The keywords**: 59 of the 62 come from the original. `ELSEIF`, `DIM` and
  `UBOUND` are new.

## What changed

| | Original | mpBASIC |
|---|---|---|
| Numbers | one floating point type | exact integers up to 64 bits, floats beyond; so counters and bit masks print in full |
| Strings | 80 characters, only as arguments of statements | 255 bytes, and values in expressions: `$A + "x"`, `$A = $B`, `IF $A < "m"` |
| Text | one byte per character | UTF-8: `STRLEN` and `MID` count characters, names may have accents |
| Date | years counted from 1900: `99`, then `100` | `YEAR` and `$YEAR` have four digits, `$DATE` is `dd/mm/yyyy` |
| Line ends | CRLF only | LF, CRLF or CR |
| Leftovers on a line | ignored | `Syntax error`: what is not understood is not skipped |
| `$A = ...` | not available | takes a list, as `PRINT` does |
| Skipped code | an `ENDIF` or `NEXT` inside a `REM` was seen | comments are skipped; a `FOR` that does not run skips the loops nested in it |
| `IF` | block form, or single-line with a command line switch | both in one program: a block when `THEN` ends the line, a single line when a statement follows it. `ELSE` on a single line, and `ELSEIF` in a block, are new |
| A `WHEN` line reached by the program | its condition was evaluated there, as an `IF` would | what is running ends there, as at `END`: a `WHEN` line runs only when woken, so one at the top of a program does not run twice when it starts |
| Division by zero | gave 0 | an error: a wrong number that looks right is the last thing to hand to an output |
| Arrays | none | `DIM A(n)`: one dimension, numbers or strings, sized by the program within a limit the host sets |
| Running | owned the process and blocked in its event loop | `run(steps)` executes a slice and returns: the host owns the loop |
| Errors | message and exit | an exception with the line number |
| Extending | a new `case` in the C source | a Python dict of callables |

## What was left out

Everything that belonged to Wizcon or to a desktop computer is gone from the
core. On a microcontroller each of these is either meaningless or something the
host should decide to offer, as a [word](modules.md):

| Group | Original keywords |
|---|---|
| Files and directories | `OPEN` `CLOSE` `READ` `WRITE` `FLUSH` `RENAME` `DELETE` `EXIST` `MKDIR` `RMDIR` `CHDIR` `AS` |
| The operating system | `SHELL` `PLAY` `BEEP` `NOBEEP` `MSGBOX` `CONSOLETITLE` |
| Operator windows | `VPOPEN` `VPCLOSE` `VPSHOW` `VPHIDE` `VPMOVE` `VPSIZE` `VPSIZEMOVE` `VPQUERY` `VPTITLE` `VPMIN` `VPMAX` `VPRESTORE` `VPSWITCH` `ZONE` `LAYERSHOW` `LAYERHIDE` `LAYERSTATUS` `LAYERRESTORE` |
| Alarms | `ON` `STARTALERT` `NEWALERT` `ACKALERT` `ENDALERT` `UNACKEDALERT` `STAMPALERT` `SETALERTTEXT` |
| Users and stations | `LOGIN` `VERIFYUSER` `GETUSER` `GETSERNUM` `GETSTATION` `GETNETCFG` `GETBKPMODE` `SETBKPMODE` |
| Wizcon data and macros | `MACRO` `RELOADMACROS` `RLOAD` `RSAVE` `READBLOCK` `INDIRECT` `ADDRESS` `SIMULATE` `SENDMSG` `RECMSG` |

A program that uses one of them fails with `Unknown command, or equals sign
missing`. Where an old program must keep running, the missing statement can be
given back as a word of the same name: nothing stops a host from offering
`BEEP`.

## Running an old program

1. Save it as UTF-8, or leave it as it is: bytes that are not UTF-8 only
   matter inside strings, where they show as `?`.
2. Single-line `IF`s run as they are. In a block `IF`, a statement that
   shared the line with `THEN` moves to the next line: `THEN` must end the
   line of an `IF` that has an `ENDIF`.
3. Provide `read` and `write` callbacks for its gates, and `vm.update()` or
   `vm.poll()` to tell it about changes.
4. Give it words for the statements it uses from the table above.
5. Expect three differences: years have four digits (`YEAR` gave 126 for
   2026), whole numbers that used to print as `1.23457e+06` now print as
   `1234567`, and a division by zero, which gave 0, now stops the program.
