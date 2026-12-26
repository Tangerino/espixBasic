"""Blink an LED from BASIC while Python goes on with its own work.

For a board with an LED on pin 2. Copy blink.bas next to this file.
"""

import asyncio

import mpbasic
from mpbasic import gpio


async def main():
    # The program may use pin 2 and nothing else.
    vm = mpbasic.load("blink.bas", modules=gpio.words(pins=[2]))
    task = asyncio.create_task(mpbasic.run(vm))

    # The program never ends, and never holds the event loop.
    for i in range(10):
        print("Python is still running:", i)
        await asyncio.sleep(1)

    task.cancel()  # stops the program


asyncio.run(main())
