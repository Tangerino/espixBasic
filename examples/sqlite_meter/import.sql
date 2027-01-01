.bail on
.timeout 3000
BEGIN IMMEDIATE;

CREATE TABLE IF NOT EXISTS meter_intervals (
    start_utc TEXT PRIMARY KEY NOT NULL CHECK (
        strftime('%Y-%m-%dT%H:%M:00Z', start_utc, '+0 seconds') IS start_utc
        AND substr(start_utc, 15, 2) IN ('00', '15', '30', '45')
    ),
    wh INTEGER NOT NULL CHECK (wh >= 0)
) STRICT, WITHOUT ROWID;

CREATE TEMP TABLE incoming (start_utc TEXT, wh TEXT);
.import --csv readings.csv incoming

-- Re-importing an interval corrects its energy. If a batch contains the
-- same timestamp twice, take the last value in CSV order.
INSERT INTO meter_intervals (start_utc, wh)
SELECT start_utc, wh FROM incoming WHERE true ORDER BY rowid
ON CONFLICT (start_utc) DO UPDATE SET wh = excluded.wh;

COMMIT;
