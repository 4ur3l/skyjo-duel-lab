#!/usr/bin/env python3
"""Run an arena trial and append its counts to the experiment ledger."""
import csv
import datetime as dt
import fcntl
import os
from pathlib import Path
import subprocess
import sys
import time

HERE = Path(__file__).resolve().parent
FIELDS = (
    "run_id", "status", "purpose", "variant", "parameters", "pairs_requested",
    "first_seed", "last_seed", "seed_reuse", "pairs_completed", "wins", "ties",
    "losses", "stalls", "share", "margin95", "lower95", "start_utc", "seconds", "notes",
)


def write_row(stream, row):
    stream.seek(0, os.SEEK_END)
    csv.DictWriter(stream, FIELDS).writerow(row)
    stream.flush()


def main():
    purpose, variant, pairs_arg, seed_arg, *args = sys.argv[1:]
    pairs, seed = int(pairs_arg), int(seed_arg)
    assert pairs >= 2 and 1100000000 <= seed <= seed + pairs - 1 <= 1199999999
    started = time.monotonic()
    row = dict(
        purpose=purpose, variant=variant, parameters=" ".join(args),
        pairs_requested=pairs, first_seed=seed, last_seed=seed + pairs - 1,
        start_utc=dt.datetime.now(dt.timezone.utc).isoformat(timespec="seconds"),
    )
    with (HERE / "audit.csv").open("a+", newline="") as ledger:
        fcntl.flock(ledger, fcntl.LOCK_EX)
        ledger.seek(0)
        previous = list(csv.DictReader(ledger))
        if not previous:
            csv.DictWriter(ledger, FIELDS).writeheader()
        ids = {int(r["run_id"]) for r in previous}
        row["run_id"] = max(ids, default=0) + 1
        overlaps = sorted({
            int(r["run_id"]) for r in previous
            if seed <= int(r["last_seed"]) and int(r["first_seed"]) <= row["last_seed"]
        })
        row["seed_reuse"] = "|".join(map(str, overlaps)) if overlaps else "none"
        row["status"] = "started"
        write_row(ledger, row)
        fcntl.flock(ledger, fcntl.LOCK_UN)
        status = "partial"
        try:
            result = subprocess.run(
                [str(HERE / ".experiment"), variant, pairs_arg, seed_arg, *args],
                cwd=HERE, check=True, capture_output=True, text=True,
            )
            values = result.stdout.strip().split(",")
            assert len(values) == 7
            row.update(zip(FIELDS[10:17], values))
            assert sum(int(x) for x in values[:4]) == 2 * pairs
            row["pairs_completed"] = pairs
            status = "complete"
        except subprocess.CalledProcessError as error:
            print(error.stderr, file=sys.stderr, end="")
        finally:
            row.update(status=status, seconds=f"{time.monotonic() - started:.3f}")
            fcntl.flock(ledger, fcntl.LOCK_EX)
            write_row(ledger, row)
        print(f"{row['run_id']} {variant} {row['parameters']} {status} "
              f"{row.get('share', '-')}, {row.get('lower95', '-')} ({row['seconds']}s)",
              flush=True)
        return status != "complete"


if __name__ == "__main__":
    sys.exit(main())
