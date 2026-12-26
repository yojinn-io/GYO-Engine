"""find_replace.mutate: a mutant's find and replace are written with LF line breaks; a file checked out with
CRLF line breaks (git core.autocrlf on Windows) must give the same occurrences and keep its own line breaks."""
import unittest

import find_replace


class FindReplace(unittest.TestCase):
    def assertStale(self, original, find, count):
        with self.assertRaises(find_replace.Stale) as raised:
            find_replace.mutate(original, find, "")
        self.assertEqual(raised.exception.count, count)

    def test_multi_line_find_on_a_crlf_file_is_found_once(self):
        self.assertEqual(find_replace.mutate(b"one\r\ntwo\r\nthree\r\n", "one\ntwo\n", "one\n"), b"one\r\nthree\r\n")

    def test_replacement_in_a_crlf_file_is_crlf_and_the_rest_is_untouched(self):
        mutated = find_replace.mutate(b"head\r\none\r\ntwo\r\ntail\r\n", "one\ntwo\n", "uno\ndos\n")
        self.assertEqual(mutated, b"head\r\nuno\r\ndos\r\ntail\r\n")

    def test_lf_file_is_matched_as_written(self):
        self.assertEqual(find_replace.mutate(b"a\nb\nc\n", "a\nb\n", "x\n"), b"x\nc\n")

    def test_mixed_file_is_matched_as_written(self):
        # git leaves a blob with any CR as it is, so a mixed checkout is the blob itself: no translation.
        self.assertEqual(find_replace.mutate(b"crlf\r\nlf\nlast\n", "lf\nlast\n", "gone\n"), b"crlf\r\ngone\n")

    def test_lone_cr_file_is_matched_as_written(self):
        self.assertEqual(find_replace.mutate(b"a\rb\rc", "b\rc", "x"), b"a\rx")

    def test_single_line_find_on_a_crlf_file(self):
        self.assertEqual(find_replace.mutate(b"a = 1;\r\nb = 2;\r\n", "b = 2;", "b = 3;"), b"a = 1;\r\nb = 3;\r\n")

    def test_find_written_with_crlf_on_a_crlf_file(self):
        self.assertEqual(find_replace.mutate(b"one\r\ntwo\r\n", "one\r\ntwo\r\n", "x\r\n"), b"x\r\n")

    def test_not_found_is_stale(self):
        self.assertStale(b"one\ntwo\n", "three\n", 0)
        self.assertStale(b"one\r\ntwo\r\n", "one\nthree\n", 0)

    def test_found_twice_on_a_crlf_file_is_stale(self):
        # Each occurrence in the CRLF file is one occurrence of the LF text, so the count is the blob's count.
        self.assertStale(b"x\r\nx\r\n", "x\n", 2)

    def test_non_ascii_text(self):
        self.assertEqual(find_replace.mutate("前\r\n後\r\n".encode("utf-8"), "前\n後\n", "後\n"), "後\r\n".encode("utf-8"))


if __name__ == "__main__":
    unittest.main()
