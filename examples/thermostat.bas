REM Thermostat. After it switches the heater off it lets it rest a while.
REM Gates: @TEMP and @SETPOINT are read, @HEATER is written.

@HEATER = 0
PRINT $TIME, " thermostat ready, set point ", @SETPOINT, " C\n"
END

WHEN @TEMP < @SETPOINT - 0.5 THEN
    IF @HEATER = 0 THEN
        @HEATER = 1
        PRINT $TIME, " ", @TEMP, " C: heater on\n"
    ENDIF
END

REM The rest is a WAIT before END: no other line runs meanwhile, and the one
REM above, if the room went cold in those seconds, runs as soon as it is over.
WHEN @TEMP > @SETPOINT + 0.5 THEN
    IF @HEATER = 1 THEN
        @HEATER = 0
        PRINT $TIME, " ", @TEMP, " C: heater off, resting 3 s\n"
        WAIT 3
    ENDIF
END
