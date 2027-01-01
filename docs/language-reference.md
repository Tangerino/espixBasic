# ESPiXBasic language reference

The same terminal dialect runs on a computer, in the ESPiX application and in the standalone ESP-IDF firmware. Each BASIC example below is a complete program. For the editor commands `EDIT`, `LIST`, `RUN`, `NEW`, `HELP` and `QUIT`/`BYE`, see the [user guide](user-guide.md).

## Source and labels

A program runs in the order its lines appear in the file. Start a new line for each statement. Spaces and tabs can indent a line. `REM` begins a comment that extends to the end of that physical line. It can follow a label or an ordinary statement. Double quotes protect words inside a string, so `PRINT "REM"` prints three letters.

Labels are optional destinations for `GOTO` and `GOSUB`. They take effect at the beginning of a physical line, after any indentation. Both forward and backward references work.

| Form | Declaration | Jump |
|---|---|---|
| Named | `read_sensor:` or `read_sensor: PRINT "sample"` | `GOTO read_sensor` |
| Numeric | `020` or `020 PRINT "sample"` | `GOTO 020` |

A named label starts with an ASCII letter or underscore, followed by ASCII letters, digits or underscores. Attach the colon directly to the name. If a statement follows on the same line, leave a space or tab after the colon. Omit the colon in a jump. Keywords are reserved. A label and a variable may share a name because a jump takes a literal destination. A declaration on its own transfers execution to the next statement.

Labels match without regard to letter case. Numeric labels preserve their spelling, so `020` and `20` are different destinations, and `0x0A` matches `0X0a`. A numeric label names a position in the source. It neither sorts the program nor indicates a physical line number. Duplicate declarations or a missing destination prevent the program from starting.

```basic
GOTO sample
020 PRINT "second\n"
END
sample: PRINT "first\n"
GOTO 020
```

Output is `first` followed by `second` on the next line. The `END` prevents execution from falling through to `sample` a second time.

## Variables and values

Variables are scalar and come into existence on first use. A numeric variable starts at `0`. A string variable starts at `""` and carries a dollar sign **before** its name, as in `$NAME`. Use an assignment such as `COUNT = 3` or `$ZONE = "East"`. The names `COUNT` and `count` refer to the same variable. `NAME` and `$NAME` can hold independent values. All subroutines in a program share its variables.

For portable identifiers, use a letter or underscore first, followed by letters, digits or underscores. Keywords are case-insensitive. UTF-8 string literals retain their original bytes and case.

- Write decimal integers as `17`, unsigned hexadecimal magnitudes as `0x2A` (one to eight hex digits), and real numbers as `0.25`, `12.0` or `1.5E-3`. A leading sign is an operator. In program text a numeric literal starts with a digit, so write `0.5`.
- Integer calculations use signed 64-bit values where possible. Addition, subtraction and multiplication promote to floating point when the integer result overflows. Division produces a floating-point result. Floating-point calculations use C `double` and require a finite result.
- String literals use double quotes. The recognised escapes are `\n` (line feed), `\r` (carriage return), `\t` (tab), `\a` (bell), `\"` (a double quote) and `\\` (a backslash). The effect of a bell depends on the terminal.
- Use `+` to concatenate two strings. Use a list separated by commas or semicolons on the right of a string assignment to combine text and numbers. Numeric assignment expects one numeric expression.

```basic
COUNT = 3
$ZONE = "East"
$LABEL = $ZONE + " bed", " ", COUNT
PRINT "[", $LABEL, "]\n"
PRINT "Sensor says \"ready\".\n"
```

This prints `[East bed 3]` and `Sensor says "ready".` on separate lines.

## Case conversion and substrings

`UCASE $variable` changes the stored string to upper case. `LCASE $variable` changes it to lower case. Both are statements. To preserve the spelling the user typed, copy the reply before converting it. String comparisons remain case-sensitive.

```basic
$reply = "ação"
$word = $reply
UCASE $word
MID $letter, $word, 2, 1
PRINT $reply, " / ", $word, " / ", $letter, "\n"
LCASE $letter
PRINT $letter, "\n"
```

The first line prints `ação / AÇÃO / Ç` and the second prints `ç`. Like mpBASIC, the case commands handle ASCII and paired accented Latin-1 letters encoded as UTF-8. Characters such as `ß`, `ÿ` and Japanese characters keep their spelling.

`MID $destination, source, first, count` copies up to `count` characters into a string variable. Position 1 is the first character. Both arguments must be positive after truncation. A count extending past the end copies the remaining text, and a start beyond the end produces an empty string.

## PRINT and INPUT

