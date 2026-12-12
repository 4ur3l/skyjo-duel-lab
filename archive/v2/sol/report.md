# Classic two-player Skyjo research

[Policy implementation](policy.hpp) · [Run ledger](audit.csv) · [Experiment runner](experiment.cpp)

The frozen policy scored **69.1446%** match-win share against `patient` over **60,000 fresh seat pairs** beginning at seed **1100300000**. Its approximate 95% interval was **68.9012% to 69.3879%**. The lower bound exceeded 64% by **4.90 percentage points**.

| Run on these deals | Wins | Ties | Losses | Stalls | Share |
|---|---:|---:|---:|---:|---:|
| Frozen policy, run 247 | 82,663 | 621 | 36,716 | 0 | 69.1446% |
| Arena V1, run 248 | 64,180 | 598 | 40,141 | 15,081 | 53.7325% |

A separate 1,000-pair run checked every frozen action against the selected research configuration, including the certain-win overlay. All actions agreed. The parity run reused discovery seeds. The frozen `policy.hpp` SHA-256 is `19e517b4e785493a3731a140aa69d49c5376b8c310cd6e34eba45873232fe13d`.

## Play sheet

Use the **ordinary rule** while each player has at least three hidden cards. Use the **late rule** as soon as either side has two or fewer hidden cards, when the opponent has closed, or when the round has gone **24 turns without revealing a new cell**. In that last case, restrict your choices to actions that reveal a hidden card, including your last. If the opponent has already closed, play the final reply normally.

Reveal the top two cards of the leftmost column at the opening. Throughout the sheet, scan columns from left to right and cells within each column from top to bottom. Keep the first equally rated choice. Score an unknown cell as **5** in the estimates. Removed columns score zero.

### Ordinary turns

| Offer | Default move |
|---|---|
| Visible discard −2 through 1 | Take and exchange using the target below. |
| Visible discard 2 through 12 | Draw from stock. |
| Stock draw −2 through 2 | Keep and exchange using the target below. |
| Stock draw 3 through 12 | Reject and reveal a hidden cell. |

**Exchange target.** Skip exposed cards that belong to an equal pair in their own column. For each remaining exposed card, start with its rank. If discarding it gives the opponent a clear, subtract the clear saving above five points. The clear saving is twice the matching rank plus their odd card, using five for a hidden odd card. Use the largest saving if they have two such columns. Consider ranks zero and above for this calculation. Choose the exposed card with the largest adjusted value if its printed rank is at least **4**. Otherwise choose the first hidden cell outside an exposed pair, or the first hidden cell if every hidden cell is beside a pair. If the hidden target would clear a negative triple, use the best eligible exposed target when one exists.

**Clear or build instead.** Apply this check to the visible discard before choosing a pile, and apply it again to the actual stock card if you draw.

- If the incoming card completes a triple, calculate the value removed as the old cell value plus twice the incoming rank. Subtract the opponent's clear saving above five if they can clear with that rank. Choose the clear with the greatest resulting saving if it saves **at least 4**. The cleared rank is the next discard.
- Otherwise consider forming a pair with an incoming rank of **0 or higher**. The placement must save points or break even before bonuses, and it must preserve any existing pair. Rate it by points saved plus **35% of twice the incoming rank plus five**, less the same opponent feed cost if you release an exposed card. A hidden exchange carries zero feed cost for this ordinary calculation. Use a build with merit of at least **1** if there is no default exchange or if it meets or beats the default exchange's immediate saving after feed cost.

**Reject target.** Reveal beside the largest sum of positive exposed neighbors, preferably outside any exposed pair. With every hidden cell beside a pair, favor a nonnegative pair first, with the highest neighbor sum breaking ties. For example, offering an 8 into an opposing **8 · 8 · 4** costs 15 in the ordinary rule. Clearing your own **8 · 8 · 10** still nets 11. If your odd card is −2, the clear nets −1 and the rule passes it.

### Late turns

Add each board's exposed cards and five per hidden card. Write down the strongest opposing clear saving for each rank. For the stock reference cards, compare the best ordinary exposed exchange, a hidden exchange, and a reject. Check matching columns separately. An ordinary exposed exchange has the same rank order across incoming cards that match neither neighbor.

