REM Fetch a page and show the headers of the answer
S = SOCKOPEN("example.com", 80)
IF S = 0 THEN
    PRINT "could not connect\n"
    EXIT
ENDIF
SOCKWRITE S, "GET / HTTP/1.0\r\nHost: example.com\r\n\r\n"
IF RESULT < 0 THEN
    PRINT "connection lost\n"
    EXIT
ENDIF
N = 0
10 $LINE = SOCKLINE(S)
IF $LINE <> "" THEN
    N = N + 1
    PRINT N, ": ", $LINE, "\n"
    GOTO 10
ENDIF
SOCKCLOSE S
PRINT N, " header lines\n"
