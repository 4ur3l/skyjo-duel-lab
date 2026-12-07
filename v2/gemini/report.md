# V2 1v1 Classic Skyjo Strategy Report — "Patient Pair-Vault" (`G5_Final`)

## 1. Executive Summary

We developed and froze **`G5_Final` ("Patient Pair-Vault")**, a completely independent, self-contained, kitchen-table human-playable 1v1 classic Skyjo policy implemented in [policy.hpp](/Users/aurelien/Dev/GeneralStuff/Skyjo/v2/gemini/policy.hpp) (`namespace gemini`, global entry point `gemini_move`). It uses **no card counting** (every hidden card is estimated at a constant `5`), **no transcendental math** (no `erf`), **no 15-rank stock expectation loops**, and **no calls to the v1 evaluator**.

On an **untouched, independent within-range verification set** (`first_seed = 1050000000`, `30,000` paired seeds = **60,000 full matches** against `arena::baseline("patient")`, run `R082`):

| Policy | Rival | Paired Seeds | Matches | W / T / L / Stalls | Win Share | 95% CI |
|---|---|---:|---:|---|---:|---|
| **`G5_Final` (frozen)** | `patient` | **30,000** | **60,000** | **43,855 / 261 / 15,884 / 0** | **73.31% ±0.34%** | **`[72.97%, 73.65%]`** |
| `v1` (V1 META baseline, V2) | `patient` | 5,000 | 10,000 | 5,338 / 53 / 3,336 / 1,273 | 53.65% ±0.90% | `[52.75%, 54.54%]` |

- **Target met with wide margin**: Lower 95% confidence bound is **72.97%**, exceeding the **64.00%** requirement by **+8.97 percentage points** (>26 SE above target), with **0 stalls** across 60,000 verification matches (and 0 stalls across all 130,000 matches played by `G5_Final` across all rivals, including self-play).
- **Strong generality**: On an independent multi-rival suite (`1060000000`, 5,000 paired seeds = 10,000 matches each), `G5_Final` also beats frozen `v1` head-to-head (**63.78% ±0.88%**), `mirror-counter` (**74.14%**), `tactical` (**73.60%**), `adaptive` (**75.44%**), and `brisk` (**78.21%**), with **0 stalls** in every matchup and exact **50.00%** symmetry in self-play.

---

## 2. Complete Human-Playable Strategy Manual ("Patient Pair-Vault")

### Core Board Conventions (Used Throughout)
- **Hidden-card estimate**: Count every face-down card on either board as **5 points**. (`MyEst = MyExposedSum + 5*h`, `OppEst = OppExposedSum + 5*o`, where `h` and `o` are the hidden counts.)
- **Safe highest exposed card (`H`)**: Your highest face-up card that is **not** part of one of your positive pairs and does **not** match an opponent's positive pair. If tied across columns, replace the copy sitting in a "dead/mixed" column (next to a keeper `<= 2` or another mismatched card) first, keeping clean `[H, ?, ?]` columns open for triples.
- **Vault placement (when putting a low card into a hidden slot)**: Pack keepers (`-2..2`) into the **same "vault" column** (without placing two identical negatives `-2,-2` or `-1,-1` together, and without spoiling a positive pair). If no keeper column is open, prefer an already-mixed column, then an all-hidden column, and avoid spoiling a clean single-high-card column.
- **Smart flip (when rejecting a stock draw)**: **Never** flip the 3rd slot of any existing pair (negative, zero, or positive). Otherwise flip beside the largest sum of exposed positive neighbors to generate new pairs.

---

### Rule 1 — Opening (Two Reveals)
Reveal your first card in **Column 1** (slot `0`) and your second card in **Column 2** (slot `3`). Always splitting the opening creates two independent clean columns (`[r1, ?, ?]` and `[r2, ?, ?]`), doubling early pair-building surface compared to opening in one column.

---

### Rule 2 — Ordinary & Tactical Play (`h >= 2` hidden cards, opponent has not closed)
Check steps in order for the incoming card `x` (first for the visible discard; if you draw from stock, check again for the drawn card):

1. **Immediate Positive Clear (`x >= 1` completing one of your pairs `x, x, odd`)**:
   - Clear if `x >= 3` and total points removed `2*x + odd >= 6` (or `x <= 2` and `2*x + odd >= 10`).
   - **Shared-pair check**: If opponent also holds an `x`-pair (`x, x, odd_opp`), clear a visible `x` only if `odd >= odd_opp + 2`. If `x` was drawn from stock (where rejecting also hands them `x`), clear unless `odd < odd_opp - 4`, in which case bury `x` via Step 5 if possible.
