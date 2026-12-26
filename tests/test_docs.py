"""The programs shown in the documentation must at least be valid programs.

Every ```basic block of the README and of docs/, and every examples/*.bas, is
loaded, which checks its structure: blocks, labels, strings, parentheses.
Skipped where the files are not there (on a board).
"""

import os

import mpbasic

FILES = ["README.md", "docs/language.md", "docs/python-api.md", "docs/modules.md", "docs/original.md"]


def blocks(text):
    """The contents of the ```basic blocks of a Markdown text."""
    found = []
    block = None
    for line in text.split("\n"):
        if block is None:
            if line.strip() == "```basic":
                block = []
        elif line.strip() == "```":
            found.append("\n".join(block) + "\n")
            block = None
        else:
            block.append(line)
    return found


def read(path):
    try:
        with open(path) as f:
            return f.read()
    except OSError:
        return None


def test_documented_programs_load():
    count = 0
    for path in FILES:
        text = read(path)
        if text is None:
            continue
        for src in blocks(text):
            try:
                mpbasic.Basic(src)
            except mpbasic.BasicError as e:
                raise AssertionError("%s: %r in the program\n%s" % (path, e.args, src))
            count += 1
    if read("README.md") is not None:
        assert count > 30, count


def test_examples_load():
    try:
        names = os.listdir("examples")
    except OSError:
        return
    count = 0
    for name in names:
        if name.endswith(".bas"):
            mpbasic.load("examples/" + name)
            count += 1
    assert count >= 4, count


def test_thermostat_example():
    # The example must do what its first line says whatever the room does. A
    # room that goes cold while the heater rests, and then stays as it is,
    # gives the program no further event: the heater must come on all the same
    # when the rest is over.
    src = read("examples/thermostat.bas")
    if src is None:
        return
    room = {"TEMP": 19.0, "SETPOINT": 21.0, "HEATER": 0}
    now = [0]

    def write(name, value):
        room[name] = value

    vm = mpbasic.Basic(src, read=room.get, write=write, out=lambda text: None, ticks_ms=lambda: now[0])

    def go(ms, temp=None):
        # What mpbasic.run() does as time goes by.
        if temp is not None:
            room["TEMP"] = temp
        for _ in range(ms // 50):
            now[0] += 50
            vm.poll()
            vm.run()
        return room["HEATER"]

    vm.run()
    assert go(100) == 1             # cold: on
    assert go(100, 22.0) == 0       # warm: off, and resting
    assert go(1000, 18.0) == 0      # cold again, but still resting
    assert go(3000) == 1, "the heater stayed off after its rest"
    assert go(200, 22.0) == 0
    assert go(4000, 21.0) == 0      # neither cold nor warm: as it is


def test_package_file():
    # package.json is what mip installs from. It must name every module of
    # the package, as the compiled file that tools/build.sh makes of it, and
    # the interpreter for each kind of processor.
    import json

    text = read("package.json")
    if text is None:
        return
    try:
        sources = os.listdir("mpbasic")
    except OSError:
        return
    package = json.loads(text)
    assert package["version"] == mpbasic.__version__, package["version"]
    for target, url in package["urls"]:
        assert url == "dist/" + target, (target, url)
    want = ["mpbasic/%s.mpy" % name[:-3] for name in sources if name.endswith(".py")]
    want += ["mpbasic/_core_rv32imc.mpy", "mpbasic/_core_xtensawin.mpy"]
    listed = sorted([target for target, url in package["urls"]])
    assert listed == sorted(want), listed
    # The files are there, and say nothing of the machine that built them:
    # a compiled module carries the name of its source, which must be the
    # one tools/build.sh gives it and not a path on somebody's disk.
    for target, url in package["urls"]:
        try:
            with open(url, "rb") as f:
                data = f.read()
        except OSError:
            raise AssertionError(url + " is missing: run tools/build.sh")
        name = target.split("/")[-1][:-4]
        if not name.startswith("_core_"):
            assert ("mpbasic/%s.py" % name).encode() in data, url
        assert b"/mpbasic/" not in data and b"/src/" not in data, url

