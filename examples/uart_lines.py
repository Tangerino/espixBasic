"""Read a serial device from BASIC.

For a board with a device on UART 1 (here: 9600 baud, TX on pin 17, RX on
pin 16). The host opens the port; the program only sees it as port 1.
Copy uart_lines.bas next to this file.
"""

import asyncio

from machine import UART

import mpbasic
from mpbasic import uart

ports = {1: UART(1, 9600, tx=17, rx=16)}
vm = mpbasic.load("uart_lines.bas", modules=uart.words(ports))
asyncio.run(mpbasic.run(vm))
