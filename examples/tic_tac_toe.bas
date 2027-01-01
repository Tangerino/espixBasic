REM Two-player noughts and crosses. Bits 0 to 8 represent squares 1 to 9.
PRINT "Tic-Tac-Toe (noughts and crosses)\n"
PRINT "X goes first. Get three in a row.\n"
CROSSES = 0
NOUGHTS = 0
TURNS = 0
$PLAYER = "X"
GOSUB draw_board

choose_square:
PRINT $PLAYER, " to play. "
INPUT "Square (1-9)? ", $CHOICE
REM Read a single digit exactly, so input such as 2x cannot place a mark.
SQUARE = 0
FOR CELL = 1 TO 9
    $DIGIT = CELL
    IF $CHOICE = $DIGIT THEN
        SQUARE = CELL
        EXITFOR
    ENDIF
NEXT
IF SQUARE = 0 THEN
    PRINT "Enter a digit from 1 to 9.\n"
    GOTO choose_square
ENDIF
IF (CROSSES | NOUGHTS) & (1 << (SQUARE - 1)) THEN
    PRINT "That square is occupied.\n"
    GOTO choose_square
ENDIF

IF $PLAYER = "X" THEN
    SETBIT CROSSES, SQUARE - 1
    MARKS = CROSSES
ELSE
    SETBIT NOUGHTS, SQUARE - 1
    MARKS = NOUGHTS
ENDIF
TURNS = TURNS + 1
GOSUB draw_board

REM 7 selects squares 1,2,3. 73 selects squares 1,4,7.
FOR OFFSET = 0 TO 2
    ROW_MASK = 7 << (3 * OFFSET)
    COL_MASK = 73 << OFFSET
    IF (MARKS & ROW_MASK) = ROW_MASK THEN GOTO winner
    IF (MARKS & COL_MASK) = COL_MASK THEN GOTO winner
NEXT
REM The two diagonals are 1,5,9 and 3,5,7.
IF (MARKS & 0x111) = 0x111 THEN GOTO winner
IF (MARKS & 0x54) = 0x54 THEN GOTO winner
IF TURNS = 9 THEN
    PRINT "It is a draw.\n"
    END
ENDIF
IF $PLAYER = "X" THEN $PLAYER = "O" ELSE $PLAYER = "X"
GOTO choose_square

winner:
PRINT $PLAYER, " wins!\n"
END

draw_board:
PRINT "\n"
FOR CELL = 1 TO 9
    BIT = 1 << (CELL - 1)
    $SYMBOL = CELL
    IF CROSSES & BIT THEN $SYMBOL = "X"
    IF NOUGHTS & BIT THEN $SYMBOL = "O"
    PRINT $SYMBOL
    IF CELL % 3 THEN
        PRINT " | "
    ELSE
        PRINT "\n"
        IF CELL < 9 THEN PRINT "--+---+--\n"
    ENDIF
NEXT
PRINT "\n"
RETURN
