.bail on
.timeout 3000
.headers off
.mode list
-- A single read transaction gives count and rows the same snapshot.
BEGIN;
SELECT count(*) FROM meter_intervals;
-- BASIC INPUT consumes one line per value.
SELECT start_utc || char(10) || wh FROM meter_intervals ORDER BY start_utc;
COMMIT;
