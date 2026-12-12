# Skyjo 2-Player Research Report: Architecture, Audit, Complete Simulation Inventory & v3 META Playbook

This report documents the full three-generation research effort (**v1 → v2 → v3**) on **2-player official Skyjo** (100-point matches) in this repository. It serves as the single self-contained technical reference covering the unified v3 architecture, every defect discovered and fixed across the codebase, an exact CSV-verified inventory of all **15,347,700 recorded 100-point match attempts** (`48,830` recorded stalls: `41,732` in v2 and `7,098` in v3's `v1`-base phase rows—`2,485` in `v1` `none` plus `4,613` in the `v1`-base hybrid `opening` [`2,434`] and `middle` [`2,179`] rows where legacy `v1` still controls the late game; **0 stalls** across all full-policy `v3-meta` and fixed-v2 runs, including all `500,000` attempts in `matchups.csv`, all `240,000` in `bugfix_ablation.csv`, and all `v1-voluntary`, `late`, `middle+late`, and `all` rows in `phases.csv`) and **14,163,776 single-position continuation rollouts** (**29,511,476 total rollouts**), all held-out experimental results, honest methodological limitations, the recommended human 2-player Skyjo META playbook, and the external adversarial review resolution log.

---

## Executive Summary

- **Champion Policy (`v3-meta`):** Implemented in `src/policies/v3_meta.hpp`, `v3-meta` achieves **77.55%** win share (95% CI `77.23–77.87%`, **0 stalls**) over 30,000 held-out paired deals (60,000 match attempts) against `patient` (`results/v3/matchups.csv`, seed `3101000000`). On those identical 30,000 paired deals (60,000 match attempts), `v3-meta` outperforms the frozen v2 champion (`v2-gemini-frozen`, `73.63%`) by **+3.92 pp** and the bug-fixed v2 champion (`v2-gemini-fixed`, `74.55%`) by **+3.00 pp**.
- **Direct Head-to-Head Dominance (0 Stalls Across All 500,000 Held-Out Matchup Attempts):**
  - **`v3-meta` vs `v2-gemini-frozen`:** **55.28%** (`54.95–55.62%`, 60,000 attempts)
  - **`v3-meta` vs `v2-gemini-fixed`:** **53.86%** (`53.54–54.19%`, 60,000 attempts)
  - **`v3-meta` vs `v2-sol-frozen`:** **61.90%** (`61.47–62.34%`, 40,000 attempts)
  - **`v3-meta` vs `v2-sol-fixed`:** **62.39%** (`61.95–62.82%`, 40,000 attempts)
  - **`v3-meta` vs `v1` (`1-2-keep2`):** **66.46%** (`66.03–66.90%`, 40,000 attempts)
  - **`v3-meta` vs `v1-voluntary`:** **67.16%** (`66.72–67.59%`, 40,000 attempts)
  - **`v3-meta` vs `mirror-counter`:** **77.70%** (`77.31–78.09%`, 40,000 attempts)
- **Measured Bugfix Impact (`results/v3/bugfix_ablation.csv`, 240,000 held-out attempts, 0 stalls):** Fixing the verified bugs in frozen v2 Gemini yields **+0.93 ± 0.38 pp** vs `patient` on paired deals (`74.47%` vs `73.54%`) and **51.16% vs 48.85%** (direct paired contrast **+2.31 ± 0.74 pp**) head-to-head against frozen v2 Gemini. Fixing the verified bugs in frozen v2 Sol yields **+0.14 ± 0.30 pp** vs `patient` (`69.73%` vs `69.59%`) and **50.16% vs 49.84%** (paired contrast `+0.32 ± 0.54 pp`) head-to-head, while eliminating catastrophic blunders like refusing `-2` discards and clearing negative triples.
- **Clean Phase Attribution (`results/v3/phases.csv`, 240,000 held-out attempts across 12 rows):** Against the stall-free `v1-voluntary` baseline (`62.85%` vs `patient`, 0 stalls), `v3-meta` achieves **+0.08 ± 0.80 pp** (`opening`), **+3.86 ± 0.82 pp** (`middle`), **+9.57 ± 0.71 pp** (`late`, when either player has `<= 2` hidden cards or `closer >= 0`), **+13.33 ± 0.80 pp** (`middle+late`), and **+14.73 ± 0.81 pp** (`all`, `77.58%`).
- **Total Verification Coverage:** `make clean && make all && make test && make verify-archive` passes with zero compiler warnings (`-O3 -std=c++17 -Wall -Wextra -Wpedantic`), executing **23,901** engine unit assertions (`engine_test`), **50,059** policy regression & fuzz assertions (`policy_test`, covering 9/9 audit + 6/6 GPT regression suites incl. end-to-end Option B/C + 25,000 fuzz decisions), **12,147** C-ABI/WASM bridge checks (`web_check` across 8 policies), `analyze.py --self-test`, `node --check scripts/check_web.mjs`, `archive/v2/results/finalists.sha256` SHA-256 verification, and `archive/v2/arena-test.cpp`.

---

## 1. Repository Architecture & Evolution (v1 → v2 → v3)

### 1.1 Evolution Across Three Generations

| Era | Location | Core Engine | Key Innovation | Key Limitation Fixed in Later Era |
|---|---|---|---|---|
| **v1** | `archive/v1/` | `simulator.cpp` + 9 duplicated CLI loops | Empirical discovery of exposed-first patience (`1-2-keep2`), 2-hidden buffer, positive pair denial, and exact 1-ply final-reply analysis | Artificial 12-turn anti-loop forced stock draw & disabled doubling guard; 1-ply opponent pool (`patient`); duplicated diverging simulators; stock-recycle belief corruption & UB/throws |
| **v2** | `archive/v2/` | `arena.hpp` wrapping `v1/meta-play.cpp` | Unrestricted official rules (no 12-turn cap), zero-credit stall accounting (`max_quiet = 96`), public-information `View` API, independent AI finalist competition (Gemini vs Sol) under pre-registered `PROTOCOL.md` & SHA-256 freezes | Inherited post-recycle `unseen` belief merge; broken `baseline("split")`; O(T²) quiet scan in policies; phase ablation vs stalling `v1` conflated stall removal with skill; 8 verified bugs across frozen finalists |
| **v3** | `src/`, `scripts/`, `results/v3/` | Self-contained `src/engine.hpp` (`namespace skyjo`) | Portable SplitMix64 + Fisher-Yates RNG; exact post-recycle `hidden_counts` vs `stock_counts` separation; official Magilano pre-opening discard timing; O(1) `View::quiet`; bug-fixed baselines & v2 ports; multi-opponent disjoint-seed development of `v3-meta` with exact card counting & `h <= 2` DP | Frozen v2 WebAssembly binary (`visual-report/v2-policy.wasm`) preserved for historical v2 parity because host lacks `wasm-ld`/`wasi-sdk` (see §5.2) |

### 1.2 Clean v3 Directory & File Architecture

- **`src/engine.hpp`** (`namespace skyjo`): Single canonical, self-contained C++17 engine with zero dependencies on `archive/v1/`. Provides exact official rules, public-information `View`, deterministic paired-deal runner `skyjo::run()`, and bug-fixed built-in baselines (`patient`, `v1`, `v1-voluntary`, `split`, `mirror`, `mirror-counter`, `brisk`).
- **`src/policies/`**:
  - `v3_meta.hpp` — Frozen v3 champion policy (`v3-meta`), structured around named strategic constants (`Params`) and four clean modules: opening, card-count-aware mid-game (`h >= 2`), `h == 1` closing zone (exact 15-rank blind-flip / stock EV and before-and-after `final_column_ev` reply model with 1-ply continuation proxy and hard anti-stall guard), and exact 100-point final-reply DP (`h <= 2`).
  - `v2_gemini_fixed.hpp` — Clean v3 port of Gemini 4 Neon High fixing all 4 verified audit defects plus O(1) `v.quiet` and empty-stock safety.
  - `v2_sol_fixed.hpp` — Clean v3 port of GPT-6.2 Sol xhigh fixing all 4 verified audit defects plus O(1) `v.quiet` and empty-stock safety.
  - `v2_adapters.hpp` — Zero-modification adapter wrapping the SHA-256-verified frozen `archive/v2/gemini/policy.hpp` (`v2-gemini-frozen`) and `archive/v2/sol/policy.hpp` (`v2-sol-frozen`) onto `skyjo::View`/`skyjo::Action`.
  - `registry.hpp` — Unified `skyjo::make_policy(name)` and `skyjo::policy_names()` lookup used by CLI runners, tests, and web bridge.
- **`src/cli/`**:
  - `runner.cpp` — Strict single-threaded paired-deal CLI runner (`pairs >= 2` validation, optional per-match CSV record export via `--records`, configurable `--max-quiet` / `--max-rounds`).
  - `tournament.cpp` — Multi-threaded, bit-exact deterministic tournament CLI supporting `matchup`, single-pass paired `h2h`, paired `compare`, and `phases` ablation modes (aggregating in exact pair order regardless of thread count).
  - `web.cpp` — Hardened C-ABI / WebAssembly policy bridge with full input bounds validation (error codes `-1..-8`), `turn = max(turn, quiet + 1)` clamping, and optional post-recycle `stock_counts_ptr` support.
- **`src/tests/`**:
  - `engine_test.cpp` (23,901 assertions), `policy_test.cpp` (50,059 assertions including 9/9 audit + 6/6 GPT bug regression suites + 25,000 random-state fuzz decisions), and `web_check.cpp` (12,147 assertions across all 8 policies + malformed-input rejections).
- **`scripts/`**:
  - `run_v3_eval.sh` — Reproducible shell script generating all 980,000 held-out confirmation match attempts in `results/v3/{bugfix_ablation,matchups,phases}.csv`.
  - `analyze.py` — Statistical analyzer computing win share, 95% paired CIs, `completed_share`, paired-difference gains vs `--control`, and strict invariant validation (`max(scores) < 100` on stalls, `rounds >= 1`, no unknown outcomes).
  - `check_web.mjs` — Node.js parity verifier checking native vs WASM policy decisions.
- **`results/v3/`**: All v3 held-out confirmation CSVs (`matchups.csv`, `bugfix_ablation.csv`, `phases.csv`) and complete development provenance (`tuning_log.csv`).
- **`visual-report/`**: Static interactive HTML/CSS/JS report and turn adviser (`index.html`, `v2-research.html`, `gemini-research.html`, `sol-research.html`, `worksheet.html`, `protocol.html`, `study.html`, `v1.html`, `adviser.js`, `recipe.js`, `turn-page.js`, `turn-v2.js`, `v2-policy.wasm`, `data/`).
- **`archive/v1/` & `archive/v2/`**: Preserved historical code, docs, and results. Frozen v2 finalists and `.csv.gz` archives remain byte-for-byte intact and verifiable via `make verify-archive`.

### 1.3 How the v3 Simulation Engine (`src/engine.hpp`) Works Mechanically

1. **Official 150-Card Deck:** Exact composition: five `-2`s, ten `-1`s, fifteen `0`s, and ten each of `1..12` (sum `760`, deck mean `760 / 150 = 5.06667`).
2. **Portable Deterministic RNG (`SplitMix64` + Fisher-Yates):** Replaces `std::uniform_int_distribution` (whose bit-consumption differs between libc++ and libstdc++) with a portable `SplitMix64` generator and Lemire/rejection-free unbiased Fisher-Yates shuffle, guaranteeing bit-identical deals across macOS, Linux, and compilers.
3. **Official Magilano Opening Setup & Simulator Conventions:** Each player is dealt 12 face-down cards (`kHidden = 20`) arranged in 4 vertical columns of 3 (`[0,1,2]`, `[3,4,5]`, `[6,7,8]`, `[9,10,11]`). Matching both the printed English and French Magilano rulebooks, the **initial discard card is flipped face up from the draw pile before players reveal their two opening cards** (`View::discards.size() == 1` and `View::top()` is visible during `Phase::opening`). Round 1 starts with the higher 2-card sum (using a deterministic seeded coin-flip on opening ties as a simulator convention); Rounds 2+ start with the previous round's closer. Stock recycling (shuffling all discards beneath the top card when the draw pile empties) is likewise documented as a simulator convention matching standard tabletop play.
4. **Turn Structure, Mandatory Clears & Exact Discard Burial Order:** On `Phase::pile`, the active player either takes the top discard (`Kind::take`) onto any live slot or draws from stock (`Kind::draw`). After drawing (`Phase::drawn`), the player either exchanges onto any live slot (`Kind::exchange`) or rejects the drawn card onto the discard pile and flips a hidden card (`Kind::reject`). Whenever 3 face-up cards in a column share any rank (including `0`, `-1`, `-2`, and including final-reveal flips at round end), the column clears immediately to `kEmptySlot = 21` and the 3 cleared cards are placed on top of the discard pile *after* the displaced/rejected card (so `discards[n-4]` is the displaced card and `discards[n-3..n-1]` are the cleared triple, leaving the cleared rank on top).
5. **Exact Post-Recycle Belief Separation (`hidden_counts` vs `stock_counts` vs `unseen`):** When the stock empties and discards (all cards beneath the top discard) are reshuffled into a new stock, `v.recycled` becomes `true`. Unlike v1 and v2—which merged known reshuffled discards back into one corrupted `unseen` histogram—`skyjo::View` tracks:
   - `hidden_counts`: exact multiset of cards still hidden on the two boards (plus unflipped stock *before* the first recycle);
   - `stock_counts`: exact multiset currently inside the draw pile (before recycle, equal to `hidden_counts`; after recycle, equal to the *exact* reshuffled discard multiset!);
   - `unseen`: total unaccounted cards (`hidden_counts` pre-recycle; `hidden_counts + stock_counts` post-recycle).
6. **Closer Doubling & 100-Point Match End:** When a player has 0 hidden cards, the opponent takes exactly one final reply turn, after which all remaining hidden cards are flipped (triggering any mandatory final-reveal column clears). If the closer's round score is **strictly positive (`> 0`)** and **not strictly lower** than the opponent's (`closer_pts >= other_pts`, including ties), the closer's round score is doubled. Non-positive scores (`<= 0`) are never doubled. Match play continues until `max(scores[0], scores[1]) >= 100`; the lower total score wins (`0.5` on tie).
7. **O(1) Stall Tracking & Paired-Deal Evaluation:** `View::quiet` directly counts consecutive non-revealing turns in O(1) (resetting whenever a hidden card is flipped or replaced). Under default `Limits{max_quiet_turns = 96, max_rounds = 1000}`, a round hitting `quiet >= 96` ends as `Status::stalled_round` and a match hitting `1000` rounds ends as `Status::stalled_match`; both receive **0 win credit** for both seats (with zero artificial 12-turn rule distortion). `skyjo::run()` evaluates each deal seed `first_seed + k` twice with seats swapped (pair score `∈ {0, 0.25, 0.5, 0.75, 1.0}`) and computes exact Welford paired standard errors and 95% CIs (`± 1.96 * SE`).

---

## 2. Audit & Bugfix Ledger (What Was Found and Fixed)

Before building v3, an independent 5-agent audit (`v1-reviewer`, `v2-core-reviewer`, `agents-reviewer`, `web-reviewer`, and `verifier`) inspected all 147 tracked files and empirically reproduced **9/9** policy bug counterexamples with zero false positives. Every Critical, Major, and Minor defect was systematically resolved across `src/`, `archive/`, and `visual-report/`.

### 2.1 Critical Defects Found & Resolved

| # | Scope | Defect & Root Cause | Fix & Location |
|---|---|---|---|
| **C1** | Frozen v2 Gemini (`archive/v2/gemini/policy.hpp:239, 251-269, 278-294, 322-326`) | **Final-reply units & scale mismatch:** (1A) On `Phase::pile`, when `opp_m + opp_pts >= 100`, `final_reply_eval()` switched to `±1000` match-win scale (`2000*(p_win - 0.5)`) and added `60*p_dbl`, yet compared `best_take_v - base_v` against a points-scale `bench` (`~2–7`), causing terrible takes (reproduced: at `90 vs 90`, `opp_pts=15`, `exp=12`, `h=1`, takes `11` onto `12`). (1B) On `Phase::drawn`, `h==0` used `0.01` tie-break weight while uncertain `h>=1` used `0.1` (`10×` larger) with no guaranteed-win guard, throwing away 100% certain match wins (reproduced: at `95 vs 85`, swaps `1` onto `11` instead of locking `110 vs 115`). | Unified continuous match-equity / terminal-utility scale, exact without-replacement `h <= 2` enumeration with natural clears over `v.hidden_counts`, Priority 1 guaranteed match-win guard (`h <= 2`) on both `pile` and `drawn`, and exact 15-rank `Phase::pile` stock EV over `v.stock_counts` in `src/policies/v2_gemini_fixed.hpp` & `src/policies/v3_meta.hpp`. Verified in `src/tests/policy_test.cpp`. |
| **C2** | Frozen v2 Sol (`archive/v2/sol/policy.hpp:207-209, 232`) | **`LateRound::stock_merit()` 2-point `(0, 7)` hallucination:** Approximated stock draws as `1/3 * best(0) + 2/3 * best(7)`. Holding `[7,7,12]` (`h=2`), the phantom 66.7% `7`-clear inflated `stock_merit()` enough to refuse a visible `-2` discard (reproduced; 466 refusals of `<= 1` discards in 4k matches). | Replaced with exact 15-rank expectation over `v.stock_counts` in `src/policies/v2_sol_fixed.hpp`. Verified in `src/tests/policy_test.cpp`. |
| **C3** | Frozen v2 Sol (`archive/v2/sol/policy.hpp:105-110, 121`) | **`early_move()` unconditional `+30` clear priority:** Missing `incoming >= 0` guard plus `30 + merit` bypassed `best < 30`, forcing negative-triple and weak clears over far better swaps (reproduced: holding `[-2,-2,10]` + exposed `12` with drawn `-2`, cleared `[-2,-2,10]` for `+6` instead of replacing `12` for `+14`; 1,005 triggers in 4k matches). | Added `incoming >= 0` guard and direct merit comparison in `src/policies/v2_sol_fixed.hpp`. Verified in `src/tests/policy_test.cpp`. |
| **C4** | v1 Engine (`archive/v1/simulator.cpp:251-252`, `tactics.cpp:189`, `replay.cpp:77-79`, `pocket-policy.cpp:66-68`) | **Artificial 12-turn anti-loop rule:** Forced stock draws and disabled the doubling guard at `quiet >= 12` (triggered 20,176 times in `mirror-matchups.csv`, 12,499 in `trace-runs.csv`), masking v1's 12.33% natural stall rate. | Eliminated completely in `src/engine.hpp` (official unrestricted rules + `Limits{96, 1000}` zero-credit stalls + stall-free `v1-voluntary`). |
| **C5** | v1 Engine (`archive/v1/simulator.cpp:128-181`) | **Final-reply raw-EV clear-math bugs in `choose()`:** Failed to price destroying an existing `(a,a,?)` final-reveal clear or creating a new `(x,x,?)` final-reveal clear (`128/5,000` rows in `endgame-results.csv` had `optimal_raw < baseline_raw`). | Fixed via exact `final_column_ev()` in `src/engine.hpp` and `col_clear_ev()` in `archive/v1/simulator.cpp` (guarded by `SKYJO_V2_FROZEN_EVAL` to preserve v2 SHA/WASM parity). Verified on proof seeds `132002211` and `132000237`. |
| **C6** | v1 Methodology (`archive/v1/META.md:62-70`, `meta-play.cpp`) | **Weak 1-ply opponent-pool & continuation bias:** Every v1 replay/tactic study used myopic 1-ply `patient`/`mirror` (beaten `62.26%` by `1-2-keep2`), ignored 100-pt cumulative match scores, and `1-2-keep2` fell back to `patient` on 58.08% of turns. | Superseded in v3 via multi-opponent tuning (`patient`, `v1-voluntary`, `mirror-counter`, `v2-sol-frozen`, `v2-gemini-fixed`) and full 100-pt scoreboard equity. Archived v1 docs bannered. |
| **C7** | Cross-cutting v1 + v2 (`archive/v1/simulator.cpp:243-247`, `archive/v2/arena.hpp:143-148`, 7 v1 CLIs) | **Stock-recycle belief corruption & v1 crash/UB:** Both v1 and v2 merged known reshuffled discards back into `unseen`/`counts`; 5 v1 CLIs threw on empty stock and `flip-target.cpp`/`rank-replay.cpp` invoked UB calling `stock.back()` unchecked. | `src/engine.hpp` strictly separates `hidden_counts` vs `stock_counts` vs `unseen` on recycle (unit-tested in `engine_test.cpp`); all archived v1 CLIs patched with `ensure_stock()`. |

### 2.2 Major Defects Found & Resolved

1. **Gemini `find_deny_bury_slot()` self-clear & doc contradiction (`archive/v2/gemini/policy.hpp:448-471`):** Never excluded `a == x && b == x`, so holding `[10,10,4]` vs opp `[10,10,12]` with drawn `10` cleared its own column and put `10` right back on top of the discard pile, contradicting `v2/GUIDE.md:28` & `visual-report/index.html:43`. **Fixed** in `v2_gemini_fixed.hpp` and `v3_meta.hpp` (`if (a == x && b == x) continue;`), and docs reconciled in `archive/v2/` and `visual-report/`.
2. **Gemini Tactic 2 vault-keeper overwrite (`archive/v2/gemini/policy.hpp:560-572`):** Line 566 checked `third <= 2` (the remaining card) instead of `old <= 2` (the displaced card), replacing `0` on `[4,0,3]` and handing `0` to the opponent (1,559 triggers in 4k matches). **Fixed** in `v2_gemini_fixed.hpp` and `v3_meta.hpp` (`if (old < kHidden && old <= 2) continue;`), and docs updated to specify `opp_has_pos_pair` and `<= 2`.
3. **Both v2 Finalists — Safe-`H` feed-protection bypass (`sol/policy.hpp:84,94`, `gemini/policy.hpp:514-515`):** Sol checked printed `board[high] >= 4` instead of `high_merit >= 4`; Gemini fell back to `allow_feed = true` even when hidden slots existed, feeding opponent a 32-pt clear when placing `0`. **Fixed** in `v2_gemini_fixed.hpp`, `v2_sol_fixed.hpp`, and `v3_meta.hpp`.
4. **Sol `take_certain_match_win()` misses double-to-100 wins (`archive/v2/sol/policy.hpp:251,262`):** Early-returned whenever `scores[1-me] + rival < 100`, missing guaranteed match wins where doubling pushes opponent `>= 100`, and omitted `rival > 0`. **Fixed** in `v2_sol_fixed.hpp` (and handled natively in `v3_meta.hpp`).
5. **v1 `meta-league.cpp` / `meta-tune.cpp` `H=7, x=3` blind-inversion bug & `simulator.cpp` off-by-one `pair_value()`:** `*-keep3` placed `x=3` into a hidden slot (~5.07 EV) instead of replacing exposed `7`; `pair_value()` failed to decrement drawn/flipped cards. **Fixed** in `src/engine.hpp` and `archive/v1/`.
6. **v2 Core — Phase-ablation stall conflation, broken `baseline("split")`, & `tournament.sh` tiebreak:** v2's `phases.csv` compared only against stalling `v1` (bundling ~6 pp of stall elimination into `late`); `arena::classic()` hardcoded slots `0,1` before checking `"split"`; `tournament.sh:31` omitted `stalled_match`. **Fixed** in `src/engine.hpp`, `results/v3/phases.csv` (benchmarking against both `v1-voluntary` and `v1`), `archive/v2/arena.hpp`, `archive/v2/tournament.sh`, and `archive/v2/REPORT.md`.
7. **v1 & v2 Provenance/Narrative Gaps:** Documented v1's unreferenced `meta-transfer.csv` null `wide+pair` result (`+0.039 pp` avg) and 5-stage tuning pipeline in `archive/v1/META.md`; corrected `archive/v2/gemini/report.md` (`130,000` → `120,000` `G5_Final` matches excluding `R089` v1 control with 1,273 stalls; `>26 SE` → `>51 SE`; `Step 5` → `Step 4`); fixed 0.01 pp rounding slips (`61.99%` → `62.00%`, `56.24` → `56.23`, `43.76` → `43.77`, `+18.19` → `+18.18`, `0.08` → `0.09`).
8. **Visual Report & WASM Hardening (`visual-report/` & `src/cli/web.cpp`):** Fixed 31 broken raw-Markdown list lines in `gemini-research.html`; fixed `meta.css` (`.fields input`, scoped `.lookup th:first-child`, mobile `.formgrid`, `pre { overflow-x: auto }`) and `study.html` WCAG AA contrast (`3.23:1` → `5.92:1`); added strict bounds checking in `src/cli/web.cpp` and `turn-v2.js` plus actionable `file://` HTTP-server guidance and `v1.html` navigation back-link.

### 2.3 Minor Defects & Subtle Setup Fixes Resolved

- **Official opening discard timing (`src/engine.hpp`):** Verified against both the English and French Magilano rulebooks—`src/engine.hpp` flips the initial discard card face up *before* opening reveals (aligned with `archive/v2/arena.hpp` and verified byte-identical across all held-out policy evaluations, since none of the current policies condition opening slots on `v.top()`).
- **O(1) `View::quiet`:** Eliminated O(T²) history scans across all v3 policies (`v2_gemini_fixed`, `v2_sol_fixed`, `v3-meta`) and added `quiet` directly to `archive/v2/arena.hpp::View`.
- **Empty-stock safety, C-ABI phase validation & strict CLI guards:** Added `v.stock_size > 0` guards before `Kind::draw` in all v3 policies; added phase-specific board/count/legal-action guards in `src/cli/web.cpp` and all policy entry points; added strict integer/u64 + seed-overflow parsing in `src/cli/runner.cpp`, `src/cli/tournament.cpp`, and `archive/v2/runner.cpp`; added `-MMD -MP` transitive header dependencies in `Makefile`; added strict outcome/stall invariant checks in `scripts/analyze.py` and `archive/v2/analyze.py`; extended `visual-report/adviser.js` to handle double-to-100 final-reply wins.
- **Expanded deterministic unit tests:** Added tests for closer tie-doubling, `<= 0` non-doubling, final-reveal positive/negative clears, 4-card burial order, clearing all 4 columns, `stalled_match`, full `View::legal` matrix, `split` opening (`0, 3`), `quiet = 24 / 56` + 100-pt match-end + malformed 0-hidden opening fixtures, and all 5 GPT Round 1 policy regressions.

### 2.4 Measured Held-Out Impact of v2 Bugfixes (`results/v3/bugfix_ablation.csv`)

Evaluated on fresh held-out seeds `3100000000+` under `src/engine.hpp` (20,000 paired deals = 40,000 match attempts per policy arm; 240,000 attempts total, **0 stalls**):

| Ablation | Fixed Policy | Frozen Policy | Rival / Mode | Fixed Win Share | Frozen Win Share | Paired Contrast `A − B` (95% CI) | Stalls (Fixed / Frozen) |
|---|---|---|---|---:|---:|---:|---:|
| Gemini vs `patient` | `v2-gemini-fixed` | `v2-gemini-frozen` | `patient` (identical deals) | **74.47%** | 73.54% | **+0.93 ± 0.38 pp** | 0 / 0 |
| Gemini Head-to-Head | `v2-gemini-fixed` | `v2-gemini-frozen` | Direct H2H | **51.16%** | 48.85% | **+2.31 ± 0.74 pp** | 0 / 0 |
| Sol vs `patient` | `v2-sol-fixed` | `v2-sol-frozen` | `patient` (identical deals) | **69.73%** | 69.59% | +0.14 ± 0.30 pp | 0 / 0 |
| Sol Head-to-Head | `v2-sol-fixed` | `v2-sol-frozen` | Direct H2H | **50.16%** | 49.84% | +0.32 ± 0.54 pp | 0 / 0 |

*(CSV exact values: Gemini vs `patient` `74.4650%` vs `73.5363%`, diff `+0.9288 ± 0.3833 pp`; Gemini H2H `51.1550%` vs `48.8450%`, `A − B` contrast `+2.3100 ± 0.7371 pp` [equivalently `+1.1550 ± 0.3686 pp` over 50%]; Sol vs `patient` `69.7250%` vs `69.5900%`, diff `+0.1350 ± 0.3043 pp`; Sol H2H `50.1575%` vs `49.8425%`, `A − B` contrast `+0.3150 ± 0.5354 pp`.)*

Fixing Gemini's verified bugs produces a statistically decisive **+0.93 pp** jump vs `patient` (confirmed again at **+0.92 pp** on the separate 60,000-attempt `3101000000` block in `results/v3/matchups.csv`: `74.55%` vs `73.63%`) and **51.16%** direct H2H over frozen v2 Gemini.

---

## 3. Complete Simulation Inventory & Exact Number of Games Simulated

Every count below was programmatically computed directly from the committed CSVs across `archive/v1/`, `archive/v2/`, and `results/v3/`, with strict de-duplication:
- **Zero double-counting of summary/subset files:** `archive/v2/results/selection.csv` (2 rows) and `archive/v2/results/phases.csv` (5 rows) are strict subsets of `archive/v2/results/summary.csv` (22 rows) and are counted **once** inside `summary.csv`.
- **Zero double-counting of `started`/`complete` log pairs:** `archive/v2/sol/audit.csv` logs both `started` and `complete` rows per run; only `complete` rows (`246` runs = `3,698,500` match attempts) are counted in the main total, with the `2` parser-failed `partial` runs (`12,200` attempts, deterministically replayed in runs 3–4) footnoted separately.
- **Explicit separation of rollout types & stalls:** Full 100-point **match attempts** (`15,347,700`, of which `48,830` recorded stalls occurred: `41,732` in v2 and `7,098` in v3's `v1`-base phase rows—`2,485` in `v1` `none` plus `4,613` in the `v1`-base hybrid `opening` [`2,434`] and `middle` [`2,179`] rows where legacy `v1` still controls the late game; **0 stalls** across all full-policy `v3-meta` and fixed-v2 runs, including all `500,000` attempts in `matchups.csv`, all `240,000` in `bugfix_ablation.csv`, and all `v1-voluntary`, `late`, `middle+late`, and `all` rows in `phases.csv`) are kept strictly separate from single-position Monte Carlo continuation rollouts (`14,163,776`) and exact analytical DP evaluations (`5,000` endgame states).

### 3.1 Grand Summary Across All Three Eras

| Era | Category | 100-Pt Match Attempts | Recorded Stalls | Single-Position Continuations | Exact DP States |
|---|---|---:|---:|---:|---:|
| **v1** (`archive/v1/`) | Recorded full-match CSVs (14 files) | 8,288,000 | 0 *(12-turn cap)* | — | — |
| **v1** (`archive/v1/`) | Conditioned continuation studies (8 CSVs) | — | — | 14,163,776 | — |
| **v1** (`archive/v1/`) | Exact final-reply DP (`endgame-results.csv`) | — | — | — | 5,000 |
| **v2** (`archive/v2/results/`) | Official selection, confirmation, phase, loop & sensitivity (`summary.csv`) | 725,000 | 16,968 | — | — |
| **v2** (`archive/v2/gemini/`) | Gemini discovery & verification ledger (`audit_ledger.csv`, 89 runs) | 492,200 | 2,797 | — | — |
| **v2** (`archive/v2/sol/`) | Sol discovery & verification ledger (`audit.csv`, 246 complete runs)¹ | 3,698,500 | 21,967 | — | — |
| **v3** (`results/v3/`) | Disjoint-seed development tuning (`tuning_log.csv`, 38 variants)² | 1,164,000 | 0 *(not logged per-row)* | — | — |
| **v3** (`results/v3/`) | Held-out confirmation (`bugfix_ablation` + `matchups` + `phases`)³ | 980,000 | 7,098 *(`v1` `none` + `v1`-base `opening`/`middle` hybrids)* | — | — |
| **TOTAL** | **All Three Eras Combined (v1 + v2 + v3)** | **15,347,700** | **48,830** | **14,163,776** | **5,000** |
| **COMBINED ROLLOUTS** | **Match Attempts + Continuation Rollouts** | **29,511,476** | | | |

*Footnotes on exact accounting:*
1. Sol's `audit.csv` also records 2 `partial` runs (runs 1–2, totaling `12,200` executed attempts) whose C++ simulator finished cleanly before an initial Python log-parser error; runs 3–4 (`smoke-recovery` = `200`, `reference-recovery` = `12,000`) replayed those exact seeds and are included in the `3,698,500` complete-run count.
2. `results/v3/tuning_log.csv` excludes nominal `50.00%` self-play reference cells (`v2-gemini-fixed` vs itself).
3. In `results/v3/phases.csv`, the `late`, `middle+late`, and `all` rows (`20,000` attempts each) were executed independently in both the `v1-voluntary` and `v1` CLI invocations (`240,000` executed attempts across 12 rows; `180,000` unique phase configurations). All `7,098` stalls in `results/v3/` occurred where legacy `v1` still controlled the late game: `2,485` in `v1` `none` plus `4,613` in the `v1`-base hybrid `opening` (`2,434`) and `middle` (`2,179`) rows. Every full-policy `v3-meta` and fixed-v2 run—all `500,000` attempts in `matchups.csv`, all `240,000` in `bugfix_ablation.csv`, and all `v1-voluntary`, `late`, `middle+late`, and `all` rows in `phases.csv`—had **0 stalls**.
4. Several v1 validation programs (`meta-cap.cpp`, `meta-tune.cpp`, `meta-league.cpp`) also ran paired `buffer` comparator matches inline to compute `vs_buffer_pp` columns, and the v1 continuation studies scanned source matches to sample boards (`32,000` discovery + `50,000` validation for `replay`, `16,000` for `flip-target`, `12,000` for `pair-offer`). Because those auxiliary matches are not individual result rows, they are excluded from the `15,347,700` row-verified headline total so every number above reproduces directly from the CSVs.

### 3.2 File-by-File Breakdown: v1 Era (`archive/v1/`)

#### A. Full 100-Point Match CSVs (`8,288,000` match attempts)

| CSV File | Stage | Rows | Paired Deals (`×2`) | Match Attempts | Purpose |
|---|---|---:|---:|---:|---|
| `archive/v1/matchups.csv` | Discovery + Validation | 20 | 156,000 | 312,000 | 1-ply policy ladder (`fast`, `greedy`, `tactical`, `patient`, ablations) |
| `archive/v1/mirror-matchups.csv` | Validation | 6 | 240,000 | 480,000 | Mirror-pair defense & `mirror-counter` study |
| `archive/v1/tactics-results.csv` | Validation | 16 | 512,000 | 1,024,000 | Tactical rule sweeps (pair, clear, 2-hidden buffer) |
| `archive/v1/transfer-results.csv` | Validation | 16 | 480,000 | 960,000 | Transfer tests of replay-derived overrides |
| `archive/v1/pocket-discovery.csv` | Discovery | 68 | 408,000 | 816,000 | Pocket-policy candidate discovery |
| `archive/v1/pocket-validation.csv` | Validation | 12 | 360,000 | 720,000 | Pocket-policy validation |
| `archive/v1/meta-transfer.csv` | Validation | 16 | 400,000 | 800,000 | Rule transfer (`buffer` / `narrow` / `wide` / `wide+pair`) |
| `archive/v1/meta-tune-discovery.csv` | Discovery | 100 | 450,000 | 900,000 | META lookup parameter discovery |
| `archive/v1/meta-tune-validation.csv` | Validation | 8 | 224,000 | 448,000 | META lookup parameter validation |
| `archive/v1/meta-cap-discovery.csv` | Discovery | 24 | 156,000 | 312,000 | Stock keep-ceiling discovery |
| `archive/v1/meta-cap-validation.csv` | Validation | 8 | 208,000 | 416,000 | Stock keep-ceiling validation |
| `archive/v1/meta-league-discovery.csv` | Discovery | 60 | 300,000 | 600,000 | 12-recipe × 5-opponent league discovery |
| `archive/v1/meta-league-validation.csv` | Validation | 7 | 210,000 | 420,000 | Final `1-2-keep2` validation vs 7 rivals |
| `archive/v1/trace-runs.csv` | Trace generation | 5 | 40,000 | 80,000 | Detailed turn/endgame trace matches (`5` matchups × `16,000`) |
| **v1 Full-Match Subtotal** | | **366** | **4,144,000** | **8,288,000** | |

#### B. Single-Position Continuation Rollouts (`14,163,776` continuations) & Exact DP (`5,000`)

| CSV File(s) | Split | Positions / Boards | Worlds / Position | Actions / World | Continuations |
|---|---|---:|---:|---:|---:|
| `archive/v1/flip-target-results.csv` | Validation | 2,880 (6 contexts × 480) | 128 | 2 (target vs alt) | 737,280 |
| `archive/v1/pair-offer-results.csv` | Validation | 2,360 (8 bands) | 128 | 2 (pair vs stock) | 604,160 |
| `archive/v1/replay-discovery-states.csv` | Discovery | 800 (799 w/ other swap) | 64 | 2–3 | 153,536 |
| `archive/v1/replay-validation-states.csv` | Validation | 1,600 (1,599 w/ other swap) | 128 | 2–3 | 614,272 |
| `archive/v1/replay-examples-states.csv` | Examples | 6 (6 w/ other swap) | 4,096 | 3 | 73,728 |
| `archive/v1/rank-replay-a.csv` (`seed 79402117`) | Discovery | 3,840 boards × 2 modes × 15 ranks | 12 | 3 (high / blind / draw-or-flip) | 4,147,200 |
| `archive/v1/rank-replay-b.csv` (`seed 81240731`) | Replication | 3,840 boards × 2 modes × 15 ranks | 12 | 3 | 4,147,200 |
| `archive/v1/rank-replay-ranges.csv` (`seed 83604193`) | Range check | 6,400 boards × 2 modes × 4 ranges | 24 | 3 | 3,686,400 |
| **v1 Continuation Subtotal** | | | | | **14,163,776** |
| `archive/v1/endgame-results.csv` | Exact DP | 5,000 final-reply states | — | Exact analytical DP | *(5,000 states)* |

### 3.3 File-by-File Breakdown: v2 Era (`4,915,700` match attempts, `41,732` stalls)

| Source CSV | Stage | Rows / Runs | Match Attempts | Notes |
|---|---|---:|---:|---|
| `archive/v2/results/summary.csv` — Selection (`selection-*.csv.gz`) | Selection | 2 | 40,000 | Seed `2202000000` (`gemini` & `sol` vs `patient`, 20k each) |
| `archive/v2/results/summary.csv` — Confirmation & Controls | Held-Out | 9 | 540,000 | Seeds `2401000000–2404000000`: 6 confirms + H2H + `reference-v1` + `legacy-v1` (60k each) |
| `archive/v2/results/summary.csv` — Phase Ablation (`phase-*.csv.gz`) | Held-Out | 5 | 75,000 | Seed `2406000000`: `none`, `opening`, `middle`, `late`, `all` (15k each) |
| `archive/v2/results/summary.csv` — Loop Control (`loop-*.csv.gz`) | Held-Out | 2 | 30,000 | Seed `2407000000`: `v1` vs `v1-voluntary` (15k each) |
| `archive/v2/results/summary.csv` — Stall Sensitivity (`sensitivity-*.csv.gz`) | Held-Out | 4 | 40,000 | Seed `2405000000`: `quiet ∈ {96, 384}` for `gemini` & `v1` (10k each) |
| `archive/v2/gemini/audit_ledger.csv` | Discovery (74) + Indep. Check (15) | 89 | 492,200 | Seeds `1000000000–1060004999` (`362,200` dev + `120,000` `G5_Final` + `10,000` `R089` v1 control) |
| `archive/v2/sol/audit.csv` (`status == complete`) | Discovery (244) + Confirm (2) | 246 | 3,698,500 | Seeds `1100000000–1100359999` (`3,458,500` dev/recovery + `240,000` confirmation) |
| **v2 Full-Match Subtotal** | | **357** | **4,915,700** | *(Official held-out/selection = `725,000`; agent ledgers = `4,190,700`)* |

### 3.4 File-by-File Breakdown: v3 Era (`2,144,000` match attempts)

| Source CSV | Stage | Seed Block | Rows | Match Attempts | Notes |
|---|---|---|---:|---:|---|
| `results/v3/tuning_log.csv` — `R0_dev` | Development | `3000000000+` | 5 | 120,000 | Initial v3 baselines & prototype diagnostics |
| `results/v3/tuning_log.csv` — `R1_ablate` | Development | `3000300000` | 4 | 90,000 | Component ablations (`reply`, `h1`, `mid`) |
| `results/v3/tuning_log.csv` — `R1_sub` | Development | `3000400000` | 11 | 264,000 | Sub-feature ablations (dynamic `mu_h`, `final_column_ev`, exact flip, draw bias, copy scaling) |
| `results/v3/tuning_log.csv` — `R2_tune` | Development | `3000500000` | 5 | 150,000 | 5-opponent tuning (bias `1.5`, tempo `-1.0`, `h==2` T2 break-even) |
| `results/v3/tuning_log.csv` — `R3_tune` | Development | `3000600000` | 5 | 150,000 | Disjoint block: tempo `-0.5`, exact opp reply, `h==1` low-feed, T2 horizon scaling |
| `results/v3/tuning_log.csv` — `R4_val` | Development | `3001000000` | 4 | 190,000 | Fresh 5,000-pair/opp validation + dead-pair rescue + T2 cap lift |
| `results/v3/tuning_log.csv` — `R5_sel` | Development | `3001500000` | 4 | 200,000 | Final T2 plateau sweep (`1.80/2.25` selected & frozen as `v3-meta`) |
| `results/v3/bugfix_ablation.csv` | **Held-Out** | `3100000000–3100219999` | 4 | 240,000 | 2 paired `vs_patient` comparisons (`160k`) + 2 direct H2H (`80k`; 0 stalls) |
| `results/v3/matchups.csv` | **Held-Out** | `3101000000–3101719999` | 10 | 500,000 | 5 primary (`60k` each = `300k`) + 5 opponent-suite (`40k` each = `200k`; 0 stalls) |
| `results/v3/phases.csv` | **Held-Out** | `3102000000` | 12 | 240,000 | 6 phases (`none`, `opening`, `middle`, `late`, `middle+late`, `all`) × 2 bases (`v1-voluntary` and `v1`) × `20k` each |
| **v3 Full-Match Subtotal** | | | **64** | **2,144,000** | *(Disjoint dev = `1,164,000`; strictly held-out confirmation = `980,000`)* |

---

## 4. Key Observations & Experimental Results

### 4.1 v1 Era Findings & Limitations

The v1 study (`archive/v1/`) established the foundational qualitative intuitions of 2-player Skyjo:
1. **Patience dominates rushing:** Replacing high exposed cards beats blindly flipping hidden cards; keeping a 2-hidden closing buffer prevents premature doubling penalties.
2. **Exposed-first lookup (`1-2-keep2`):** A compact rule—take discards `<= 1` (or `2` onto exposed `>= 7`), keep drawn cards `<= 2` (or `H - x >= 5` onto `>= 7`)—reached **62.26%** (`meta-league-validation.csv`) against the 1-ply `patient` baseline under v1's rules.
3. **Why v1 plateaued and misled:**
   - **12-turn anti-loop artifact:** Forcing stock draws and disabling the doubling guard at `quiet >= 12` hid the fact that `1-2-keep2` stalls on **12.33%** of unrestricted matches (`7,400 / 60,000` in v2 `reference-v1-patient.csv.gz`).
   - **Weak 1-ply baseline:** All v1 replay and tactic evaluations played continuations with myopic `patient` (ignoring cumulative 100-pt scores), which understated the value of pair building and late-game scoreboard play.
   - **Null `wide+pair` transfer:** In `archive/v1/meta-transfer.csv`, adding v1's simple pair-building heuristic on top of `wide` produced **+0.039 pp** average gain (`+0.093 ± 0.126` vs `patient`, `-0.003 ± 0.129` vs `buffer`, `+0.057 ± 0.127` vs `mirror-counter`, `+0.008 ± 0.099` vs `brisk`), showing that naive pair building without copy/horizon discipline and closing-zone coordination does not beat simple exposed-first play.

### 4.2 v2 Era Findings

The v2 tournament (`archive/v2/results/summary.csv`) removed the 12-turn cap, penalized stalls with 0 win credit, and ran two independent AI research tracks (`gemini` vs `sol`):
1. **Stall elimination matters:** Under unrestricted official rules, raw `v1` fell from `62.00%` (`legacy-v1-patient.csv.gz`) to **54.01%** (`reference-v1-patient.csv.gz`, 7,400 stalls; `completed_share = 61.60%`). Adding voluntary loop-breaking (`v1-voluntary`, `loop-voluntary.csv.gz`) eliminated all stalls (`0/15,000`) and restored **60.06%** win share.
2. **Gemini vs Sol:** Frozen v2 Gemini (`73.02%` vs `patient`, `63.69%` vs `v1`, `73.55%` vs `mirror-counter`) beat frozen v2 Sol (`69.17%` vs `patient`, `58.39%` vs `v1`, `69.62%` vs `mirror-counter`) by **56.60%** (`56.23–56.96%`, 60,000 matches) head-to-head with **0 stalls**. Sensitivity runs at `quiet = 384` (`sensitivity-*-384.csv.gz`) were byte-identical to `quiet = 96`, proving that every stall was a true mutual equilibrium deadlock rather than an arbitrary timeout cutoff.
3. **Phase-ablation conflation in v2:** Because v2 ablated Gemini only against stalling `v1` (`phase-none` = `54.09%`, 1,892 stalls; `completed_share = 61.90%`), ~6–7 pp of `phase-late`'s `+15.09 pp` gain came from eliminating v1's stalls rather than pure late-game skill (`completed_share` rose from `61.90%` to `69.18%`, i.e., `+7.28 pp` of pure skill).

### 4.3 v3 Held-Out Confirmation Results (`results/v3/matchups.csv`)

All 10 matchups below were executed on strictly held-out seeds `3101000000+` under `src/engine.hpp` (500,000 total match attempts; **0 stalls** across every single row):

| Hero | Rival | Seed | Attempts | Wins | Ties | Losses | Stalls | Win Share (95% CI) |
|---|---|---|---:|---:|---:|---:|---:|---:|
| **`v3-meta`** | `patient` | `3101000000` | 60,000 | 46,430 | 199 | 13,371 | 0 | **77.55%** (77.23–77.87%) |
| `v2-gemini-fixed` | `patient` | `3101000000` | 60,000 | 44,604 | 249 | 15,147 | 0 | 74.55% (74.22–74.88%) |
| `v2-gemini-frozen` | `patient` | `3101000000` | 60,000 | 44,043 | 266 | 15,691 | 0 | 73.63% (73.29–73.96%) |
| **`v3-meta`** | `v2-gemini-frozen` | `3101100000` | 60,000 | 33,066 | 208 | 26,726 | 0 | **55.28%** (54.95–55.62%) |
| **`v3-meta`** | `v2-gemini-fixed` | `3101200000` | 60,000 | 32,197 | 243 | 27,560 | 0 | **53.86%** (53.54–54.19%) |
| **`v3-meta`** | `v2-sol-frozen` | `3101300000` | 40,000 | 24,695 | 133 | 15,172 | 0 | **61.90%** (61.47–62.34%) |
| **`v3-meta`** | `v2-sol-fixed` | `3101400000` | 40,000 | 24,879 | 151 | 14,970 | 0 | **62.39%** (61.95–62.82%) |
| **`v3-meta`** | `v1` | `3101500000` | 40,000 | 26,496 | 179 | 13,325 | 0 | **66.46%** (66.03–66.90%) |
| **`v3-meta`** | `v1-voluntary` | `3101600000` | 40,000 | 26,774 | 176 | 13,050 | 0 | **67.16%** (66.72–67.59%) |
| **`v3-meta`** | `mirror-counter` | `3101700000` | 40,000 | 31,005 | 150 | 8,845 | 0 | **77.70%** (77.31–78.09%) |

**Exploratory development lineage of the +3.92 pp gain over frozen v2 Gemini** *(note: individual development lifts in `results/v3/tuning_log.csv` are exploratory and measured against their respective round-local baselines and opponent subsets; the independent held-out confirmation in `results/v3/matchups.csv` and `bugfix_ablation.csv` establishes the overall policy comparisons)*:
1. **Verified held-out bugfixes (+0.92–0.93 pp vs `patient`, 51.16% H2H):** Fixing Gemini's final-reply scale mismatch (including exact `h == 2` natural-clear enumeration), Tactic 2 vault-keeper overwrite, denial self-clear, and safe-`H` feed bypass lifts `73.63%` → `74.55%` on identical `3101000000` deals (`+0.92 pp`), and `+0.93 ± 0.38 pp` on `3100000000`.
2. **Exact `h <= 2` Final-Reply DP (exploratory `+0.63 pp` 4-opp avg in `R1_ablate` vs `gfix_base`):** Replaces heuristic points/probability blends with exact without-replacement `h == 0, 1, 2` column-clear enumeration over `v.hidden_counts` (full `[-48..+30]` cache support) and exact 15-rank `Phase::pile` stock expectation over `v.stock_counts` under one unified continuous `[-1000, +1000]` 100-pt match-equity model.
3. **Exact-Column-Delta `h == 1` Closing Zone (exploratory lifts across `R1_sub`–`R3_tune`):** Combines exact 15-rank blind-flip expectation (`+0.76 pp` 4-opp avg in `R1_sub` vs `v3_reply_base`), exact 15-rank `Phase::pile` stock EV with continuation bias (`+1.13 pp` in `R1_sub` at `bias = 2.0` vs `v3_reply_base`; `bias = 1.5` in `R2_tune` improved 4/5 opponents and 5-opp avg `+0.20 pp` while `v1-voluntary` dipped slightly `65.68%` → `65.62%`), dynamic `mu_h` & `var_h` (`+0.34 pp`), exact before-and-after opponent `final_column_ev` & conditioned 1-ply reply gain (recomputing `rem_opp_dg` after observing each outgoing hidden rank in both Option B and Option C; note: the 1-ply closing calculation remains a heuristic for multi-turn continuation equity and Gaussian doubling variance), closing tempo `-0.5`, and opponent-aware low-card denial.
4. **Card-Count & Horizon-Scaled Mid-Game (exploratory lifts across `R1_sub`–`R5_sel`):** Scales Tactic 2 pair-building cost budgets by both remaining stock copies (`rem_stock / 7`) and remaining game horizon (`min(h, o) / 5`, capped at `1.80` / overall scale `2.25`), copy-weighted smart flips using `hidden_counts`, dead-pair rescue when `unseen[r] == 0`, and mid-game low-card (`-2..1`) discard denial.

*(Interesting detail: `v3-meta` scores `62.39%` against `v2-sol-fixed` vs `61.90%` against `v2-sol-frozen`—within ~1.6 SE—because fixing Sol's early-move negative clears slightly alters Sol's discard stream in ways `v3-meta`'s pair-builder exploits slightly better, while `v2-sol-fixed` still beats `v2-sol-frozen` directly H2H and vs `patient`.)*

### 4.4 Clean Phase Breakdown (`results/v3/phases.csv`)

Evaluated on held-out seed `3102000000` (`10,000` pairs = `20,000` match attempts per phase vs `patient`). Here `opening` means `v.phase == Phase::opening`, `late` means non-opening turns where **either** player has `<= 2` hidden cards or `v.closer >= 0` (so it covers both `h <= 2` closing/final-reply decisions and `o <= 2` sprint/anti-stall decisions), `middle` is all remaining non-opening turns, and `middle+late` replaces all non-opening turns (`!is_open`):

| Base Policy | Phase Replaced by `v3-meta` | Win Share (95% CI) | Completed Share | Stalls | Paired Delta vs `none` (95% CI) |
|---|---|---:|---:|---:|---:|
| **`v1-voluntary`** *(stall-free)* | `none` | 62.85% (±0.61) | 62.85% | 0 | — |
| **`v1-voluntary`** *(stall-free)* | `opening` | 62.94% (±0.63) | 62.94% | 0 | +0.08 ± 0.80 pp |
| **`v1-voluntary`** *(stall-free)* | `middle` | 66.71% (±0.61) | 66.71% | 0 | **+3.86 ± 0.82 pp** |
| **`v1-voluntary`** *(stall-free)* | `late` (`h<=2` or `o<=2` or reply) | 72.43% (±0.57) | 72.43% | 0 | **+9.57 ± 0.71 pp** |
| **`v1-voluntary`** *(stall-free)* | `middle+late` (all non-opening) | 76.18% (±0.56) | 76.18% | 0 | **+13.33 ± 0.80 pp** |
| **`v1-voluntary`** *(stall-free)* | `all` | **77.58%** (±0.56) | **77.58%** | 0 | **+14.73 ± 0.81 pp** |
| `v1` *(unrestricted)* | `none` | 56.24% (±0.64) | 64.22% | 2,485 | — |
| `v1` *(unrestricted)* | `opening` | 56.48% (±0.65) | 64.30% | 2,434 | +0.24 ± 0.84 pp |
| `v1` *(unrestricted)* | `middle` | 60.39% (±0.64) | 67.77% | 2,179 | **+4.15 ± 0.88 pp** |
| `v1` *(unrestricted)* | `late` (`h<=2` or `o<=2` or reply) | 72.43% (±0.57) | 72.43% | 0 | **+16.19 ± 0.75 pp** |
| `v1` *(unrestricted)* | `middle+late` (all non-opening) | 76.18% (±0.56) | 76.18% | 0 | **+19.94 ± 0.83 pp** |
| `v1` *(unrestricted)* | `all` | **77.58%** (±0.56) | **77.58%** | 0 | **+21.34 ± 0.84 pp** |

**Key takeaway:** Against stall-free `v1-voluntary`, replacing `middle` (`+3.86 pp`) and `late` (`+9.57 pp`) combines additively in the direct `middle+late` arm (`+13.33 pp`, vs `3.86 + 9.57 = 13.43 pp` sum—no statistically significant middle×late synergy). Interestingly, adding `v3-meta`'s split opening (`0, 3`) on top of `v1-voluntary` alone adds only `+0.08 ± 0.80 pp`, whereas adding it on top of `v3-meta`'s own `middle+late` game lifts `76.18%` → `77.58%` (`+1.40 pp`)—consistent with split openings feeding `v3-meta`'s copy- and horizon-scaled pair builder two live column hooks from Turn 1.

---

## 5. Conclusions & Honest Limitations

### 5.1 Where the Evidence Is Rock-Solid

1. **Multi-opponent generality:** `v3-meta` beats every baseline and every previous champion (`patient`, `mirror-counter`, `v1`, `v1-voluntary`, `v2-sol-frozen`, `v2-sol-fixed`, `v2-gemini-frozen`, `v2-gemini-fixed`) on strictly held-out deals (`3101000000+`) by statistically decisive margins (`+3.86 pp` to `+27.70 pp` over 50%), with **zero stalls** across all full-policy `v3-meta` and fixed-v2 runs (`500,000` held-out matchup attempts, `240,000` bugfix-ablation attempts, and all `v1-voluntary`, `late`, `middle+late`, and `all` rows in `phases.csv`, while legacy `v1` still controlling the late game produced `2,485` stalls in `v1` `none` and `4,613` stalls in the `v1`-base `opening`/`middle` hybrids).
2. **Held-out generalization:** Across the 5-opponent development benchmark (`patient`, `v1-voluntary`, `mirror-counter`, `v2-sol-frozen`, `v2-gemini-fixed`), `v3-meta` averaged `67.90%` in final dev selection (`R5_sel`) and `67.63%` on the independent held-out confirmation block (`3101000000+`), confirming minimal overfitting.
3. **Engine & archive integrity:** Official 2-player rules (including pre-opening initial discard), post-recycle belief separation, SHA-256 finalist verification, and **86,107** automated test assertions (`engine_test` + `policy_test` + `web_check`) confirm zero known rule bugs or state-corruption defects.

### 5.2 Honest Limitations & Open Questions

1. **2-Player Skyjo Only:** All simulations, doubling math, and anti-feed rules assume **1v1 (2-player)** Skyjo. In 3–8 player Skyjo, discard denial is shared across multiple rivals, only the next clockwise player sees your discard, doubling risk scales with `min(all rivals)`, and passing a high card hurts far less when only one player sits immediately downstream. Do **not** blindly extrapolate 1v1 denial weights to 4+ player tables.
2. **No Dynamic Multi-Round Opponent Adaptation:** `v3-meta` plays a strong game-theoretic / best-response-to-strong-field strategy, not an online adaptive learner. Against an adversarial human who deliberately exploits a fixed policy (for example, aggressively hoarding a specific rank or bluff-sprinting at `h == 2`), `v3-meta` responds to board state (`opp_sprint`, `opp_est`, `opp_has_pos_pair`) rather than inferring opponent style from prior rounds.
3. **Post-Recycle Card Counting Value Is Real Architecturally, Rare Empirically:** `src/engine.hpp` now tracks exact post-recycle `stock_counts` separately from `hidden_counts`, and `v3_meta.hpp` exploits both arrays natively. However, in 2-player Skyjo between strong patient players, stock recycles are rare (most rounds finish before all 125 stock cards are drawn), so post-recycle stock memory contributes primarily in unusually long rounds rather than typical turns.
4. **Human vs. Computer Execution Gap in `h <= 2`:** A human cannot mentally evaluate 225 without-replacement `(r0, r1)` rank pairs with exact logistic 100-pt match equity in real time. The playbook in §6 translates the exact `v3-meta` principles into clean human heuristics that capture the vast majority of the edge, while honestly noting where exact DP adds the final ~1–2 pp.
5. **Pre-Built WebAssembly Binary (`visual-report/v2-policy.wasm`):** Because the build host does not have `wasm-ld` or `wasi-sdk` installed, `visual-report/v2-policy.wasm` remains the verified frozen v2 binary (`v1`, `gemini`, `sol`), while the hardened v3 C++ bridge (`src/cli/web.cpp`, verified natively across all 8 policies including `v3-meta` by `build/web_check`) is ready for one-command WASM compilation whenever `wasi-sdk`/`emcc` is available.

---

## 6. Recommended 2-Player Skyjo META (Actionable Human Playbook)

This playbook distills `src/policies/v3_meta.hpp` and 29.51 million rollouts into concrete, table-usable rules for **2-player 100-point Skyjo**.

### 6.1 Opening Reveals (Before Turn 1)

- **Rule:** Reveal **two cards in two different columns** (e.g., top-left and top-second-column; slots `0` and `3`).
- **Why:** Splitting columns gives you immediate pair-building hooks in two columns instead of locking one column early and risking an unwanted negative/zero pair.
- **Perspective:** Under `v1-voluntary`, opening geometry alone is tiny (`+0.08 pp`), whereas paired with `v3-meta`'s copy- and horizon-scaled pair-builder (`all` vs `middle+late` in `results/v3/phases.csv`), split openings add **+1.40 pp** (`76.18%` → `77.58%`). Still, most of the edge lives in the middle game (**+3.86 pp**) and late game (**+9.57 pp**).

### 6.2 Ordinary Mid-Game Turns (`h >= 2` Hidden Cards Remaining)

Think of your board as two zones: **vault columns** (where you pack permanent keepers `-2, -1, 0, 1, 2`) and **disposal/pair columns** (where you either swap down high exposed cards or build positive triples to clear).

Let **`H`** be your **highest safe exposed card**—your highest face-up card that is **not** part of a live positive pair of yours (one with at least 1 unseen copy still left) and **not** a rank where your opponent already holds a positive pair.

1. **Exposed-First Patience (`target_h`):**
   - Normally, place incoming keepers onto **`H`** whenever **`H >= 3`** (saving hidden cards so you do not rush toward closing prematurely). Only swap onto a hidden slot ("blind swap") when every safe exposed card is `<= 2`.
   - Tighten this threshold to **`H >= 4`** when you are comfortably ahead by `>= 6` expected points or sitting in a **2-hidden buffer** (`h == 2, o >= 2` while behind/close), and **`H >= 5`** if your opponent is **sprinting to close** (`o == 1` and `opp_est <= my_est + 6`, or `o == 2` and `opp_est <= my_est + 2`).
   - **Vault-packing blind swaps:** When you do swap onto a hidden slot, place `-2..2` beside existing `-2..2` keepers (packing low cards into one safe vault column), and **never** drop a `0` or negative card into a column that already has a pair of `0`s or negatives (accidentally clearing three `-1`s or `-2`s destroys `-3` or `-6` points!).
   - **Exposed tie-breaker:** When two exposed cards tie for `H`, replace the one sitting in a column that already contains a keeper (`<= 2`) or mismatched exposed cards rather than a clean pair-building column.

2. **When to Take the Visible Discard vs. Draw Stock (`src/policies/v3_meta.hpp:1175-1184`):**
   - **Always take** `-2, -1, 0, 1` (placing onto `H` when `H >= target_h`, otherwise a hidden slot—and if your only high exposed card feeds their pair, use a hidden slot instead!).
   - **Take `2`** onto `H` if `H >= 9`, or if in a 2-hidden buffer with `H >= 6`, or against a sprinting opponent with `H >= 8`.
   - **Take `3`** onto `H` against a sprinting opponent when `H >= 8` (or via Pair Building below; note `v3_meta.hpp:1180` checks `opp_sprint && H_slot >= 0 && x <= 3 && H >= 8`, which covers both `2` and `3` over `H >= 8` when sprinting, while `x == 2` also triggers at `H >= 9` normally and `H >= 6` in buffer).
   - **Otherwise, draw from stock.**

3. **When to Keep a Drawn Stock Card vs. Reject & Smart-Flip:**
   - **Always keep** `-2, -1, 0, 1, 2`.
   - **Keep `3`** onto safe `H >= 9` (or `H >= 8` in buffer, `H >= 7` vs sprint).
   - **In a 2-hidden buffer (`h == 2`):** Keep any card `<= 4` that saves at least `5` points (`H - x >= 5`) onto an exposed card—buying time without exposing your last buffer card.
   - **Against a sprinting opponent:** Keep any card that saves at least `4` points (`H - x >= 4`) onto an exposed card.
   - **Otherwise, check Anti-Feed Burial (§6.4); if not burying, reject and Smart-Flip:**
     - **Never flip** the third card under an existing face-up pair (especially negative or zero pairs) when any other hidden slot exists.
     - **Prefer flipping** in a column that holds a single **high positive card with many remaining `hidden_counts` copies** (maximize `rank × (2 + hidden_counts[rank])`—pre-recycle this equals `unseen`, and post-recycle it specifically weights cards still hidden on boards rather than reshuffled discards).

### 6.3 Pair Building, Shared Pairs & Copy-Aware Discipline

One of `v3-meta`'s biggest breakthroughs over v1 (`meta-transfer.csv` null result) and v2 Gemini is **copy-aware and horizon-aware pair discipline**:

1. **Immediate Positive Clear (Tactic 1):**
   - If the visible discard or drawn card `x > 0` completes your vertical triple, take/keep it whenever net gain (`2x + odd_card`, minus any low-card feed penalty if `x ∈ {1, 2}`) is `>= 6` for `x >= 3` or `>= 10` for `x ∈ {1, 2}`.
   - **Shared-pair rule (both players hold a pair of `x`):** Clearing puts `x` right on top of the discard pile for your opponent!
     - On a **visible discard**, only clear if your odd third card is at least **2 points worse** than your opponent's odd third card (`my_odd >= opp_odd + 2`). Otherwise draw from stock and force them to blink first.
     - On a **drawn card**, clear if `my_odd >= opp_odd - 4`; if their third card is much worse than yours (`opp_odd > my_odd + 4`), try **burying** `x` safely first (§6.4) before clearing.

2. **Copy- & Horizon-Scaled Pair Building (Tactic 2):**
   - **When allowed:** Not against a sprinting opponent, `x >= 3`, you already hold a single `x` in a column (not yet a pair), and `h >= 3` (or `h == 2` with `o >= 3` at break-even cost `0` only).
   - **Base cost tolerance (`max_cost`):** You may pay a small immediate point cost (`x - replaced_card <= max_cost`) to form a pair:
     - Base budget: **`2` pts** from discard / **`4` pts** from stock, plus **`+1` pt** for `9–10` and **`+2` pts** for `11–12`.
   - **Scale by remaining copies & game horizon:**
     - **Drop budget to `0`** (break-even only) if your **opponent already holds a pair of `x`** or if **0 unseen copies of `x` remain** (never overpay to build a dead or contested pair!).
     - **Scale up early (up to ~2×):** When both players still have many hidden cards (`min(h, o) >= 7`) and `>= 7` copies of `x` remain in stock, paying a few extra points to assemble a `9–12` pair is massively profitable because you have many turns to draw or catch the third copy.
     - **Scale down late (down to ~0.25–0.5×):** When few copies remain (`<= 3` unseen) or either player is down to `3–4` hidden cards, stop overpaying for speculative pairs.
   - **Two non-negotiable safety guards on Tactic 2:**
     - **Never displace a vault keeper (`<= 2`)** to build a pair—that destroys a permanent low card and hands it straight to your opponent (Gemini's Bug #2).
     - **Never displace a card that completes your opponent's positive pair** (`opp_has_pos_pair(old)`) or breaks a live pair of your own.
   - **Dead-pair rescue:** If **0 unseen copies** remain of a positive pair you already hold (all 10 copies are visible/buried), stop protecting it! Treat its cards as ordinary high exposed cards and swap them out immediately.

### 6.4 Anti-Feed & Low-Card Denial

1. **Never hand your opponent a free positive clear:** If discarding a card `x > 0` lets your opponent clear a pair for `>= 12` points (`2x + opp_odd >= 12`), check **Anti-Feed Burial** before rejecting a drawn card: swap `x` onto a slot where `0.75 * (opp_gain - 4) + (old - x) + pair_bonus - out_feed > 0`.
2. **Never self-clear when burying:** Do not "bury" `x` into your own pair of `x`s—clearing puts `x` right back on top of the discard pile! (Gemini's Bug #3.)
3. **Never bypass feed protection while hidden slots exist:** If your only high exposed card is your opponent's pair rank, place your incoming keeper (`-2..2`) onto a **hidden slot** instead of feeding them a 20–35 pt clear. (Both v2 finalists' Bug #4.)
4. **Price low-card (`-2..1`) discard denial:** Especially in the mid/late game when your opponent still has high exposed cards (`8–12`), avoid clearing `1`s or `2`s for tiny gains or displacing `-2..1` cards unnecessarily—handing a `0` or `-1` to an opponent holding a `12` hands them ~12 points of free improvement.

### 6.5 Closing Zone (`h <= 2`) & 100-Point Final-Reply Discipline

This phase accounts for **+9.57 pp** of pure skill (`v1-voluntary` `late` arm)—more than double the mid-game.

1. **Respect the 2-Hidden Buffer (`h == 2`):** Do not flip down to `h == 1` while behind or close unless forced. Keeping two hidden cards lets you absorb high draws onto exposed cards while your opponent risks stepping into the closing trap first.
2. **Closing at `h == 1` (The Doubling Equation):**
   - Closing with a **non-positive score (`<= 0`)** is **immune to doubling**—close aggressively!
   - Closing with a **positive score (`S > 0`)** exposes you to doubling whenever your opponent finishes `<= S` *after their final reply*. Always subtract your opponent's **expected final-reply improvement** (their best clear or high-card swap off the card you leave on discard, or ~3–6 pts from drawing stock) from their current expected board (`exposed + o × mean_hidden`, accounting for any `(a,a,?)` final-reveal clears they hold).
   - **Scoreboard discipline at `h == 1`:**
     - **Close faster** if your opponent's expected total crosses `>= 100` while you stay safely ahead (`my_m + S + dbl_risk < opp_m + opp_after - 3`).
     - **Hold off** if closing pushes *your* score `>= 100` behind or tied with them, or if getting doubled pushes you `>= 100` into a match loss!
   - **Optionality bias on `Phase::pile`:** At `h == 1`, drawing from stock retains the choice between closing, swapping exposed, or rejecting+flipping; only take a visible discard when it beats your expected stock draw by a small continuation margin (~`1.5` pts).
3. **Final Reply (Opponent Has Already Closed):**
   - **Priority 1 — Lock in any 100% guaranteed match win immediately:** Check *every* legal swap (and reject+flip after drawing) for a move that guarantees `max(my_tot, opp_tot) >= 100` and `my_tot < opp_tot` across every possible remaining hidden card. **Never forget double-to-100 traps:** if your opponent closed with `opp_pts > 0` and sits at e.g. `88` with `opp_pts = 12`, forcing a tie or lower (`my_pts <= 12`) doubles them to `24` (`88 + 24 = 112 >= 100`), ending and winning the match on the spot!
   - **Priority 2 — Account for `(a,a,?)` and `(a,?,?)` final-reveal clears:** When you have 1–2 hidden cards left, remember that flipping under a face-up pair can clear the whole column—do not destroy a high `(10,10,?)` clear by replacing one `10` with a mediocre `5` unless you need certainty to beat/double the closer.
   - **Priority 3 — Play the 100-pt scoreboard, not raw round points:** If you are losing the match (`92 vs 70`), take high-variance moves (like flipping or drawing) that keep you under `100` or double the closer; if you are safely ahead (`55 vs 94`), play low-variance moves that lock the closer at `>= 100` without risking a spike.
4. **Anti-Stall Discipline:** If both players sit at `h == 1` cycling exposed swaps to avoid doubling (`quiet >= 24` consecutive non-revealing turns), apply a progressively stronger penalty to exposed delay (`+0.6` pts/turn from `quiet = 24`) and enforce a hard closing guard at `quiet >= 56` (`v3_meta.hpp:805-856` forbids exposed swaps at `h == 1` when `quiet >= 56`, matching the `h >= 2` forced-reveal guard at `v3_meta.hpp:1052-1061`), guaranteeing closure well before `quiet = 96` (verified at `quiet = 95` in `policy_test.cpp` and **0 stalls** across all full-policy held-out `v3-meta` match attempts).

---

## 7. External Review & Resolution Log

### Round 1 — Codex (Amor) / GPT-6.2 Sol High Adversarial Review

An independent read-only adversarial audit by **Codex (Amor) / GPT-6.2 Sol (`reasoningEffort: high`)** verified byte-for-byte reproduction of all held-out CSVs, all frozen SHA-256 hashes, 199,258 adapter decisions, 4,628 post-recycle states across 12 recycles, and v3 WASM parity (6,032 comparisons), and raised **13 findings** (`GPT-1` through `GPT-13`). Every finding was investigated, fixed, regression-tested, and re-benchmarked:

| ID | Severity | Finding Summary | Disposition | Resolution & Verification |
|---|---|---|---|---|
| **GPT-1** | Critical | `src/cli/web.cpp` accepted invalid 0-hidden opening boards, causing OOB in Sol and `front()` on empty legal-action lists | **Fixed** | Added phase-specific board/closer/card-count validation and `view.actions().empty()` guard in `src/cli/web.cpp`; hardened `v2_sol_fixed.hpp`, `v2_gemini_fixed.hpp`, `v3_meta.hpp`, and `v2_adapters.hpp` to throw cleanly when no legal actions exist. Regression-tested in `web_check.cpp` & `policy_test.cpp`. |
| **GPT-2** | Major | `src/engine.hpp` flipped initial discard *after* opening reveals instead of *before* (reversing Magilano's English & French rulebooks) | **Fixed** | Restored official Magilano order in `src/engine.hpp` (initial discard flipped before opening reveals), updated `src/tests/engine_test.cpp` and `REPORT.md` §1.3 (keeping seeded tiebreak & stock recycle explicitly documented as simulator conventions). |
| **GPT-3** | Major | `v3_meta::HiddenPairDist` clipped `-48` (two `[12,12,?]` clears) to `-40`, distorting a guaranteed `1000.03` win to `153.504` | **Fixed** | Expanded `HiddenPairDist::kMinVal` to `-48` (full reachable support `[-48..+30]`) with bounds check; added `h == 2` to `v3_meta::is_guaranteed_match_win`; added exact cached-vs-direct regression on GPT's `[12,12,?]` counterexample in `policy_test.cpp`. |
| **GPT-4** | Major | `v2_gemini_fixed.hpp` missed a 2-hidden natural-clear guaranteed match win (`90–60`, closer `42`, drawn `2`, both hidden `2`s) | **Fixed** | Added exact without-replacement `h == 2` enumeration with natural clears and unified terminal utility to both `final_reply_eval()` and `is_guaranteed_match_win()` in `v2_gemini_fixed.hpp`; added GPT's counterexample to `policy_test.cpp`. |
| **GPT-5** | Major | `v2_sol_fixed.hpp` ordinary take forced negative clear on `[-2,-2,?] [-1,-1,?] [-1,-1,?] [×]` with visible `-2` | **Fixed** | Scored actual column-clear delta across all hidden slots in `v2_sol_fixed::early_move()` so non-clearing hidden slots are strictly preferred over negative clears; added GPT's counterexample to `policy_test.cpp`. |
| **GPT-6** | Major | `v3_meta.hpp` closing reply helper predicted impossible `-12` on `[12,12,?]` (known hidden `12`), and unconditioned stock/outgoing-rank counts | **Fixed** | Rewrote `opp_reply_card_gain()` to compute exact before-and-after `final_column_ev` deltas, conditioned `compute_opp_draw_reply_gain()` & `Phase::pile` stock loops on decremented counts, averaged Option B closing hidden-exchange outgoing rank over `h_counts`, added GPT's `[12,12,?]` regression in `policy_test.cpp`, and noted heuristic scope in §4.3. |
| **GPT-7** | Major | Phase experiment lacked `middle+late` arm and overclaimed statistically insignificant synergy | **Fixed** | Added `middle+late` phase arm to `src/cli/tournament.cpp`, re-ran `scripts/run_v3_eval.sh` (`results/v3/phases.csv`), updated §4.4 with exact measured values (`middle+late` = `+13.33 pp` after `GPT-R2-1`, `+13.32 pp` in R1; additive with `middle` + `late`) and explicit `<= 2` hidden trigger scope. |
| **GPT-8** | Minor | Inventory counted attempts as completed matches despite 48,830 stalls; overbroad zero-stall claim | **Fixed** | Renamed inventory totals to **match attempts**, added an explicit `Recorded Stalls` column (`48,830` total: `41,732` v2 + `7,098` v3 `v1`-base phase rows), and scoped zero-stall claims strictly to `v3-meta`, fixed-v2, `matchups.csv`, and `bugfix_ablation.csv`. |
| **GPT-9** | Minor | Dev ledger breakdown mixed round-local controls and misstated `v1-voluntary` on `h1_bias_1.5` | **Fixed** | Clarified in §4.3 that dev lifts in `tuning_log.csv` are exploratory against round-local baselines, fixed `tuning_log.csv:23–24` notes (`h1_bias_1.5` improved 4/5 opponents with `v1-voluntary` `65.68% -> 65.62%`; `h1_tempo_-1.0` improved 5-opp avg with `v1-voluntary` `65.68% -> 65.48%`), and explicitly attributed `+1.13 pp` to `bias = 2.0` in `R1_sub`. |
| **GPT-10** | Minor | Playbook overstated anti-stall hard cutoff, `opp_sprint` discard rule, and smart-flip `hidden_counts` vs `unseen` | **Fixed** | Tightened `decide_closing_h1` in `v3_meta.hpp:837` to strictly forbid exposed swaps at `quiet >= 56` (regression-tested at `quiet = 95` in `policy_test.cpp`), and aligned §6.2 and §6.5 precisely with `v3_meta.hpp` (`hidden_counts` weighting in `best_flip_slot`, exact `x <= 3 && H >= 8` sprint discard rule, and hard anti-stall guard). |
| **GPT-11** | Minor | Archived `visual-report/adviser.js` missed double-to-100 wins (`80–75`, closer `15`, visible `5`) | **Fixed** | Extended `adviser.js` `advise()` gate to include `rawOpp > 0 && oppTotal + 2 * rawOpp >= 100` and handled non-ending continuation branches smoothly in `exact()`; verified in Node on GPT's exact fixture, `study.html` fixture, and continuation case. |
| **GPT-12** | Minor | `scripts/run_v3_eval.sh` computed H2H second share as `100 - first_share` and hardcoded 0 stalls | **Fixed** | Added `tournament h2h` mode in `src/cli/tournament.cpp` computing both shares directly from actual match counts (0 credit for stalls on both sides) and exact paired `A − B` contrast; updated `scripts/run_v3_eval.sh`. |
| **GPT-13** | Nit | `Makefile` missed transitive header deps (`archive/v2/arena.hpp`); `tournament.cpp` accepted `2junk` and `-1` | **Fixed** | Added `-MMD -MP` dependency files (`-include $(DEPS)`) to `Makefile` (verified `archive/v2/arena.hpp` tracked in `build/*.d`), and added strict integer/u64 + seed-overflow parsing to `tournament.cpp` and `runner.cpp`. |

### Round 2 — Codex (Amor) / GPT-6.2 Sol High Adversarial Re-Check

Round 2 verified 8/13 Round 1 fixes completely and raised **7 remaining findings** (`GPT-R2-1` through `GPT-R2-7`: 0 Critical, 1 Major, 5 Minor, 1 Nit). Every finding was resolved, regression-tested, and all held-out confirmation benchmarks in `results/v3/` were re-run byte-for-byte:

| ID | Severity | Finding Summary | Disposition | Resolution & Verification |
|---|---|---|---|---|
| **GPT-R2-1** | Major | `src/policies/v3_meta.hpp:875` Option B (hidden-exchange) & Option C (blind-flip) reused pre-exchange `opp_dg` after decrementing `rem_h` | **Fixed** | Recomputed `rem_opp_dg = compute_opp_draw_reply_gain(opp, rem_s, rem_st.s_n, rem_h, v.recycled)` inside both Option B (all `cur_st.h_n > 0` branches including `close_clears`) and Option C using `s_counts` passed into `eval_h1_card`. Added GPT's exact `[12,12,?]` + `{0, 12, 12}` counterexample (`8.0 -> 0.0`) to `src/tests/policy_test.cpp` and re-ran `scripts/run_v3_eval.sh` so all `results/v3/*.csv` and report tables match 100%. |
| **GPT-R2-2** | Minor | `src/cli/web.cpp:158` accepted 4 impossible public states (asymmetric opening reveals, 2-card opening discard, uncleared exposed triples, and per-rank card inventory overflow) | **Fixed** | Enforced `me_hidden == opp_hidden` (`-4`) and `discard_size == 1` (`-3`) during `phase == 0`, rejected any column holding 3 identical exposed ranks (`-4`) in `valid_grid()`, and enforced per-rank `exposed + discards + drawn + unseen <= full[i]` (`-6`) in `src/cli/web.cpp`. Fixed synthetic fixture conservation and added all 4 impossible-state rejection regressions across all 8 policy IDs in `src/tests/web_check.cpp`. |
| **GPT-R2-3** | Minor | `visual-report/adviser.js:159` & `visual-report/turn-page.js:187` labeled `tanh` continuation equity as `"Exact match win share"` | **Fixed** | Tracked `allTerminal` (`exactWin`) and per-move `exact` flags in `adviser.js::exact()`; updated `turn-page.js` to display `"Exact match win share"` only when `res.exactWin` is true and `"Estimated match equity (includes continuation rounds)"` whenever continuation branches exist. Verified in Node across `84–94`, `80–75` (mixed), `90–75` (all-terminal), and `50–50` (pure-continuation) + `node --check visual-report/*.js`. |
| **GPT-R2-4** | Minor | `src/cli/tournament.cpp:72, 158` worker partition `(pairs * t) / threads` risked signed `int` overflow for large `pairs * threads` | **Fixed** | Widened worker partition arithmetic to `static_cast<int>((static_cast<int64_t>(pairs) * t) / threads)` and `static_cast<int>((static_cast<int64_t>(pairs) * (t + 1)) / threads)` in both `run_parallel()` and `run_phase_parallel()`. |
| **GPT-R2-5** | Minor | `scripts/run_v3_eval.sh:11` bypassed Makefile `-MMD -MP` dependency generation when compiling `build/tournament` standalone | **Fixed** | Replaced raw `c++` invocation in `scripts/run_v3_eval.sh` with `make -s build/tournament`. Verified `make clean && bash scripts/run_v3_eval.sh` generates `build/tournament.d` tracking `archive/v2/arena.hpp`. |
| **GPT-R2-6** | Minor | `README.md:3` and `REPORT.md:128` zero-stall wording swept in `v1`-base hybrid `opening`/`middle` rows in `phases.csv` | **Fixed** | Rewrote all zero-stall wording in `README.md` and `REPORT.md` to state **0 stalls across all full-policy `v3-meta` and fixed-v2 runs** (`matchups.csv`, `bugfix_ablation.csv`, and `v1-voluntary`/`late`/`middle+late`/`all` in `phases.csv`), explicitly noting `4,613` stalls in `v1`-base `opening` (`2,434`) + `middle` (`2,179`) hybrids plus `2,485` in `v1` `none` (`7,098` total v3 stalls). |
| **GPT-R2-7** | Nit | `src/engine.hpp:187, 298` contained stale comments describing post-opening discard timing | **Fixed** | Updated both comments in `src/engine.hpp` (`View::discards` and round setup) to accurately describe the official pre-opening initial discard sequence. |

### Round 3 — Codex (Amor) / GPT-6.2 Sol High Re-Verification

Round 3 confirmed all 7 Round 2 code fixes (reproducing the 60,000-attempt headline matchup and all six `v1`-base phase rows byte-for-byte, passing all 86,105 assertions, frozen hashes, and 120 post-recycle bridge states) and raised **3 final hygiene items** (`GPT-R3-1` through `GPT-R3-3`), all resolved immediately:

| ID | Finding Summary | Disposition | Resolution & Verification |
|---|---|---|---|
| **GPT-R3-1** | `test_gpt_r2_1_closing_conditioned_opp_draw_gain()` only exercised `compute_opp_draw_reply_gain()`, so reverting Option B/C to stale `opp_dg` still passed `policy_test` | **Fixed** | Added two end-to-end `v3_meta::move()` decision-flip regressions in `src/tests/policy_test.cpp` (one for Option B closing exchange and one for Option C reject+blind-flip), mutation-verified so reverting EITHER call site independently fails `policy_test`. |
| **GPT-R3-2** | `scripts/run_v3_eval.sh` skipped generating `build/tournament.d` if an up-to-date `build/tournament` existed without a `.d` file | **Fixed** | Guarded with `[ -f build/tournament.d ] || rm -f build/tournament` before `make -s build/tournament` in `scripts/run_v3_eval.sh` so `build/tournament.d` is guaranteed present even on pre-existing binaries. |
| **GPT-R3-3** | `REPORT.md:405` still listed `+13.32 pp` (pre-`GPT-R2-1`) instead of `+13.33 pp` for `middle+late`, and `REPORT.md:9` wrote "60,000 deals" instead of "30,000 paired deals (60,000 match attempts)" | **Fixed** | Corrected both phrases in `REPORT.md` and synchronized assertion counts (`50,059` policy / `86,107` total) across `README.md` and `REPORT.md`. |

### Round 4 — Final Clean Sign-Off

**Codex (Amor) / GPT-6.2 Sol (`reasoningEffort: high`)** issued a **CLEAN SIGN-OFF** after independently mutation-testing both `v3_meta.hpp:890` (Option B) and `v3_meta.hpp:931` (Option C), verifying `scripts/run_v3_eval.sh` missing-`.d` rebuild behavior, reconciling all numbers in `README.md` and `REPORT.md`, and confirming `make test && make verify-archive` passes all **86,107** v3 assertions, frozen v2 SHA-256 hashes, and archive arena checks. Zero findings remain open (all 23 findings across Rounds 1–3 were fixed; 0 declined).
