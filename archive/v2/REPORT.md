> **Archived (V2 tournament report):** Preserved for historical reference alongside the frozen V2 finalists and **superseded by V3** ([V3 Report](../../REPORT.md) · [current README](../../README.md)).

# Two-player Skyjo V2 research report

**Gemini 4 Neon High’s strategy achieved 73.02% match win share against patient.** The 95% interval was **72.68%–73.36%** on 60,000 fresh matches. The lower endpoint beat the agreed 64% target by **8.68 percentage points**. GPT‑6.2 Sol xhigh scored **69.17%** on the same deals. Both finished every match. [V2 playing guide](GUIDE.md) · [Decision worksheet](WORKSHEET.md) · [Final match statistics](results/summary.csv)

### Same deals, same opponents

The selection screen on 10,000 separate seat pairs gave Gemini 73.50% and Sol 69.30% against patient. That selected Gemini before either confirmation score was examined. Each cell below then used 30,000 fresh deal seeds played from both seats. The two policies faced a given opponent on identical shuffles. Intervals are approximate 95% intervals for seat-pair means. A tie counts as half a win.

| Opponent | Gemini win share (95% interval) | Sol win share (95% interval) |
|---|---:|---:|
| Patient, the agreed target | **73.02%** (72.68–73.36) | **69.17%** (68.83–69.52) |
| Frozen V1 strategy in the new arena | 63.69% (63.33–64.04) | 58.39% (58.03–58.74) |
| Pair-copying counterstrategy | 73.55% (73.21–73.89) | 69.62% (69.28–69.96) |
| The other finalist | **56.60%** (56.23–56.96) | 43.40% (43.04–43.77) |

The head-to-head row describes one contest from both seats’ perspectives. Against patient, Gemini recorded **43,687 wins, 251 ties and 16,062 losses**. Its outright win rate was **72.81%**. Sol recorded **41,357 wins, 292 ties and 18,351 losses**, an outright win rate of **68.93%**. Neither finalist stalled in any of these matchups. Compared with V1 playing patient under the same rules on the same deals, the paired gain was **19.01 points** for Gemini (95% interval 18.53–19.50) and **15.17 points** for Sol (14.68–15.65).

### Which change mattered most?

I played five versions of the same player against patient on the same 7,500 paired seeds. Each version started with V1 and used Gemini's rules for the named part of the game. For this experiment, “late” begins when either side has two or fewer hidden cards or the opponent has closed.

| Which decisions used Gemini's rules | Win share | Completed share | Change from V1 in percentage points (95% interval) | Stalls in 15,000 matches |
|---|---:|---:|---:|---:|
| None | 54.09% | 61.90% | — | 1,892 |
| Opening reveals only | 54.84% | 62.37% | +0.75 (−0.22 to +1.72) | 1,811 |
| Middle turns only | 59.63% | 66.56% | +5.54 (+4.53 to +6.54) | 1,563 |
| Late turns and final replies only | **69.18%** | **69.18%** | **+15.09 (+14.21 to +15.97)** | **0** |
| Entire game | **73.25%** | **73.25%** | **+19.16 (+18.18 to +20.13)** | **0** |

If you change one part of your play, start with the last two hidden cards. After a stock draw, evaluate replacing an exposed card, closing with a known card, and closing with a blind flip separately. The late-only comparison includes stall avoidance, score doubling, denial and the last reply together. The isolated opening estimate crosses zero. Choosing two columns fits the winning policy, while the size of an opening-only benefit remains uncertain. [Paired phase comparisons](results/phases.csv)

### How the agents searched

| Agent | Logged match executions | Distinct paired seeds in completed records | Independent check vs patient |
|---|---:|---:|---:|
| Gemini 4 Neon High | 492,200 across 89 runs | 44,100 | 73.31% on 60,000 matches |
| GPT‑6.2 Sol xhigh | 3,698,500 across 246 fully logged runs | 114,750 | 69.14% on 120,000 matches |