2. **Pair Building (`x` in `3..12`, `h >= 3`, you hold a single `x` in a column with no keeper `<= 2`, and not in opponent sprint mode)**:
   - Place `x` onto the highest safe other slot `old` in its twin's column (outside your own positive pairs and opponent-pair feeds) if the swap cost `x - old` (treating hidden `old` as `5`) is within budget:
     - **Visible discard**: cost `<= 2` for `3..8`, `<= 3` for `9..10`, `<= 4` for `11..12`.
     - **Drawn from stock**: cost `<= 4` for `3..8`, `<= 5` for `9..10`, `<= 6` for `11..12`.
     - **Mirror exception**: If opponent already holds an `x`-pair, only build if cost `<= 0` (saves points or breaks even).
3. **Ordinary Acceptance & Placement (Exposed-First Patience)**:
   - **Placement target**: Put a kept card on `H` whenever `H >= target_h`; otherwise exchange into a **vault hidden slot**.
     - Normal: `target_h = 3` (`4` if leading by `>= 6`, to advance toward closing slightly faster).
     - Two-hidden buffer (`h == 2`, `o >= 2`, `MyEst > 0`, and `MyEst + 8 >= OppEst`): `target_h = 4`.
     - Opponent sprint (`o == 1` with `OppEst <= MyEst + 6`, or `o == 2` with `OppEst <= MyEst + 2`): `target_h = 5`.
     - Protect `0`-pairs and negative pairs from accidental clears if a safe `H` exists.
   - **Visible discard**: Take `-2..1` always; take `2` onto `H` if `H >= 9` (or `H >= 6` in two-hidden buffer); in opponent sprint, take `<= 3` onto `H` if `H >= 8`. Otherwise **draw from stock**.
   - **Drawn from stock**: Keep `-2..2` always; keep `3` onto `H` if `H >= 9`; in two-hidden buffer, keep `<= 4` onto `H` if `H - x >= 5`; in opponent sprint, keep any `x` onto `H` if `H - x >= 4`.
4. **Anti-Feed Denial (before rejecting a drawn card `x`)**:
   - If opponent holds a positive `x`-pair worth `G = 2*x + odd_opp >= 12` points, price the denial benefit as `0.75 * (G - 4)`. Bury `x` on the slot `old` maximizing `deny + (old - x) + (2.5 if next to own x) - feed(old)` if net `> 0`.
5. **Reject & Smart Flip**: Otherwise discard `x` and flip the best non-pair hidden slot. (Anti-stall guard: after 56 consecutive non-revealing turns, force a hidden reveal/exchange.)

---

### Rule 3 — Closing Zone (`h == 1` hidden card remaining)
Let `OppAfter = OppEst - ReplyGain`, where `ReplyGain = max(3, H_opp - 5)`, raised to opponent's clear value if your discard feeds their pair, or `max(H_opp, 5) - d_out` if you discard `d_out <= 2`.

- **Linear doubling risk**: For a closing score `S`:
  - If `S <= 0`: doubling risk is **0**, plus a **+2.5** zero-risk closing bonus.
  - If `S > 0`: cushion width `W = 6 + 2*o` (add `+3` for a blind flip). Linear doubling chance `P_dbl = clamp(0.5 * (1 - (OppAfter - S)/W), 0, 1)`. Risk penalty = `1.75 * P_dbl * S`.
- **Patient closing bias**: Add `-1.5` to closing moves (net `+1.0` at `S <= 0`), so you clean up remaining exposed junk before closing.
- **100-point match awareness**: Add `+8` if closing likely pushes opponent `>= 100` while you win; subtract `14 * P_dbl` if being doubled pushes you `>= 100` to a loss; subtract `12` if even undoubled closing pushes you `>= 100` to a loss.
- **Anti-stall ramp**: Subtract `0.6 * (quiet - 24)` from non-closing exposed swaps once `quiet >= 24`, and force closing at `quiet >= 56` (guaranteeing zero 96-turn stalls).
- **On a drawn card `x`**, compare the 3 concrete moves directly and pick the highest net value:
  1. **Stay alive (exposed swap)** onto best exposed slot `old`: `(old - x + clear) - feed(d_out) - low_discard_pen - pair_break_pen - stall_pen`. (Automatically parks a bad draw onto `H` when blind-closing would risk a large double.)
  2. **Exact close (exchange `x` into last hidden slot)**: `(5 - x + clear) + CloseAdj(S_exact, blind=false)`.
  3. **Blind-flip close (reject `x` and flip last hidden slot)**: `clear_ev + CloseAdj(ExposedSum + 5, blind=true, d_out=x)`.
