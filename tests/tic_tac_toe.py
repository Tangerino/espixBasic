"""Play the terminal example and check each board, turn and result."""

from itertools import combinations
from pathlib import Path
import subprocess
import sys


BASIC = Path(sys.argv[1]).resolve()
GAME = Path(__file__).resolve().parents[1] / "examples" / "tic_tac_toe.bas"
SQUARES = tuple(range(1, 10))
DIGITS = tuple(str(square) for square in SQUARES)
LINES = (
    (1, 2, 3), (4, 5, 6), (7, 8, 9),
    (1, 4, 7), (2, 5, 8), (3, 6, 9),
    (1, 5, 9), (3, 5, 7),
)


def board(cells):
    rows = [" | ".join(cells[i:i + 3]) for i in (0, 3, 6)]
    return "\n" + "\n--+---+--\n".join(rows) + "\n\n"


def play(moves, result):
    replies = [str(move) for move in moves]
    cells = list(DIGITS)
    player = "X"
    expected = [board(cells)]
    for reply in replies:
        expected.append(f"{player} to play. Square (1-9)? ")
        if reply not in DIGITS:
            expected.append("Enter a digit from 1 to 9.\n")
        elif reply not in cells:
            expected.append("That square is occupied.\n")
        else:
            cells[int(reply) - 1] = player
            expected.append(board(cells))
            player = "O" if player == "X" else "X"
    expected.append(result + "\n")

    p = subprocess.run([BASIC, GAME], input="\n".join(replies) + "\n",
                       text=True, capture_output=True, timeout=8)
    assert p.returncode == 0 and not p.stderr, (replies, p)
    assert p.stdout.endswith("".join(expected)), (replies, p.stdout, expected)


# Each line is the first completed line in one game for X and one for O.
for a, b, c in LINES:
    spare = [square for square in SQUARES if square not in (a, b, c)]
    play([a, spare[0], b, spare[1], c], "X wins!")
    p, q, r = next(trio for trio in combinations(spare, 3) if trio not in LINES)
    play([p, a, q, b, r, c], "O wins!")

# A full board can end either way. Check the winning line before the draw.
play([1, 2, 3, 5, 4, 6, 8, 7, 9], "It is a draw.")
play([1, 2, 3, 4, 5, 6, 8, 7, 9], "X wins!")

# Neither invalid nor occupied choices consume a turn, including on retries.
play(["", "?", "0", "10", "3x", "2.0", "01", 1, 1, " 4", 4,
      4, 2, 2, 5, 1, 3], "X wins!")
print("Tic-Tac-Toe boards, wins for both players, draw and retries passed")