Together the agents logged **4,190,700 match executions**. Replaying the same seed with another policy counts as another simulation, while the unique-seed column counts it once. Sol also completed two runs totaling 12,200 match executions whose result logging failed. Including those gives **4,202,900 executions**, with the affected results identified as reconstructed. Separately, the parent experiments saved **725,000 per-match records** across selection, confirmation, head-to-head, controls, cutoff checks and phase comparisons. Engineering smoke tests and interface-parity checks are outside that total.

### Gemini 4 Neon High

Gemini divided the game into opening reveals, turns with several hidden cards, the last hidden card, and the opponent's final reply. Its first standalone player scored only **38.15%** in discovery. Comparing phases against V1 exposed a specific failure: after drawing an awkward card with one hidden cell, the bot could close into a double even when an exposed exchange could keep the round open. Pricing all three options brought the revised combination to **64.26%** on that discovery set.

It then tested split openings, how cheaply to buy a pair, where to put low cards and when to give up a high exposed card. Its finalist will trade away an ordinary exposed 3 while preserving a hidden cell. It lets a drawn second copy cost more than a visible second copy. It tightens that budget to break-even when the other player already has the pair. It concentrates low cards in the same column and avoids flipping underneath an existing pair when another hidden cell is available.

A simpler combined late rule replaced a 15-rank forecast and a more elaborate doubling calculation with a stock benchmark and linear risk estimate. It scored **72.76% versus 70.91%** for the earlier combination on the agent's second deal set. Extending deliberate pair building down to 2s performed worse in its search. Replacing the unseen-card mean with a flat five changed one discovery score by just 0.09 points. The submitted policy therefore needs both visible grids, current offer or draw, cumulative scores, closure status, and the length of the current run of face-up exchanges. It can be played without counting buried ranks.