- **On the visible discard `top`**:
  - Take an immediate exposed positive clear worth `>= 5` net.
  - Otherwise compare `max(best exposed swap, exact close)` against the stock benchmark `max(2.0, H - 4.5)` (and `blind_close_adj + 2.2` when closing is safe). Take only if it beats the benchmark; otherwise **draw from stock**.

---

### Rule 4 — Final Reply (`closer >= 0`, opponent's final score `S_opp` is exact)
Score any resulting board by:
- If `h == 0` (exact score `S_me`): `S_opp_eff - S_me` (with `S_opp_eff = 2*S_opp` if `S_opp > 0 && S_me <= S_opp`), overriding to `±1000` if either cumulative match score reaches `100`.
- If `h >= 1`: linear doubling chance `P_dbl = clamp(0.5 * (1 + (S_opp + 0.5 - Mean)/W), 0, 1)` with `W = 6 + 2*h`, valuing the board at `S_opp + P_dbl * S_opp - Mean` (with 100-point match-end priority when opponent hits 100).
- **On a drawn card `x`**: Pick the highest-value slot exchange or reject+flip.
- **On the visible discard `top`**:
  1. If `h == 1` and putting `top` on the hidden slot guarantees a **match win**, or guarantees **doubling `S_opp >= 5`** with `top <= 5`: **take immediately**.
  2. If `top >= 3` completes a positive pair: **take immediately**.
  3. Otherwise take if net utility gain beats the closed-form stock benchmark `max(1.8, 0.8 * (max(H, 5) - 3.5))` (scaled `1.35x` when within 8 points of `S_opp`); else **draw from stock**.

---

## 3. Public Research Rationale: Hypotheses, Interventions & Ablations

### 3.1 Baseline Audit & Discovery Setup
All discovery runs stayed strictly inside `[1000000000, 1099999999]` with at most 1–2 concurrent CPU jobs, using cleanly partitioned seed blocks:
- **Smoke (`1000000000`, 100 pairs)**, **D1 (`1001000000`, 2,000 pairs)**, **D2 (`1002000000`, 5,000 pairs)**, **D3 (`1005000000`, 2,000 pairs)**.
- **Untouched Independent Verification**: **Set V (`1050000000`, 30,000 pairs = 60,000 matches)** vs `patient`, and **Set V2 (`1060000000`, 5,000 pairs = 10,000 matches each)** vs multiple rivals.
- Primary holdout outside our discovery range is left entirely to the parent.

**Key Finding #0 (Why frozen `v1` drops to 52.5–53.6% in `arena.hpp`)**:
On D1 (`R002`), `v1` vs `patient` scored **52.48% ±1.43%** with **490 stalls in 4,000 matches (12.25%)** (and **53.65%** with 1,273 stalls / 10,000 matches on V2, `R089`). In v1's original simulator, a forced-stock override broke quiet loops at 12 turns; in `arena.hpp`, there is no override, so mutual closing-guard stalemates hit the 96-quiet-turn stall limit and score 0 for hero. Even adding a simple anti-stall break to `v1` (`R010`, first 1,000 pairs of D1) raised it from ~52.5% to **58.77%** (0 stalls). Beyond stalls, `v1` only applied its lookup table on ~42% of pile turns (falling back to `patient` on the other 58%) and ignored doubling/match-end thresholds on final replies.

### 3.2 Evolution of the Policy (Discovery Trajectory)

