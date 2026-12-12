> **Archived (V1 historical study):** This guide describes the frozen V1 strategy (`1-2-keep2`) preserved for historical reference and has been **superseded by V3** ([current README](../../README.md) · [V3 Report](../../REPORT.md) · [archived V2 Guide](../v2/GUIDE.md)).

# Two-player Skyjo META guide

**On an ordinary turn, take a visible −2 through 1. Take a visible 2 only if you can put it on a 9 or higher. Once you have drawn from stock, keep any 2 or lower.** Put a kept card on your highest exposed card if that card is at least 7. Otherwise exchange into a hidden cell. Reject higher stock draws and flip one hidden card.

A **visible 2 with a 7 showing** is the easiest way to remember the distinction. Pass the visible 2 and see what stock offers. If you actually draw a 2, keep it and give up the 7. Before drawing you have the option of getting a better card. After drawing, your alternative is revealing a hidden card.

## Before using the table

1. **Look for a finish.** If either player has two hidden cards or fewer, use the closing guidance below. If the opponent has closed, this is your last move.
2. **Look down each vertical column on both boards.** If the offer matches one of your exposed cards or either of a rival's paired positive cards, check the clear, build and denial rules below. An unrelated pair elsewhere on the table is fine.
3. **Find H, your actual highest exposed card.** At least one copy of H must be safe to give away. It must sit outside a same-rank pair and must not complete an opposing positive pair. If your only 12 belongs to a pair, use tactical judgment for the turn. You also need one hidden cell outside a column with two equal exposed cards. With no exposed cards, use the low-H rule.

Check the incoming rank again after drawing. You can pass an ordinary discard and then draw a card that completes a column.

## All 15 cards

| Card | If it is the visible discard | If you already drew it from stock |
|---:|---|---|
| −2 | Take. Replace H if H ≥ 7, otherwise exchange into a hidden cell. | Keep. Replace H if H ≥ 7, otherwise exchange into a hidden cell. |
| −1 | Take. Replace H if H ≥ 7, otherwise exchange into a hidden cell. | Keep. Replace H if H ≥ 7, otherwise exchange into a hidden cell. |
| 0 | Take. Replace H if H ≥ 7, otherwise exchange into a hidden cell. | Keep. Replace H if H ≥ 7, otherwise exchange into a hidden cell. |
| 1 | Take. Replace H if H ≥ 7, otherwise exchange into a hidden cell. | Keep. Replace H if H ≥ 7, otherwise exchange into a hidden cell. |
| 2 | Take over H if H ≥ 9. Otherwise draw. | Keep. Replace H if H ≥ 7, otherwise exchange into a hidden cell. |
| 3 | Pass. Draw stock. | Reject. Flip a hidden card. |
| 4 | Pass. Draw stock. | Reject. Flip a hidden card. |
| 5 | Pass. Draw stock. | Reject. Flip a hidden card. |
| 6 | Pass. Draw stock. | Reject. Flip a hidden card. |
| 7 | Pass. Draw stock. | Reject. Flip a hidden card. |
| 8 | Pass. Draw stock. | Reject. Flip a hidden card. |
| 9 | Pass. Draw stock. | Reject. Flip a hidden card. |
| 10 | Pass. Draw stock. | Reject. Flip a hidden card. |
| 11 | Pass. Draw stock. | Reject. Flip a hidden card. |
| 12 | Pass. Draw stock. | Reject. Flip a hidden card. |

A hidden **exchange** puts the incoming card face up in the chosen cell and discards the old card. On a **reject**, discard the stock draw and turn up the card already in the chosen cell. You choose the cell before seeing what it holds.

## When the columns change the move

