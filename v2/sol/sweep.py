#!/usr/bin/env python3
"""Reproduce the named parameter screens in the report, at most one worker each."""
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parent
TABLE = [1, 1, 9, 2, 7, 3, 3, 4, 0, 4, 1, 1, 0, 0, 0, 24]
SIMPLER = [-3, 8, 12, 70, 25, 0, 0, 1, 3, 3, 4, 0, 24, 13, 15, 1, 8]


def table_cases(settings):
    for field, values in settings:
        for val in values:
            candidate = TABLE.copy()
            candidate[field] = val
            yield "table", candidate


def combinations():
    for high in (3, 4, 5, 6):
        for pair_min in (0, 1, 2, 3):
            candidate = TABLE.copy()
            candidate[4] = high
            candidate[7] = pair_min
            yield "table", candidate


def combination_features():
    for field, values in [
        (1, [0, 2]), (2, [4, 6, 7, 13]), (3, [1, 3]),
        (5, [2, 4, 5]), (6, [1, 2, 4, 5]),
        (8, [-1, 1, 2]), (9, [0, 8]), (10, [0, 2, 3]), (11, [0]),
        (13, [1, 2, 4, 5]), (14, [-2, -4, -6]), (15, [12, 48]),
    ]:
        for val in values:
            candidate = TABLE.copy()
            candidate[4] = 4
            candidate[7] = 0
            candidate[field] = val
            yield "table", candidate


def late_cases():
    baseline = TABLE.copy()
    baseline[2], baseline[4], baseline[7] = 13, 4, 0
    yield "table", baseline
    yield "plain", SIMPLER
    for field, values in [
        (0, [0, -1, -5, -7, -10]), (1, [4, 12, 18]), (2, [4, 8, 16, 30]),
        (3, [0, 40, 100]), (4, [0, 15, 40]), (5, [6, 12, 24]), (6, [-2, -1, 1, 2]),
        (7, [0, 2, 3]), (8, [2, 4]), (9, [1, 2, 4]), (14, [1, 2, 4, 8, 10, 13, 14]),
        (15, [0, 2]), (16, [0, 4, 12, 40]),
    ]:
        for val in values:
            candidate = SIMPLER.copy()
            candidate[field] = val
            yield "plain", candidate


def refine_cases(family):
    baseline = SIMPLER.copy()
    baseline[6] = 2
    baseline.extend([0, 0, 12, -1, 1, 0, 1])
    yield "plain", baseline
    if family == "refine-late":
        for penalty, bias, source, pair in (
            (16, 2, 1, 25), (24, 2, 1, 25), (30, 2, 1, 25),
            (36, 2, 1, 25), (50, 2, 1, 25), (30, 1, 1, 25),
            (30, 3, 1, 25), (30, 4, 1, 25), (30, 5, 1, 25),
            (12, 3, 1, 25), (12, 4, 1, 25), (12, 5, 1, 25),
            (30, 2, 1, 0), (30, 2, 1, 15), (30, 2, 1, 35),
            (30, 2, 3, 15), (30, 2, 4, 25), (30, 2, 4, 15),
            (30, 2, 5, 25), (30, 0, 0, 25), (30, 2, 0, 25),
            (30, 3, 4, 15), (30, 4, 4, 15), (30, 3, 3, 15),
        ):
            candidate = baseline.copy()
            candidate[2], candidate[6], candidate[7], candidate[4] = penalty, bias, source, pair
            yield "plain", candidate
    else:
        for field, values in [
            (10, [3, 5, 6]), (11, [1, 2, 3]), (8, [2, 4]), (9, [1, 2, 4]),
            (12, [12, 36, 48]), (13, [4, 7, 9]), (17, [1, 2]),
            (18, [1, 2, 3, 4, 5, 6, 7, 8]), (19, [3, 5, 8]),
            (20, [1, 6, 8]), (21, [0]), (22, [1, 2, 3, 4, 5]), (23, [2, 3]),
        ]:
            for val in values:
                candidate = baseline.copy()
                candidate[field] = val
                yield "plain", candidate


def run(cases, pairs, first, purpose):
    for name, fields in cases:
        subprocess.run(
            [sys.executable, str(HERE / "run.py"), purpose, name, str(pairs),
             str(first), *map(str, fields)], check=True,
        )


def main():
    name = sys.argv[1]
    if name == "cutoffs":
        cases = table_cases([
            (1, [-1, 0, 2, 3]), (2, [5, 7, 13]), (3, [0, 1, 3, 4]),
            (4, [4, 5, 6, 8, 9, 10, 12]),
        ])
    elif name == "features":
        cases = table_cases([
            (5, [1, 2, 4, 5]), (6, [0, 2, 4, 5]), (7, [0, 2, 6, 13]),
            (8, [-3, -1, 1, 2]), (9, [0, 8, 12]), (10, [0, 2]),
            (11, [0]), (12, [1, 2, 3, 4, 5, 8, 14]), (13, [1, 2, 3, 4, 5]),
            (14, [-2, -4, -6, -10]),
        ])
    elif name == "combine":
        run(combinations(), 7500, 1100120000, name)
        return
    elif name == "combined-features":
        run(combination_features(), 7500, 1100120000, name)
        return
    elif name == "late":
        run(late_cases(), 6500, 1100180000, name)
        return
    elif name in ("refine-late", "refine-early"):
        run(refine_cases(name), 8500, 1100200000, name)
        return
    else:
        raise ValueError(name)
    run(cases, 6000, 1100100000, name)


if __name__ == "__main__":
    main()
