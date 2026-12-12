> **Archived (V1 intermediate study):** The `hold-high` pocket table below was superseded within V1 by [META.md](META.md) (`1-2-keep2`, ~6–9 pp stronger) and has since been **superseded by V3** ([current README](../../README.md) · [V3 Report](../../REPORT.md) · [archived V2 Guide](../v2/GUIDE.md)).

# A pocket table for ordinary two-player Skyjo turns

## Selected table

On an ordinary turn, check your highest exposed card H. Apply the visible-discard column before drawing. Apply the stock column only after drawing a card that passes the pair screen below.

| Your highest disposable card H | Visible discard | After drawing stock x |
|---|---|---|
| No exposed card, or H ≤ 6 | Take −2 through 2 into a hidden spot. Draw on 3–12. | Put −2 through 3 into a hidden spot. Reject 4–12 and flip. |
| H = 7–9 | Take −2 through 2 over H. Draw on 3–12. | Replace H if x ≤ H − 3. Otherwise reject and flip. |
| H = 10–12 | Take −2 through 3 over H. Draw on 4–12. | Replace H if x ≤ H − 3. Otherwise reject and flip. |

For example, with H = 9 pass a visible 3, but keep a stock 6 over the 9. With H = 5, pass a visible 3, but keep a drawn 3 in a hidden spot. Taking a visible card commits you to it. Drawing gives you a chance to reject and flip if the card is too expensive. The table applies only to decisions meeting all of the screens below.

## Full-match results

The selected table plus buffer won **53.51% against plain patient** on fresh deals. Patient with the buffer alone won 51.21% on those same deals, so the ordinary-turn table added **2.29 percentage points** (approximate 95% interval +1.97 to +2.62). The full policy gained 3.51 points over plain patient facing itself.

| Rival, 30,000 fresh seat pairs each | Pocket win share | Plain patient win share | Buffer-only win share | Pocket minus plain patient, pp | Pocket minus buffer alone, pp |
|---|---:|---:|---:|---:|---:|
| Patient | 53.51% | 50.00% | 51.21% | +3.51 ±0.32 | +2.29 ±0.33 |
| Buffer | 52.20% | 48.94% | 50.00% | +3.26 ±0.39 | +2.20 ±0.29 |
| Mirror-counter | 53.90% | 50.22% | 51.44% | +3.68 ±0.36 | +2.46 ±0.33 |
| Brisk | 65.79% | 63.98% | 64.20% | +1.81 ±0.33 | +1.59 ±0.32 |
| Four rivals weighted equally | 56.35% | 53.29% | 54.21% | **+3.06 ±0.18** | **+2.14 ±0.16** |

The table handled the visible-source decision on **17.52%** of the selected player's validation turns (all turns, including final replies, in the denominator). It handed a drawn card back to the tactical evaluator whenever the draw matched an own exposed rank. The margins use the sample standard error of the **within-seed, seat-averaged difference** times 1.96. For the equally weighted average, independent rival seed ranges allow their four variances to be summed and divided by 16. These intervals measure simulated-deal sampling error against the four programmed rivals.

In discovery, the selected table gained **2.33 pp** over buffer alone, followed by picky-stock (+1.58 pp) and progress (+0.77 pp). Tightening just the visible cap yielded smaller or negative gains: cap-two +0.13 pp, cap-three −0.24 pp and low-only −0.23 pp. Cap-five lost 1.91 pp, and the more permissive H-scaled take-more lost 1.62 pp. These are selection-set results. Only the selected table and controls went to validation. This experiment tests the table as a package and does not establish an optimal action for any individual rank or board. The three-point stock improvement rule applies only after the pair and endgame checks.

[Discovery results](pocket-discovery.csv) · [Fresh validation results](pocket-validation.csv) · [Simulator](pocket-policy.cpp)

## Experiment

We compare complete matches ending at 100 points. Both players reveal the first two cards of the first column at setup. Each independent block uses the same deal sequence for all candidates and reverses their seats. A match tie counts as half a win. The deal seed for a block is `mix(first_seed+i)` and the fresh shuffle for round `r` uses `mix(deal_seed+r)`. Positions may diverge after the first changed decision. No player sees unrevealed cards when deciding whether to take the discard.

Every candidate plays the existing patient policy outside the defined ordinary decisions, including its previously tested two-hidden-card buffer. The buffer uses tempo −4 when the player has exactly two hidden cards, the opponent has at least two, the player's estimated total is positive and is at least the opponent's estimate minus eight, and the turn permits an ordinary source choice. The estimate prices each hidden at the current public unseen mean. Two control players run on the same deals: plain patient and patient with that buffer alone. Subtract the second control to isolate the pocket table.

