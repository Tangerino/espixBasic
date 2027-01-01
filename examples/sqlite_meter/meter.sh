#!/bin/sh
# Run from the directory containing the example and the CSV to import.
set -eu

if [ "$#" -gt 1 ]; then
    echo "Usage: sh meter.sh [database]" >&2
    exit 2
fi
database=${1:-meter.db}
case $database in
    -*) database=./$database ;;
esac
sqlite=${SQLITE3:-sqlite3}
basic=${BASIC:-basic}

work=$(mktemp -d "${TMPDIR:-/tmp}/sqlite-meter.XXXXXX")
trap 'rm -rf "$work"' 0
trap 'exit 1' HUP INT TERM

"$sqlite" "$database" < import.sql
"$sqlite" "$database" < export.sql > "$work/readings.in"
"$basic" report.bas < "$work/readings.in"
