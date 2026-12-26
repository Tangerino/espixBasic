REM Show each line a serial device sends, with the time it arrived
10 $LINE = UARTLINE(1, 60)
IF $LINE <> "" THEN
    PRINT $TIME, " ", $LINE, "\n"
ENDIF
GOTO 10
