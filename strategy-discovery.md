# Two-player Skyjo strategy study

**Current playing guide** · [The card-by-card META, with pair and closing exceptions](META.md). The study below documents an earlier strategy.

**The strongest new full-match tactic was keeping two cards face down when finishing looked dangerous.** It gained 0.92–1.41 percentage points of match win share across four rivals, including one that learned to attack the tactic. When both players held the same pair, the cost of the third card in each column predicted when to clear and when to draw. A player could also recognize a stubborn pair collector from public moves, but speeding up to punish that player cost wins.

All results use classic Magilano scoring, mandatory vertical clears, a final reply for the opponent, and doubling a positive closer on a tie or loss. “Win share” counts a tied match as half a win. A change from 50% to 51% is one percentage point (pp). [Rules and base strategy](README.md) · [Publisher sources](sources.md)

## Four experiments and what each measures

| Question | Data | What the result means |
|---|---|---|
| Which tactical opportunities arise in actual play? | 80,000 complete matches, 12,158,876 turns, five matchups | Rates among eligible turns, with both public boards visible |
| Would a different move have won more often from the same position? | 800 discovery and 1,600 held-out positions from 82,000 source matches, 256,000 paired hidden deals | Each move played through the end of the match from identical hidden cards |
| Which public features change the recommendation? | Eight board contexts, 200 held-out positions per context, 128 hidden deals per held-out position | Estimated match-win effect of clearing vs drawing in that particular context |
| Does adopting the tactic win more complete matches against an opponent who can react? | 1,024,000 match runs for the buffer and pressure tactics, plus 960,000 for the clear-or-draw rule | Changes against the same rival and deals, with seats swapped. These two tournaments used **248,000 independent seed blocks** |

A separate exact calculation covered 5,000 final replies. The study used three parallel workstreams for opportunity logging, hidden-deal replays, and the tournament with responsive opponents. The first supplied the endgame positions. The second supplied the rule frozen before the separate 960,000-match test. Replays, seats and strategy variants often share deals by design. Their raw counts should not be added up as independent observations.

## 1. What players actually did

When clearing would hand the opponent the third matching card, the opponent took it and cleared on the next turn **15,320 times in 18,221 opportunities (84.1%)**. When both held the same pair and both third cards were exposed, players cleared first 81.0% of the time when their third card was higher and 53.2% when it was lower.

Taking a discard to clear over a card the opponent wanted was less common. It was available on **7,065 of 11,722,292** ordinary turns, about once in 1,659 turns across the tested policies. Players chose it 90.2% of the time. In one recorded position, a player holding **3, 3, 6** took a 3. That buried the 6 underneath the three 3s. The opponent's **6, 6, 2** stayed on the table. The trace records their actual reply, a stock draw. [Trace report](trace-method.md) · [Recorded decisions](trace-sample.csv) · [Opportunity counts](trace-rates.csv)

Public actions can reveal style if you count the chances to act. Against the original patient player, the dedicated copier took an available visible discard to form the opponent's existing pair on **64.3%** of qualifying offers. The patient player did so on **26.6%**. In a different comparison, the pair-builder kept its expensive pair through 97.6% of cheap offers and the greedy player did so through 2.2%. Even for the pair-builder, only 34.9% of matches produced two such offers. Two memorable moves in one match can be a thin basis for predicting a person. [Behavior definitions and denominators](trace-method.md)

## 2. When clearing beats drawing

These results apply **before committing to a pile**, when the visible discard would immediately clear your positive pair. The patient player faces a deliberate copier. Drawing from stock keeps the normal option to exchange or reject after seeing the card. The number in the middle is the change in eventual match win share if you clear now instead. Margins are approximate 95% intervals around those estimates.

| Public board condition | Clear minus draw | 95% margin | Table decision |
|---|---:|---:|---|
| Clear would close and you project a lead after their reply | +10.66 pp | ±1.21 | Favor closing |
| Clear would close and you project a tie or worse | −6.49 pp | ±2.07 | Favor drawing |
| Both hold the pair, your third card is at least 3 higher | +3.85 pp | ±0.79 | Favor clearing |
| Both hold the pair, third cards differ by less than 3 | −0.30 pp | ±0.70 | Use the rest of the board |
| Both hold the pair, their third card is at least 3 higher | −2.64 pp | ±0.84 | Favor drawing |
| Unopposed clear buries a card wanted for their other pair | +6.64 pp | ±0.99 | Favor the clear |
| Other unopposed clears, ranks 1–3 | +3.18 pp | ±0.70 | Even a small clear can pay |
| Other unopposed clears, ranks 4–12 | +7.27 pp | ±0.93 | Favor the clear |

