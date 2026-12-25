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
    return copied(name).translate(DIRECTIONS)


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

    def test_whole_page(self):
        for name in ("lam-alef.pdf", "pieces-and-marks.pdf", "stored-backwards.pdf"):
            self.assertEqual(page(name).get_text(), copied(name), name)

    def test_letter_positions(self):
        for name in ("lam-alef.pdf", "pieces-and-marks.pdf", "search-top-line.pdf"):
            text, (_, places) = page(name).get_text(), page(name).get_text_layout()
            self.assertEqual(len(text), len(places), name)
        text, (_, places) = page("pieces-and-marks.pdf").get_text(), page("pieces-and-marks.pdf").get_text_layout()
        word = [places[text.index("الرسائل") + i] for i in range(7)]
        self.assertEqual([place.x1 for place in word], sorted((place.x1 for place in word), reverse=True))
        latin = [places[text.index("Linux") + i] for i in range(5)]
        self.assertEqual([place.x1 for place in latin], sorted(place.x1 for place in latin))

    def test_english(self):
        self.assertEqual(copied("search-top-line.pdf", rtl=False), "Hello first line\nHello second line")


if __name__ == "__main__":
    unittest.main()
