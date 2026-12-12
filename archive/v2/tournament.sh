#!/usr/bin/env bash
set -euo pipefail
# Works from any cwd; script lives in archive/v2/, so parent is archive/
# (matching paths inside archive/v2/results/finalists.sha256).
cd "$(dirname "$0")/.."
regen_controls=0
out=""
for arg in "$@"; do
    case "$arg" in
        --regenerate-controls) regen_controls=1 ;;
        -h|--help)
            echo "usage: archive/v2/tournament.sh [--regenerate-controls] [OUT_DIR]"
            exit 0
            ;;
        *)
            if [[ -n "$out" ]]; then
                echo "unexpected argument: $arg" >&2
                exit 2
            fi
            out=$arg
            ;;
    esac
done
out=${out:-v2/results}
mkdir -p "$out"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
c++ -O3 -std=c++17 v2/validate.cpp -o "$tmp/validate"
c++ -O3 -std=c++17 v2/ablation.cpp -o "$tmp/ablation"
run_match() {
    local file=$1
    shift
    "$tmp/validate" "$@" | gzip -n > "$out/$file.csv.gz.part"
    mv "$out/$file.csv.gz.part" "$out/$file.csv.gz"
}
pair_wait() {
    local failed=0
    wait "$1" || failed=1
    wait "$2" || failed=1
    return "$failed"
}
shasum -a 256 v2/gemini/policy.hpp v2/sol/policy.hpp > "$out/finalists.sha256"
run_match selection-gemini gemini patient 10000 2202000000 & p1=$!
run_match selection-sol sol patient 10000 2202000000 & p2=$!
pair_wait "$p1" "$p2"
python3 v2/analyze.py "$out"/selection-{gemini,sol}.csv.gz > "$out/selection.csv"
winner=$(python3 - "$out/selection.csv" <<'PY'
import csv,sys
def stalls(r):
    return int(r["stalled_round"]) + int(r["stalled_match"])
with open(sys.argv[1]) as f:
    rows=sorted(csv.DictReader(f), key=lambda r:(float(r["share"]),-stalls(r)),reverse=True)
if rows[0]["share"]==rows[1]["share"] and stalls(rows[0])==stalls(rows[1]):
    sys.exit("Tie on selection criteria. Apply registered simplicity tiebreak before confirmation.")
print(rows[0]["hero"])
PY
)
printf '%s\n' "$winner" > "$out/selected.txt"
for opponent in patient v1 mirror-counter; do
    case "$opponent" in patient) base=2401000000;; v1) base=2402000000;; mirror-counter) base=2403000000;; esac
    run_match "confirm-gemini-$opponent" gemini "$opponent" 30000 "$base" & p1=$!
    run_match "confirm-sol-$opponent" sol "$opponent" 30000 "$base" & p2=$!
    pair_wait "$p1" "$p2"
done
run_match finalists-head-to-head gemini sol 30000 2404000000
if [[ "$regen_controls" -eq 1 ]]; then
    c++ -O3 -std=c++17 v2/loop-control.cpp -o "$tmp/loop-control"
    run_match reference-v1-patient v1 patient 30000 2401000000 & p1=$!
    run_match legacy-v1-patient v1-legacy patient 30000 2401000000 & p2=$!
    pair_wait "$p1" "$p2"
    run_match sensitivity-v1-96 v1 patient 5000 2405000000 96 & p1=$!
    run_match sensitivity-v1-384 v1 patient 5000 2405000000 384 & p2=$!
    pair_wait "$p1" "$p2"
    run_match loop-reference v1 patient 7500 2407000000 & p1=$!
    ("$tmp/loop-control" | gzip -n > "$out/loop-voluntary.csv.gz.part" && mv "$out/loop-voluntary.csv.gz.part" "$out/loop-voluntary.csv.gz") & p2=$!
    pair_wait "$p1" "$p2"
else
    # These controls were produced before either finalist was submitted. Reuse identical frozen results.
    for control in reference-v1-patient legacy-v1-patient sensitivity-v1-96 sensitivity-v1-384 loop-reference loop-voluntary; do
        if [[ ! -f "$out/$control.csv.gz" ]]; then cp "v2/results/$control.csv.gz" "$out/$control.csv.gz"; fi
    done
fi
for cutoff in 96 384; do
    run_match "sensitivity-$winner-$cutoff" "$winner" patient 5000 2405000000 "$cutoff"
done
for mode in none opening middle late all; do
    "$tmp/ablation" "$winner" 7500 2406000000 "$mode" | gzip -n > "$out/phase-$mode.csv.gz.part"
    mv "$out/phase-$mode.csv.gz.part" "$out/phase-$mode.csv.gz"
done
shasum -a 256 -c "$out/finalists.sha256"
python3 v2/analyze.py --control "$out/reference-v1-patient.csv.gz" "$out"/*.csv.gz > "$out/summary.csv"
python3 v2/analyze.py --control "$out/phase-none.csv.gz" "$out"/phase-*.csv.gz > "$out/phases.csv"
