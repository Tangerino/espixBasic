"""Event-driven control: a BASIC program that reacts to gates.

The room is simulated, so this runs on any board and on the unix port.
Copy thermostat.bas next to this file.
"""

import asyncio

import mpbasic

room = {"TEMP": 19.0, "SETPOINT": 21.0, "HEATER": 0}


def read(name):
    return room[name]


def write(name, value):
    # The program may switch the heater and nothing else.
    if name != "HEATER":
        raise ValueError("@%s is read only" % name)
    room[name] = value


async def simulate():
    """The room warms while the heater is on and cools while it is off."""
    while True:
        room["TEMP"] = round(room["TEMP"] + (0.3 if room["HEATER"] else -0.2), 1)
        await asyncio.sleep_ms(200)


async def main():
    vm = mpbasic.load("thermostat.bas", read=read, write=write)
    sim = asyncio.create_task(simulate())
    try:
        # A program with WHEN lines never ends by itself: give it 15 seconds.
        await asyncio.wait_for(mpbasic.run(vm, poll_ms=50), 15)
    except asyncio.TimeoutError:
        print("15 seconds are over: program stopped")
    sim.cancel()


asyncio.run(main())
