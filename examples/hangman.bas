REM Hangman: three five-letter word cards for a 40-column terminal.
PRINT "HANGMAN\nGuess one letter at a time.\n"
PRINT "Six different misses end the round.\n"
PRINT "\n1  Workbench\n2  On the water\n3  In the garden\n"

choose_card:
INPUT "Pick a card (1-3, 0 to quit): ", $card
IF $card = "0" THEN GOTO leave_game
IF $card = "1" THEN
    $word = "LEVEL"
ELSEIF $card = "2" THEN
    $word = "KAYAK"
ELSEIF $card = "3" THEN
    $word = "POPPY"
ELSE
    PRINT "Choose 1, 2 or 3.\n"
    GOTO choose_card
ENDIF
$guessed = ""
guess_count = 0
misses = 0
$wrong = ""
GOSUB build_pattern

play_round:
GOSUB draw_frame
PRINT "Word: ", $pattern, "\nMisses: ", misses, "/6\n"
IF $wrong <> "" THEN PRINT "Wrong letters: ", $wrong, "\n"
IF hidden = 0 THEN GOTO won
IF misses = 6 THEN GOTO lost

read_guess:
INPUT "Your letter (0 to quit): ", $reply
IF $reply = "0" THEN GOTO leave_game
$letter = $reply
UCASE $letter
MID $initial, $letter, 1, 1
IF $letter <> $initial OR $letter < "A" OR $letter > "Z" THEN
    PRINT "Enter one letter from A to Z.\n"
    GOTO read_guess
ENDIF
GOSUB check_guessed
IF known THEN
    PRINT "Already guessed. Try a new letter.\n"
    GOTO read_guess
ENDIF
$guessed = $guessed + $letter
guess_count = guess_count + 1
before = hidden
GOSUB build_pattern
IF before = hidden THEN
    misses = misses + 1
    IF $wrong <> "" THEN $wrong = $wrong, " "
    $wrong = $wrong, $reply
ENDIF
GOTO play_round

won:
PRINT "You won!"
GOTO reveal
lost:
PRINT "Out of guesses!"
reveal:
PRINT " The word was ", $word, ".\n"
END

leave_game:
PRINT "Game ended.\n"
END

build_pattern:
REM A single guess reveals every occurrence of its letter.
hidden = 0
$pattern = ""
FOR pos = 1 TO 5
    MID $letter, $word, pos, 1
    GOSUB check_guessed
    IF pos > 1 THEN $pattern = $pattern, " "
    IF known THEN
        $pattern = $pattern, $letter
    ELSE
        $pattern = $pattern, "_"
        hidden = hidden + 1
    ENDIF
NEXT
RETURN

draw_frame:
$head = " "
$body = "   "
$legs = "   "
IF misses >= 1 THEN $head = "O"
IF misses >= 2 THEN $body = " | "
IF misses >= 3 THEN $body = "/| "
IF misses >= 4 THEN $body = "/|\\"
IF misses >= 5 THEN $legs = "/  "
IF misses >= 6 THEN $legs = "/ \\"
PRINT "\n+---+\n|   |\n|   ", $head, "\n|  ", $body, "\n|  ", $legs, "\n+------\n"
RETURN

check_guessed:
known = 0
FOR i = 1 TO guess_count
    MID $previous, $guessed, i, 1
    IF $letter = $previous THEN
        known = 1
        EXITFOR
    ENDIF
NEXT
RETURN
