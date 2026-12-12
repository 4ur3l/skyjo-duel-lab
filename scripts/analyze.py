#!/usr/bin/env python3
"""Statistical analyzer for seat-swapped Skyjo v3 match logs.

Computes paired win_share, 95% paired CI, completed_share, and optional
paired-difference gain & 95% CI against a matched-seed control file.
Strictly validates seat-pair integrity, seed continuity, outcome taxonomy,
round counts, and terminal vs. stall score invariants.
"""

import argparse
import csv
import gzip
import math
import statistics
import sys
import tempfile
from collections import Counter
from pathlib import Path

CREDIT = {
    "win": 1.0,
    "tie": 0.5,
    "loss": 0.0,
    "stalled_round": 0.0,
    "stalled_match": 0.0,
}

REQUIRED_COLUMNS = (
    "hero",
    "rival",
    "seed",
    "seat",
    "outcome",
    "own_total",
    "other_total",
    "rounds",
)


def parse_int(value: str, field: str, path: Path) -> int:
    try:
        return int(value)
    except (TypeError, ValueError) as exc:
        raise ValueError(f"{path}: invalid integer for {field}: {value!r}") from exc


def read(path: Path, reverse: bool = False):
    opener = gzip.open if path.suffix == ".gz" else open
    outcomes: Counter[str] = Counter()
    blocks: list[float] = []
    start = 0
    first_hero = ""
    first_rival = ""

    with opener(path, "rt", encoding="utf-8", newline="") as stream:
        rows = csv.DictReader(stream)
        if rows.fieldnames is None or any(col not in rows.fieldnames for col in REQUIRED_COLUMNS):
            raise ValueError(f"{path}: missing required columns {REQUIRED_COLUMNS}")

        for left in rows:
            right = next(rows, None)
            if right is None or left["seat"] != "0" or right["seat"] != "1":
                raise ValueError(f"{path}: incomplete or out-of-order seat pair")

            hero = left["hero"]
            rival = left["rival"]
            seed = parse_int(left["seed"], "seed", path)
            right_seed = parse_int(right["seed"], "seed", path)

            if not blocks:
                start, first_hero, first_rival = seed, hero, rival
            elif seed != start + len(blocks) or hero != first_hero or rival != first_rival:
                raise ValueError(f"{path}: mixed or discontinuous seed blocks at seed {seed}")

            if (right["hero"], right["rival"], right_seed) != (hero, rival, seed):
                raise ValueError(f"{path}: mismatched seat pair at seed {seed}")

            grades: list[float] = []
            for row in (left, right):
                result = row["outcome"]
                if result not in CREDIT:
                    raise ValueError(f"{path}: unknown outcome {result!r} at seed {seed}")

                ours = parse_int(row["own_total"], "own_total", path)
                theirs = parse_int(row["other_total"], "other_total", path)
                rounds = parse_int(row["rounds"], "rounds", path)
                if rounds < 1:
                    raise ValueError(f"{path}: invalid rounds={rounds} (must be >= 1) at seed {seed}")

                if result in ("win", "tie", "loss"):
                    expected = "win" if ours < theirs else "loss" if ours > theirs else "tie"
                    if max(ours, theirs) < 100 or result != expected:
                        raise ValueError(
                            f"{path}: inconsistent terminal result {result!r} "
                            f"(own={ours}, other={theirs}) at seed {seed}"
                        )
                else:
                    # stalled_round or stalled_match: neither player may have reached 100.
                    if max(ours, theirs) >= 100:
                        raise ValueError(
                            f"{path}: stalled row {result!r} has terminal score "
                            f"(own={ours}, other={theirs}) at seed {seed}"
                        )

                if reverse:
                    result = {"win": "loss", "loss": "win"}.get(result, result)

                outcomes[result] += 1
                grades.append(CREDIT[result])

            blocks.append(sum(grades) / 2.0)

    if len(blocks) < 2:
        raise ValueError(f"{path}: need at least 2 paired seeds, got {len(blocks)}")

    if reverse:
        first_hero, first_rival = first_rival, first_hero

    return first_hero, first_rival, start, outcomes, blocks


