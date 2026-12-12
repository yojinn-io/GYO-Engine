#!/usr/bin/env python3
"""Runs schema_cases.json's arguments through a JSON Schema validator (draft 2020-12 and draft-07).

The shell's own tests (ShellTests.cpp, [sh-schema-cases]) check that InputSchema writes this schema and that a call
takes exactly the cases marked "fits". This script checks the other side: that a JSON Schema validator takes the same
cases, so the schema says what the call does (shell.zh-Hant.md SH-2). It needs the jsonschema package, which CI does
not have: run it by hand, and keep its output as evidence.

    python3 tests/common/shell/check_schema_cases.py

Exit status: 0 every case agrees, 1 some case does not, 2 jsonschema is not installed.
"""

import importlib.metadata
import json
import pathlib
import sys


def main() -> int:
    try:
        import jsonschema
    except ImportError:
        print("jsonschema is not installed", file=sys.stderr)
        return 2
    cases_file = pathlib.Path(__file__).with_name("schema_cases.json")
    data = json.loads(cases_file.read_text(encoding="utf-8"))
    schema = data["schema"]
    validators = {
        "draft 2020-12": jsonschema.Draft202012Validator,
        "draft-07": jsonschema.Draft7Validator,
    }
    disagreements = 0
    for name, validator_class in validators.items():
        validator_class.check_schema(schema)
        validator = validator_class(schema)
        for case in data["cases"]:
            fits = validator.is_valid(case["arguments"])
            if fits != case["fits"]:
                disagreements += 1
                print(f"{name}: {json.dumps(case['arguments'], ensure_ascii=False)}: "
                      f"the validator says {fits}, the call {case['fits']}")
        print(f"{name}: {len(data['cases'])} cases checked (jsonschema {importlib.metadata.version('jsonschema')})")
    return 1 if disagreements else 0


if __name__ == "__main__":
    sys.exit(main())