| What you see | What to do |
|---|---|
| A third copy for your unopposed positive pair | Favor the clear. Taking a 9 over the 11 in **9 · 9 · 11** removes 29 points. The 11 goes underneath the triple, leaving a 9 for the opponent. Check the closing score first if this is your last hidden cell. |
| Both players have the same positive pair | Compare the odd cards in the two columns. You will offer the opponent the matching rank when you clear. Favor clearing if your odd card is at least three points higher. Favor stock if theirs is at least three higher. With a smaller gap, use the two scores, other targets and turns left. Estimate an unknown odd card from the unseen deck, roughly five early. |
| The visible 4–12 can become your second copy | Find the best target **in the twin’s column**. If the exchange also saves points or breaks even, it is a good reason to take it. If it adds three or more points, favor stock. Small costs were unresolved. This comparison assumes time to build, no breakage of an existing positive pair and no known feed. |
| Your move would discard a card they want | Price their next turn. Throwing a 10 to **10 · 10 · 4** offers them 24 points. Check an alternative target, a cheap way to keep a drawn 10, or a clear that buries the 10. |
| You reject a stock draw | Flip outside an existing pair when possible. Preserve two exposed negatives. Completing a negative triple removes valuable negative points. For otherwise ordinary cells the tested rule flips beside the largest sum of exposed positive neighbors. The experiment could not reliably distinguish a flip next to one high card from a flip in a blank column. *(Significance caveat in [flip-target-results.csv](flip-target-results.csv): only `negative-pair` at −0.656 ± 0.246 pp was individually significant at 95%; all four positive/zero pair rows — `positive-pair-1-5` −0.044 ± 0.235, `positive-pair-6-12` −0.241 ± 0.258, `shared-positive-pair` −0.205 ± 0.237, and `zero-pair` −0.229 ± 0.252 — fell within 95% sampling noise individually.)* |

**Two 8s on each board.** Yours are beside a −1, theirs are beside a 12. Taking the third 8 clears 15 for you and offers them a 28-point reply. Favor drawing. Reverse the odd cards and the same visible 8 is attractive. In matched replays, clearing gained **3.85 ±0.79 percentage points** when your odd card was at least three higher. It cost **2.64 ±0.84 points** when theirs was at least three higher. These comparisons were made before either player closed. [Shared-pair replays](replay-method.md)

**Building with a 9.** Placing a 9 over an 11 beside your existing 9 saves two points and creates a pair. Placing it over a hidden card beside the 9 costs about four points early. In the first type of position, taking a second 8–12 while saving fewer than three points or breaking even beat stock by **1.01 ±0.44 points**. Adding at least three points cost **1.39 ±0.58**. These compare that placement with drawing stock. A different exchange can be better. [Pair-building data](pair-offer-results.csv). **Full-match null transfer (`meta-transfer.csv`):** When that pair-building overlay (`wide+pair`) was tested in full matches against `wide` (25,000 seed pairs × 4 rivals = 200,000 matches), it produced no statistically significant net gain (`+0.093 ± 0.126` pp vs `patient`, `−0.003 ± 0.129` pp vs `buffer`, `+0.057 ± 0.127` pp vs `mirror-counter`, `+0.008 ± 0.099` pp vs `brisk`; average `+0.039` pp). [Transfer data](meta-transfer.csv) · [Implementation](meta-play.cpp)

## When to speed up or wait

