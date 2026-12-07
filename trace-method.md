# Public decision opportunities in two-player Skyjo

Across **80,000 complete matches**, the existing simulator played **424,085 rounds** and took **12,158,876 turns**. The observers counted **11,722,292** ordinary turns with free choice between the public discard and stock. The other turns were final replies or turns on which the existing anti-loop rule selected stock. An ordinary turn that closes a round is included because the opponent still gets one reply.

## Behaviors that can be seen across the table

| Decision on an ordinary turn | Eligible turns | Observed action | Rate |
|---|---:|---:|---:|
| A positive face-up discard can clear your column; opponent has no pair of that rank | 157,037 | 129,059 accepted that exact discard and cleared | 82.2% |
| Both players can clear with that same face-up discard | 9,760 | 6,426 accepted it and cleared first | 65.8% |
| Both players have a unique pair of this rank and both third cards are exposed; yours is higher | 3,572 | 2,894 cleared first | 81.0% |
| Same conditions; yours is lower | 3,577 | 1,903 cleared first | 53.2% |
| The public discard can clear your column over an exposed card that would complete the opponent's positive pair | 7,065 | 6,372 took the discard and buried the wanted card | 90.2% |
| A positive column clear made by any exchange or flip left its rank on top for an opponent with a matching pair | 18,221 | 15,320 replies took it and cleared | 84.1% |
| Any move left a positive rank on top that could clear the opponent's pair | 181,324 | 145,807 replies took it and cleared | 80.4% |
| Two hidden cards remained and a face-up swap was available | 911,525 | 253,109 moves preserved both hidden cards | 27.8% |

Pooled frequencies weight each eligible turn once across the five matchups. Different policies reach different positions. The rates describe their choices. Conditional replays and fresh policy matchups are needed for match-win effects.

A burial opportunity occurred on about **one ordinary turn in 1,659**, or 4.2% of the 166,797 public positive-clear opportunities. After a successful burial, the opponent took the newly exposed top rank and cleared in **261 of 6,372** cases (4.1%). The buried rank was always unavailable from the discard pile on that reply. The 4.1% concerns the different rank placed on top by the clear. This does not estimate the value of the burial compared with the available alternatives.

## Which actions reveal a player's style?

When the visible discard could form your first positive pair at a rank the opponent had already paired, the dedicated mirror player did so **4,369/6,794** times (64.3% ±1.2 percentage points). Its patient opponent did so **1,919/7,211** times (26.6% ±1.0). These are rates of deliberate take-and-place actions available from public information before drawing. They exclude coincidental pairs from flips and stock draws.

Define an expensive pair as two exposed 8s through 12s in the same column. Define a cheap offer as a visible discard of 2 or lower. Whenever a player has both, breaking a pair is legal and saves at least six raw points. Other actions may be better, including replacing a separate high card or drawing a third copy from stock.

| Patient player's opponent | Eligible cheap offers to that opponent | Kept every existing expensive pair through the turn | Took the public offer and broke a pair |
|---|---:|---:|---:|
| Pair-builder | 20,906 | 97.6% ±0.2 pp | 1.5% ±0.2 pp |
| Greedy | 596 | 2.2% ±1.2 pp | 97.8% ±1.2 pp |

For the pair-builder, restricting to states where an expensive pair member was tied for the highest exposed value still yielded only **310 cheap breaks of that highest value in 19,838 opportunities** (1.6%). The greedy player made **583/583**. The greedy policy breaks pairs early and consequently offers fewer observations. Retention and taking the cheap break are not exact complements: for example, the player can draw stock and clear the column.

Repeated observations were scarce within a single match. The pair-builder received at least one qualifying cheap offer in **8,691/16,000** matches (54.3%) and at least two in **5,577/16,000** (34.9%). The greedy player did so in **583/16,000** (3.6%) and **13/16,000** (0.08%) respectively. Even a sharp difference in conditional behavior can take several matches with the same person to observe.

In the patient versus patient-no-denial matchup, the patient player left a wanted rank on top on **17,301/562,632** turns (3.08% ±0.04 pp) when the opponent had any visible positive pair. The player lacking the denial term did so on **29,369/520,327** such turns (5.64% ±0.06 pp). These include unexpected discards from swaps into a hidden cell. The measure records the offer that actually reached the other player, regardless of intent.

## A recorded example

In seed 130000009 of patient versus mirror, seat A = 0, round index 4, turn index 8, the mirror player's first column was **3, 3, 6**, its opponent's was **6, 6, 2**, and the top discard was **3**. It took the 3 and cleared, burying the 6 and leaving a 3 on top. Its opponent drew a 9 from stock, discarded it, and flipped slot 4. Handing over a 6 instead would have given the opponent the option of removing 14 raw points. [Public sample decisions and replies](trace-sample.csv)

## Sampling and reproduction

Five matchups used 8,000 independent starting seeds apiece, each played twice with seats swapped. All matches used the original policy and scoring functions. Starts for the five seed ranges were 130000000, 131000000, 132000000, 133000000, and 134000000. Each interval in the per-policy rate file is a normal-approximation 95% margin for a ratio of event totals. Its standard error uses the pair of full matches on a seed as one independent cluster, including eligible repeats in the same round. The pooled rates above serve as descriptive frequencies. No stock was recycled.

The sample file saves the first three illustrations of each opportunity per player and matchup, combining labels when one turn qualifies more than once. Its rows include both public grids, discard, remaining counts, disclosed stock draw if chosen, the actual move, and the following player's response. Its target lists enumerate the relevant alternative targets for the visible discard. All legal swap targets can also be recovered from the nonempty grid slots. A slot index is zero-based, grouped in four consecutive columns of three. In grids 20 means hidden and 21 means removed. Remaining counts are ordered from −2 to 12. The sample's intentional balancing by opportunity makes it unsuitable as a frequency estimator. [Opportunity rates and cluster margins](trace-rates.csv) · [Match and seed counts](trace-runs.csv)

The focused endgame export contains up to the first 1,000 matching seat-matches per matchup with exactly one face-down responder card and a closer whose cumulative plus raw score already reaches 100. There were 14,405 eligible matches across the 80,000 (18.0%). The 5,000 selected snapshots contain only information available before the responder chose a pile. A deal seed and seat identify each replay; both seats can share a seed. [Endgame states](trace-endgames.csv)

Run the Python collector from this folder. It generates a temporary read-only instrumented build of the existing C++ simulator and writes four CSV files. Replaying all 80,000 production matches with the original uninstrumented executable reproduced the wins, ties, turns, rounds, stock recycles, and anti-loop counts in all five matchups. The final checks verified endgame stock/grid encodings and the one-to-one correspondence between each dangerous offer and a reply observation.

```sh
python3 trace.py
```

[Collector](trace.py) · [C++ observers](trace.cpp)