1. **Points saved.** On an exchange, take **old minus incoming**. If it clears a triple, also add **three times the incoming rank**. On a reject, points saved are zero unless the hidden cell is beside an exposed pair. In that case, credit **three times the pair rank divided by 15**, including the loss for clearing negative cards.
2. **Discard cost.** Before anyone closes, price each rank at **70% of the opposing clear saving above four**, floored at zero. For a known discarded rank subtract that cost. A clear releases its matching rank. For a hidden exchange without a clear, subtract the deck average of those costs. Zero has weight 1/10, −2 has weight 1/30, and each other rank has weight 1/15. A reject releases the stock card, with a 1/15 chance that an exposed pair next to the chosen flip clears and releases the pair rank instead. Subtract the corresponding weighted cost.
3. **Two-card buffer.** Subtract **3** for using any hidden cell when you have exactly two hidden cards, the opponent has at least two, your projected score is positive, and their projected score is at most eight above yours. Skip this adjustment after a close or during the 24-turn rule.
4. **Pairs.** Before anyone closes, and when the action leaves your round open, credit a new nonnegative pair with **15% of twice its rank plus its odd card**. Subtract that same value for an old pair lost on the exchange. A reject with unequal neighbors gets 1/15 of the value of each exposed nonnegative neighbor's prospective pair.
5. **Closing first.** If you use your last hidden cell, call your projected score minus the action's points saved **your finish**. Subtract five from the opponent's projected total and then subtract your finish to get your **lead**. Add **0.7 × lead**, bounded between −12 and +8. Also subtract the positive part of your finish, capped at 30, multiplied by **(6 − lead) ÷ 12**, bounded between zero and one. This second term prices the possible doubling. A projected finish of 14 against an opposing estimate of 26 gives a lead of seven and a closing bonus of 4.9 with zero estimated doubling cost.
6. **Final reply.** Feed, buffer and future pair values are zero. If the closer's round score is positive, add **65% of that score multiplied by the chance you tie or beat it**. For a known ending use chance zero or one. Otherwise start at 50%, then add **half of (closer's score + 0.5 − your projected finish) ÷ (6 + your remaining hidden count)** and bound it between zero and one. A reject still has the uncertainty of the cell turned up.

**Choose a pile.** Rate the best placement of the visible discard. Pretend you drew a **0** and then pretend you drew a **7**. In each case rate the best exchange or reject. Take the discard if its merit **exceeds** two points plus one third of the best score for 0 and two thirds of the best score for 7. Otherwise draw. After drawing, use the highest-rated exchange or reject for the actual rank. Scan each cell's exchange before its reject.

**Lock a match win.** On the final reply with one hidden cell, if the opponent's running score plus their undoubled round score is already at least 100, check for a certain match win before applying the pile or stock threshold. When placing into that last hidden cell, compute both final scores directly. With an exposed exchange or a reject, use every still-possible rank for the one hidden card, including any triple it would clear. Take or keep a move that wins in every such case. If several lock a win, the implementation favors the one with lower mean raw points using the remaining rank counts. This tie-break changes the finish of a match that is already won. Double a positive closer score if it ties or exceeds the responder's score.

## Tests and hypotheses

The frozen early rule keeps the V1 idea of declining middling ranks, extends it to tactical positions with a specific clear and build check, and lowers the safe exposed target from seven to four. The tested hypothesis was that a strong low card on an exposed 4–6 can preserve a future chance to reject and discover a hidden card. Lower rank pairs were eligible for builds because the odd card can be the majority of the column's remaining burden, and zeros have 15 copies. The late rule was evaluated separately because feeding a reply, closing, and score doubling can be worth more than the immediate card savings.

The rows below show the principal discovery comparisons. The full counts and parameters for each row are in the ledger. Percentages in this table are match-win shares.