Gemini's own independent patient check produced 43,855 wins, 261 ties, 15,884 losses and zero stalls. Its ledger records each experiment and seed range. The retained harness reproduces the frozen policy. The earlier Gemini variant implementations were not separately archived, so their intermediate comparisons are supported by the logs rather than by independently replayable source snapshots. [Gemini's full strategy and experiments](gemini/report.md) · [Gemini's trial ledger](gemini/audit_ledger.csv)

### GPT‑6.2 Sol xhigh

Sol started from V1’s reluctance to accept middling cards. It tested which exposed card deserves a low draw, whether to build pairs of zeros, and how much to charge a move that could double the closer. It varied those decisions in batches on identical deals. Letting a low card replace an exposed **4** instead of waiting for a 7, and allowing a zero pair, each reached about 64% in individual screens. Accepting ordinary visible 3s fell to 57.60%. During the late-game screens, a higher charge for possible doubling and requiring a visible discard to beat the stock alternative by two evaluation points improved the result. The final rule estimates the value of stock from two reference draws, a 0 with weight one-third and a 7 with weight two-thirds.

Its 246 fully logged invocations covered **3,698,500 match executions** on **114,750 distinct seed pairs**. That includes smoke and parity checks, repeats, and both sides of its own confirmation. Two earlier invocations ran another 12,200 matches, but the result parser failed. Sol reconstructed their counts by deterministic reruns and excluded them from its fully logged total. All draws and targets in the submitted policy use the public view. Its strategy checked remaining rank counts for a certain terminal win. It also counted consecutive turns without reveals and used 24 as its personal limit.

On its private fresh block against patient, Sol recorded 82,663 wins, 621 ties, 36,716 losses and zero stalls in 120,000 matches. That was **69.14%** with a 95% interval of **68.90%–69.39%**. The parent confirmation below uses a separate block. [Sol's full play sheet and research report](sol/report.md) · [Sol's trial ledger](sol/audit.csv)

A recorded turn illustrates the placement change. The visible discard was −2. Sol's exposed columns included **2 · 1 · 0** and **6 · 1 · ?**. The opponent had no pair. V1 put the −2 into the unknown cell under the 6 and 1. Sol took out the 6, secured an eight-point saving and kept the hidden cell for a later flip. Both policies were evaluated on that identical public board.

### What changed between V1 and V2

Both players now choose both opening cells and receive the entire public match history. The same C++ interface enumerates legal actions for every phase. A player commits to taking the visible discard or drawing stock before it sees the stock rank. After a draw it can exchange into any live cell or reject and flip any hidden one. Both players can receive the complete public outcome of each turn and each round, including the last.

The earlier simulator broke prolonged exchanges by forcing a stock draw after 12 non-revealing actions. V2 lets both players keep exchanging. For a finite experiment, 96 consecutive non-revealing moves stop the match with a recorded stall. A stall receives zero credit toward the target. The analysis also reports results among completed games and the upper bound obtained by assigning every stall to the strategy.

| V1 on the same 60,000 deals vs patient | Wins | Ties | Losses | Stalls | Win share across all attempts |
|---|---:|---:|---:|---:|---:|
| Frozen rule, forced stock after 12 | 37,016 | 362 | 22,622 | 0 | 62.00% |
| V2 rules, no forced stock | 32,243 | 322 | 20,035 | 7,400 | 54.01% |

V1 earned 61.60% among its 52,600 completed matches under V2 rules. Of the 7,400 stalled positions, the former rule had turned 4,671 into wins, 45 into ties, and 2,684 into losses on the same seeds. A new strategy could therefore gain by managing repeated exchanges, playing better in ordinary positions, or both. On another 10,000 V1 matches, extending the stall cutoff to 384 produced identical results for every seat and seed.

### How the games were checked

With V1's anti-loop rule temporarily restored by a test adapter, both final totals matched the frozen simulator exactly in 500 matches. The public-state tests also checked all legal action counts and card conservation at 5,946 actual decision points. They exercised legal non-default opening choices, both seats' view of the opening, negative clears, discard burial, recycling, final replies, terminal notifications, an illegal action and an intentionally infinite exchange.

### Selection and statistical test

Both agents received the same 1v1 engine, frozen V1 guide and patient opponent. Each had a disjoint search seed range. Their task was to supply a deterministic policy with instructions a person could execute. The parent registered the selection and primary-test procedure in commit **f43ceea**, before inspecting either finalist.

The selection opponent was patient. Both frozen candidates played 10,000 fresh seed pairs there. The better conservative win share determined the challenger for a separate confirmation on 30,000 fresh seed pairs. Each pair uses the same round shuffles twice with the strategies swapping seats. A win earns 1, a tie earns ½, a loss or stall earns zero. The approximate two-sided 95% interval uses the variation between independent seed-pair averages. The success criterion was a lower endpoint above 64%. The runner-up's measurements and the other opponent matchups provide context. They do not choose the primary challenger after confirmation.

In the voluntary-loop control, V1 alone chose stock after twelve face-up exchanges while patient remained free to keep exchanging. V1 scored **60.06%** with zero stalls, versus **54.03%** without that convention on the same 15,000 matches. The paired gain was **6.03 percentage points** (95% interval 5.60–6.45). On the separate 10,000-match cutoff check, the Gemini finalist scored **73.18%** both at 96 and at 384 non-reveals, with zero stalls.

### Using the result at a real table

The measured rate belongs to the complete written policy and the named programmed opponent. A person rounding the late-game math may choose differently. The interactive adviser runs the actual frozen functions and can show every possible rank for the same board. I checked its outputs against native C++ on **541 public positions** covering opening, pile choice and observed draws. All **1,623 policy decisions** matched, both with event history and with the manually entered public summary. The same fixed policies faced each other throughout the tournament. Repeated matches against a human adapting to the guide have a different opponent distribution. [Simulator and reproduction commands](README.md) · [Registered protocol](PROTOCOL.md)
