# Ordinary two-player Skyjo turns, rank by rank

**Pass a visible 5 through 12 and draw stock. If you have already drawn a 7 through 12, reject it and flip.** Those choices beat both tested exchange targets at every exposed-high band on the sampled boards. Even with an 11 or 12 showing, passing a visible 6 gained **1.52 ± 0.85 percentage points of match win share** over putting it on that high card. Rejecting a stock 8 and flipping gained **1.18 ± 0.72 pp** over replacing the 11 or 12, and **1.81 ± 0.68 pp** over replacing a hidden card.

**Where a low card goes depends on what you can remove.** With a highest exposed card of 4 or less, taking a visible 0 into a hidden slot won **2.05 ± 0.87 pp** more than drawing and **1.04 ± 0.82 pp** more than placing it on the highest exposed card. With an 11 or 12 showing, putting that same visible 0 on the high card beat drawing by **2.86 ± 0.87 pp** and beat blind placement by **0.86 ± 0.79 pp**. The quoted uncertainties are paired, approximate 95% margins from the second cohort.

These are mid-round decisions with four to eight hidden cards on each board and no exposed vertical pair on either board. A pair, an imminent finish or the final reply changes the decision. A blind target may *make* a pair under the rules below.

## What won at each rank

Each cell gives **visible discard / observed stock draw**. **H** exchanges onto your highest exposed card. **B** exchanges into a hidden slot. **D** passes the visible card and draws stock, then chooses where to play or whether to reject the draw. **F** rejects the observed stock card and flips a hidden slot. Several letters mean that the experiment left multiple actions in contention.

| Incoming rank | Highest ≤4 | Highest 5–6 | Highest 7–8 | Highest 9–10 | Highest 11–12 |
|---:|:---:|:---:|:---:|:---:|:---:|
| −2 | B / HB | HB / HB | HB / HB | H / HB | H / HB |
| −1 | B / B | H / HB | HB / HB | HB / HB | HB / HB |
| 0 | B / B | HB / HB | HBD / HB | HB / H | H / HB |
| 1 | B / HB | HBD / HB | HBD / H | HB / HB | HB / HB |
| 2 | BD / B | HBD / HBF | HBD / HB | HBD / HB | HD / HB |
| 3 | BD / BF | HD / HBF | D / HBF | HBD / HBF | HBD / HF |
| 4 | D / BF | D / HBF | D / HF | HD / HF | HD / HF |
| 5 | D / F | D / F | D / HBF | D / F | D / HF |
| 6 | D / F | D / BF | D / F | D / F | D / HF |
| 7 | D / F | D / F | D / F | D / F | D / F |
| 8 | D / F | D / F | D / F | D / F | D / F |
| 9 | D / F | D / F | D / F | D / F | D / F |
| 10 | D / F | D / F | D / F | D / F | D / F |
| 11 | D / F | D / F | D / F | D / F | D / F |
| 12 | D / F | D / F | D / F | D / F | D / F |

The table drops an action when a rival action has a higher estimated match win share in cohort A and the paired difference in cohort B exceeds 1.96 standard errors in the same direction. A surviving action can still have a lower point estimate. For example, with an exposed 11–12 and stock 3, flipping beat the high exchange by only **0.02 ± 0.85 pp**. The table retains both. In that same cell, both beat the blind exchange in cohort B. Cellwise intervals permit individual comparisons and carry no simultaneous 95% guarantee across the chart.

## Independent check of practical rank ranges

On a third set of 1,280 fresh boards per exposed-high band, test −2 through 1, 2–4, 5–6 and 7–12 as groups. For each board and range, sample 24 ranks uniformly with replacement and run both decisions, all three actions, on conditional worlds. This adds 3,686,400 completed match continuations. These averages give equal weight in expectation to each rank in a range. They can distinguish a broad default even when a particular rank is close. A letter survives below if no other action beats it by 1.96 paired standard errors on this fresh cohort.

| Highest exposed | Incoming −2 to 1 | Incoming 2–4 | Incoming 5–6 | Incoming 7–12 |
|---|:---:|:---:|:---:|:---:|
| ≤4 | B / B | D / BF | D / F | D / F |
| 5–6 | HB / HB | D / HBF | D / F | D / F |
| 7–8 | HB / HB | D / HF | D / F | D / F |
| 9–10 | HB / H | HD / HBF | D / F | D / F |
| 11–12 | H / H | HD / HF | D / F | D / F |

- **−2 through 1.** On average, keeping the card beat drawing or flipping at every high band. Blind placement beat high placement when the exposed maximum was ≤4, by **0.99 ± 0.48 pp** for visible cards and **0.94 ± 0.46 pp** for stock cards. With an 11–12 exposed, using the high slot won by **0.71 ± 0.42 pp** and **0.69 ± 0.41 pp**, respectively. The target choice was less distinct in the middle bands.
- **2 through 4.** Passing the visible card won on average through an exposed maximum of 8. With a 9–12 showing, the high exchange remained competitive. For the stock decision with an 11–12 showing, replacing the high card led flipping by only **0.20 ± 0.45 pp**, while both beat blind placement. Use the individual-rank results for specific offers.
- **5 through 12.** Drawing for visible cards and flipping for stock cards each beat both exchanges in both tested ranges for all five high bands. The narrowest stock 5–6 comparison came with an 11–12 showing. Flipping beat replacing that high card by **0.54 ± 0.42 pp** on average, although an individual stock 5 or 6 remained unresolved in the exact-rank table.

