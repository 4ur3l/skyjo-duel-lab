# Should I use this discard to clear a column?

The starting decision is a visible **positive** discard matching two cards in one of your standing columns. You are the patient player, the other player uses the deliberate copying strategy. Both can change their actions after observing the new board. The other player's next turn and every subsequent turn are played through the end of the match.

| Held-out board context | Clear now minus draw from stock, match win percentage points | Approximate 95% margin |
|---|---:|---:|
| Clearing closes with a projected lead | +10.66 | ±1.21 |
| Clearing closes at risk of doubling | −6.49 | ±2.07 |
| Shared pair, your third card is ≥3 points higher | +3.85 | ±0.79 |
| Shared pair, third cards differ by <3 points | −0.30 | ±0.70 |
| Shared pair, their third card is ≥3 points higher | −2.64 | ±0.84 |
| Unopposed clear buries a rank that completes their other pair | +6.64 | ±0.99 |
| Other unopposed clear, rank 1–3 | +3.18 | ±0.70 |
| Other unopposed clear, rank 4–12 | +7.27 | ±0.93 |

A plus sign favors clearing. For example, when the opposing third is more costly, clearing supplies the rival a higher-value exchange. On average in that group, drawing from stock gave a better match result. Taking the discard and spending it elsewhere gave different results. In that same group, clearing scored **1.33 points of match win share above** spending the matching discard elsewhere. The public stock option has value even when you intend to keep your pair. The full [summary](replay-summary.csv) reports the alternative-swap comparison.

### Which positions count

The patient player used the first fixed seat in all source matches. Both policies use the original simulator's public-information choices. The replay engine reproduced exact final point totals for 500 complete matches against the original simulator on identical seeds. Source matches randomized the opening hands and first-round starter according to the same rules. Each generated match ran until someone reached 100. Source games used the same policies as subsequent play.

Eligibility requires a patient-player turn before the opponent has closed, a positive face-up discard and a legal immediate clear with it. The anti-loop forced-stock turns were excluded. If more than one column qualifies, clear the one with the greatest known or expected third-card value, breaking ties in grid order. The counts cover 30,944 eligible decisions out of 2,453,619 non-final patient turns in discovery, then 48,752 out of 3,840,475 in validation. The opportunity unit is a turn. Positive stock draws that happen to clear a column are a different decision.

The mutually exclusive strata apply in the order below. An unidentified card's estimated value is the mean of all unidentified cards given the public history.

1. If the clear exposes the last hidden card, project the opponent's raw total after their reply. Subtract five points from their estimated total, or subtract the value of the best matching clear you would give them if that is larger. Compare the result to your known closing score. A strictly positive lead defines “projected lead.” The second group includes equality. This classifies a forecast. A negative or zero closer never actually doubles.
2. Otherwise, if the opponent has the same pair, use the third card in their highest-value qualifying column. Compare the two third-card values. Use a three-point margin in either direction.
3. Otherwise, flag clearing over a known positive card that matches a different visible opponent pair. This tests the whole clear versus the ability to draw. It does not isolate how much of the advantage is due to burying that card.
4. Split remaining unopposed clears by rank, 1–3 versus 4–12.

Within each source match, sample one uniformly selected occurrence per context. Then select matches uniformly from the matches that contained that context. This gives distinct source matches within each row and avoids oversampling matches that repeat the same opportunity. The same match may supply different contexts. The rows describe respective conditional populations. An unweighted average of the rows would exaggerate the prevalence of closing or contested positions.

### What is counterfactual

For each saved position, replace **all** still-hidden cells and the entire remaining stock with a uniformly shuffled assignment of the public unseen multiset. Use that identical assignment for each available action, then give all branches the same fresh shuffle at each subsequent round index. The next starter still depends on who actually closes each branch. Hidden values never enter policy evaluation. Source selection uses public features. No source match or continuation required reshuffling the discard pile.

The primary arms are (1) take the visible discard to clear immediately and (2) pass the visible card and draw stock with the usual contingent keep-or-flip policy. The draw may itself match and clear. The third action takes the visible discard and swaps it in another column, preserving the targeted pair. It chooses the highest expected value displaced among remaining non-clearing slots, with deterministic grid-order tiebreaks. It is a fixed feasible alternative and can incidentally form another pair or close the round. Two sampled states had no such slot. Other successors play their assigned policies normally.

Each hidden world yields a matched difference in match win share, with ties worth half. Within each position the reported standard error uses those paired differences. Each contextual row averages positions equally and uses the standard deviation of the position means divided by the square root of the number of positions. This includes both heterogeneity between positions and stochastic replay error. Approximate 95% intervals are per comparison. They do not adjust for multiple comparisons. Full-match results depend on the continuation policies. A tactic can change the immediate risk without being optimal against every opponent.

### Reproduce

```sh
c++ -O3 -std=c++17 replay.cpp -o /tmp/skyjo-replay
/tmp/skyjo-replay discovery 618000000 32000 100 64
/tmp/skyjo-replay validation 732000000 50000 200 128
/tmp/skyjo-replay examples 618000000 32000 100 4096 replay-example-ids.txt
```

Discovery used 800 positions from 32,000 source matches. Validation used another 1,600 from 50,000 disjoint matches. The contextual definitions were fixed in the generator before either run. Discovery suggested drawing when a close was at risk or a mirrored rival had a third card at least three higher, clearing where your own third was substantially higher, and allowing either option for similar thirds. The independent validation data reproduced those directional findings. Across the two cohorts, 256,000 matched hidden worlds produced 767,808 completed branch continuations.

The [discovery decisions](replay-discovery-states.csv) and [validation decisions](replay-validation-states.csv) retain public grids, scores, counts and per-action match shares. Grid groups separated by slashes are columns, question marks are hidden and dots are previously cleared. In numeric third-card fields, 20 is hidden and −99 indicates the opponent lacks the pair. Unseen counts are ordered from −2 through 12. Baseline action codes are 0 for drawing stock, 1 for clearing the selected column and 2 for a different discard exchange. The [discovery denominator](replay-discovery-counts.csv) and [validation denominator](replay-validation-counts.csv) also record source matches with opportunities.

The six illustrative discovery boards in [example IDs](replay-example-ids.txt) were selected by public features: match-score difference under 25, exposed thirds where possible, and rank close to 8. Estimated effects were excluded from selection. Each board was then rerun on 4,096 new matched worlds using an independent seed namespace. [Example results and full boards](replay-examples-states.csv)

### Three specific boards

| What the player sees | Win share if clearing | Win share if drawing | Clear minus draw, 95% margin |
|---|---:|---:|---:|
| On 65–57, your column is 8, 8, −1 and theirs is 8, 8, 2. A visible 8 would clear either pair. | 43.33% | 46.06% | −2.72 ±1.51 pp |
| On 76–60, your last hidden cell is below 8, 8. Taking the visible 8 closes on 13. The opponent shows 15 points plus two hidden cards and has no matching 8 pair. | 42.54% | 24.62% | +17.92 ±1.57 pp |
| On 16–6, you can use the visible 8 to close on 14. The opponent has 10 exposed points and one hidden card. The forecast flags doubling risk. | 29.88% | 26.23% | +3.65 ±1.48 pp |

The third board is a counterexample to treating the at-risk group average as a rule for every position. Drawing gives the opponent more time and leaves the original player with an unfinished pair. The forced-action results combine these consequences. They do not attribute the gain to any one mechanism.
