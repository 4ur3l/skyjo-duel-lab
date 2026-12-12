> **Archived (V1 historical study):** This document is preserved for historical reference and has been **superseded by V3** ([current README](../../README.md) · [V3 Report](../../REPORT.md) · [archived V2 Report](../v2/REPORT.md)).

# How to win at two-player Skyjo

**Historical V1 guide** · [Current V3 README](../../README.md) · [V3 Report](../../REPORT.md) · [Archived V2 turn guide](../v2/GUIDE.md) · [Archived V2 tournament report](../v2/REPORT.md) · [Frozen V1 META guide](META.md).

For the classic 150-card Magilano game, with three identical face-up cards in a vertical column removed. The best policy in this study took good exchanges, built cheap positive pairs, and kept the last card hidden when closing would give the opponent a profitable reply. It won against every opponent in its nine-matchup validation set. The original comparison covers 312,000 complete matches, including 180,000 played on fresh seeds after selecting the patient policy. A game-theoretic optimal strategy for every deal remains open.

The follow-up study found a benefit from preserving two hidden cards in close rounds and tested when matching pairs on opposite boards favor clearing or waiting. [Strategy discovery report](strategy-discovery.md)

## A turn at the table

1. **Look across the table first.** Which discard would clear their most expensive pair? If they have two 10s above a 4, handing them a 10 offers a 24-point reduction. If you clear a column yourself, its number becomes the discard they can take.
2. **Compare the face-up offer with drawing from stock.** With a 12 showing, taking a 4 saves eight certain points. With only a 1 and a 2 showing, the same 4 is usually worth passing. A stock draw lets you keep a low card and reject a high one.
3. **Make a positive pair when it costs little.** If you can put the same card into either of two equally good slots, align it with its twin. Take a third 8 to erase a column worth twenty-plus points. If the opponent is close to finishing and you can replace one of two 8s with a 0, take the eight-point saving seriously.
4. **Keep control of the last reveal.** With one card face down, putting a drawn card over a *face-up* card buys another turn. Throwing a stock draw away forces you to flip. Before closing, work out what the opponent can do with the exact discard you leave. When your score is low and their best reply still leaves them behind, close and cut off their recovery.
5. **At 90-plus, add the round to the scoreboard.** If the match can end now, choose the line with the best chance of finishing below the opponent. A move that improves your average round score can still cost you the match.

## Rules that determine the strategy

Each player gets 12 unseen cards, arranged in four columns of three. Turn two cards face up per player and turn one stock card face up to start the discard pile. The higher sum of the two exposed cards starts the first round. The previous round's closer starts subsequent rounds.

On each turn, take the visible discard and exchange it for any live card in your grid, or draw from stock. After seeing a stock card, you may exchange it for any live card, or discard it and flip one face-down card. An exchange puts the newly acquired card face up and the replaced card on the discard pile. You must commit to a face-down target before seeing it.