Discovery uses 6,000 independent seat pairs against each of patient, buffer, mirror-counter and brisk, in that order, with first seeds 93,000,000, 93,100,000, 93,200,000 and 93,300,000. These rivals respectively use the original patient evaluator, its buffer variant, a patient player using shared-pair and counter-clear adjustments, and a faster player with a five-point reveal incentive. The selection criterion is the highest equally weighted mean win share across the four rivals among the 15 pocket tables. Fresh validation uses the selected table and both controls, with 30,000 independent seat pairs per rival and first seeds 94,000,000, 94,100,000, 94,200,000 and 94,300,000. The validation set does not choose the rule.

## Where the table applies

- Each player has at least three hidden cards, neither player has closed, and the game is outside the 12-consecutive-exposed-exchange stock-draw convention.
- Neither player has two equal exposed cards in any one column. This conservative screen includes pairs of all ranks. It rules out a pre-existing pair being broken, completed or fed, including by a blind swap.
- The visible discard has no match anywhere on your exposed board. A match could build a pair, so the entire turn then follows the tactical baseline. If you draw stock under the table and it matches any of your exposed cards, evaluate that draw with the tactical baseline, keeping the source choice fixed. A random flip can still reveal a match.
- H is your highest exposed card. All exposed cards on a qualifying board are disposable by these screens. With no exposed card, use the lowest H band. The implementation picks the first slot in column-major order to break equal-H ties and for a blind exchange. To flip, choose a hidden card in the column whose exposed positive cards have the highest sum, with the same tie-break. These placement conventions were held fixed.

## Candidate formulas

For a candidate with parameters `L, C, G, V, S, B, D` in the table below, the visible cutoff is `min(C, max(L, H − G))`. An offer at or below that cutoff is taken. Replace H if H ≥ V, otherwise replace a hidden card. On drawing a stock card x that passes the tactical screen, replace H if H ≥ S and x ≤ H − D. Failing that, put x into a hidden spot if x ≤ B. Otherwise discard x and flip a hidden card. All boundaries are inclusive. Use H = −3 when there are no exposed cards.

| Candidate | L | C | G | V | S | B | D |
|---|---:|---:|---:|---:|---:|---:|---:|
| balanced | 3 | 5 | 6 | 6 | 6 | 5 | 1 |
| low-only | 0 | 0 | 6 | 6 | 6 | 5 | 1 |
| cap-two | 2 | 2 | 6 | 6 | 6 | 5 | 1 |
| cap-three | 3 | 3 | 6 | 6 | 6 | 5 | 1 |
| cap-four | 4 | 4 | 6 | 6 | 6 | 5 | 1 |
| cap-five | 5 | 5 | 6 | 6 | 6 | 5 | 1 |
| scaled | 2 | 6 | 6 | 6 | 6 | 5 | 1 |
| blind-first | 3 | 5 | 6 | 8 | 8 | 5 | 1 |
| exposed-first | 3 | 5 | 6 | 4 | 4 | 3 | 1 |
| picky-stock | 3 | 5 | 6 | 6 | 6 | 3 | 3 |
| hold-high | 2 | 3 | 7 | 7 | 7 | 3 | 3 |
| progress | 3 | 5 | 6 | 8 | 8 | 4 | 2 |
| early-blind | 3 | 5 | 6 | 8 | 6 | 5 | 1 |
| late-blind | 3 | 5 | 6 | 6 | 8 | 5 | 1 |
| take-more | 4 | 8 | 4 | 6 | 6 | 5 | 1 |

## Reproduce

Build with `c++ -O3 -march=native -flto -std=c++17 pocket-policy.cpp -o /tmp/skyjo-pocket-policy`. For patient, run `/tmp/skyjo-pocket-policy patient 6000 93000000 all` for discovery and `/tmp/skyjo-pocket-policy patient 30000 94000000 hold-high` for validation. Substitute the other rivals and their corresponding first seeds listed above. The executable prints data rows in CSV column order.

Across all rivals and profiles this ran 816,000 discovery matches and 720,000 validation matches, with controls included. The code checks original simulator score parity for the first eight blocks against each non-buffer rival. On an additional 500 seed pairs against patient, the buffer implementation reproduced the original tactics runner's win share (50.65%), paired margin and total player turns (83,750). No discovery or validation run hit the replay engine's stock or turn limit.