Closing takes precedence over the other categories. For hidden third cards, the projection uses the average of the remaining unidentified cards. To forecast a closing lead, estimate their board total and subtract the larger of five points and the clear you would hand them. Compare that with your closing total. This simple forecast can miss a better reply. The burial row measures the whole move, including the points you remove. It cannot assign the entire 6.64 pp to hiding the card. [Replay definitions and all three actions](replay-method.md) · [Discovery and validation estimates](replay-summary.csv)

**A decision you can recognize.** At cumulative scores of 65 for you and 57 for them, both players held two 8s. Your third card was −1 and theirs was 2. Clearing the visible 8 gave **43.33%** match win share. Drawing gave **46.06%**. This board was replayed on 4,096 new hidden deals. Here, giving them the 8 made their third card disappear as well. On another board, closing on 14 beat drawing by 3.65 pp despite the coarse forecast flagging the close as risky. Both cases are recorded with their full grids. [Worked boards](replay-method.md) · [Example data](replay-examples-states.csv)

Taking the matching discard and putting it elsewhere is a different choice from drawing. When the opposing third card was at least three higher, drawing beat clearing by 2.64 pp, yet clearing beat the tested alternative placement by 1.33 pp (±1.57). The draw gives you a fresh card and lets you decide what to do after you see it. [All alternative placements](replay-summary.csv)

## 3. Which rules improved a complete match?

### Keep a two-card buffer when your lead is small

The tested rule activates when you have **exactly two hidden cards**, they have **at least two**, your projected round score is positive, and you trail or lead by **at most eight**. It makes revealing less attractive by four points in the move evaluator. A sufficiently good exchange can still justify revealing. With two hidden, you can reject the next bad draw and flip once while keeping the round open.

| Opponent | Buffer vs. original patient policy | Approximate 95% margin |
|---|---:|---:|
| Patient player | +0.92 pp | ±0.26 |
| Stubborn high-pair keeper | +1.41 pp | ±0.26 |
| Keeper that breaks pairs when it detects a rush | +1.29 pp | ±0.26 |
| Player that detects a buffer and tries to close first | +1.26 pp | ±0.26 |

Against the patient rival, the buffer player preserved both hidden cards **112,497 times** when the original player would have revealed on that same decision. The buffer-aware opponent activated its counter 6,378 times against the buffer player. The advantage survived that particular response. [Tactic weights, adaptation rules and seeds](tactics-method.md) · [Full tournament](tactics-results.csv)

### Recognizing a pair collector does not make rushing profitable

One player accelerated whenever it had at most three hidden cards, projected a lead of at least six and saw an opposing pair of 9s–12s. A second accelerated only after observing the rival retain an expensive pair at least twice through a qualifying cheap offer and on at least two thirds of such offers. The observers used public behavior earlier in the same match. The rival could also learn to break its pair when it saw opponents rushing.

The stubborn keeper really did preserve its pair on **99.6%** of the strict qualifying offers in the tournament. Yet unconditional pressure cost **1.04 ±0.14 pp** against it. Waiting for evidence before applying pressure still cost **0.47 ±0.09 pp**. Against the keeper that adjusted to a rush, the losses were **0.96** and **0.39 pp**, respectively. This result concerns an extra incentive to reveal. The base player could already close when the opponent's board made that attractive. [Opponent policies and pressure results](tactics-method.md)

### The clear-or-draw pattern helped describe positions. Automating it added little.

We froze a rule after discovery. Take the clear for a projected closing lead, for an unopposed positive pair, or for a shared pair with our third at least three higher. Draw when closing projects a tie or loss, or their third is at least three higher. Keep the original choice with similar thirds. We ran the combined rule and its clear-only and wait-only components against four rivals. The original patient strategy already valued points removed, pairs, the discard offered, and the risk of closing.