- **Two hidden on your side, at least two on theirs.** Estimate each board from its exposed sum plus the mean unseen card per hidden slot. If your estimate is positive and you trail or lead by eight or less, favor swapping onto an exposed card. That preserves two hidden cells and another chance to reject a poor draw without closing.
- **One hidden on your side.** Rejecting a stock draw or exchanging into the last hidden cell closes. Work out your finishing score, the discard you will leave and their strongest reply. A quick estimate allows them a five-point improvement, or the whole saving from a clear you hand them if larger. If your positive score could tie or lose after their reply, look for an exposed exchange to buy time. Closing at zero or below carries no doubling risk.
- **One last reply for you.** Their exposed closing total is known. If your finish ties or beats it, their positive score doubles. Include both cumulative totals when either can reach 100. A certain match win is worth taking even if its card is a 4 that the ordinary table passes. The online adviser enumerates all remaining ranks when you have one hidden cell and their cumulative plus undoubled closing score already reaches 100.
- **Opening the round.** The tested strategy turns up two cards in the same column. The chance of an immediate pair there is 6.26%. A fresh deck has 150 cards and mean 5.07. One third of it is 2 or lower. As cards are exposed, replace these estimates with the remaining counts when you can. [Deck and two-player rules](README.md#rules-that-determine-the-strategy)

## How much confidence to put in a cutoff

The final tournament compared 12 combinations of visible and stock cutoffs, then tested the selected guide against seven rivals on fresh seeds. Every rival faced 30,000 independent seed pairs, played once from each seat. That gives **420,000 full matches** for the selected strategy. Scores accumulate until someone reaches 100. Tied matches receive half credit. The ordinary lookup handled **41.92% of pile choices**. On other turns the simulated player valued actual exchanges, possible columns, opponent feeds and closing risk. The exact final-reply calculation in the web adviser is a separate enhancement.

**Tuning provenance & prose-vs-code caveats:**
- **Five-stage sequential tuning pipeline:** The 12-recipe league in [meta-league.cpp](meta-league.cpp) was the fifth stage of sequential tuning against the same four base rivals (`patient`, `buffer`, `mirror-counter`, `brisk`), preceded by: (1) 15 pocket tables in [pocket-policy.cpp](pocket-policy.cpp) ([pocket-discovery.csv](pocket-discovery.csv), [pocket-validation.csv](pocket-validation.csv)); (2) widening the table and testing the pair-building overlay in [meta-play.cpp](meta-play.cpp) ([meta-transfer.csv](meta-transfer.csv)); (3) 25 threshold variants in [meta-tune.cpp](meta-tune.cpp) ([meta-tune-discovery.csv](meta-tune-discovery.csv), [meta-tune-validation.csv](meta-tune-validation.csv)); and (4) 6 absolute stock keep ceilings in [meta-cap.cpp](meta-cap.cpp) ([meta-cap-discovery.csv](meta-cap-discovery.csv), [meta-cap-validation.csv](meta-cap-validation.csv)).
- **`META.md` prose vs `1-2-keep2` binary:** The `1-2-keep2` executable that produced [meta-league-validation.csv](meta-league-validation.csv) runs `play_wide(r, Rule::wide, ...)`, which falls back to plain `policy("patient")` (`counter = false`, no `Rule::pair`, no `transfer.cpp` shared-pair override) and delegates `≤ 2` hidden turns to `side_for("buffer")` (`counter = false`, fixed `reply_gain = 5.0`). Consequently, the shared-pair ≥3 clearing rule, visible 4–12 pair-building rule, and matching-clear closing-reply pricing described above are tactical recommendations from standalone replays rather than features compiled into `1-2-keep2`.
- **Historical `*-keep3` bug note:** In the original archived CSVs (`meta-league-discovery.csv`, `meta-league-validation.csv`, `meta-tune-discovery.csv`), `stock_target = 7`, `stock_gap = 5`, `blind_keep = 3` inverted `H = 7, x = 3` into a hidden slot instead of replacing `7`, handicapping `2-3-keep3` in the historical validation row. That inversion has been fixed in the archived C++ sources.

| Simulated rival | Match win share |
|---|---:|
| Patient player who prices pairs, discards and closing | 62.26% |
| Player who copies pairs and counters shared clears | 62.27% |
| Previous patient strategy with two-hidden buffer | 61.16% |
| Player who pays extra to reveal quickly | 70.61% |
| Stricter lookup, keeping stock only through 1 | 50.64% |
| More permissive lookup, keeping stock through 3 | 51.65% |
| Identical lookup and tactics | 50.00% |

Against the patient rival, the guide's 62.26% carried an approximate 95% margin of 0.35 percentage points. It gained **11.23 ±0.43 percentage points** over using the previous two-hidden strategy against that same rival on the same deals. Results against other selective strategies indicate how much the choice of opponent matters. They measure play against these programmed policies. The best response of a human who adapts across matches remains open. The simulator uses a stock draw to break long runs of non-revealing exchanges. The board adviser assesses a single turn without that history. [Final matchup data](meta-league-validation.csv) · [Selection data](meta-league-discovery.csv) · [Tournament implementation](meta-league.cpp)

An independent test replayed **11,980,800 match continuations** with specific ranks and forced alternatives. On the sampled mid-round boards, stock beat taking a visible 5–12, and rejecting a drawn 7–12 beat both tested exchanges across all five highest-card bands. Ranks **2–4** produced closer decisions. With an 11 or 12 showing, flipping a stock 3 led exchanging it over the high card by just **0.02 ±0.85 points**. Use the table as a repeatable match strategy. On a particular board, an immediate clear, a dangerous feed or a decisive finish can easily be worth more than that margin. [Rank replays and intervals](rank-replay.md) · [Flip targets](flip-target-results.csv)

The public Monte Carlo article by Houman was identified, but its full method and code could not be verified. Hohn's open-source implementation supplied a useful comparison for how to value a visible offer against all possible stock draws. The thresholds above come from the local tests. [External source audit](meta-sources.md) · [Houman’s article](https://hhouman.medium.com/using-the-monte-carlo-method-to-determine-the-best-strategy-to-win-at-skyjo-4fa57b1c350c) · [Hohn’s code](https://github.com/chadmhohn/skyjo-online)

To reproduce the first final validation row from this folder, run on a toolchain with the same standard-library shuffle implementation.

```sh
c++ -O3 -std=c++17 meta-league.cpp -o /tmp/skyjo-meta-league
/tmp/skyjo-meta-league test patient 30000 419400000 1-2-keep2
```
