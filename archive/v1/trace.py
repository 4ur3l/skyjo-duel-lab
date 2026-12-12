"""Build a read-only, instrumented copy of the original simulator and collect public turns."""
import argparse
import concurrent.futures
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parent
MATCHUPS = [
    ("patient", "mirror"), ("patient", "patient-no-denial"),
    ("patient", "pair-builder"), ("patient", "hold-back"), ("patient", "greedy"),
]


def insert(source, marker, replacement):
    if source.count(marker) != 1:
        raise ValueError("Expected one simulator insertion point: " + marker)
    return source.replace(marker, replacement)


def build(tmp):
    source = (ROOT / "simulator.cpp").read_text()
    marker = "array<int,2> match(Policy a, Policy b, uint64_t seed, Stats &stats, int seat_a) {"
    source = insert(source, marker, '#include "trace.cpp"\n' + marker)
    marker = "            int x=choices.take_discard?pop(pile):pop(stock);"
    source = insert(source, marker,
                    """            observer.before(board[side].shown,board[1-side].shown,unseen,pile.back(),
                            scores[side],scores[1-side],closer>=0,prefer_stock,round,t,side!=seat_a,stock.size());
""" + marker)
    marker = "            clear(g,col);"
    source = insert(source, marker, marker + """
            observer.after(g,choices.take_discard,x,m,pile.back());""")
    source, marker, _ = source.partition("int main(int argc,char **argv) {")
    if not marker:
        raise ValueError("Expected original simulator entry point")
    source += "\nint main(int argc, char **argv) { return trace_main(argc,argv,match); }\n"
    cpp = tmp / "instrumented.cpp"
    exe = tmp / "trace"
    cpp.write_text(source)
    subprocess.run(["c++", "-O3", "-std=c++17", "-Wall", "-Wextra", "-I", str(ROOT),
                    str(cpp), "-o", str(exe)], check=True)
    return exe


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--pairs", type=int, default=8000)
    parser.add_argument("--seed", type=int, default=130000000)
    parser.add_argument("--output", type=Path, default=ROOT)
    args = parser.parse_args()
    if args.pairs < 2 or args.pairs > 1000000:
        parser.error("pairs must be between 2 and 1,000,000")
    args.output.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory() as work:
        tmp = Path(work)
        exe = build(tmp)
        def run(item):
            i, (a, b) = item
            prefix = tmp / str(i)
            subprocess.run([str(exe), a, b, str(args.pairs), str(args.seed + 1000000*i), str(prefix)], check=True)
            return prefix
        with concurrent.futures.ThreadPoolExecutor(min(3, os.cpu_count() or 1)) as pool:
            prefixes = list(pool.map(run, enumerate(MATCHUPS)))
        for suffix in ["rates", "sample", "endgames", "runs"]:
            with (args.output / ("trace-" + suffix + ".csv")).open("w") as out:
                for i, prefix in enumerate(prefixes):
                    with Path(f"{prefix}-{suffix}.csv").open() as part:
                        if i:
                            next(part)
                        out.writelines(part)


if __name__ == "__main__":
    main()
