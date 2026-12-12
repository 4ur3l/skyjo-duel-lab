> **Archived (V2 historical guide):** Preserved for historical reference alongside the frozen V2 finalists and **superseded by V3** ([current README](../../README.md) · [V3 Report](../../REPORT.md)).

# Two-player Skyjo META guide, V2

Gemini’s submitted policy scored **73.02%** against the patient opponent on 60,000 fresh complete matches. Its 95% interval was **72.68%–73.36%**, with zero stalls. The quick table covers ordinary turns. The measured result includes the placement, tactical and late choices below and the precise worksheet. [Research report](REPORT.md)

### Open in two different columns

Turn up the top card of column 1 and the top card of column 2. A lone exposed 8 now gives you two possible places for a second 8. Keep that column available by putting low cards together elsewhere.

### On an ordinary turn

Count each hidden card as **5**. Call **H** your highest exposed card that you can give up without breaking your own positive pair or feeding an opponent's positive pair. If every eligible exposed card would feed the opponent, the policy allows a feed and uses the highest eligible card. Apply the following table while you have at least two hidden cards and the opponent has yet to close. Check for a clear or a second copy first.

| Incoming card | On the discard pile | After you draw it from stock |
|---|---|---|
| −2, −1, 0, 1 | Take it | Keep it |
| 2 | Take over H if H is 9 or higher | Keep it |
| 3 | Draw stock | Keep over H if H is 9 or higher |
| 4 through 12 | Draw stock | Reject and flip |

**Where to put a kept card.** Replace H as soon as it is **3 or higher**. If your estimated board is already at least six points lower than theirs, use **4** as the threshold. Otherwise, when H is below the applicable threshold, exchange into a hidden cell. Group low cards in a column, leave lone high cards room to form pairs, and avoid putting identical negatives together. Among tied high cards, replace one in a mixed column first.

**Which hidden card to flip.** Prefer a column without an exposed pair. Look for the largest sum of positive neighbors. If every flip is underneath a pair, choose a positive pair before a zero pair, and a zero pair before a negative pair. The adviser breaks equal choices in board order.

### When a column changes the decision

1. **You can clear.** For ranks 3–12, favor a clear that removes at least six points. For a pair of 1s or 2s, require ten. If both players hold that pair, take the visible third copy to clear when your odd card is **at least two higher** than theirs. If you drew the third copy, rejecting it would also hand it over. Clear when your odd card is no more than four lower than theirs. With a larger deficit, first look for a placement that denies their clear.
2. **You can build a second copy.** With at least three hidden cards and time left, build a pair of 3–12 beside its twin. Count the cost as *incoming minus displaced*, with a hidden target worth 5. For a visible 3–8, 9–10 or 11–12, you may spend up to **2, 3 or 4** points respectively. For a stock draw the budgets are **4, 5 or 6**. Preserve existing positive pairs, avoid feeding an opponent's positive pair with the displaced card, and avoid leaving a low odd card (2 or lower) in the new pair's column. If the opponent already holds the pair you want to copy, your budget is **zero**.
3. **Rejecting would give them a large clear.** If the stock card would complete an opponent's column worth at least 12, look for an exchange that keeps it off the pile. Credit the denial at three-quarters of their saving above four points. Add your own saving, add 2.5 if next to a twin, and subtract the same feed cost for the card you would discard. Use the best positive option. *(Note: the frozen V2 implementation in `gemini/policy.hpp` prices the displaced card and does not check whether the denial placement itself clears a column and returns that rank to the top of the pile; see [WORKSHEET.md](WORKSHEET.md) and the V3 fix in [../../REPORT.md](../../REPORT.md).)*

**Example.** A 9 is showing. You have **9 · 7 · ?**. Putting the 9 over the 7 costs two, within the visible-9 budget of three. If your opponent already has **9 · 9 · 12**, that two-point cost exceeds the zero budget for copying their pair. Draw from stock unless you have another qualifying play. If you later both hold two 9s, compare the odd cards again before handing over the third copy.

### When to change pace

- **You have exactly two hidden cards.** If they have at least two, your estimate is positive, and you trail or lead by eight or less, favor exposed exchanges. Use H of **4** for low cards, take a visible 2 over **6 or higher**, and keep a stock 3 or 4 over H if the saving is at least **five**.
- **They are close to finishing.** If they have one hidden and their estimate is at most six above yours, or two hidden and their estimate is at most two above yours, stop building speculative pairs. Take a visible 2 or 3 over **8 or higher**. Keep a stock card that saves **four or more** over H. Use H of **5** for routine low exchanges, or **4** if the two-hidden condition above also applies.
- **You have one hidden card.** Compare keeping it hidden with two ways of closing: replacing it with the incoming card gives a known finish, and rejecting a stock draw gives an uncertain finish. Estimate the opponent's final reply, including a clear or low discard you hand them. A tie doubles your positive score. When doubling would erase your lead, even an unattractive face-up exchange can be worthwhile. With repeated face-up exchanges, the policy starts penalizing delay after 24 turns and applies a much larger penalty at 56.
- **They have closed.** Work from their actual round score and both cumulative totals. A final move that ties their positive score doubles it. If that wins the match, the usual cutoff for the visible discard has little relevance. The board adviser compares placements, reveals, doubling and the 100-point line.

**A real last-card decision.** Your last column is **4 · 9 · ?** and your other three columns sum to one. You draw a 2. Replacing the hidden card would close at 16. Putting the 2 over the 9 takes seven points off your board and leaves the finish open. On this recorded board, both running totals were zero and the opponent still had three hidden cards. V1 closed. V2 took out the 9. The exact endgame comparisons are in the [decision worksheet](WORKSHEET.md).
