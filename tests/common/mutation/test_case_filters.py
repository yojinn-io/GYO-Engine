"""run_mutations: the filters of a mutant's "cases" are split as doctest's -tc splits them, and each must select
a test case."""
import unittest

import run_mutations


def counter(counts):
    """count(target, filter) from {filter: count}, recording each call."""
    calls = []

    def count(target, case_filter):
        calls.append((target, case_filter))
        return counts[case_filter]
    count.calls = calls
    return count


class CaseFilters(unittest.TestCase):
    def test_split_at_commas(self):
        self.assertEqual(run_mutations.case_filters("a*,b*,c"), ["a*", "b*", "c"])

    def test_escaped_comma_stays_in_its_filter(self):
        self.assertEqual(run_mutations.case_filters(r"x\, y*,z"), [r"x\, y*", "z"])

    def test_escaped_backslash_then_comma_splits(self):
        self.assertEqual(run_mutations.case_filters("x\\\\,z"), ["x\\\\", "z"])

    def test_empty_filters_are_dropped(self):
        self.assertEqual(run_mutations.case_filters(",a,,b,"), ["a", "b"])

    def test_case_count_from_doctest_output(self):
        output = ("[doctest] doctest version is \"2.5.3\"\n"
                  "[doctest] run with \"--help\" for options\n"
                  "[doctest] unskipped test cases passing the current filters: 3\n")
        self.assertEqual(run_mutations.case_count(output), 3)
        self.assertEqual(run_mutations.case_count(output.replace(": 3", ": 0")), 0)
        self.assertIsNone(run_mutations.case_count("not doctest\n"))


class MutantsWithoutCase(unittest.TestCase):
    def test_one_filter_selecting_nothing_is_reported(self):
        mutants = [{"id": "m", "target": "t", "cases": "world: a seat per user*,world: a keyed,world: a Match*"}]
        count = counter({"world: a seat per user*": 1, "world: a keyed": 0, "world: a Match*": 2})
        self.assertEqual(run_mutations.mutants_without_case(mutants, count), {"m": ["world: a keyed"]})
        self.assertEqual([target for target, _ in count.calls], ["t", "t", "t"])

    def test_a_name_with_a_comma_is_two_filters_and_both_reported(self):
        mutants = [{"id": "m", "target": "t", "cases": "client: it connects, then plays"}]
        count = counter({"client: it connects": 0, " then plays": 0})
        self.assertEqual(run_mutations.mutants_without_case(mutants, count),
                         {"m": ["client: it connects", " then plays"]})

    def test_every_filter_selecting_a_case_reports_nothing(self):
        mutants = [{"id": "m", "target": "t", "cases": "a*,b*"}]
        self.assertEqual(run_mutations.mutants_without_case(mutants, counter({"a*": 1, "b*": 4})), {})

    def test_command_mutants_and_mutants_without_cases_are_not_counted(self):
        mutants = [{"id": "c", "target": "t", "cases": "a*", "command": ["{python}", "x.py"]},
                   {"id": "n", "target": "t"},
                   {"id": "e", "target": "t", "cases": ""}]
        count = counter({})
        self.assertEqual(run_mutations.mutants_without_case(mutants, count), {})
        self.assertEqual(count.calls, [])


if __name__ == "__main__":
    unittest.main()