| Change tested | Seat pairs | Run IDs | Share |
|---|---:|---|---:|
| V1-style thresholds with a limit of 12 or 24 quiet turns | 8,500 each | 11, 12 | 60.118%, 60.494% |
| Ordinary starting rule with a 24-turn limit | 8,500 | 13 | 61.518% |
| Accept ordinary visible 3, or keep stock only through 0 | 6,000 each | 24, 32 | 57.604%, 53.692% |
| Allow pairs from rank 0, or lower the exposed target to 4 | 6,000 each | 37, 40 | 64.096%, 64.217% |
| Combine the lower exposed target and low pairs, with no ordinary visible 2 | 7,500 | 103 | 65.750% |
| Late scorer at default settings, or with a two-point premium to take | 6,500 each | 122, 157 | 65.123%, 67.208% |
| Raise the doubling charge cap from 12 to 30 with that premium | 8,500 each | 179, 191 | 67.418%, 68.591% |
| Reduce late pair value from 25% to 15% | 8,500 | 213 | 69.097% |
| Use two stock reference ranks, or four without the extra clear adjustment | 8,500 each | 217, 221 | 69.235%, 69.000% |

An exposed threshold of 12 scored 53.046% in run 52. Pair eligibility floors of 1 and 2 produced small changes on the refinement deals, so the frozen policy retained zero pairs. The highest doubling caps tested scored almost the same as 30 on the shared deals. The exact terminal reply and the guaranteed-win-only overlay had small effects in runs 212 and 210. The frozen version uses the guaranteed-win-only check because a player can evaluate it directly from both running totals and possible ranks for one cell.

The two hidden buffer was already suggested in V1. The larger late-round findings were to price more of the possible double and to demand a better discard before giving up the stock option. The stock estimate with two sample ranks takes the low third of the deck and the higher two thirds as separate cases. It is an approximation intended for table play.

## Method and limits

- Every trial used `arena::run(candidate, arena::baseline("patient"), seat_pairs, first_seed)` under Apple clang 21. The arena swaps seats on each deal. The observation used for the interval is one seed pair's average across both seats. Win, tie, loss and either type of stall earn 1, 0.5, 0 and 0. The reported approximate two-sided 95% interval is the mean plus or minus 1.96 seed-pair standard errors.
- Most discovery variants reused the same deals for their screen. The audit marks overlapping run IDs, including repeat benchmarks and the action-parity run. Discovery intervals describe individual rows. Model selection makes the top discovery row optimistic. The frozen run used a fresh block within the assigned range. The linked files allow a separate validation by the parent.
- The strategy uses only visible boards, discard or drawn ranks, cumulative scores and other public state in the supplied view. The quiet rule reads the round's public reveal history. The certain-win overlay uses public remaining counts only to rule out impossible hidden ranks. Ordinary and late placements use a hidden estimate of five regardless of those counts.
- The game arena censors rounds after 96 turns without a reveal. The proactive 24-turn rule made stalls avoidable in the tested policy. The original tagged simulator used an anti-loop intervention of its own, so its historical 62.26% used a different stall treatment from the fresh V1 comparator.
- The simulated opponent is the supplied patient player. The study measures performance against that policy under the arena's opening, recycling, scoring and finish rules. Human adherence, other opponents, and accuracy of the simple round-score projection remain unmeasured.

## Audit accounting

The ledger contains 248 simulator invocations with unique run IDs. It records a `started` event and then an outcome event. The 246 complete outcome rows cover **1,849,250 seat-pair executions** and **3,698,500 matches**, with deliberate reuse across variants. Three complete smoke or parity rows account for **1,250 pairs** within that total. Runs 1 and 2 completed the simulator but their output parser failed while recording the counts. Their partial rows show the **100** and **6,000** requested pairs separately, with counts reconstructed from deterministic repeats in runs 3 and 4. Those reconstructed rows are excluded from the complete-execution totals and supply no additional independent evidence.

For reproduction, `sweep.py` lists the scripted parameter screens. Initial smoke and threshold runs also give their exact parameters and seed bounds in the ledger. The independent sample size for the frozen interval is 60,000 seat pairs.

Reproduce the frozen confirmation from this directory on a toolchain with the same standard-library shuffle.

```sh
c++ -O3 -std=c++17 -Wall -Wextra experiment.cpp -o .experiment
python3 run.py confirmation-repeat frozen 60000 1100300000
```
