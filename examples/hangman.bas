REM Hangman: three five-letter word cards for a 40-column terminal.
PRINT "HANGMAN\nGuess one letter at a time.\n"
PRINT "Six different misses end the round.\n"
PRINT "\n1  Workbench\n2  On the water\n3  In the garden\n"

choose_card:
INPUT "Pick a card (1-3, 0 to quit): ", $card
IF $card = "0" THEN GOTO leave_game
IF $card = "1" THEN
    $first = "L"
    $second_letter = "E"
    $third = "V"
    $fourth = "E"
    $fifth = "L"
ELSEIF $card = "2" THEN
    $first = "K"
    $second_letter = "A"
    $third = "Y"
    $fourth = "A"
    $fifth = "K"
ELSEIF $card = "3" THEN
    $first = "P"
    $second_letter = "O"
    $third = "P"
    $fourth = "P"
    $fifth = "Y"
ELSE
    PRINT "Choose 1, 2 or 3.\n"
    GOTO choose_card
ENDIF
guessed = 0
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
GOSUB letter_key
IF key < 0 THEN
    PRINT "Enter one letter from A to Z.\n"
    GOTO read_guess
ENDIF
IF guessed & (1 << key) THEN
    PRINT "Already guessed. Try a new letter.\n"
    GOTO read_guess
ENDIF
SETBIT guessed, key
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
PRINT " The word was ", $first, $second_letter, $third, $fourth, $fifth, ".\n"
END

leave_game:
PRINT "Game ended.\n"
END

build_pattern:
REM One bit per letter. All positions share it, including repeated letters.
hidden = 0
$pattern = ""
FOR pos = 1 TO 5
    IF pos = 1 THEN $letter = $first
    IF pos = 2 THEN $letter = $second_letter
    IF pos = 3 THEN $letter = $third
    IF pos = 4 THEN $letter = $fourth
    IF pos = 5 THEN $letter = $fifth
    GOSUB letter_key
    IF pos > 1 THEN $pattern = $pattern, " "
    IF guessed & (1 << key) THEN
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

letter_key:
REM Match the whole reply. Both cases map to the same bit.
key = -1
IF $letter = "A" OR $letter = "a" THEN key = 0
IF $letter = "B" OR $letter = "b" THEN key = 1
IF $letter = "C" OR $letter = "c" THEN key = 2
IF $letter = "D" OR $letter = "d" THEN key = 3
IF $letter = "E" OR $letter = "e" THEN key = 4
IF $letter = "F" OR $letter = "f" THEN key = 5
IF $letter = "G" OR $letter = "g" THEN key = 6
IF $letter = "H" OR $letter = "h" THEN key = 7
IF $letter = "I" OR $letter = "i" THEN key = 8
IF $letter = "J" OR $letter = "j" THEN key = 9
IF $letter = "K" OR $letter = "k" THEN key = 10
IF $letter = "L" OR $letter = "l" THEN key = 11
IF $letter = "M" OR $letter = "m" THEN key = 12
IF $letter = "N" OR $letter = "n" THEN key = 13
IF $letter = "O" OR $letter = "o" THEN key = 14
IF $letter = "P" OR $letter = "p" THEN key = 15
IF $letter = "Q" OR $letter = "q" THEN key = 16
IF $letter = "R" OR $letter = "r" THEN key = 17
IF $letter = "S" OR $letter = "s" THEN key = 18
IF $letter = "T" OR $letter = "t" THEN key = 19
IF $letter = "U" OR $letter = "u" THEN key = 20
IF $letter = "V" OR $letter = "v" THEN key = 21
IF $letter = "W" OR $letter = "w" THEN key = 22
IF $letter = "X" OR $letter = "x" THEN key = 23
IF $letter = "Y" OR $letter = "y" THEN key = 24
IF $letter = "Z" OR $letter = "z" THEN key = 25
RETURN
