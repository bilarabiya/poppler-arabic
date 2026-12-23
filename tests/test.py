import os
import subprocess
import unittest
from pathlib import Path

import gi

gi.require_version("Poppler", "0.18")
from gi.repository import Poppler

SAMPLES = Path(__file__).resolve().parent / "samples"
DIRECTIONS = dict.fromkeys(map(ord, "\u200e\u200f\u202a\u202b\u202c"))


def page(name):
    return Poppler.Document.new_from_file((SAMPLES / name).as_uri(), None).get_page(0)


def count(name, word):
    return len(page(name).find_text(word))


def copied(name, rtl=True):
    p = page(name)
    width, height = p.get_size()
    area = Poppler.Rectangle()
    area.x1, area.y1, area.x2, area.y2 = (width, 0, 0, height) if rtl else (0, 0, width, height)
    return p.get_selected_text(Poppler.SelectionStyle.GLYPH, area)


def extracted(name):
    run = subprocess.run(["pdftotext", "-enc", "UTF-8", SAMPLES / name, "-"], capture_output=True, text=True, check=True)
    return run.stdout.translate(DIRECTIONS)


class Search(unittest.TestCase):
    def test_hamza(self):
        for word in ("ذهب", "أحمد", "إلى", "البيت"):
            self.assertEqual(count("search-hamza.pdf", word), 1, word)

    def test_first_line(self):
        self.assertEqual(count("search-top-line.pdf", "Hello"), 2)

    def test_marks_and_tatweel_are_skipped(self):
        self.assertEqual(count("pieces-and-marks.pdf", "العربية"), 4)
        self.assertEqual(count("pieces-and-marks.pdf", "اللغة"), 1)

    def test_typed_marks_must_match(self):
        self.assertEqual(count("pieces-and-marks.pdf", "كَتَبَ"), 1)
        self.assertEqual(count("pieces-and-marks.pdf", "كُتِبَ"), 0)

    def test_english(self):
        self.assertEqual(count("pieces-and-marks.pdf", "linux"), 1)


class Text(unittest.TestCase):
    def test_ligatures(self):
        self.assertIn("خلال السلام", extracted("lam-alef.pdf"))

    def test_ligatures_stored_backwards(self):
        self.assertIn("على الاسم لا الإسلام في المحتوى التي خلال", extracted("stored-backwards.pdf"))

    def test_copied_text(self):
        text = copied("pieces-and-marks.pdf")
        self.assertEqual(text, text.translate(DIRECTIONS))
        for part in ("اللُّغَةُ الْعَرَبِيَّةُ", "كَتَبَ النَّاسُ بِالْعَرَبِيَّةِ الشِّعْرَ والعلوم والرسائل، وما", "Linux و PDF", "2026."):
            self.assertIn(part, text)

    def test_english(self):
        self.assertEqual(copied("search-top-line.pdf", rtl=False), "Hello first line\nHello second line")


if __name__ == "__main__":
    unittest.main()
