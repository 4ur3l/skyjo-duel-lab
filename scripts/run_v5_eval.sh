#!/usr/bin/env bash
# Reproduce the published V5 experiments with the policies held fixed.
set -euo pipefail
cd "$(dirname "$0")/.."
make -s build/tournament build/v5_discover build/v5_equity build/v5_rules
mkdir -p results/v5
scratch=$(mktemp -d results/v5/run.XXXXXX)
trap 'rm -rf "$scratch"' EXIT

header="hero,rival,first_seed,pairs,matches,wins,ties,losses,stalled_rounds,stalled_matches,win_share_pct,ci95_low_pct,ci95_high_pct,margin95_pct,completed_share_pct"

# These exploratory blocks are separate from the final matchups.
build/v5_discover 200 5000000000 100 64 512 > "$scratch/discovery.csv"
build/v5_equity validate > "$scratch/equity.csv"
{
    echo "$header"
    build/tournament matchup v5-pair v4-meta 2500 5100000000 --csv
    for hero in v5-search v5-close v5-wide v5-table v5-meta; do
        build/tournament matchup "$hero" v4-meta 2000 5100000000 --csv
    done
} | tee "$scratch/development.csv"

{
    echo "$header"
    for hero in v5-meta v5-human; do
        build/tournament matchup "$hero" v4-meta 50000 5200000000 --csv
    done
    build/tournament matchup v5-human v4-human 60000 5580000000 --csv
} | tee "$scratch/matchups.csv"

{
    echo "$header"
    for rival in v4-human v4-no-search v3-meta; do
        build/tournament matchup v5-meta "$rival" 2500 5300000000 --csv
    done
    build/tournament matchup v5-human v3-meta 5000 5300000000 --csv
} | tee "$scratch/transfer.csv"

build/v5_rules | tee "$scratch/rules.csv"
{
    echo "hero_a,hero_b,rival,first_seed,pairs,a_win_share_pct,b_win_share_pct,diff_pp,margin95_pp,a_stalls,b_stalls"
    build/tournament compare v5-meta v5-table v4-meta 5000 5600000000 --csv
} | tee "$scratch/endgame.csv"

# Leave existing reports intact if any simulation or validation fails.
mv "$scratch"/*.csv results/v5/
