REM Report energy and quarter-hour demand for one meter.
REM Input: number of intervals, then two lines per interval (UTC and Wh).
INPUT N
IF N = 0 THEN
    PRINT "No intervals recorded.\n"
    END
ENDIF

TOTAL = 0
FOR I = 1 TO N
    INPUT $UTC
    INPUT WH
    PRINT $UTC, "  ", WH, " Wh  ", WH / 250, " kW\n"
    TOTAL = TOTAL + WH
    IF I = 1 OR WH > PEAK THEN
        PEAK = WH
        $PEAKUTC = $UTC
    ENDIF
NEXT

PRINT "Intervals: ", N, "\n"
PRINT "Total energy: ", TOTAL / 1000, " kWh\n"
PRINT "Peak 15-minute demand: ", PEAK / 250, " kW at ", $PEAKUTC, "\n"
