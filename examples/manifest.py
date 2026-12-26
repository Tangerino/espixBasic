"""What a program may use, kept in a file that changes while the device runs.

The host has relays, and a word to switch them. Which relays a program may
switch is not written in the code: it is in a manifest, a JSON file that can
be replaced on a device in the field and read again without restarting it.

The same file takes the lists for the bundled GPIO, serial and socket words:
see docs/modules.md.
"""

import os

import mpbasic
from mpbasic import manifest

PATH = "manifest_demo.json"

PROGRAM = """
FOR N = 1 TO 3
    RELAY N, 1
NEXT
"""


def save(text):
    # On a real device the file arrives with its configuration.
    with open(PATH, "w") as f:
        f.write(text)


save('{"relay": {"outputs": [1, 2]}}')
m = manifest.Manifest(PATH)
relays = m.allowed("relay", "outputs")  # follows the file


def relay(n, on):
    if n not in relays:
        raise ValueError("relay %d is not available" % n)
    print("  relay %d %s" % (n, "on" if on else "off"))


def attempt():
    vm = mpbasic.Basic(PROGRAM, modules={"RELAY": relay})
    try:
        mpbasic.run_sync(vm)
        print("  the program ended")
    except mpbasic.BasicError as e:
        print("  the program stopped at line %d: %s" % (e.args[1], e.args[0]))


print("With relays 1 and 2 in the manifest:")
attempt()

save('{"relay": {"outputs": [1, 2, 3]}}')
m.reload()
print("After relay 3 was added to the file:")
attempt()

os.remove(PATH)
