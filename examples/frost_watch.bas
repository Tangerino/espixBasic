REM Frost Watch. A turn-based greenhouse game for a 40-column terminal.
REM Thermostat control adapted from Carlos Tangerino's mpBASIC example:
REM https://github.com/Tangerino/mpBASIC/blob/4d816b4dc935b0b8f32deef3d24a2dcca25f5bfc/examples/thermostat.bas

PRINT "Frost Watch\n"
PRINT "Midnight in the nursery. Three charges.\n"
PRINT "Keep the seedlings alive until 06:00.\n\n"
GOSUB show_help
PRINT "\n1  Valley floor      2  Hillside\n"
choose_station:
INPUT "Choose a station (0 to quit): ", $STATION
IF $STATION = "0" THEN GOTO end_shift
IF $STATION <> "1" AND $STATION <> "2" THEN GOTO choose_station

TEMP = 8
CHARGES = 3
HEATER = 0
FOR TURN = 1 TO 6
    REM Forecast temperature drop in the coming hour at each station.
    DROP = 1
    IF $STATION = "1" THEN
        IF TURN = 3 THEN DROP = 3
        IF TURN = 4 THEN DROP = 4
        IF TURN = 6 THEN DROP = 2
    ELSE
        IF TURN = 1 OR TURN = 5 THEN DROP = 2
        IF TURN = 2 OR TURN = 6 THEN DROP = 4
    ENDIF

    PRINT "\n0", TURN - 1, ":00 | Tray ", TEMP, " C | Battery ", CHARGES, "/3\n"
    IF HEATER THEN PRINT "Heater on. " ELSE PRINT "Heater off. "
    PRINT "Forecast drop: ", DROP, " C\n"

set_temperature:
    INPUT "Set [5/9] (? help, 0 quit): ", $CHOICE
    IF $CHOICE = "0" THEN GOTO end_shift
    IF $CHOICE = "?" THEN
        GOSUB show_help
        GOTO set_temperature
    ENDIF
    IF $CHOICE <> "5" AND $CHOICE <> "9" THEN
        PRINT "Choose 5 or 9 degrees.\n"
        GOTO set_temperature
    ENDIF
    SETTING = 5
    IF $CHOICE = "9" THEN SETTING = 9

    REM Use the original thermostat's half-degree band, sampled once per turn.
    IF TEMP < SETTING - 0.5 THEN HEATER = 1
    IF TEMP > SETTING + 0.5 THEN HEATER = 0
    IF CHARGES = 0 THEN HEATER = 0
    IF HEATER THEN
        TEMP = TEMP + 4
        CHARGES = CHARGES - 1
        PRINT "Heat +4 C. "
    ENDIF
    TEMP = TEMP - DROP
    PRINT "Hour ends at ", TEMP, " C.\n"
    IF CHARGES = 0 THEN HEATER = 0
    IF TEMP < 4 THEN
        PRINT "TOO COLD! The seedlings are lost.\n"
        END
    ENDIF
    IF TEMP > 10 THEN
        PRINT "TOO HOT! The seedlings are lost.\n"
        END
    ENDIF
NEXT

PRINT "\n06:00 | DAWN! The seedlings survived.\n"
PRINT "Battery at dawn: ", CHARGES, "/3.\n"
END

show_help:
PRINT "Keep the tray between 4 and 10 C.\n"
PRINT "Set the thermostat to 5 or 9 C.\n"
PRINT "Below the setting, the heater turns on.\n"
PRINT "Above it, the heater turns off.\n"
PRINT "At the setting it stays as it was.\n"
PRINT "Heating adds 4 C and uses one charge.\n"
PRINT "Then the forecast drop cools the tray.\n"
RETURN

end_shift:
PRINT "Shift ended.\n"
END
