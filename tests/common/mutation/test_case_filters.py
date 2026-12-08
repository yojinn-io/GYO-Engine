"""run_mutations: the filters of a mutant's "cases" are split as doctest's -tc splits them, and each must select
a test case."""
import unittest

import run_mutations


class CaseFilters(unittest.TestCase):
    def test_split_at_commas(self):
        self.assertEqual(run_mutations.case_filters("a*,b*,c"), ["a*", "b*", "c"])

    def test_escaped_comma_stays_in_its_filter(self):
        self.assertEqual(run_mutations.case_filters(r"x\, y*,z"), [r"x\, y*", "z"])

    def test_escaped_backslash_then_comma_splits(self):
        self.assertEqual(run_mutations.case_filters("x\\\\,z"), ["x\\\\", "z"])

    def test_empty_filters_are_dropped(self):
        self.assertEqual(run_mutations.case_filters(",a,,b,"), ["a", "b"])

    def test_one_filter_selecting_nothing_is_unmatched(self):
        counts = {"world: a seat per user*": 1, "world: a keyed": 0, "world: a Match*": 2}
        self.assertEqual(run_mutations.unmatched_filters("world: a seat per user*,world: a keyed,world: a Match*",
                                                         counts.__getitem__), ["world: a keyed"])

    def test_a_name_with_a_comma_is_two_filters_and_both_unmatched(self):
        counts = {"client: it connects": 0, " then plays": 0}
        self.assertEqual(run_mutations.unmatched_filters("client: it connects, then plays", counts.__getitem__),
                         ["client: it connects", " then plays"])

    def test_case_count_from_doctest_output(self):
        output = ("[doctest] doctest version is \"2.5.3\"\n"
                  "[doctest] run with \"--help\" for options\n"
                  "[doctest] unskipped test cases passing the current filters: 3\n")
        self.assertEqual(run_mutations.case_count(output), 3)
        self.assertEqual(run_mutations.case_count(output.replace(": 3", ": 0")), 0)
        self.assertIsNone(run_mutations.case_count("not doctest\n"))


if __name__ == "__main__":
    unittest.main()