def interval(blocks: list[float]) -> tuple[float, float, float, float]:
    mean = statistics.mean(blocks)
    se = statistics.stdev(blocks) / math.sqrt(len(blocks))
    half = 1.96 * se
    return mean, mean - half, mean + half, se


def summarize(path: Path, control=None, reverse: bool = False) -> dict[str, object]:
    hero, rival, start, counts, blocks = read(path, reverse)
    n = 2 * len(blocks)
    stalls = counts["stalled_round"] + counts["stalled_match"]
    completed = n - stalls
    win_share, lower, upper, se = interval(blocks)

    data: dict[str, object] = {
        "file": path.name,
        "hero": hero,
        "rival": rival,
        "first_seed": start,
        "pairs": len(blocks),
        "matches": n,
        "wins": counts["win"],
        "ties": counts["tie"],
        "losses": counts["loss"],
        "stalled_round": counts["stalled_round"],
        "stalled_match": counts["stalled_match"],
        "win_share": win_share,
        "se": se,
        "lower95": lower,
        "upper95": upper,
        "strict_win_rate": counts["win"] / n,
        "completed_share": (counts["win"] + 0.5 * counts["tie"]) / completed if completed > 0 else "",
        "upper_if_all_stalls_win": win_share + stalls / n,
        "paired_gain": "",
        "gain_se": "",
        "gain_lower95": "",
        "gain_upper95": "",
    }

    if control is not None:
        _, other_rival, other_start, _, other_blocks = control
        if (rival, start, len(blocks)) == (other_rival, other_start, len(other_blocks)):
            diffs = [a - b for a, b in zip(blocks, other_blocks)]
            delta, lo, hi, gse = interval(diffs)
            data.update(
                paired_gain=delta,
                gain_se=gse,
                gain_lower95=lo,
                gain_upper95=hi,
            )

    return data


