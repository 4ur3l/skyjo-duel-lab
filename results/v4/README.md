# V4 against V3

The goal is a **META strategy people can use at the table**. Start with the [human playbook](../../HUMAN.md). Its strongest evidence is for the midgame, especially the set of decisions about clearing, building pairs and choosing safe swaps. The tests isolate phases of play. They do not establish a gain for every individual rule.

## Head-to-head results

Both versions played the same 20,000 fresh deals against unchanged `v3-meta`, once per seat. A win earns one point and a tie earns half. All matches finished.

| Strategy against V3 | Wins | Ties | Losses | Win share | 95% interval |
|---|---:|---:|---:|---:|---:|
| **V4 Human** | 20,680 | 131 | 19,189 | **51.86%** | 51.44–52.29% |
| V4 with Monte Carlo | 22,436 | 154 | 17,410 | **56.28%** | 55.87–56.70% |

[Raw results](matchups.csv) · [Human policy](../../src/policies/v4_human.hpp) · [Research policy](../../src/policies/v4_meta.hpp)

The human result measures a bot following the playbook consistently, including its exact tie-breaks. The coach uses visible cards, the previous closer, the match scores and a fixed five points per hidden card. It never simulates a turn or tracks how many copies of each rank remain. Actual human performance and results against other opponents are open questions.

## What should a person practice first?

In a separate diagnostic, V3 played against itself with selected decisions on one side replaced by V4 Human. Each row used the same 5,000 seat-swapped deals. The difference is measured against the V3 self-play row.

| Decisions replaced | Win share vs V3 | Change in percentage points | 95% margin |
|---|---:|---:|---:|
| None | 50.000% | 0 | 0 |
| Opening only | 49.955% | −0.045 | ±0.207 |
| **Midgame only** | **52.425%** | **+2.425** | **±0.844** |
| Late game only | 49.695% | −0.305 | ±0.732 |
| Midgame and late game | 51.910% | +1.910 | ±0.846 |
| All decisions | 51.830% | +1.830 | ±0.848 |

The midgame covers ordinary turns with at least three hidden cards on **both** boards. The late game starts once either board has two or fewer, and includes the final reply. The opening covers the two initial reveals. [Phase results](human_phases.csv)

**Practice comparing a pair against a certain saving.** For example, with a drawn 3, a column of 3 · 6 · −2 and an exposed 12 elsewhere, pairing saves three now and at most four more by clearing that column as it stands. Replacing the 12 saves nine immediately. This cue is easy to apply without tracking the deck.

The opening and late-game intervals each include zero. The phases interact, so their individual changes cannot be added together. The midgame-only row still relies on V3 for all other turns.

## What did Monte Carlo add?

On a separate 5,000 deals per strategy, both versions faced V3 from both seats. Full V4 achieved **55.635%** and the identical policy with search disabled achieved **53.320%**. The paired increase was **2.315 percentage points** with a 95% interval of **1.50–3.13**. Both versions retain the exact final-reply calculation. The [search comparison](search.csv) measures the effect of enabling rollouts on this set of deals.

The [search code](../../src/policies/v4_search.hpp) samples 64 possible deals on selected late decisions. It uses only the public position and the acting player's own draw. Both candidate moves see the same sampled board and stock sequence. Before recycling, hidden cards and the stock share one pool. After recycling, the stock has its own known composition. The actual deck order and benchmark seed are unavailable to the policy.

- **One hidden card.** Compare closing with drawing or swapping an exposed card to stay open. With at most two opposing hidden cards, [enumerate the close](../../src/policies/v4_close.hpp) and their best reply, then simulate staying open. Keep the fallback if the difference is within half a standard error. Lock in a certain win when identified.
- **Other close calls.** When both players have at most three hidden cards, compare the midgame choice with drawing, taking, keeping or rejecting as appropriate. For two simulated alternatives, require a difference greater than one paired standard error to override the fallback. High offers and long exchange loops can skip search.
- **Rollout limits.** Simulations play through the end of the round using V3's midgame, a faster V2 closing rule and the engine's expected-points reply. They apply column clears, the final turn and positive-score doubling. If the match continues, V3 estimates future winning chances from both scores. The bot evaluates a shortlist of actions and models later rounds approximately.