Removing boards on which either target could form a positive pair gave nearly the same upper-rank decisions. In the exact-rank replication screen, two cells then also retained H alongside the pass or flip. These were visible 9 with a 9–10 exposed, and stock 7 with a 7–8 exposed. The smaller conditional samples had 493 and 508 boards in cohort B, respectively. [Rank-range results](rank-replay-ranges.csv) · [Exact-rank sensitivity rows](rank-replay-b.csv)

## How the turns were sampled

Source matches use the replay engine's patient player against its mirror player and run until a score reaches 100. At a patient turn, the immediately preceding opponent must have exchanged into a hidden slot without clearing the column. The displaced hidden card becomes the new public discard. Source selection uses each player's exposed grid, the number of hidden cards and public history. Each player must have four to eight hidden cards and neither can have two matching exposed ranks in one live column. Before revealing the displaced card, at least two unidentified copies of every rank must remain, so every study observation is feasible.

In each independent match take the first qualifying turn in each highest-card band, stopping collection for that band at its quota. One match supplies at most one board to a given band, and it can supply another band. Both exact-rank cohorts used 768 boards per band and 12 paired worlds per board, rank and decision. This gives 2,764,800 three-action comparisons and 8,294,400 completed match continuations across the two cohorts. A band shows what happens on its sampled boards with each rank supplied in turn. It does not estimate how often that rank shows up in actual play. In the 5–6 band, about four in five highest cards were 5s. The board summary reports the exact mix and scores. [Board composition](rank-replay-boards.csv)

**Visible discard.** Return the naturally displaced card at the top of the pile to the unidentified multiset, then withdraw the rank being tested and display it in the same position. The opponent had committed to the exchange before seeing the displaced card. The older pile, exposed grids, current match scores and stock size remain as dealt. Uniformly shuffle the remaining unknowns into all hidden grid slots and the stock. The three actions share this world. The player who passes gets the normal patient stock policy with all its conditional options, including taking a favorable card into any legal slot.

**Observed stock draw.** Keep the actual exposed discard and history from the source turn. Withdraw one copy of the specified stock rank from the public unseen multiset *before* assigning any hidden slot or remaining stock position. Restore the reserved card at the top of the stock for all three actions. This samples the conditional hidden world without replacement. The forced draw can be studied even on boards where the patient policy would have taken the original discard.

**Targets.** For H, select the highest exposed value. Among equal highs, prefer a slot where the incoming card forms a new positive pair. For B, select a hidden slot where the incoming card forms a positive pair if possible. Then prefer the hidden target with the most hidden column neighbors. F uses the same hidden-neighbor preference without a rank-match preference. Break remaining ties in grid order. All choices can be written down from the public board and the offered rank. For example, the blind choice never compares actual face-down card values. The exact-rank CSVs also report a sensitivity subset where neither fixed exchange can form a new positive pair.

**Outcome and uncertainty.** Resume the normal patient and mirror policies after the first action, with standard column clearing, final reply and positive-closer doubling on a tie or loss. Compare ultimate match win share, counting a match tie as half a win. The secondary measure is the opponent's round points minus the patient's, after doubling. Within a world, arms share the original stock order and future-round seeds. Future starters still depend on actual closers. Each paired difference is averaged over worlds on a board, then across independent source matches within that band. The standard error is the sample standard deviation of board-level means divided by the square root of the board count. Reusing a board across ranks or bands creates dependence across rows.

## Reproduce

```sh
c++ -std=c++17 -O3 rank-replay.cpp -o /tmp/skyjo-rank-replay
/tmp/skyjo-rank-replay --check
/tmp/skyjo-rank-replay 79402117 768 12 rank-replay-a.csv
/tmp/skyjo-rank-replay 81240731 768 12 rank-replay-b.csv
/tmp/skyjo-rank-replay 83604193 1280 24 rank-replay-ranges.csv --ranges
/tmp/skyjo-rank-replay --describe 79402117 768
/tmp/skyjo-rank-replay --describe 81240731 768
```

The check conserved the full deck and unseen counts on 300 conditional worlds, reproduced every assignment after erasing the original private deal, and matched all 900 forced-action results against the existing uncached full-match replay. CSV win shares and their standard errors are proportions. Multiply by 100 for percentage points. Gap columns are round points. The final contrast is draw-or-flip **minus** high. [Cohort A](rank-replay-a.csv) · [Cohort B](rank-replay-b.csv) · [Range cross-check](rank-replay-ranges.csv) · [Simulation source](rank-replay.cpp)