| Rival | Combined rule's change in match win share | 95% margin |
|---|---:|---:|
| Patient | −0.008 pp | ±0.118 |
| Deliberate copier | +0.023 pp | ±0.122 |
| Player that prices a matching reply more heavily | +0.017 pp | ±0.120 |
| Copier that also prices the reply more heavily | +0.054 pp | ±0.122 |

The equally weighted change across those opponents was **+0.022 pp**, with an approximate 95% interval of **−0.039 to +0.082 pp**. Only **1.27%** of the patient's non-final turns in the replay validation set offered an immediate positive clear from the discard under the eligibility rules. In the fresh test against the copier, the combined rule actually changed 10,619 moves in 60,000 complete matches. A move can matter greatly when it arises and add little to a player who already handles many such positions well. [Transfer results and move-change counts](transfer-results.csv) · [Rule implementation](transfer.cpp)

## 4. A final reply you can solve exactly

With one hidden card and a closer whose cumulative total already reaches 100 before any doubling, the current turn settles the match. We enumerated every possible hidden card, stock draw, target and legal flip. When drawing, the player picks a move after seeing the stock card and before seeing their hidden card. This gives exact win equity on each saved position.

The trace found **14,405** such replies in 80,000 matches. In 5,000 saved positions, 1,000 per matchup, the best match-winning decision improved on the original policy in **1,289**. Across the sample the average gain for the responder was **1.35 ±0.12 pp per eligible final reply**. This interval measures variation between sampled positions, clustering the two seats from a seed. Each individual position was enumerated without sampling its cards. The gain applies to the player with the reply, not automatically to the player in a particular seat.

**A guaranteed win that the original player passed.** You enter the round on 84, the opponent on 94. They close on 8. Your exposed cards sum to 12, one card remains hidden, and the discard is 4. Replacing the hidden card with the 4 makes no triple. You score 16, so the match ends **100 to 102 in your favor**. The original player drew from stock, choosing exchanges with a lower expected raw score of 15.5, and won only **67.66%** from this position. Even picking the best possible placement after every stock draw gives only 76.74%. Taking the 4 locks in the win. [Exact decisions and win probabilities](endgame-results.csv) · [Public boards and unseen counts](trace-endgames.csv) · [Evaluator](endgame.cpp)

## What to use at the table

1. When your lead is slim, keep two hidden cards if both players still have room to play and you have a decent exchange over a face-up card.
2. For a shared pair, compare the **two third cards**. If the opponent's is substantially worse, drawing is often worth more than giving them the matching discard. Check closing and doubling first.
3. Take an unopposed clear seriously, even at a low rank. Notice when it also buries the card the opponent wants.
4. Let costly pairs on the opponent's board inform your closing decision. A standing instruction to hurry as soon as you spot a collector gave away wins.
5. On your final reply, add the totals. Take a guaranteed match win whenever one is visible.

## Reliability and reproduction

The simulated players share the published deck and game rules and see public information. The optional coin toss for an opening tie, half-credit for a tied match, and the anti-loop rule after 12 reveal-free turns follow the original study. The experiments cover specific opponents and rule weights. Human play, opponent memory across multiple matches, and optimal multi-turn responses remain untested. The margins are per comparison. They quantify repeatability under these agents. Model differences can be larger.

The trace totals were checked against the original match engine in all five matchups. The replay engine reproduced original final scores for 500 test matches. The tactics tournament checked baseline scores on matched deals. A second enumeration independently reproduced discard and stock equity on 25 sampled terminal boards. The strongest evidence for general play is the combination of disjoint validation positions, complete-match results and a plausible opposing response.

Commands for the trace, conditional replay, and tactics tournament are in their linked method files. The final two analyses run from the Skyjo folder with the following commands. Each transfer invocation prints all four strategy variants for one rival. [Trace](trace-method.md) · [Replays](replay-method.md) · [Tournaments](tactics-method.md)

```sh
c++ -std=c++17 -O3 transfer.cpp -o /tmp/skyjo-transfer
/tmp/skyjo-transfer patient 30000 81000000
/tmp/skyjo-transfer mirror 30000 81100000
/tmp/skyjo-transfer counter 30000 81200000
/tmp/skyjo-transfer mirror-counter 30000 81300000
c++ -std=c++17 -O3 endgame.cpp -o /tmp/skyjo-endgame
/tmp/skyjo-endgame trace-endgames.csv endgame-results.csv
```
