"""Play Hangman through the native file and terminal entry points."""

from pathlib import Path
import re
from string import ascii_lowercase
import subprocess
import sys
import unittest


BASIC = Path(sys.argv.pop(1)).resolve()
GAME = Path(__file__).resolve().parents[1] / 'examples' / 'hangman.bas'


def play(*answers, in_editor=False):
    data = ('\n'.join(answers) + '\n').encode()
    command = [BASIC, GAME]
    if in_editor:
        command = [BASIC]
        data = b'EDIT\n' + GAME.read_bytes() + b'.END\nRUN\n' + data
    result = subprocess.run(command, input=data, capture_output=True, timeout=5)
    if result.returncode or result.stderr:
        raise AssertionError((result.returncode, result.stdout, result.stderr))
    return result.stdout.decode('ascii')


def boards(text):
    return re.findall(r'^Word: ([A-Z_ ]+)\nMisses: ([0-6])/6$', text, re.MULTILINE)


class Hangman(unittest.TestCase):
    def test_each_card_winnable_in_both_cases(self):
        for card, word in [('1', 'LEVEL'), ('2', 'KAYAK'), ('3', 'POPPY')]:
            for choices in (word, word.lower()):
                with self.subTest(card=card, choices=choices):
                    distinct = list(dict.fromkeys(choices))
                    text = play(card, *distinct)
                    self.assertTrue(text.endswith(f'You won! The word was {word}.\n'))
                    self.assertNotIn(word, text[:text.index('Your letter')])
                    self.assertEqual(boards(text)[-1], (' '.join(word), '0'))

    def test_repeated_hits_and_misses(self):
        text = play('1', 'e', 'E', 'z', 'Z', 'l', 'v')
        self.assertEqual(text.count('Already guessed.'), 2)
        self.assertEqual(boards(text), [
            ('_ _ _ _ _', '0'), ('_ E _ E _', '0'), ('_ E _ E _', '1'),
            ('L E _ E L', '1'), ('L E V E L', '1'),
        ])
        self.assertIn('Wrong letters: z\n', text)
        self.assertTrue(text.endswith('You won! The word was LEVEL.\n'))

    def test_entire_alphabet_is_case_insensitive(self):
        for letter in ascii_lowercase:
            with self.subTest(letter=letter):
                text = play('1', letter, letter.upper(), '0')
                self.assertEqual(text.count('Already guessed.'), 1)
                self.assertEqual(boards(text)[-1][1], '0' if letter in 'level' else '1')

    def test_invalid_input_spends_no_guess(self):
        invalid = ['', '5', 'AB', 'a ', ' R', '?', '@', '[', 'Ze', 'á', 'ß']
        text = play('10', '3', *invalid, 'p', 'o', 'y')
        self.assertIn('Choose 1, 2 or 3.', text)
        self.assertEqual(text.count('Enter one letter from A to Z.'), len(invalid))
        self.assertEqual(boards(text), [
            ('_ _ _ _ _', '0'), ('P _ P P _', '0'), ('P O P P _', '0'), ('P O P P Y', '0'),
        ])
        self.assertTrue(text.endswith('You won! The word was POPPY.\n'))

    def test_six_distinct_misses(self):
        text = play('2', 'k', 'z', 'b', 'c', 'd', 'e', 'f')
        expected = [('_ _ _ _ _', '0')] + [('K _ _ _ K', str(i)) for i in range(7)]
        self.assertEqual(boards(text), expected)
        self.assertIn('Wrong letters: z b c d e f\n', text)
        self.assertIn('|   O\n|  /|\\\n|  / \\\n', text)
        self.assertTrue(text.endswith('Out of guesses! The word was KAYAK.\n'))
        self.assertNotIn('You won!', text)

    def test_quit_or_run_in_editor(self):
        self.assertNotIn('Word:', play('0'))
        self.assertTrue(play('1', '0').endswith('Game ended.\n'))
        self.assertEqual(play('2', 'y', 'K', 'a', in_editor=True), play('2', 'y', 'K', 'a'))


if __name__ == '__main__':
    unittest.main()
