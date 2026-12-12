"""Summarize seat-swapped matches; optional paired comparison on identical seeds."""
import argparse
import csv
import gzip
import math
import statistics
import sys
from collections import Counter
from pathlib import Path

CREDIT = {"win": 1, "tie": .5, "loss": 0, "stalled_round": 0, "stalled_match": 0}


def read(path, reverse=False):
    opener = gzip.open if path.suffix == ".gz" else open
    outcomes = Counter()
    blocks = []
    with opener(path, "rt") as stream:
        rows = csv.DictReader(stream)
        for left in rows:
            right = next(rows, None)
            if right is None or left["seat"] != "0" or right["seat"] != "1":
                raise ValueError(f"{path}: incomplete seat pair")
            hero, rival, seed = left["hero"], left["rival"], int(left["seed"])
            if blocks and (seed != start + len(blocks) or hero != first_hero or rival != first_rival):
                raise ValueError(f"{path}: mixed or discontinuous seed blocks")
            if not blocks:
                start, first_hero, first_rival = seed, hero, rival
            if (right["hero"], right["rival"], int(right["seed"])) != (hero, rival, seed):
                raise ValueError(f"{path}: mismatched pair")
            grades = []
            for row in (left, right):
                result = row["outcome"]
                if result not in CREDIT:
                    raise ValueError(f"{path}: unknown outcome {result!r}")
                ours, theirs = int(row["own_total"]), int(row["other_total"])
                rounds = int(row["rounds"])
                if result in ("win", "tie", "loss"):
                    expected = "win" if ours < theirs else "loss" if ours > theirs else "tie"
                    if max(ours, theirs) < 100 or result != expected:
                        raise ValueError(f"{path}: inconsistent terminal result")
                else:
                    if max(ours, theirs) >= 100 or rounds < 1:
                        raise ValueError(f"{path}: inconsistent stalled result")
                if reverse:
                    result = {"win": "loss", "loss": "win"}.get(result, result)
                outcomes[result] += 1
                grades.append(CREDIT[result])
            blocks.append(sum(grades) / 2)
    if len(blocks) < 2:
        raise ValueError(f"{path}: need multiple paired seeds")
    if reverse:
        first_hero, first_rival = first_rival, first_hero
    return first_hero, first_rival, start, outcomes, blocks


def interval(blocks):
    value = statistics.mean(blocks)
    half = 1.96 * statistics.stdev(blocks) / math.sqrt(len(blocks))
    return value, value-half, value+half


def summarize(path, control=None, reverse=False):
    hero, rival, start, counts, blocks = read(path, reverse)
    n = 2*len(blocks)
    stalls = counts["stalled_round"]+counts["stalled_match"]
    share, lower, upper = interval(blocks)
    data = dict(file=path.name, hero=hero, rival=rival, first_seed=start, pairs=len(blocks),
                matches=n, wins=counts["win"], ties=counts["tie"], losses=counts["loss"],
                stalled_round=counts["stalled_round"], stalled_match=counts["stalled_match"],
                share=share, lower95=lower, upper95=upper, strict_win_rate=counts["win"]/n,
                completed_share=n*share/(n-stalls) if n>stalls else "",
                upper_if_all_stalls_win=share+stalls/n, paired_gain="", gain_lower95="", gain_upper95="")
    if control is not None:
        _, other_rival, other_start, _, other_blocks = control
        if (rival, start, len(blocks)) == (other_rival, other_start, len(other_blocks)):
            delta, lo, hi = interval([a-b for a,b in zip(blocks,other_blocks)])
            data.update(paired_gain=delta, gain_lower95=lo, gain_upper95=hi)
    return data


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--control", type=Path)
    parser.add_argument("--reverse", action="store_true", help="Score the other player, retaining zero for stalls")
    parser.add_argument("files", nargs="+", type=Path)
    args = parser.parse_args()
    control = read(args.control, args.reverse) if args.control else None
    out = [summarize(path, control, args.reverse) for path in args.files]
    writer = csv.DictWriter(sys.stdout, fieldnames=out[0])
    writer.writeheader()
    writer.writerows(out)
