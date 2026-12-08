"""find_replace.apply: a mutant's find and replace are written with LF line breaks; a file checked out with
CRLF line breaks (git core.autocrlf on Windows) must give the same occurrences and keep its own line breaks."""
import unittest

import find_replace


class FindReplace(unittest.TestCase):
    def test_multi_line_find_on_a_crlf_file_is_found_once(self):
        count, _ = find_replace.apply(b"one\r\ntwo\r\nthree\r\n", "one\ntwo\n", "one\n")
        self.assertEqual(count, 1)

    def test_replacement_in_a_crlf_file_is_crlf_and_the_rest_is_untouched(self):
        _, mutated = find_replace.apply(b"head\r\none\r\ntwo\r\ntail\r\n", "one\ntwo\n", "uno\ndos\n")
        self.assertEqual(mutated, b"head\r\nuno\r\ndos\r\ntail\r\n")

    def test_lf_file_is_matched_as_written(self):
        count, mutated = find_replace.apply(b"a\nb\nc\n", "a\nb\n", "x\n")
        self.assertEqual((count, mutated), (1, b"x\nc\n"))

    def test_mixed_file_is_matched_as_written(self):
        # git leaves a blob with any CR as it is, so a mixed checkout is the blob itself: no translation.
        original = b"crlf\r\nlf\nlast\n"
        count, mutated = find_replace.apply(original, "lf\nlast\n", "gone\n")
        self.assertEqual((count, mutated), (1, b"crlf\r\ngone\n"))

    def test_single_line_find_on_a_crlf_file(self):
        count, mutated = find_replace.apply(b"a = 1;\r\nb = 2;\r\n", "b = 2;", "b = 3;")
        self.assertEqual((count, mutated), (1, b"a = 1;\r\nb = 3;\r\n"))

    def test_lf_find_does_not_match_inside_a_crlf_line_break_twice(self):
        # Every occurrence in the CRLF file is one occurrence in its LF form, no more.
        count, _ = find_replace.apply(b"x\r\nx\r\n", "x\n", "y\n")
        self.assertEqual(count, 2)

    def test_non_ascii_text(self):
        count, mutated = find_replace.apply("前\r\n後\r\n".encode("utf-8"), "前\n後\n", "後\n")
        self.assertEqual((count, mutated), (1, "後\r\n".encode("utf-8")))


if __name__ == "__main__":
    unittest.main()