`PRINT` assembles and writes a list. A comma and a semicolon both join items directly. Include literal spaces, tabs or newlines where you want them. Empty items and a trailing separator are allowed. A bare `PRINT` produces no characters. Integers print in decimal. Reals use up to six significant digits and may appear in scientific notation.

`INPUT variable` reads one line. An optional literal prompt comes before a comma, as in `INPUT "Station? ", $STATION`. It is displayed before the program waits. String input preserves spaces and punctuation up to the end of the line. End of input while an answer is required is an error.

```basic
INPUT "Station? ", $STATION
INPUT "Reading? ", READING
PRINT $STATION, " measured ", READING, " C\n"
```

Enter `Valley` and `18.5` on separate lines. The result is `Valley measured 18.5 C`.

For **numeric** input, this version reads the leading number after whitespace and an optional sign. For example, `12.5 C` gives `12.5`, `.5` gives `0.5`, and a word such as `off` gives `0`. A non-finite value such as `NaN` or `Infinity`, or a numerical overflow such as `1e999`, gives a range error. For menu choices, read a string and compare it with accepted replies, as [Frost Watch](../examples/frost_watch.bas) does. This distinguishes the reply `"0"` from a typing mistake.

## Operators and precedence

The table runs from the **strongest binding** at the top to the weakest at the bottom. Parentheses group a subexpression explicitly. Operators on the same binary row associate from left to right, except exponentiation, which associates from right to left.

| Operators or forms | Meaning |
|---|---|
| Unary `+`, `-`, `~`, numeric functions | Sign, 32-bit bitwise complement, function application |
| `^` | Power |
| `*`, `/`, `%` | Multiply, divide, integer remainder |
| `+`, `-` | Add or subtract, or join two strings with `+` |
| `MAX` | Greater of two numbers |
| `MIN` | Lesser of two numbers |
| `>>` | Signed right shift |
| `<<` | Left shift |
| `&` | Bitwise AND |
| `\|` | Bitwise OR |
| `XOR` | Bitwise exclusive OR |
| `=`, `<>`, `<`, `<=`, `>`, `>=` | Compare |
| `NOT` | Logical negation |
| `AND` | Logical AND |
| `OR` | Logical OR |

`MIN` and `MAX` are **infix** operators. For example, `(VALUE MAX 0) MIN 10` clamps a value to the range 0–10. Unary minus binds before power, so `-2 ^ 2` gives `4`. Use `-(2 ^ 2)` for `-4`. With `2 ^ 3 ^ 2` the right-hand power is evaluated first and the answer is `512`.

For `%`, fractional operands are truncated towards zero before division. The remainder takes the dividend's sign if non-zero. A divisor that truncates to zero gives a division-by-zero error. Floating operands of `%` must fit into signed 64-bit integers after truncation.

```basic
PRINT 2 ^ 3 ^ 2, " ", -2 ^ 2, " ", -(2 ^ 2), "\n"
PRINT -7.9 % 3, " ", (14 MAX 0) MIN 10, "\n"
```

The two output lines are `512 4 -4` and `-1 10`.

**Comparisons and truth.** Every comparison returns `1` or `0`. Two numbers compare numerically. Two strings compare by their byte sequences, case-sensitively. A string and a number compare unequal. Ordering a string relative to a number is an error. For conditions, `0` and `""` are false. All other numbers and non-empty strings, including `"0"`, are true. `NOT`, `AND` and `OR` return `1` or `0`. Both operands of `AND` and `OR` are evaluated. Put a division in a separate `IF` branch when its denominator might be zero.

**Bit operations.** `~`, `&`, `|`, `XOR` and the shifts work on 32-bit patterns. They truncate fractional operands towards zero, retain the low 32 bits and return a signed value. The shift count is truncated towards zero. Right shift propagates the sign bit. With a count of 32 or more, left shift gives zero and right shift gives zero or minus one according to the sign. With a negative count, left shift gives zero and right shift returns the signed input pattern.

## Numeric functions

Each function takes one numeric expression. Parentheses make its extent clear. A prefix form such as `SQRT 16` is also accepted.

| Function | Result |
|---|---|
| `ABS(x)` | Absolute value |
| `FLOOR(x)` | Greatest integer less than or equal to `x` |
| `SIN(x)` | Sine of `x` in radians |
| `COS(x)` | Cosine of `x` in radians |
| `SQRT(x)` | Square root for `x >= 0` |
| `LOG(x)` | Base-10 logarithm for `x > 0` |
| `LN(x)` | Natural logarithm for `x > 0` |

```basic
PRINT ABS(-3), " ", FLOOR(-2.1), " ", SQRT(81), "\n"
PRINT SIN(0), " ", COS(0), " ", LOG(1000), " ", LN(1), "\n"
```