One human cue came from comparing close and wait decisions during development. If you have one hidden card, your draw and all exposed cards are 4 or lower, and a small face-up swap makes no clear, consider closing with an eight-point lead **before** the reply. Require that even a double keeps you below 100. The phase results leave the benefit of this individual cue uncertain.

## The ten changes

The full policy uses the following ten ideas. The human coach simplifies several of them and leaves out exact probability calculations. See [opening and midgame rules](../../src/policies/v4_middle.hpp), [closing decisions](../../src/policies/v4_meta.hpp) and [final replies](../../src/policies/v4_reply.hpp).

| # | Research implementation | At the table |
|---|---|---|
| 1 | Value low and nonpositive clears using the actual top discard after removing the column. | Three zeros cover the 11 displaced from 0 · 0 · 11. |
| 2 | Compare a close and the opponent's final reply with the value of waiting. | Allow a seven-point reply or the larger play you give them. A positive tie doubles your score. |
| 3 | Discount high pairs using remaining copies, time and opponent pace. | When they can close soon, consider breaking an 8+ pair for four extra points of saving. |
| 4 | With two hidden cards, check both projected match totals for danger near 100. | Bank a large saving with two hidden. The coach uses a simple threshold here and uses the match score explicitly at one hidden and on the reply. |
| 5 | Compare V3's proposed pair and its discounted clear value against a safe high-card swap. | Compare the saving now with the value of eventually clearing the pair. |
| 6 | Count useful stock ranks, including profitable clears, when judging borderline 2s and 3s. | Use the fixed swap table in the guide. No rank inventory is needed. |
| 7 | Average the cost of the unknown outgoing card in a blind swap. | Find a safe exposed target. Be especially careful when they have several pairs. |
| 8 | Condition the second opening reveal on the initial discard, first reveals and previous closer. | Split unless your high first card matches the discard and you expect to start. |
| 9 | For three or more hidden cards on the final reply, compute the full distribution of scores without replacement, including simultaneous clears. | Preserve a high pair if a small swap still trails and a natural clear could double their score. |
| 10 | Track the fraction of opponent turns that uncover a new slot across rounds. After ten turns, at least 75% means fast, below 50% means patient. Exclude compulsory replies. | Watch how close they are to finishing. The coach uses current hidden counts and estimated lead as its shortcut. |

**An example of the final reply.** At 57–51, they close on 19. You draw a 10 with columns 12 · 12 · ?, 1 · −1 · 1, 1 · 2 · 0 and 2 · ? · ?. V3 breaks the 12s. Both V4 versions reject the 10. Keeping the pair allows 38,980 of 1,224,936 possible ordered hidden deals (3.18%) to tie or beat 19 and double it. Breaking the pair eliminates that chance. This probability is specific to the remaining cards in the [recorded test position](../../src/tests/v4_reply_test.cpp).

## Reproduction

Run `make test` and then `make bench-v4` from the project root. The [benchmark script](../../scripts/run_v4_eval.sh) writes three CSVs using the [paired tournament runner](../../src/cli/tournament.cpp). For a quick check, run `make build/runner` followed by `./build/runner v4-human v3-meta 100 42000`.

| Run | First seed | Deal pairs per row | Rows | Match attempts |
|---|---:|---:|---:|---:|
| Head-to-head | 4,100,000,000 | 20,000 | 2 | 80,000 |
| Search on and off | 4,100,100,000 | 5,000 per policy | 1 paired comparison | 20,000 |
| Human phases | 4,100,200,000 | 5,000 | 6 | 60,000 |

These blocks are disjoint from development. The policies were frozen before the first evaluation. The phase diagnostic was added after the head-to-head run, on fresh deals. All **160,000 match attempts** finished. The runner gives stalled attempts zero credit. Each confidence interval uses 1.96 times the standard error across independent two-seat deal averages, or their paired differences for comparisons. The intervals describe sampling uncertainty against V3. They do not account for human mistakes or uncertainty about other opponents.
