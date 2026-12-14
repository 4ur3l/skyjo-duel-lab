# V5 against V4 META

**V5 META beat V4 META on 50,000 fresh deals played from both seats.** It won 54,944 matches outright, tied 400 and lost 44,656. Counting a tie as half a win gives **55.14% win share** with a 95% interval of **54.86–55.43%**.

The most useful finding for a player came early in the round. After deciding to discard a draw, try flipping in a column where all three cards are still hidden. That change alone improved V4 Human by **2.07 percentage points** against an unchanged copy of itself.

## Three rules to try

Start with the [V4 Human playbook](../../HUMAN.md). V5 keeps the two initial reveals and changes three decisions after that. These cues apply while **both players have at least three hidden cards**. Stop using them during a final reply or after 30 consecutive turns without uncovering a card.

1. **Open an untouched column when you reject a draw.** Suppose you have a 12 in column one, a 5 in column two and no other cards showing. After rejecting a poor draw, flip in column three. The revealed card now has two spaces for matching cards. When every column has been opened, use the usual flip rule.
2. **Keep a high card available early.** While **both players have at least eight hidden cards**, consider putting a −2, −1, 0 or 1 into a hidden slot even if you could replace a face-up 4 or higher. You uncover a slot and keep the high card as a possible pair. V5 preserves a pair or clear the original move would make and avoids forcing a clear with the new placement.
3. **Usually pass on a 2 on the discard pile.** If taking it would only reduce a face-up 12 to 2, try the stock. Keep the original decision if it makes a pair or clear, the opponent already has a pair of 2s, or the stock is empty. A 2 you have already drawn is a different choice. V5 Human will often keep it over a safe 10 or higher.

**A drawn 2 with a 2 and a 5 showing.** Suppose the score is 0–0, your first two columns are `2 · ? · ?` and `5 · ? · ?`, their exposed cards are 4 and 1, and the pile shows 8. You draw a 2. A pair of 2s would lock up just four visible points for a possible future clear, plus the third slot. Both V4 coaches discard the 2 and flip below the 5. Both V5 coaches discard it and open column three. The **FLIP** badge identifies the card to turn over after discarding. This [constructed example](../../src/tests/v5_meta_test.cpp) illustrates the coaches' choices. An individual position can favor a different play.

Use `make play` and switch coaches before taking your turn to see the differences. V4 Human remains the default. [V5 Human](../../src/policies/v5_human.hpp) uses visible cues and five points per hidden card. [V5 META](../../src/policies/v5_meta.hpp) starts from V4 META, applies the three rules outside its late search, and changes selected closing decisions and final replies.

## Held-out matches

| Strategy | Opponent | Wins | Ties | Losses | Win share | 95% interval |
|---|---|---:|---:|---:|---:|---:|
| V5 META | V4 META | 54,944 | 400 | 44,656 | **55.14%** | 54.86–55.43% |
| V5 Human | V4 META | 49,464 | 382 | 50,154 | **49.66%** | 49.37–49.94% |
| V5 Human | V4 Human | 64,824 | 392 | 54,784 | **54.18%** | 53.93–54.44% |

All 320,000 matches finished. **V5 Human beat V4 Human but fell just short of V4 META.** V4 Human previously scored [46.01% against V4 META](../v4/human_vs_all.csv) on a different set of deals. The three new rules help close that gap without requiring exact card counts or simulations.

[Head-to-head results](matchups.csv) · [Frozen source hashes](policies.sha256) · [Paired tournament runner](../../src/cli/tournament.cpp)

The primary test was whether the lower end of V5 META's 95% interval exceeded 50% against V4 META. We fixed the strategies before testing. Both V5 strategies faced V4 META on the same 50,000 deals starting at seed `5200000000`. The comparison between human strategies used a separate 60,000 deals starting at `5580000000`.

Each match ends when either total reaches 100. The lower total wins. Each deal contributes the average of the two seat results, with one point for a win, half for a tie and zero for a loss or stall. Intervals use 1.96 standard errors across deal averages. These measure sampling uncertainty for each bot matchup. No human players took part.

### What helped the human strategy?

The [rule test](../../src/cli/v5_rules.cpp) added one rule at a time. Each row faced V4 Human on the same 20,000 new deals from both seats. The last column compares each row with the preceding one on each deal.

| Changes so far | Win share | Change in percentage points | Paired 95% interval for change |
|---|---:|---:|---:|
| V4 Human | 50.00% | — | — |
| Open untouched columns | 52.07% | +2.07 | +1.64 to +2.51 |
| Also keep high cards early | 53.17% | +1.10 | +0.57 to +1.62 |
| Also pass on visible 2s | 54.04% | +0.87 | +0.54 to +1.21 |

