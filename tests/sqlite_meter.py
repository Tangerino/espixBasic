"""Run the documented SQLite CLI + BASIC workflow against a fresh database."""
from pathlib import Path
import os
import shutil
import subprocess
import sys
import tempfile


def main():
    basic, sqlite = (str(Path(arg).resolve()) for arg in sys.argv[1:3])
    version = subprocess.check_output([sqlite, "-version"], text=True).split()[0]
    if tuple(map(int, version.split(".")[:3])) < (3, 37, 0):
        print(f"SQLite 3.37+ required, found {version}")
        return 77
    example = Path(__file__).resolve().parents[1] / "examples" / "sqlite_meter"
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp) / "meter space"
        shutil.copytree(example, work)
        temp = work / "tmp"
        temp.mkdir()
        env = dict(os.environ, BASIC=basic, SQLITE3=sqlite, TMPDIR=str(temp))
        database = "test meter.db"

        def run(*args, data="", ok=True, environ=env):
            result = subprocess.run(args, cwd=work, input=data, text=True, capture_output=True,
                                    env=environ, timeout=10)
            assert (result.returncode == 0) == ok, (args, result)
            return result

        def launch(ok=True, environ=env):
            result = run("sh", "meter.sh", database, ok=ok, environ=environ)
            assert not list(temp.iterdir()), "private export should be removed after every run"
            return result

        csv = work / "readings.csv"
        # Run the three stock-shell steps, reopening the database each time.
        run(sqlite, database, data=(work / "import.sql").read_text())
        stream = run(sqlite, database, data=(work / "export.sql").read_text()).stdout
        report = run(basic, "report.bas", data=stream).stdout
        assert report.endswith("Intervals: 4\nTotal energy: 4.4 kWh\n"
                               "Peak 15-minute demand: 5.64 kW at 2026-01-15T08:30:00Z\n")
        # The same report can be sent to a BASIC child inside the SQLite shell.
        cli_env = dict(env, PATH=os.pathsep.join([str(Path(basic).parent), env["PATH"]]))
        session = '.output "|basic report.bas"\n.read export.sql\n.output stdout\n'
        assert run(sqlite, database, data=session, environ=cli_env).stdout == report
        assert len(report.splitlines()) == 7
        assert launch().stdout == report  # Replay is idempotent.
        csv.write_text("2026-01-15T09:00:00Z,1500\n")
        assert "Total energy: 5.9 kWh\nPeak 15-minute demand: 6 kW at 2026-01-15T09:00:00Z" in launch().stdout
        csv.write_text("2026-01-15T09:00:00Z,2000\n2026-01-15T09:00:00Z,1410\n")
        corrected = launch().stdout
        assert "Intervals: 5\nTotal energy: 5.81 kWh\n" in corrected
        assert corrected.endswith("5.64 kW at 2026-01-15T08:30:00Z\n")  # Earliest tie.

        for bad in ["2026-02-30T00:00:00Z,8", "2026-01-15T09:01:00Z,8",
                    "2026-01-15T09:15:00Z,-7", "2026-01-15T09:15:00Z,1.5",
                    "bad',0); DROP TABLE meter_intervals;--,4", "2026-01-15T09:15:00Z"]:
            csv.write_text("2026-01-15T09:00:00Z,1\n" + bad + "\n")
            failed = launch(ok=False)
            assert failed.stdout == "" and failed.stderr
            stream = run(sqlite, database, data=(work / "export.sql").read_text()).stdout
            assert run(basic, "report.bas", data=stream).stdout == corrected
        csv.write_text("2026-01-15T09:00:00Z,1410,extra\n")
        extra = launch()
        assert "extras ignored" in extra.stderr and extra.stdout == corrected

        # A query or report failure must propagate through the launcher.
        export = work / "export.sql"
        query = export.read_text()
        export.write_text(".bail on\nSELECT * FROM missing_table;\n")
        csv.write_text("")
        assert "no such table" in launch(ok=False).stderr
        export.write_text(query)
        assert launch(ok=False, environ=dict(env, BASIC="/missing/basic")).stdout == ""
        database = "empty.db"
        assert launch().stdout == "No intervals recorded.\n"
        csv.write_text("2026-01-15T09:15:00Z,0\n")
        assert launch().stdout.endswith("Peak 15-minute demand: 0 kW at 2026-01-15T09:15:00Z\n")
    print(f"SQLite {version} import, persistence, corrections, rollback and BASIC reports passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
