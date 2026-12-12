#!/usr/bin/env bash
# Reproducible held-out confirmation benchmark suite for Skyjo v3.
# Uses strictly disjoint held-out seed blocks (3100000000+), never touched during
# v3-meta development (3000000000..3099999999).
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT_DIR"

mkdir -p build results/v3
[ -f build/tournament.d ] || rm -f build/tournament
make -s build/tournament

BIN="./build/tournament"

echo "=== 1. Bugfix Ablations (20,000 pairs = 40,000 matches each, seeds 3100000000+) ==="
{
    echo "kind,hero_a,hero_b,rival,first_seed,pairs,matches,a_win_share_pct,b_win_share_pct,diff_pp,ci95_pp,a_stalls,b_stalls"
    # Paired comparison vs patient on identical 20,000 deals
    "$BIN" compare v2-gemini-fixed v2-gemini-frozen patient 20000 3100000000 --csv | sed 's/^/vs_patient,/' | awk -F, 'BEGIN{OFS=","}{print $1,$2,$3,$4,$5,$6,$6*2,$7,$8,$9,$10,$11,$12}'
    "$BIN" compare v2-sol-fixed v2-sol-frozen patient 20000 3100000000 --csv | sed 's/^/vs_patient,/' | awk -F, 'BEGIN{OFS=","}{print $1,$2,$3,$4,$5,$6,$6*2,$7,$8,$9,$10,$11,$12}'
    # Head-to-head fixed vs frozen (direct paired contrast, 0 credit for stalls on both sides)
    "$BIN" h2h v2-gemini-fixed v2-gemini-frozen 20000 3100100000 --csv
    "$BIN" h2h v2-sol-fixed v2-sol-frozen 20000 3100200000 --csv
} | tee results/v3/bugfix_ablation.csv

echo ""
echo "=== 2. Held-Out Matchups (30,000 pairs primary / 20,000 pairs suite, seeds 3101000000+) ==="
{
    echo "hero,rival,first_seed,pairs,matches,wins,ties,losses,stalled_rounds,stalled_matches,win_share_pct,ci95_low_pct,ci95_high_pct,margin95_pct,completed_share_pct"
    # Primary benchmarks (30,000 pairs = 60,000 matches each)
    "$BIN" matchup v3-meta patient 30000 3101000000 --csv
    "$BIN" matchup v2-gemini-frozen patient 30000 3101000000 --csv
    "$BIN" matchup v2-gemini-fixed patient 30000 3101000000 --csv
    "$BIN" matchup v3-meta v2-gemini-frozen 30000 3101100000 --csv
    "$BIN" matchup v3-meta v2-gemini-fixed 30000 3101200000 --csv
    # Full opponent suite (20,000 pairs = 40,000 matches each)
    "$BIN" matchup v3-meta v2-sol-frozen 20000 3101300000 --csv
    "$BIN" matchup v3-meta v2-sol-fixed 20000 3101400000 --csv
    "$BIN" matchup v3-meta v1 20000 3101500000 --csv
    "$BIN" matchup v3-meta v1-voluntary 20000 3101600000 --csv
    "$BIN" matchup v3-meta mirror-counter 20000 3101700000 --csv
} | tee results/v3/matchups.csv

echo ""
echo "=== 3. Phase Ablations (10,000 pairs = 20,000 matches per phase, seed 3102000000) ==="
{
    echo "hero,base,rival,phase,first_seed,pairs,matches,wins,ties,losses,stalls,win_share_pct,margin95_pct,completed_share_pct,delta_pp,delta_margin95_pp"
    "$BIN" phases v3-meta v1-voluntary patient 10000 3102000000 --csv
    "$BIN" phases v3-meta v1 patient 10000 3102000000 --csv
} | tee results/v3/phases.csv

echo ""
echo "All held-out v3 benchmarks completed cleanly!"