| Milestone | Run ID | Seed Set (Matches) | W / T / L / Stalls | Win Share vs `patient` | Key Intervention |
|---|---|---|---:|---:|---|
| Frozen `v1` baseline | `R002` | D1 (4,000) | 2,087 / 24 / 1,399 / 490 | 52.48% ±1.43% | Baseline in `arena.hpp` (12.25% stalls) |
| `G1_base` (first standalone) | `R003` | D1 (4,000) | 1,522 / 8 / 2,470 / 0 | 38.15% ±1.44% | Buggy `h==1` rule (diagnostic target) |
| Phase isolation: `v1 + G1_mid` | `R009` | D1/2 (2,000) | 1,133 / 6 / 631 / 230 | 56.80% ±2.06% | Proved mid-round beat `v1` (+4.3% despite stalls); isolated `h==1` bug (`R007` = 44.90%) |
| `G2_fixed_h1` | `R011` | D1 (4,000) | 2,558 / 25 / 1,417 / 0 | **64.26% ±1.40%** | Fixed `h==1` (proper blind-flip vs exchange vs emergency park; 0 stalls) |
| `G3_combined` | `R037` | D1 (4,000) | 2,762 / 19 / 1,219 / 0 | **69.29% ±1.35%** | Combined R1 winners: split opening, no-flip-pair, wider pair build, `target_h=6/7/5`, drawn `3` on `10+`, patient closing (`tempo=-2`, `dbl=1.5`) |
| `G4_combined` | `R057` | D1 (4,000) | 2,828 / 12 / 1,160 / 0 | **70.85% ±1.34%** | Added `target_h=4/5/3`, rank-scaled pair build from `4`, `o==2` sprint, `dbl=1.75` |
| `G4_100pct_manual` | `R068` | D1 (4,000) | 2,953 / 14 / 1,033 / 0 | **74.00% ±1.29%** | Replaced `erf()` + 15-rank stock loops with pure manual linear doubling + stock benchmark (+3.15% jump!) |
| `G4_100pct_manual` (fresh D2) | `R070` | D2 (10,000) | 7,256 / 40 / 2,704 / 0 | **72.76% ±0.83%** | Confirmed +1.85% gain over `G4_combined` (`R069`: 70.91%) on fresh seeds |
| `G5_manual_full` (fresh D2) | `R071` | D2 (10,000) | 7,304 / 38 / 2,658 / 0 | **73.23% ±0.83%** | Added `pair_min_rank=3`, `target_h=3/4/3`, drawn `3` on `9+`, `tempo=-1.5` |
| `G5_fixed_mu5` (zero counting) | `R072` | D2 (10,000) | 7,293 / 43 / 2,664 / 0 | **73.15% ±0.83%** | Removed all `v.unseen` deck counting (constant `5.0`) — only -0.08% cost! |
| `G5_mirror_build` (D2) | `R073` | D2 (10,000) | 7,316 / 37 / 2,647 / 0 | **73.34% ±0.83%** | Allowed break-even mirror pair building (+0.11%) |
| **`G5_Final` (INDEPENDENT V)** | **`R082`** | **V (60,000)** | **43,855 / 261 / 15,884 / 0** | **73.31% ±0.34%** | **Frozen finalist (`fixed_mu5` + `mirror_build`) on untouched Set V** |

### 3.3 Key Component Ablations & Strategic Discoveries

All single-factor ablations on D1 (2,000 paired seeds) and D2 (5,000 paired seeds) revealed five strong, synergistic mechanisms:

1. **Exposed-First Patience ("Preserve Hidden Cards")**:
   - Moving `target_h` (the minimum exposed card replaced before burning a hidden slot) down from `8/9/7` (`R025`: 62.02%) → `7/8/6` (`R011`: 64.26%) → `6/7/5` (`R026`: 65.35%) → `4/5/3` (`R039`: 69.74%) → `3/4/3` (`R058`: 71.69%) produced monotonic gains. Removing lead-adaptivity (`R024`: fixed `7`) cost `-0.91%`.
   - *Why*: In 2-player Skyjo, revealing hidden cards ends the round; swapping exposed cards does not. Preserving hidden cards buys more stock draws (positive option value), gives pairs time to clear, and keeps closing control in your hands.
2. **Aggressive, Rank-Scaled Pair Building + Split Opening**:
   - Disabling pair building (`R018`) dropped win share by **-2.86%** (64.26% → 61.40%). Scaling build budgets by rank and extending down to rank `3` (`R047` = 70.28%, `R061` = 71.97%) added another **+1.5–2.0%**.
   - Always splitting the opening across two columns (`R014`: 64.99%) beat always opening in the same column (`R013`: 63.99%) by **+1.00%**, because two clean columns double early pair-building opportunities.
3. **Never Flip Inside an Existing Pair**:
   - Flipping the 3rd slot of a positive pair (`flip_pair_first=true`) lost **-0.86%** (`R011` 64.26% vs `R017` 65.12%). Flipping an unopposed `10, 10, ?` only clears ~7% of the time and ~35% of the time uncovers a low keeper that spoils the triple, whereas flipping elsewhere leaves the ~5-point hidden card to be wiped for free when the 3rd `10` arrives.
