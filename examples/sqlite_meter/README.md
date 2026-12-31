# Quarter-hour meter log

Store one meter's 15-minute energy readings in a SQLite database and run a BASIC demand report. The timestamp identifies the start of the interval in UTC. The second CSV field is the energy consumed during that quarter-hour, in whole watt-hours. For example, 1,250 Wh in 15 minutes corresponds to an average of 5 kW.

## Run the sample

On a computer, build `basic` from the repository root as described in the [project README](../../README.md#run-on-your-computer). With the SQLite 3.37+ command-line program on your path, run:

```sh
cd examples/sqlite_meter
BASIC=../../build/basic sh meter.sh
```

The launcher imports `readings.csv` into `meter.db` and runs the report. Pass a database filename to use a different file, for example `sh meter.sh greenhouse.db`. It requires `sh` and `mktemp`. If both executables are on your path, their default names are `basic` and `sqlite3`. Set `BASIC` or `SQLITE3` to an executable path to override them.

On ESPiX, install `basic` and the optional `sqlite3` shell for ESP32-S3 or ESP32-S31. Copy `readings.csv`, `import.sql`, `export.sql` and `report.bas` to the same writable directory. From that directory, the stock ESPiX shell can run the three steps directly. Run each command after the previous one succeeds:

```sh
sqlite3 meter.db < import.sql
sqlite3 meter.db < export.sql > readings.in
basic report.bas < readings.in
```

The intermediate file lets the two external programs run one at a time. If `sh` and `mktemp` are installed on the board, copy `meter.sh` as well and run `sh meter.sh`. Run this example under ESPiX to use its filesystem and the two command-line programs. [Build and install SQLite for ESPiX](https://github.com/RoanBrand/espix/blob/v0.6.0/apps/sqlite/README.md)

The supplied four readings produce:

```text
Intervals: 4
Total energy: 4.4 kWh
Peak 15-minute demand: 5.64 kW at 2026-01-15T08:30:00Z
```

## Run the report from an open SQLite shell

With `basic` on your executable path, open `sqlite3 meter.db` in the example directory. At the `sqlite>` prompt, use:

```text
.output "|basic report.bas"
.read export.sql
.output stdout
```

SQLite streams the query output into the BASIC program. The last line closes the stream and restores the terminal output. This is useful for interactive reports. The launcher above also checks the BASIC process's exit status, which the SQLite shell can lose when closing an output pipe.

## Add or correct readings

Replace `readings.csv` with a batch of two-column records without a header, for example:

```csv
2026-01-15T09:00:00Z,1500
```

Run the launcher or the three individual commands again. The database keeps previously imported intervals. The new peak is 6 kW at 09:00 UTC. Importing the same timestamp updates that interval. When a batch repeats a timestamp, its last reading wins.

Use exactly two CSV fields. SQLite warns about surplus columns and imports the first two. A missing or invalid required field rolls back the batch.

The database requires UTC timestamps on a quarter-hour boundary and nonnegative whole Wh. The import commits the batch in one transaction. `export.sql` reads a snapshot and writes the count, then the timestamp and Wh on separate lines for each interval in time order. `readings.in` is a disposable copy. The BASIC report sums the recorded intervals. A tie for peak shows the earliest interval. On ESPiX, use a USB filesystem for a frequently updated database.
