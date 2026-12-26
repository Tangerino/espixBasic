# Examples

Each example is a Python host and, where the program is worth reading on its
own, a `.bas` file that goes next to it.

| Example | Shows | Needs |
|---|---|---|
| [hello.py](hello.py) | the smallest host | nothing |
| [my_words.py](my_words.py) | adding commands and functions of your own, one of them async | nothing |
| [manifest.py](manifest.py) | what a program may use, kept in a JSON file and changed while the device runs | nothing |
| [thermostat.py](thermostat.py) + [.bas](thermostat.bas) | gates and `WHEN` lines reacting to a simulated room, with a rest between two actions | nothing |
| [http_get.py](http_get.py) + [.bas](http_get.bas) | TCP sockets from BASIC, restricted to one host | a network |
| [blink.py](blink.py) + [.bas](blink.bas) | a program that never ends, next to Python code that keeps running | a board with an LED |
| [uart_lines.py](uart_lines.py) + [.bas](uart_lines.bas) | reading a serial device | a board with a UART device |

The first five also run on the MicroPython unix port, which is how they were
tried:

```sh
tools/test.sh /path/to/micropython          # builds build/unix/micropython
cd examples
MICROPYPATH=".frozen:.." ../build/unix/micropython thermostat.py
```

On a board, install the `mpbasic` folder in `/lib` (see the main README), then
copy and run the example:

```sh
mpremote cp examples/thermostat.bas : + run examples/thermostat.py
```