4. **Why the Pure-Manual `h == 1` Rule Beat the 15-Rank Expectation Loop by +3.7% (`R066` vs `R057`)**:
   - This was our most surprising discovery. In `R057` (`G4_combined`, 70.85%), `h == 1` evaluated `Phase::pile` via a 1-step 15-rank average over stock draws. When trailing at `h == 1`, roughly half of stock draws force a temporary negative-EV "park" on an exposed card, pulling the 1-step stock average below 0 — which tricked the 15-rank loop into taking mediocre visible cards (`4, 5, 6`) instead of drawing for `-2..2`.
   - Replacing that loop with the human benchmark (`max(2.0, H - 4.5)`, plus linear doubling risk `W = 6 + 2*o`) jumped win share from **70.85% to 74.56%** on D1 (`R066`) and from **70.91% to 72.76%** on fresh D2 (`R069` vs `R070`)!
5. **Zero Deck Counting (`mu = 5.0`) Costs Virtually Nothing**:
   - Comparing exact unseen-pool mean (`R071`: 73.23%) against constant `H_EST = 5.0` with zero reads of `v.unseen` (`R072`: 73.15%) differed by just **0.08%** on 10,000 matches — well within noise (±0.83%) — making the strategy genuinely playable without card counting.

### 3.4 Dead Ends & Rejected Ideas
- **Naive `h == 1` threshold without parking (`R003`: 38.15%)**: Early `G1_base` lacked emergency parking when `x > H + 2` while trailing (forcing suicide blind-closes into doubles) and erroneously exchanged high drawn cards into `hslot` instead of rejecting+flipping when safe. Phase isolation (`R005`–`R010`) immediately exposed this single module as the entire -26% drop.
- **Building pairs of `2`s (`R074`: 70.78% vs `R071`: 73.23%, -2.45%)**: Sharp cliff below rank 3; clearing `2, 2, odd` sacrifices two strong keepers and gifts the opponent a `2`.
- **Widening ordinary draws to 4–5 or visible takes to 3 (`R040`–`R044`)**: Keeping drawn `4` on `11+` dropped `-0.99%`; keeping drawn `5` on `11+` dropped `-1.49%`; taking visible `3` dropped `-0.30%` to `-0.84%`. Keeping drawn `3` on `9+` (`R064`: +0.58%) was the exact profitable boundary.
- **Over-patient or rushed closing (`R033`, `R051`, `R052`)**: `close_tempo = +4` dropped to 62.55%; `close_tempo = -4` dropped to 65.48%; `close_tempo = -6` collapsed to 60.59% by giving `patient` too many free turns. Sweet spot was `-1.5` to `-2.0`.
- **15-rank exact stock loop & `erf()` CDF at `h == 1` (`R057`, `R069`)**: Both slower and **-1.85% to -3.7%** weaker than the clean manual stock benchmark due to 1-step parking myopia.

---

## 4. Independent Within-Range Verification & Multi-Rival Results

Frozen `G5_Final` ([policy.hpp](/Users/aurelien/Dev/GeneralStuff/Skyjo/v2/gemini/policy.hpp)) was evaluated on completely untouched seed ranges inside `[1000000000, 1099999999]`:

| Run ID | Policy | Rival | Seed Range | Pairs (Matches) | W / T / L / Stalls | Win Share | 95% CI |
|---|---|---|---|---:|---|---:|---|
| **`R082`** | **`G5_Final`** | **`patient`** | **`1050000000..1050029999`** | **30,000 (60,000)** | **43,855 / 261 / 15,884 / 0** | **73.31% ±0.34%** | **`[72.97%, 73.65%]`** |
| `R083` | `G5_Final` | `v1` | `1060000000..1060004999` | 5,000 (10,000) | 6,354 / 48 / 3,598 / 0 | 63.78% ±0.88% | `[62.90%, 64.66%]` |
| `R084` | `G5_Final` | `mirror-counter` | `1060000000..1060004999` | 5,000 (10,000) | 7,392 / 44 / 2,564 / 0 | 74.14% ±0.82% | `[73.32%, 74.96%]` |
| `R085` | `G5_Final` | `tactical` | `1060000000..1060004999` | 5,000 (10,000) | 7,331 / 58 / 2,611 / 0 | 73.60% ±0.82% | `[72.78%, 74.42%]` |
| `R086` | `G5_Final` | `brisk` | `1060000000..1060004999` | 5,000 (10,000) | 7,799 / 44 / 2,157 / 0 | 78.21% ±0.78% | `[77.43%, 78.99%]` |
| `R087` | `G5_Final` | `adaptive` | `1060000000..1060004999` | 5,000 (10,000) | 7,520 / 48 / 2,432 / 0 | 75.44% ±0.80% | `[74.64%, 76.24%]` |
| `R088` | `G5_Final` | `G5_Final` (self) | `1060000000..1060004999` | 5,000 (10,000) | 4,970 / 60 / 4,970 / 0 | 50.00% ±0.00% | `[50.00%, 50.00%]` |
| `R089` | `v1` | `patient` | `1060000000..1060004999` | 5,000 (10,000) | 5,338 / 53 / 3,336 / 1,273 | 53.65% ±0.90% | `[52.75%, 54.54%]` |