Output is `3 -3 9` and `0 1 3 0`. Outside a function's real-valued domain, execution reports a range error.

## Bit statements

`SETBIT variable, position` sets a bit. `RESETBIT variable, position` clears it. `TOGGLEBIT variable, position` flips it. All three update a numeric variable in place. Position `0` is the least significant bit and `31` is the sign bit. A fractional position is truncated towards zero. A position outside 0–31 leaves the pattern unchanged. The value written back is always the signed 32-bit representation.

```basic
FLAGS = 0
SETBIT FLAGS, 3
SETBIT FLAGS, 0
PRINT FLAGS, "\n"
RESETBIT FLAGS, 0
TOGGLEBIT FLAGS, 3
SETBIT FLAGS, 31
PRINT FLAGS, "\n"
```

The first line prints `9` (bits 3 and 0). The second prints `-2147483648` (bit 31 alone).

## Decisions, loops and subroutines

### IF, THEN, ELSEIF, ELSE and ENDIF

An inline `IF condition THEN statement` applies to the rest of that line. Add `ELSE` on the same line for the alternative. An inline `IF` ends at the physical line ending.

For a block, put `THEN` at the end of the opening line. Each optional `ELSEIF condition THEN` adds another test. An optional `ELSE` catches all remaining cases. The first true arm runs and the later conditions are skipped. Put block `ELSEIF`, `ELSE` and the closing `ENDIF` at the beginning of their own statements on separate lines.

```basic
TEMP = 6
IF TEMP < 4 THEN
    PRINT "Cold\n"
ELSEIF TEMP > 10 THEN
    PRINT "Hot\n"
ELSE
    PRINT "In range\n"
ENDIF
IF TEMP = 6 THEN PRINT "Six degrees\n" ELSE PRINT "Check the sensor\n"
```

### FOR, TO, STEP, NEXT and EXITFOR

`FOR counter = start TO limit` uses a numeric counter and includes the end value if a step lands on it. The default step is `1`. Supply `STEP increment` for a different positive or negative increment. The limit and step are evaluated when the loop starts. A zero step is an error. A start value already past the limit in the direction of travel skips the body.

`NEXT` stands alone, increments the counter and tests the bound. After normal completion the counter holds the first value past the bound. `EXITFOR` leaves the innermost active loop immediately and continues after its `NEXT`, without a final increment.

```basic
FOR LEVEL = 9 TO 1 STEP -2
    IF LEVEL = 3 THEN EXITFOR
    PRINT LEVEL, " "
NEXT
PRINT "stopped at ", LEVEL, "\n"
```

This prints `9 7 5 stopped at 3`.

### GOTO, GOSUB, RETURN, END and EXIT

`GOTO destination` jumps directly to a label. `GOSUB destination` saves the return point and jumps to a subroutine. `RETURN` resumes after the most recent `GOSUB`. A subroutine exchanges data through shared variables. `RETURN` requires an active call.

`END` and `EXIT` both stop the current BASIC program. Reaching the end of the source also stops it. Place an explicit `END` before subroutines at the bottom of a file so normal execution stops before their bodies.

```basic
CHARGE = 3
GOSUB show_charge
CHARGE = CHARGE - 1
GOSUB show_charge
END

show_charge:
    PRINT "Charge ", CHARGE, "/3\n"
    RETURN
```

This prints `Charge 3/3` followed by `Charge 2/3`.

## Limits and compatibility

| Resource in this revision | Limit |
|---|---|
| Program source in a file or the editor | 32 KiB |
| Tokens in a compiled program | 32,768, including internal end markers |
| Labels and scalar variables | 1,024 labels and 256 variables |
| Identifier | 47 bytes, including any string prefix |
| Numeric token or decoded string literal | 127 bytes |
| String value, assembled `PRINT` list or `INPUT` line | 255 bytes |
| Terminal command or line entered in `EDIT` | 1,024 bytes |
| Expression evaluation depth | 24 levels, including the outer expression |
| Nested conditionals, loops or subroutine calls | 25 levels for each |
| Executed statements per run | 1,000,000 by default, configurable at build time with `BASIC_STEP_LIMIT` |

A UTF-8 character may take several bytes. Diagnostics identify the **physical source line**, counting from one and including blank lines and comments. The tokenizer and branch linker inspect the source before execution, so structural errors can be reported even in a branch the program would skip.

The native terminal profile supports scalar control and terminal I/O. mpBASIC features such as arrays (`DIM` and `UBOUND`), `WHEN` events, timers, `@` hardware gates, clock words, other string statements such as `STRCAT`, and MicroPython extension words belong to other profiles. For a terminal-only control example, see [Frost Watch](../examples/frost_watch.bas).