A fully exposed vertical triple of the same value is discarded **on top of** the card just discarded. The first player with no face-down cards closes. The other player takes exactly one turn, then reveals everything. Clear completed columns before scoring. Add the remaining cards in each grid. A closer with a positive round score doubles it if the opponent scores **the same or lower**. Once either running total reaches or exceeds 100, the lower cumulative score wins. [Magilano’s English rulebook, pp. 2–3](https://debordspelbar.nl/wp-content/uploads/2025/01/Skyjo-rules-of-the-game-EN.pdf) · [French booklet with deck counts on the back cover](https://www.ludoasis.fr/catalogue/fichiers/3357/files/Skyjo%20regle.pdf)

For a demonstration with two players, see [Une partie de Skyjo (2 joueurs)](https://www.youtube.com/watch?v=tIUfsscZ8FQ). An English introduction is available from [Triple S Games](https://www.youtube.com/watch?v=I5tQDPW30yw). The [source notes](sources.md) document the publisher editions, Google and YouTube research, and video access limits.

## What an unseen card is worth

| Value | Copies | Probability of that value on a fresh deal |
|---|---:|---:|
| −2 | 5 | 3.33% |
| −1 | 10 | 6.67% |
| 0 | 15 | 10.00% |
| Each of 1 through 12 | 10 each | 6.67% each |
| **Total** | **150** | **100%** |

The deck totals **760 points**, giving an unseen card a mean of **5.067** before any cards are known. A fresh card is zero or negative 20% of the time, 2 or lower 33⅓%, and 9 or higher 26⅔%. All opening cells have the same distribution. Two fixed opening cells match with probability **6.264%**, calculated as the sum of n(n−1) over the ranks divided by 150×149. Opening them in the same column makes that match useful immediately. In the opening-layout experiment, the same-column policy scored 49.5% ± 0.8 percentage points against the otherwise identical split-column policy. Choose either layout.

For live counting, subtract every publicly identified physical card once, including buried discards and exposed cards in either grid. Moving an already visible card does not remove another copy. If N cards remain unidentified and K of those are 8s, a particular unseen cell or the next stock card is an 8 with probability K/N before a reshuffle. The unseen pool includes both grids' hidden cards. Right after setup it contains 145 cards, although the stock contains only 125.

### Why a visible 3 can be a take and a 4 a pass

> **Superseded 1-ply table:** The table below measures strictly 1-turn raw-EV savings under the original V1 myopic evaluator and is **superseded** by full-match multi-turn play in [META.md](META.md) (which passes visible 3–4 and draws stock), [V2 GUIDE.md](../v2/GUIDE.md), and the [V3 Report](../../REPORT.md).

Here are exact expectations for the first turn of a later round. You closed the preceding round, so you start. Your cards are in different columns, the opponent shows 7 and 8, and only the four opening cards and the top discard are public. The numbers measure the immediate reduction in your expected raw grid total over one turn. They omit future turns, pair-building, and the value of the card you give the opponent.

| Your exposed cards | Visible discard | Take it | Draw stock and choose after seeing it | Best immediate play |
|---|---:|---:|---:|---|
| 1, 2 | 3 | 2.10 | 1.86 | Put the 3 over a hidden card |
| 1, 2 | 4 | 1.09 | 1.87 | Draw stock |
| 1, 12 | 4 | 8.00 | 6.98 | Put the 4 over the 12 |
| 1, 12 | 5 | 7.00 | 6.99 | Effectively even before future effects |

To reproduce the arithmetic, let H be your highest exposed value, S the sum of the N unidentified cards, and d the known discard. Taking d saves max(H, S/N) − d. For a stock card x, the other unseen cards now average (S−x)/(N−1). Your best saving on that draw is max(0, H−x, (S−x)/(N−1)−x). Average over all x with their remaining frequencies. The zero is the option to reject and flip, which leaves the raw grid total unchanged. This calculation applies to the example with no available triple. It explains why “take everything below five” gives up value.

### What a third copy is worth

With a column 8, 8, 10, taking an 8 removes **26 points** from your current board. With 8, 8, hidden, the reduction is **16 plus the displaced card**, about 21 points at an early-round mean. Clearing three −1s increases your score by three compared with leaving them in place. Avoid arranging negative triples when possible.

A large payoff does not make waiting cheap. With eight copies of your target among 140 unidentified cards, one unconditioned stock look hits **5.71%** of the time. Five specified stock positions contain at least one hit with probability **25.82%**, from 1 − C(132,5)/C(140,5). The opponent can close before you get those looks. They can also see your pair and withhold the matching discard. Buried copies reduce your chances. An opponent who regularly discards your target gives you extra chances.

## Closing is a two-player decision

**A third 8 that doubles your score.** Your last column with a hidden card reads 8, 8, hidden. Your other live cards total 9. You draw an 8. If you complete the column, three 8s leave and you close on 9. Across the table is another 8, 8, hidden, and the opponent's other cards total 8. Your clear places an 8 on top. They take it, clear their column and finish on 8. You score **18**. This reply is guaranteed regardless of either buried card. Putting your drawn 8 over a different, already exposed card keeps the round open.

For a **known** closing score C > 0, let q be the probability that the opponent's final raw score is at most C **after their reply and any reveals**. Your expected booked score from closing is C(1+q). Closing on 12 with q = ¼ costs 15 points on average. Closing on 12 with q = ¾ costs 21. To choose whether to wait, also consider what the opponent can achieve on extra turns and their chance of closing first. If your final flip is unknown, evaluate the possible C values and their corresponding reply risks together. At zero or below, the doubling penalty disappears, though the opponent still gets their turn.

**When the match can end.** Suppose your running totals are 91 for you and 92 for them. Closing on 8 wins immediately if their final score is 9 (99 to 101). If their final score is 8, you double and lose (107 to 100). A one-point difference in their reply changes the match winner.

**When doubling is affordable.** You enter the round on 45 and your opponent on 94. You can close on 8 and know their final score will be at least 6. Even if you double, your total is at most 61 and theirs is at least 100. Closing wins the match.

**When you have the final reply.** You started the round tied 85–85. The opponent closes on 10 and leaves a 2. Your exposed cards total 8 and you have one hidden card. If placing the 2 there makes no triple, taking it guarantees you finish on 10. The tied round doubles their 10 to 20. You win the match 95–105 without drawing from stock. More generally, if the opponent closes on C > 0, moving your final score from C+1 down to C improves your round margin by **C+1 points**. Against a closer on 10, one point saved flips a one-point loss into a ten-point lead.

## What it would mean to solve the game

Use match win probability as the objective. At the start of a turn both players know the same exposed information. Before the stock is recycled, all unidentified cards are exchangeable. A decision state can therefore record the public grids, unseen counts, top discard, stock size, both running totals, whose turn it is, and whether this is the final reply. A full solver also needs the discard history or equivalent count information for recycling. The player drawing from stock briefly knows the new card before deciding what to do with it.

The order of decisions matters. For a discard, choose the best target **before** seeing an unknown card there. For stock, compute the best exchange or flip **for each possible draw**, then average those best outcomes by their draw probabilities. Compare those two values. At the opponent's turn, reverse the objective because their match win is your loss, with shared ties worth half. At a round boundary, apply column removal, doubling and the 100-point check before evaluating the next deal. This recursion explains both the stock's option value and the importance of the other player's reply. The simulator uses a short-horizon approximation to the turns ahead.

## What the simulated matches found

The **patient** policy puts no automatic bonus or penalty on turning over a hidden card. It values immediate exchanges, gives modest credit for a positive pair, discounts discards that complete an opponent's pair, and compares its possible finish with the opponent's estimated score after one reply. These are implementable heuristics with public information. All policies recognize an immediate triple and can choose among all legal target cells.

Each row below used 10,000 fresh match seeds, played twice with the strategies in opposite seats. Win share counts a tied match as half. The intervals are approximate 95% Monte Carlo intervals, calculated on the **10,000 paired results**. They measure uncertainty for these opponents.

| Opponent of the patient policy | Patient win share | 95% margin |
|---|---:|---:|
| Same policy, closing check removed | 69.9% | ±0.5 pp |
| Same policy, speculative pair bonus removed | 57.4% | ±0.6 pp |
| Same policy, penalty for feeding a column removed | 55.7% | ±0.5 pp |
| Small bonus for revealing (baseline) | 54.6% | ±0.6 pp |
| Small penalty for revealing | 55.5% | ±0.6 pp |
| Larger pair bonus and a small reveal bonus | 57.4% | ±0.6 pp |
| Reveal bonus changes with estimated score lead | 55.3% | ±0.6 pp |
| Immediate-score policy without closing or opponent adjustments | 79.5% | ±0.5 pp |
| Speed-first policy without closing or opponent adjustments | 98.5% | ±0.2 pp |

The most consequential error in the otherwise identical opponents was closing carelessly. Cheap pair-building and watching what you hand over each contributed a smaller, measurable edge. The speed-first opponent deliberately puts a very large premium on reveals, so its loss rate describes that extreme strategy. The closer comparisons are better guides for decisions against experienced players.

### Reproducing and interpreting the experiment

[Simulator](simulator.cpp) · [All matchups, seeds, win counts and uncertainty](matchups.csv)

```sh
c++ -O3 -std=c++17 simulator.cpp -o /tmp/skyjo-study
/tmp/skyjo-study patient tactical 10000 9253000
```

Each deal uses the listed seed series, the same shuffled deck by round number in both seat assignments, and another fresh shuffle each round. Policies see only the exposed grids, top discard and publicly inferable remaining counts. In each turn they compare the best discard exchange against a frequency-weighted estimate across all possible stock cards. The printed rules leave the opening-sum tiebreak and a final cumulative tie unspecified. The simulation uses a fair coin for the former and half a win for each player for the latter. All rows use mandatory column removal, including columns made on the final reveal. After 12 consecutive turns without a reveal, both policies switch to stock and suspend the closing adjustment until someone makes progress. This prevents deterministic exchange loops. No reported match exhausted the stock.

The CSV includes six initial comparisons, five strategy variants, then nine fresh validation matchups for the selected patient policy. Quoted confidence margins are per matchup. Exact RNG replay can depend on the standard library's shuffle implementation. The policies approximate the opponent's reply, use the same left-to-right tie-breaking when actions are equally rated, and do not adjust their weights for the cumulative match score. Human bluffing, targeted exploitation of a particular opponent, and exhaustive optimal play are outside the experiment. On the final reply they optimize a raw-score estimate that can miss a triple created by the subsequent forced reveals, although the scoring engine resolves those triples. They also omit the extra value of tying a positive closer. The 91–92 and 85–85 examples are exact scoreboard calculations independent of the simulated policy.

## When both players build the same pair

In the original experiment each player chose moves by a fixed scoring rule using both public grids, the discard and the unseen-card counts. The patient player favored positive pairs of its own and discounted a move that would leave a third matching card for the opponent. This discount also applied when its own clear put the matching value back on top. The pair-building bonus depended on value and remaining copies. It gave no extra reward for copying a pair already visible across the table.

**The uncovered third card decides who benefits.** Suppose you have 8, 8, 1 and your opponent has 8, 8, 12. Both players still have hidden cards elsewhere. Clearing with an 8 cuts 17 off your board and offers the opponent a 28-point clear. If they take it, your relative position worsens by 11. If they clear first and you reply, the same two columns disappear and the net score change is still 11 in their favor. The difference is who spends a turn to make the card available and which alternatives they give up. Look for a different swap when giving away the first clear helps the opponent more. Also consider whether their likely reply would double a positive closing score.

### Focused experiment

Six matchups each used 40,000 independently seeded deals played as full matches twice with seats reversed (480,000 matches). The **mirror** player started from the patient strategy and increased the bonus for forming or preserving a positive pair of the exact rank already paired in an opposing column. The **counter** player started from the same patient strategy and changed the price it assigned to clearing first when both players held the pair. It charged the opponent’s full estimated gain above a four-point alternative, up from 70% of that difference. When weighing a closing clear, it also allowed for the opponent's matching reply in the doubling check. With a hidden third card it used the unseen-card mean. These agents evaluated each turn from the current board using fixed rules.

| Matchup | First player's match win share | Approximate 95% margin |
|---|---:|---:|
| Patient vs. patient (seat-swap control) | 50.00% | Identical policies |
| Mirror vs. patient | 49.76% | ±0.17 pp |
| Counter vs. mirror | 50.36% | ±0.17 pp |
| Counter vs. patient | 49.97% | ±0.04 pp |
| Mirror with counter vs. mirror | 50.02% | ±0.05 pp |
| Mirror with counter vs. counter | 49.76% | ±0.17 pp |

The mirror player formed a positive pair matching an existing opponent pair **14.74 times per 100 rounds**, against **8.59** for its patient opponent. These counts include incidental reveals. In patient self-play, **7,510 of 9,052** clear offers were immediately used to clear by the opponent in one seat (the reversed seat gives the identical counts). An offer here means that a player cleared a positive column with the opponent visibly holding that rank as a pair and having a turn to reply.

Against the copier, the original patient's win share was **50.24%** and the stronger counter's was **50.36%**. The incremental difference was **+0.12 percentage points**, with an approximate 95% interval of **−0.12 to +0.37** from the two independent paired-seed samples. Deliberate copying increased shared pairs. Its small match cost and the uncertain added benefit of stronger denial support assessing the individual exchange. These results cover one copying weight and one counter rule. The agents do not infer a rival's intentions from previous turns or search a sequence of best replies.

[All matchup results and event counts](mirror-matchups.csv) · [Simulator](simulator.cpp)

```sh
c++ -O3 -std=c++17 simulator.cpp -o /tmp/skyjo-study
/tmp/skyjo-study mirror patient 40000 41100000 --mirror-stats
```

With `--mirror-stats`, the six extra columns count, for each policy in order, same-rank pairs formed, clears offered, and those offers used immediately by the opponent. The original 312,000-match comparison keeps its original settings and output format.