def run_self_test() -> None:
    def write_csv(directory: Path, name: str, rows: list[list[object]]) -> Path:
        p = directory / name
        with p.open("w", encoding="utf-8", newline="") as f:
            w = csv.writer(f)
            w.writerow(REQUIRED_COLUMNS)
            w.writerows(rows)
        return p

    with tempfile.TemporaryDirectory() as tmp:
        d = Path(tmp)

        # 1. Valid dataset + control with paired gain and a valid stall row.
        ctrl = write_csv(
            d,
            "ctrl.csv",
            [
                ["v1", "patient", 100, 0, "win", 80, 105, 5],
                ["v1", "patient", 100, 1, "loss", 110, 90, 6],
                ["v1", "patient", 101, 0, "stalled_round", 40, 50, 3],
                ["v1", "patient", 101, 1, "tie", 102, 102, 4],
            ],
        )
        hero = write_csv(
            d,
            "hero.csv",
            [
                ["v3-meta", "patient", 100, 0, "win", 70, 104, 4],
                ["v3-meta", "patient", 100, 1, "win", 85, 101, 5],
                ["v3-meta", "patient", 101, 0, "win", 75, 112, 5],
                ["v3-meta", "patient", 101, 1, "loss", 108, 92, 6],
            ],
        )
        c_data = read(ctrl)
        s_ctrl = summarize(ctrl)
        s_hero = summarize(hero, control=c_data)

        # Control: pair 100 = 0.5, pair 101 = (0 + 0.5)/2 = 0.25 -> win_share = 0.375
        # Completed in control: 1 win, 1 tie, 1 loss (3 completed) -> completed_share = 1.5 / 3 = 0.5
        assert math.isclose(float(s_ctrl["win_share"]), 0.375, abs_tol=1e-12)
        assert math.isclose(float(s_ctrl["completed_share"]), 0.5, abs_tol=1e-12)
        assert s_ctrl["stalled_round"] == 1

        # Hero: pair 100 = 1.0, pair 101 = 0.5 -> win_share = 0.75; gain vs ctrl = +0.375
        assert math.isclose(float(s_hero["win_share"]), 0.75, abs_tol=1e-12)
        assert math.isclose(float(s_hero["paired_gain"]), 0.375, abs_tol=1e-12)

        # Reverse mode swaps wins/losses and keeps stall at 0 credit.
        s_rev = summarize(ctrl, reverse=True)
        assert s_rev["hero"] == "patient" and s_rev["rival"] == "v1"
        assert math.isclose(float(s_rev["win_share"]), 0.375, abs_tol=1e-12)

        # 2. Reject unknown outcome.
        bad_outcome = write_csv(
            d,
            "bad_outcome.csv",
            [
                ["a", "b", 1, 0, "bogus", 50, 105, 4],
                ["a", "b", 1, 1, "win", 50, 105, 4],
                ["a", "b", 2, 0, "win", 50, 105, 4],
                ["a", "b", 2, 1, "win", 50, 105, 4],
            ],
        )
        try:
            read(bad_outcome)
            raise AssertionError("expected ValueError for unknown outcome")
        except ValueError as err:
            assert "unknown outcome" in str(err)

        # 3. Reject stalled row with max(ours, theirs) >= 100.
        bad_stall = write_csv(
            d,
            "bad_stall.csv",
            [
                ["a", "b", 1, 0, "stalled_round", 100, 80, 4],
                ["a", "b", 1, 1, "win", 50, 105, 4],
                ["a", "b", 2, 0, "win", 50, 105, 4],
                ["a", "b", 2, 1, "win", 50, 105, 4],
            ],
        )
        try:
            read(bad_stall)
            raise AssertionError("expected ValueError for stalled row with score >= 100")
        except ValueError as err:
            assert "stalled row" in str(err)

        # 4. Reject invalid rounds (< 1).
        bad_rounds = write_csv(
            d,
            "bad_rounds.csv",
            [
                ["a", "b", 1, 0, "win", 50, 105, 0],
                ["a", "b", 1, 1, "win", 50, 105, 4],
                ["a", "b", 2, 0, "win", 50, 105, 4],
                ["a", "b", 2, 1, "win", 50, 105, 4],
            ],
        )
        try:
            read(bad_rounds)
            raise AssertionError("expected ValueError for rounds < 1")
        except ValueError as err:
            assert "invalid rounds" in str(err)

        # 5. Reject terminal row with max(ours, theirs) < 100.
        bad_term = write_csv(
            d,
            "bad_term.csv",
            [
                ["a", "b", 1, 0, "win", 50, 99, 4],
                ["a", "b", 1, 1, "win", 50, 105, 4],
                ["a", "b", 2, 0, "win", 50, 105, 4],
                ["a", "b", 2, 1, "win", 50, 105, 4],
            ],
        )
        try:
            read(bad_term)
            raise AssertionError("expected ValueError for terminal row with max < 100")
        except ValueError as err:
            assert "inconsistent terminal result" in str(err)

    print("analyze.py self-test: all checks passed.")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--control", type=Path, help="Matched-seed control CSV(.gz) for paired diff")
    parser.add_argument(
        "--reverse",
        action="store_true",
        help="Score the rival perspective, retaining 0 credit for stalls",
    )
    parser.add_argument(
        "--self-test",
        action="store_true",
        help="Run built-in statistical and invariant self-tests",
    )
    parser.add_argument("files", nargs="*", type=Path)
    args = parser.parse_args()

    if args.self_test:
        run_self_test()
        return 0

    if not args.files:
        parser.error("provide at least one match log file or --self-test")

    control = read(args.control, args.reverse) if args.control else None
    out = [summarize(path, control, args.reverse) for path in args.files]
    writer = csv.DictWriter(sys.stdout, fieldnames=list(out[0].keys()))
    writer.writeheader()
    writer.writerows(out)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