All 160,000 matches finished. The effects depend on rule order and opponent. The intervals are for individual comparisons. [Rule results](rules.csv)

### Does it work against other opponents?

The smaller [additional matchups](transfer.csv) used deals beginning at `5300000000`. Each matchup finished without stalls.

| Strategy | Opponent | Matches | Win share | 95% interval |
|---|---|---:|---:|---:|
| V5 META | V4 Human | 5,000 | 59.53% | 58.30–60.76% |
| V5 META | V4 No Search | 5,000 | 57.91% | 56.66–59.16% |
| V5 META | V3 META | 5,000 | 60.80% | 59.54–62.06% |
| V5 Human | V3 META | 10,000 | 56.16% | 55.27–57.05% |

## What changes when the round is about to end?

To see how much the endgame contributes, we compared two bots on the same 5,000 fresh deals against V4 META, from both seats. With just the three rules added to V4 META, `v5-table` earned **54.38%**. With the revised endgame too, `v5-meta` earned **55.24%**. The paired gain was **0.865 percentage points** (95% interval 0.11–1.62). All 20,000 matches finished. This [comparison](endgame.csv) measures the closing and reply changes together. It cannot tell us how much each change contributed.

The closer starts the next round. To measure how much that matters, we gave two V4 Human bots identical scores, seats and future decks across two runs and switched who started. At **85–85**, the first seat earned **53.94%** when starting and **46.46%** when playing second. The paired difference was **7.48 percentage points** (95% interval 6.67–8.29).

The [continuation model](../../src/policies/v5_equity.hpp) estimates the probability of winning the rest of the match from both scores and the next starter. It uses seven fitted score levels with 20,000 paired deals per level. On four fresh score scenarios of 20,000 pairs each, it reduced mean squared prediction error compared with both V4's score-only estimate and a version with the starter adjustment disabled. The [calibration results](equity.csv) use fractions from 0 to 1. V4 Human was a fast proxy. The size of this advantage may differ for other opponents.

With one card hidden against at most two, V5 META enumerates the close and the best final reply. It can compare taking a discard for an exposed swap with drawing to keep the round open. It uses 64 shared simulated deals where sampling is needed. Later turns in those simulations use cheaper rules, so close and wait estimates can have different biases. V5 also uses the new value model when choosing its own final reply. A match that ends immediately uses its actual outcome.

## How the candidates were found

The [decision sampler](../../src/v5_discovery.hpp) observed 81,562 pile and draw decisions in 200 V4 META self-play matches. It sampled 100 positions in each of ten groups covering five stages and two decision types. The two opening reveals are excluded. Each legal move saw 64 common simulated deals. The best distinct alternative and V4's choice then shared 512 fresh deals. The sampler sees the public position and the acting player's own draw. It generates new hidden cards and stock orders without using the original deal seed.

Of 1,000 positions, 486 showed an alternative ahead in the first pass. Only 188 of those still had a positive estimate in the second pass. These estimates use approximate play through the rest of the round and a score model for later rounds. Searching many alternatives can produce apparent gains by chance. Use the [sampled positions](discovery.csv) to form hypotheses. Weight rows by `bucket_visits / bucket_rows` for overall decision frequencies. Several rows can come from the same match.

The following [development runs](development.csv) used overlapping deals starting at `5100000000`. These were used to choose a strategy. Several variants change multiple decisions together.

| Candidate against V4 META | What changed | Matches | Win share |
|---|---|---:|---:|
| `v5-pair` | Withhold a discard that could give the opponent a profitable pair | 5,000 | 50.31% |
| `v5-search` | Search more moves with a different continuation policy and V4 score valuation | 4,000 | 47.95% |
| `v5-close` | Try the experimental closing search and starter model with V4's ordinary turns | 4,000 | 48.99% |
| `v5-wide` | Combine the wider search with the starter model | 4,000 | 49.34% |
| `v5-table` | Apply the three table rules to V4 META and retain V4's endgame | 4,000 | 54.64% |
| `v5-meta` | Apply the table rules and a narrower revision of closing and final replies | 4,000 | 55.33% |

## Reproduce the experiments

From the project root, run the checks and a small matchup first.

```sh
make test-v5
shasum -a 256 -c results/v5/policies.sha256
make build/tournament
build/tournament matchup v5-meta v4-meta 100 42000
```

Run `make bench-v5` to regenerate the seven CSVs. The [script](../../scripts/run_v5_eval.sh) uses fixed seed blocks and writes the files after the simulations finish. The full benchmark includes 550,000 matches across development, evaluation and diagnostics, plus the decision sample and continuation study. Run `build/v5_equity fit` separately to reproduce the fitted coefficients. It prints them without editing the policy. For a small decision sample, run `build/v5_discover 10 5000000000 2 16 128`.
