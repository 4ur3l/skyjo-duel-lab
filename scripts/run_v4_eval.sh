#!/usr/bin/env bash
# Freeze the policies before using these deals. Both strategies play both
# seats on each seed. The separate comparison isolates the search overlay.
set -euo pipefail
cd "$(dirname "$0")/.."
make -s build/tournament
mkdir -p results/v4
scratch=$(mktemp -d results/v4/run.XXXXXX)
trap 'rm -rf "$scratch"' EXIT

{
    echo "hero,rival,first_seed,pairs,matches,wins,ties,losses,stalled_rounds,stalled_matches,win_share_pct,ci95_low_pct,ci95_high_pct,margin95_pct,completed_share_pct"
    for hero in v4-human v4-meta; do
        build/tournament matchup "$hero" v3-meta 20000 4100000000 --csv
    done
} | tee "$scratch/matchups.csv"

{
    echo "hero_a,hero_b,rival,first_seed,pairs,a_win_share_pct,b_win_share_pct,diff_pp,margin95_pp,a_stalls,b_stalls"
    build/tournament compare v4-meta v4-no-search v3-meta 5000 4100100000 --csv
} | tee "$scratch/search.csv"

{
    echo "hero,base,rival,phase,first_seed,pairs,matches,wins,ties,losses,stalls,win_share_pct,margin95_pct,completed_share_pct,delta_pp,delta_margin95_pp"
    build/tournament phases v4-human v3-meta v3-meta 5000 4100200000 --csv
} | tee "$scratch/human_phases.csv"

mv "$scratch/matchups.csv" results/v4/
mv "$scratch/search.csv" results/v4/
mv "$scratch/human_phases.csv" results/v4/