---

## 5. Audit Ledger, Reproducibility & Limitations

### Audit Summary
Every simulation run executed in this investigation — smoke test, baselines, diagnostics, ablations, sweeps, and independent checks — is logged in [audit_ledger.csv](/Users/aurelien/Dev/GeneralStuff/Skyjo/v2/gemini/audit_ledger.csv):
- **Total runs**: `89` (`R001`–`R089`), **0 aborted runs**, **0 out-of-range seeds**.
- **Total matches**: `492,200` (`332,999` wins, `2,361` ties, `154,043` losses, `2,797` stalls).
- **Stalls**: All `2,797` stalls occurred exclusively in `v1` baseline/diagnostic arms (`R001, R002, R005, R006, R008, R009, R089`). **Every standalone Gemini policy (`G1`–`G5_Final`) recorded 0 stalls across all 464,000+ matches.**
- **Seed reuse**: Explicitly documented per row in `seed_reuse` (`D1`, `D2`, `D3` reused intentionally for low-variance paired discovery comparisons; `V` (`1050000000`) and `V2` (`1060000000`) used strictly once for frozen `G5_Final` verification).

### Reproducibility
All deliverable source files live in `/Users/aurelien/Dev/GeneralStuff/Skyjo/v2/gemini/`:
- [policy.hpp](/Users/aurelien/Dev/GeneralStuff/Skyjo/v2/gemini/policy.hpp) — Frozen single-TU strategy (`namespace gemini`, global `gemini_move`).
- [harness.cpp](/Users/aurelien/Dev/GeneralStuff/Skyjo/v2/gemini/harness.cpp) — Standalone runner & audit logger calling `arena::run`.
- [audit_ledger.csv](/Users/aurelien/Dev/GeneralStuff/Skyjo/v2/gemini/audit_ledger.csv) — Complete match ledger (`R001`–`R089`).
- [report.md](/Users/aurelien/Dev/GeneralStuff/Skyjo/v2/gemini/report.md) — This report.

To reproduce the 30,000-pair independent check of the frozen finalist from `/Users/aurelien/Dev/GeneralStuff/Skyjo/v2/gemini`:
```sh
c++ -std=c++17 -O3 harness.cpp -o harness
./harness VERIFY repro G5_Final gemini patient 30000 1050000000 none "reproduce independent check"
```

### Limitations
1. **Opponent distribution**: Benchmarks measure performance against fixed heuristic bots (`patient`, `v1`, `mirror-counter`, `tactical`, `adaptive`, `brisk`). Best-response dynamics against an adaptive human who intentionally counters slow-play or mirrors pair-building aggressively remain open.
2. **Human arithmetic at `h == 1` and Final Reply**: While zero card counting and zero transcendental functions are required, the closing (`h == 1`) and final-reply rules still involve quick linear mental arithmetic (estimating `OppAfter`, cushion `W = 6 + 2*o`, and comparing 3 option scores). Humans approximating those thresholds to the nearest integer may see minor variance, though sensitivity checks (`R075`–`R077`) showed flat performance (`73.0%–73.2%`) across nearby threshold perturbations.
3. **Anti-stall ramp**: The 24/56 quiet-turn anti-stall ramp is calibrated to eliminate stalls cleanly under `arena.hpp`'s 96-quiet-turn rule; casual tabletop games without a formal turn-stall rule rarely reach 24 consecutive non-revealing turns.
