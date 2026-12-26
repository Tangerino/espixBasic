"""Adding your own words to the language.

A (pretend) dosing pump: PUMP is a command that takes time, TOTAL a function,
NOTE a command with any number of arguments. Runs wherever mpBASIC does, the
MicroPython unix port included.
"""

import asyncio

import mpbasic


def words(notes):
    """The pump's words. `notes` is a list that receives what NOTE writes."""
    state = {"total": 0}

    async def pump(ml):
        if not 0 < ml <= 100:
            raise ValueError("a dose is 1 to 100 ml")
        await asyncio.sleep_ms(int(ml * 10))  # the pump moves 1 ml in 10 ms
        state["total"] += ml
        return state["total"]

    def note(*values):
        notes.append("".join([str(v) for v in values]))

    return {
        "PUMP": pump,  # async def: the program waits, nothing else does
        "TOTAL": lambda: state["total"],
        "NOTE": note,
    }


PROGRAM = """
FOR I = 1 TO 3
    PUMP 20 * I
    NOTE "dose ", I, " done, ", RESULT, " ml so far"
NEXT
PRINT "pumped ", TOTAL, " ml\\n"
PUMP 500
PRINT "never reached\\n"
"""


async def main():
    notes = []
    vm = mpbasic.Basic(PROGRAM, modules=words(notes))
    try:
        await mpbasic.run(vm)
    except mpbasic.BasicError as e:
        print("program stopped at line %d: %s" % (e.args[1], e.args[0]))
    for n in notes:
        print(n)


asyncio.run(main())
