# Testing a two-card buffer and timing a finish against pair collectors

The unit of evaluation was a complete two-player match to 100 points. Four versions of the patient player faced four rivals. For each rival, 32,000 independent seed blocks supplied the same decks by round number to every player version, with both seat assignments in every block. The four rival groups used disjoint block ranges. That gives 1,024,000 full-match runs across 128,000 independent seed blocks. Additional instrumented replays of the same seeds add no observations. Each draw and exchange was selected using public information. Player tendencies were learned within one match and reset at the next match.

## Match win results

The first numeric column is the patient player's win share. Each subsequent column shows the change in **percentage points of match win share** when the same player adopts the named tactic against the same opponent. The ± values are approximate paired 95% Monte Carlo margins. A match tie counts as half a win.

| Opponent | Patient win share | Keep two hidden when closing looks risky | Pressure visible expensive pairs | Pressure after observing pair retention |
|---|---:|---:|---:|---:|
| Patient | 50.00% | +0.92 ± 0.26 | −0.07 ± 0.04 | −0.01 ± 0.02 |
| Stubborn pair keeper | 66.45% | +1.41 ± 0.26 | −1.04 ± 0.14 | −0.47 ± 0.09 |
| Pair keeper who adapts to reveal pace | 66.46% | +1.29 ± 0.26 | −0.96 ± 0.14 | −0.39 ± 0.09 |
| Opponent who adapts to a two-card buffer | 50.00% | +1.26 ± 0.26 | −0.06 ± 0.04 | −0.01 ± 0.02 |

**Preserving a two-card buffer helped in all four matchups.** The rule can still take an exceptional exchange into a hidden slot. It gives up a marginal chance to reveal when both players still have time and the player would be uncomfortable finishing. Its advantage is the option to reject a subsequent high stock draw and flip once without automatically closing. The tournament measures the net effect of changing the decision rule. Against the patient rival, the buffer rule activated on 239,869 turns, changed the chosen move on 115,193, and preserved two hidden cards on **112,497 turns when the original patient decision on that exact board and draw would have revealed**. An individual win cannot establish which later turn caused the benefit.

**Chasing a stubborn pair-collector by speeding up was costly.** Against the stubborn keeper, keeping the normal pace beat both the board-triggered and history-triggered versions. Adding history to the pressure policy recovered 0.56 ± 0.11 pp against that keeper compared with applying pressure whenever the board qualified. The same comparison was +0.56 ± 0.11 pp against the responsive keeper. The history gate fires less often, so this comparison alone cannot attribute its advantage to fingerprinting a particular player. The opportunity probe did detect genuine behavioral differences: against the unchanged patient player, the stubborn keeper retained its pair on 96,545 of 96,927 eligible offers (99.6%). A patient opponent retained its pair on 11,258 of 14,591 (77.2%). Correctly identifying a tendency did not make speeding up a profitable response to it. The regular patient policy already accounts for scores, pairs, and the risks of closing.

## What the agents could observe and change

All numerical weights were fixed before the 32,000-block comparisons for the corresponding matchup. No opponent received private stock identities, undisclosed grid cards, the other policy's name, or a stored profile from a previous match.

- **Patient control.** The documented historical patient strategy. Its reveal bonus is zero. It estimates each player's raw score by valuing every hidden card at the current unseen mean. Scores here are current-round estimates before final reveals or doubling.
- **Buffer.** If the player has exactly two hidden cards, the opponent has at least two, the player's estimated raw score is positive, and the player's estimated lead is at most eight points (or the player trails), subtract four heuristic points from each move that reveals a card. The same weight applies to flipping and exchanging into a hidden slot.
- **Board pressure.** If the player has at most three hidden cards, leads the estimated round by at least six, and sees a vertical pair of 9s, 10s, 11s, or 12s on the opposing board, add four heuristic points to moves that reveal. This can override an otherwise attractive known-card exchange.
- **History pressure.** Apply the board-pressure rule only once the opponent has twice retained an expensive pair and has retained it on at least two thirds of observed qualifying offers. An offer qualifies when the top discard is 3 or lower, the pair members are the only two highest exposed cards on the opponent’s board, and that discard could not instead clear an immediate column. Replacing a member would save at least six points before any pair or timing effects. Qualifying offers on which the watched column actually clears are censored. The player need not take the public discard to count as having been offered the exchange. These eligibility conditions describe an available saving. They do not guarantee that breaking the pair was the best response.
- **Stubborn keeper opponent.** The original patient policy with its pair-building/retention weight raised from 0.27 to 0.85 for positive pairs. The history probe watches expensive pairs specifically.
- **Responsive keeper opponent.** Usually behaves as the stubborn keeper. It monitors a rival's actual decisions while the rival has at most three hidden cards and the keeper holds an expensive pair. After at least three such opportunities and a reveal rate of at least 75%, the keeper drops its own pair weight to 0.10 whenever facing three or fewer hidden cards with an expensive pair exposed. The historical rate uses only prior turns. It can fall below the threshold again.
- **Buffer-hunter opponent.** Uses the patient baseline. It observes offers of a visible 2 or lower when the rival has two hidden cards and satisfies the buffer guard. Once it has seen at least two holds and a hold rate of at least two thirds, it adds a four-point reveal bonus when it leads the projected round by at least six, has at most three hidden cards, and its opponent has exactly two hidden. Across 64,000 matches per player version, it activated on 6,378 turns against the buffer player and 428 turns against the patient player. The tested buffer retained its edge against this particular response.

The final reply and the historical forced-stock convention after 12 consecutive turns without a reveal both disable the new context-dependent weights and the behavioral probes. A rival about to close can benefit from an immediate opportunity regardless of any estimated tendency. All simulated ordinary decisions still use the engine's existing closing check.

## Reproducibility and uncertainty

Build in this directory and run each rival with its seed-block range. The executable emits one CSV row for each player version.

```sh
c++ -O3 -std=c++17 tactics.cpp -o /tmp/skyjo-tactics
/tmp/skyjo-tactics patient 32000 65100000
/tmp/skyjo-tactics keeper 32000 65200000
/tmp/skyjo-tactics responsive-keeper 32000 65300000
/tmp/skyjo-tactics buffer-hunter 32000 65400000
```

For every seed, the win share averages the two seat outcomes. The effect averages the within-seed difference between the variant and patient shares. Margins use 1.96 times the empirical standard error of these **block differences**, including covariance between strategies on the same deals. The final pair of effect columns uses the board-pressure policy as reference. Intervals are per comparison. State and turn counts within matches are descriptive and dependent. Activations count eligible turns, including turns on which the chosen move is identical to the baseline. Additional counters record actual discrepancies from a patient decision on the very same public board and offered draw. The hypothetical patient's result is computed only for diagnostics after the actual policy commits to a source.

The experimental harness includes the historical evaluator directly. For the patient and static-keeper opponents, the first 100 seeds in each run automatically check both seat assignments against the original full-match engine and require identical final scores. The original learning-free control scored exactly 50% in seat-swapped self-play. These policies do not optimize for the cumulative scoreboard, search multiple opponent replies, or demonstrate optimal play against human opponents.

[Runnable tournament](tactics.cpp) · [Full match and event data](tactics-results.csv)
