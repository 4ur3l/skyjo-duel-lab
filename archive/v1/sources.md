# Classic Magilano Skyjo (2-Player): Research & Source Notes

> **Scope:** Original/classic 150-card **Skyjo** by Alexander Bernhardt, published by **Magilano** (excluding spin-offs *Skyjo Action*, *Skyjo Junior*, and *Skyjo Voyage*). Focused specifically on **two-player** rules, edge cases, verified primary/secondary/YouTube sources, discrepancies, access limits, and practical two-player strategy distinguishing **exact mathematical proofs** from **heuristic/empirical observations**.

---

## 1. Primary Publisher Rules & Verified Edge Cases

Three official Magilano printed rulebook PDFs were retrieved and inspected directly page-by-page across three languages (English, German, and French). The three translations agree on the rule details below.

### Primary Publisher Sources (Directly Inspected)

1. **Magilano Official English Rulebook (`Skyjo-rules-of-the-game-EN.pdf`, booklet pp. 2–3, contact `info@magilano.com`)**
   - **URL:** <https://debordspelbar.nl/wp-content/uploads/2025/01/Skyjo-rules-of-the-game-EN.pdf>
   - **Access:** Fully accessible PDF scan; read directly.
   - **Supports:** Full English text of classic Skyjo rules, Image I (tie-doubling worked example), Image II (3-step column-clear and discard-order diagram), round-start rule for Round 1 vs. later rounds, final-reveal column clearing, and positive-only doubling rule.

2. **Magilano Official German Rulebook (`Skyjo-Spielanleitung.pdf`, booklet pp. 6–7, contact `info@magilano.eu`)**
   - **URL:** <https://kleopas.de/wp-content/uploads/2020/11/Skyjo-Spielanleitung.pdf>
   - **Access:** Fully accessible 2-page PDF scan; read directly.
   - **Supports:** Original-language German rules confirming English wording is not a translation artifact (e.g., *"weniger oder gleich viele Punkte"* for ties, *"muss"* for mandatory column clears, *"immer nach der getauschten Karte"* for discard ordering, and *"Der Spieler, der die aktuelle Spielrunde beendet hat, darf die nächste Spielrunde beginnen"* for later rounds).

3. **Magilano Official French Rulebook + Booklet Cover & Back Cover (`Skyjo regle.pdf`, booklet cover, pp. 10–11, and official card-count back cover, `magilano.eu` / `info@magilano.eu`)**
   - **URL:** <https://www.ludoasis.fr/catalogue/fichiers/3357/files/Skyjo%20regle.pdf>
   - **Access:** Fully accessible 4-page vector PDF of the official Magilano booklet; read directly.
   - **Supports:** All official French rules consistent with the English and German editions **plus** the official publisher back-cover graphic verifying the exact 150-card deck composition and color bands:
     - **5 ×** `-2` (dark blue)
     - **10 ×** `-1` (dark blue)
     - **15 ×** `0` (light blue/cyan)
     - **10 ×** each of `1, 2, 3, 4` (green), `5, 6, 7, 8` (yellow), `9, 10, 11, 12` (red)
     - **Total:** 150 cards.

4. **Magilano Product Page (Official Publisher Site)**
   - **URL:** <https://magilano.com/en/products/skyjo>
   - **Access limit:** Direct HTTP fetch returned **HTTP 429 (Too Many Requests)**; indexed via Google search snippets only.
   - **Supports:** Confirms classic Skyjo is officially 2–8 players, age 8+, ~30 min, distinct from *Skyjo Action*, *Skyjo Junior*, and *Skyjo Voyage*.

---

### Verified Edge-Case Rulings (Primary Evidence)

| Edge Case | Official Magilano Ruling (EN / DE / FR Primary Text) | 2-Player Impact & Notes |
|---|---|---|
| **Closing / Ending a Round** | *"The game round ends as soon as a player has revealed all his cards. Then, each subsequent player will have one more move. Afterwards, the points of each player's open and hidden cards are added up and added to his current score."* (EN p. 2; DE p. 6; FR p. 10) | The moment Player A ends their turn with 0 hidden cards remaining (via flip, swap into last hidden slot, or clearing a column containing the last hidden slot), Player B gets **exactly one final turn**, then reveals all remaining hidden cards. |
| **Ties on Closing & Doubling Penalty** | *"The player who finishes the game round must have the smallest number of points in the evaluation of the round. If he does not have the lowest points because another player has reached **fewer or the same amount**, it leads to a **doubling** of his points collected in this round (Image I). Attention: This rule only applies to **positive points, not to zero or negative points**."* (EN pp. 2–3; DE p. 7; FR p. 10–11). **Image I worked example:** A closes with `10`, B has `24`, C has `10` → **A doubles to `20`**. | **A tie doubles the closer.** In 2-player Skyjo, closer A with score $S_A$ is doubled to $2S_A$ iff $S_A > 0$ and $S_A \ge S_B$. If $S_A \le 0$, closer A is **never** doubled, even if $S_B \le S_A$. |
| **Column Clearing: Mandatory, Fixed Grid Order, Discard Order, & Final Reveal** | *"Special Rule: If a player has uncovered or places three of the same playing cards in a vertical row, the player **has to** place the entire row of cards on the discard pile (Image II). **This rule also applies in the last turn of a game round when the remaining cards are turned over and added up for the evaluation.** **The triplet always has to be placed on the discard pile after the exchanged card** if the row of cards is achieved due to an exchange with the draw pile or discard pile."* (EN p. 3; DE p. 7; FR p. 11). | Four concrete rules verified by text + Image II:<br>1. **Mandatory** (*"has to"* / *"muss"* / *"doit"*), including for `-2` and `-1` triplets.<br>2. **Vertical columns only, fixed grid geometry:** Image II step 3 shows the cleared column leaves an empty gap; cards never slide/shift between columns or rows.<br>3. **Applies on final reveal:** Any vertical triplet uncovered when flipping remaining hidden cards for scoring is still cleared and scores `0`.<br>4. **Discard order ("bury" mechanic):** Image II shows swapping a `9` for a `-1` to complete three `9`s: first `-1` goes onto the discard pile, then the three `9`s go **on top** of it — burying the `-1` so the 2-player opponent only sees `9` on top. |
| **First Player in Round 1 vs. Later Rounds** | *"The player with the highest sum (points) of the two open cards gets to start the **first game round**."* / *"The player who ended the current game round gets to start the next game round."* (EN p. 2; DE p. 6; FR p. 10). | Round 1: highest 2-card initial sum goes first. Rounds 2+: **the closer of Round $k$ starts Round $k+1$** (after both players still flip 2 initial cards per *"Preparing a Game Round"*). |
| **Match End Threshold** | *"The game ends as soon as one of the players has reached 100 points or more. The player with the lowest score wins the game."* (EN p. 3; DE p. 7; FR p. 11). | Checked at the end of each round after round scores (including any doubling, and subtracting negative round scores) are added to cumulative totals. |

### Edge Cases Silent / Unspecified in the Official Magilano Printed Booklet

To avoid inventing publisher authority where none exists, the following edge cases are **not** explicitly specified in the official 2-page EN/DE/FR Magilano booklets inspected:
1. **Round 1 initial 2-card sum tie:** Not specified in the booklet. Common table conventions are either flipping a 3rd card (symmetric in 2-player) or breaking ties without altering starting hidden counts (highest single card / coin flip).
2. **Draw pile exhaustion (reshuffling):** Not mentioned in the printed booklet. Standard convention (and standard in implementations such as Reichel 2026) is keeping the top discard card face-up and shuffling the remaining discard pile to form a new draw pile. In 2-player Skyjo, 25 cards are used at setup (12 + 12 + 1), leaving **125 cards** in the draw pile, so exhaustion is rare unless both players stall heavily.
3. **End-of-game cumulative score tie (at ≥ 100 pts):** Not specified in the printed booklet (*"The player with the lowest score wins"*). The simulator counts a tied match as half a win for each policy.
4. **Clearing all 4 columns (0 cards left):** Not called out separately, but follows directly from the text: 0 hidden cards remain → round ends, opponent gets 1 final turn, closer scores `0` (immune to doubling).

---

## 2. Verified Secondary Rules, Strategy, Mathematical, & YouTube Sources

### A. Mathematical / Quantitative Analyses

5. **Felix Reichel — *"A Mathematical Analysis and Simulation-Based Evaluation of Local Decision Rules in Skyjo"* (Preprints.org, 4 Jan 2026, DOI: `10.20944/preprints202601.0112.v1`, NOT PEER-REVIEWED)**
   - **URL (landing page):** <https://www.preprints.org/manuscript/202601.0112>
   - **URL (PDF):** <https://www.preprints.org/frontend/manuscript/046044de153939dcad24645a61da3c06/download_pub>
   - **URL (ResearchGate mirror):** <https://www.researchgate.net/publication/399440763_A_Mathematical_Analysis_and_Simulation-Based_Evaluation_of_Local_Decision_Rules_in_Skyjo>
   - **Access:** Full 16-page PDF downloaded and read directly (including Appendices A and B).
   - **What it supports:** Formalizes the 150-card multiset, deck-belief mean $\mu_{\mathcal{U}}$, linearity of expectation across tableau slots, and basic single-step lemmas (replacing a hidden card with $y$ lowers immediate expected score iff $y < \mu_{\mathcal{U}}$; replacing the largest revealed card $g > y$ minimizes immediate post-swap score).
   - **Critical audit / flaws found in this source (do NOT cite uncritically as proof):**
     - **Algebraic & directional error in Propositions 5 & 9 / Corollaries 1 & 2:** States that completing a column of two revealed $v$'s and one hidden card changes expected score by $\Delta(v) = -3v - \mu_{\mathcal{U}}$ and claims *"Completion attempts for smaller $v$ give larger expected score reduction."* In fact, before completion the column's expected value is $2v + \mu_{\mathcal{U}}$ and after completion it is $0$, so the true change is $\Delta(v) = 0 - (2v + \mu_{\mathcal{U}}) = -2v - \mu_{\mathcal{U}}$, which gives a **larger** score reduction for **larger** positive $v$ (e.g., three `12`s saves $24 + \mu_{\mathcal{U}}$, whereas three `-2`s actually changes score by $+4 - \mu_{\mathcal{U}}$, worse than putting `-2` elsewhere).
     - **Strawman baseline in Proposition 3 / Proposition 7:** Compares taking discard $x < \mu_{\mathcal{U}}$ against *"drawing from the unknown pile and discarding"*, ignoring the option to *keep* a favorable blind draw. Once optimal blind-draw continuation is included, the one-turn comparison must include the gain on favorable draws and condition the other unknown cards on the draw (see Section 4).
     - **Major rule bugs in Appendix A Python simulation code:** (i) When `replacement_index is None`, `play_turn()` discards `drawn_card` **without flipping a hidden card** (breaking Skyjo's clock and even allowing an illegal return of a taken discard card); (ii) `play_game()` omits the **doubling penalty** entirely; (iii) `select_replacement_index()` never actually implements the column-completion targeting claimed in Section 14; (iv) remaining hidden cards at round end are never checked for final-reveal column clears. Consequently, its Table 1 simulation numbers (`threshold=0` giving mean `3.08`) are artifacts of broken rules and are **not valid proof** of real Skyjo strategy.

6. **Houman — *"Using The Monte Carlo Method To Determine The Best Strategy To Win at Skyjo"* (Medium)**
   - **URL:** <https://hhouman.medium.com/using-the-monte-carlo-method-to-determine-the-best-strategy-to-win-at-skyjo-4fa57b1c350c>
   - **Access limit:** Direct HTTP fetch returned **HTTP 403 (Forbidden)**; summarized via Google search grounding only.
   - **Supports:** Compares heuristic Monte Carlo agents (10,000 iterations) contrasting pure value-minimization (cutoff ~6, only taking triplets ≥ 2) vs. aggressive column-clearing heuristics. Because the full code and exact rule fidelity could not be inspected past HTTP 403, treat its conclusions as **unverified empirical observations**, not proof.

---

### B. Verified YouTube Sources (Playthroughs, Rules Tutorials, & Strategy Guides)

All YouTube URLs, channel names, and exact video titles below were verified via YouTube's official `oembed` JSON endpoint (<https://www.youtube.com/oembed?url=...&format=json>).
**Access limit:** Direct scraping of YouTube watch HTML pages (for descriptions/captions) returned **HTTP 429 (Too Many Requests)** from this environment; video descriptions below draw on titles and search indexing. Specific moves and spoken claims were not independently verified.

| # | Exact Verified URL | Channel | Exact Verified Title | What It Supports |
|---|---|---|---|---|
| 7 | <https://www.youtube.com/watch?v=u8NIVf5zIHc> | **Conscience Rationnelle** | *Skyjo : Toutes les meilleures techniques (Partie 1)* | Credible French analytical strategy guide: card tracking/memorization, column organization, shifting from high-risk column hunting early to low-risk point-dumping late, opponent observation, and round-end timing. |
| 8 | <https://www.youtube.com/watch?v=nty35j7bs_M> | **Conscience Rationnelle** | *Skyjo : Toutes les meilleures techniques (Partie 2)* | Follow-up strategy analysis refining micro-decisions: corrections to Part 1, aligning/diverging from opponent card choices, draw vs. discard timing, and endgame closing triggers. |
| 9 | <https://www.youtube.com/watch?v=gwa2d1HgSOQ> | **Rolling With Two** | *Rolling With Two: Skyjo* | Two-player-specific review and gameplay breakdown highlighting how pacing, discard visibility, and interaction shift with two players. |
| 10 | <https://www.youtube.com/watch?v=tIUfsscZ8FQ> | **La ludothèque de Vincent et Mister Lou** | *Une partie de Skyjo (2 joueurs)* | Full 2-player live table playthrough illustrating turn cadence, discard interaction, and endgame closing decisions. |
| 11 | <https://www.youtube.com/watch?v=7KoUgg0Cs94> | **Objectif dés Jeux** | *SKYJO - Partie 2 joueurs avec Vidéo règle du jeu de société en Français.* | French rules explanation followed by a 2-player demonstration match. |
| 12 | <https://www.youtube.com/watch?v=xvUkDsB-T_A> | **Miniature Market** | *That's a good swap! \| Skyjo Playthrough* | Table playthrough illustrating swap choices, column-clearing setups, and endgame tension. |
| 13 | <https://www.youtube.com/watch?v=ih3iTJz0V8o> | **boardgamesTV** | *How to play SKYJO CARD GAME (official rules, instructions and gameplay) \| boardgamesTV Basic Action* | Official rules walkthrough covering column clearing and final-turn scoring. |
| 14 | <https://www.youtube.com/watch?v=-yatcpBAD_Q> | **Playful Chalet** | *How to Play SKYJO Card Game \| Rules, Scoring & Tips* | Rules, doubling-penalty scoring (including tie/negative rules), and beginner-to-intermediate tips. |
| 15 | <https://www.youtube.com/watch?v=NYff58Ax0mA> | **Bower's Game Corner** | *How To Play Skyjo Card Game* | Widely cited concise rules tutorial. |
| 16 | <https://www.youtube.com/watch?v=H5nNG9gTpM0> | **Once Upon a Boardgame** | *Skyjo Boardgame - “How To” Play Through* | Combined rules overview and playthrough. |
| 17 | <https://www.youtube.com/watch?v=zhtGIzxaomM> | **JestaThaRogue** | *How to play Skyjo* | Rules walkthrough referenced in BGG/search rules summaries. |
| 18 | <https://www.youtube.com/watch?v=boDmMOX_ygw> | **Le coin des joueurs** | *L'un des meilleurs jeux de société : Skyjo Astuces (#10/30)* | Concise French strategy tips (eliminating 10–12s, avoiding common mistakes). |

---

### C. Secondary Strategy Articles, Community Discussions, & Platform Checks

19. **Skyjo.co.uk (Priya Shah, independent guide) — *"Skyjo Strategy for Two Players"***
    - **URL:** <https://skyjo.co.uk/articles/skyjo-two-player-strategy>
    - **Access:** Fully accessible; read directly.
    - **Supports:** Practical 2-player heuristic framework: deliberate discard management (only 1 opponent alters the pile), reading opponent columns to avoid feeding matches, easier closing-risk estimation against a single board, holding 1 hidden card to extend rounds when opponent is stuck with high cards, and tracking opponent wants/rejects.

20. **BoostYourPlay (Mike Rhea) — *"Win at Skyjo: 12 Tips and Strategies to Win More Often"***
    - **URL:** <https://boostyourplay.com/win-at-skyjo-12-tips-and-strategies-to-win-more-often/>
    - **Access:** Fully accessible; read directly.
    - **Supports:** Several strong heuristic observations: dedicating a column to negative numbers while guarding against accidental negative-triplet clears; flipping initial 2 cards in the **same column**; playing for the 100-point **match** (intentionally closing while ahead on match score to push an opponent over 100 even if doubled); hunting high-card columns because opponents discard 10–12s more frequently than mid-range cards; keeping a buffer of unflipped cards so you aren't forced to close prematurely.
    - **Minor numerical inaccuracy noted:** Claims *"you have a 50% chance of flipping a card with a value less than 5"*; exact fresh-deck probability is $70/150 = 46.67\%$ for $< 5$ (and $80/150 = 53.33\%$ for $\le 5$).

21. **GAMBR — *"Skyjo Rules: How to Play and Keep Score"***
    - **URL:** <https://gambr.fr/en/skyjo-rules/>
    - **Access:** Fully accessible; read directly.
    - **Supports:** Cleanly accurate secondary summary matching official Magilano rules across card counts, final-reveal column clears, strict-lowest doubling (with worked tie and negative-score table), and closer-starts-next-round.

22. **Skymo.online — *"How to Play Skymo | Rules & Strategy Guide"***
    - **URL:** <https://skymo.online/rules>
    - **Access:** Fully accessible; read directly.
    - **Supports:** Online clone documentation accurately mirroring classic Magilano rules (150-card distribution, discard-then-triplet order, strict-lowest doubling with tie example, positive-only doubling).

23. **Skyjo.de — *"Rules"***
    - **URL:** <https://skyjo.de/rules>
    - **Access:** Fully accessible; read directly.
    - **Supports:** Explicitly notes mandatory clearing of 3-of-a-kind columns *"Even if they are negative value cards (-1, -2)"*. (Brief summary; omits doubling and round-start details.)

24. **Board Game Arena (BGA) Forum Threads (Platform Verification)**
    - **URLs:** <https://forum.boardgamearena.com/viewtopic.php?p=255002>, <https://et.boardgamearena.com/forum/viewtopic.php?p=216151>, <https://sl.boardgamearena.com/forum/viewtopic.php?p=266029>
    - **Access:** HTTP 200 (public forum pages); these threads request Skyjo. They provide no competitive match data.

25. **BoardGameGeek (BGG) & Reddit Community Threads (Access-Limited)**
    - **BGG Skyjo Game Page:** <https://boardgamegeek.com/boardgame/204387/skyjo> — **Access limit:** BGG XML API (`xmlapi2/thing?id=204387`) returned **HTTP 401 (Unauthorized)**; Geekdo forum API returned **HTTP 404**.
    - **Reddit `r/boardgames` threads:**
      - <https://www.reddit.com/r/boardgames/comments/1kh750f/how_do_you_become_a_skyjo_master/> (strategy discussion)
      - <https://www.reddit.com/r/boardgames/comments/1ihb51g/skyjo_question/> (end-of-game tie consensus)
      - <https://www.reddit.com/r/boardgames/comments/1el158n/skyjo_question/> (columns vs. rows / mandatory clears)
      - <https://www.reddit.com/r/boardgames/comments/10nebe7/a_rule_change_that_changes_everything/> (common house-rule error: keeping a swapped-in card face-down instead of face-up)
      - **Access limit:** Direct Reddit JSON fetches returned **HTTP 403 (Blocked)**; exact URLs were verified via Google search redirect resolution, and topics corroborated via search snippets.

---

## 3. Differing Rules & Common Errors Across Secondary Sources

Comparing secondary websites directly against the three primary Magilano booklets revealed multiple **rule errors** circulating online:

| Secondary Source (Verified URL) | Discrepancy vs. Official Magilano Booklet |
|---|---|
| **Overrules** (<https://overrules.mobi/en/skyjo/rules/>) | Claims *"Each new round starts with the winner of the last round (The one with the fewest points)."* **Official rule:** The player who **ended** (closed) the previous round starts the next round — even if they got doubled and did not win the round. |
| **Règle du Jeu** (<https://www.regledujeu.fr/regle-du-skyjo/>) & **Université Bretagne Sud** (<https://sup-ubs.fr/wp-content/uploads/fiche_skyjo.pdf>) | Omit the subsequent-round rule, implying highest 2-card sum starts *every* round. (Both are otherwise faithful on discard-then-triplet order and doubling.) |
| **Group Games 101** (<https://groupgames101.com/skyjo-rules/>) | Three errors: (1) claims a drawn/discard card can only replace a *down-facing* card (official rule explicitly allows replacing open **or** hidden cards); (2) claims an extra round is played on a 100-point tie (not in Magilano booklet); (3) claims *"you cannot run out of cards in Skyjo"* without specifying reshuffling. |
| **64 Ounce Games** (<https://www.64ouncegames.com/pages/skyjo-rules>) | Omits the final-reveal column-clear clarification, omits discard-then-triplet ordering, omits the subsequent-round starting player rule, and ambiguously states *"not have the least amount of points"* without specifying that ties double. |
| **SEO-spam PDF** (<https://cdn.prod.website-files.com/6803f757666961f938282760/681dad90d7b46203493d31cf_14614116192.pdf>) | Scraped, self-contradictory text (even contains `"first player to reach 100 wins"` and wrong doubling examples). Excluded as non-credible. |
| **Common table misplay** (documented in Reddit `10nebe7`) | Placing a card drawn from the draw pile *face-down* when swapping out a hidden card. **Official rule:** Replaced slots are always displayed **face-up** (*"openly display it"*). |

---

## 4. Independent Two-Player Strategic Analysis: Proof vs. Observation

To maintain strict epistemic hygiene, the analysis below separates **exact mathematical proofs / structural facts** (derivable directly from the 150-card multiset and official Magilano rules without simulation) from **unproven heuristic / tactical observations**.

### Part A: Mathematical Proofs & Exact Structural Facts (No Simulation Needed)

1. **Exact Fresh-Deck Distribution & Moments**
   - From Magilano's official 150-card composition (`5×(-2)`, `10×(-1)`, `15×0`, `10×(1..12)`):
     - **Exact mean:** $\mu_0 = \frac{5(-2) + 10(-1) + 15(0) + 10\sum_{k=1}^{12}k}{150} = \frac{760}{150} = \frac{76}{15} \approx 5.0667$.
     - **Exact variance & SD:** $\sigma_0^2 = \frac{4019}{225} \approx 17.8622$, $\sigma_0 \approx 4.2264$.
     - **Exact quantiles:** $P(X \le 0) = 30/150 = 20.00\%$; $P(X \le 4) = 70/150 = 46.67\%$; $P(X \le 5) = 80/150 = 53.33\%$; $P(X \ge 9) = 40/150 = 26.67\%$.
     - **Exact natural match probabilities:** Two random cards match with probability $\frac{\sum \binom{c_v}{2}}{\binom{150}{2}} = 6.264\%$; a random 3-card column naturally matches with probability $\frac{\sum \binom{c_v}{3}}{\binom{150}{3}} = 0.367\%$.
   - **Dynamic unseen mean $\mu_{\mathcal{U}}$:** Because every revealed board card and discard is public, the exact mean of every remaining hidden card (both yours, your opponent's, and the draw pile) updates deterministically:
     $$\mu_{\mathcal{U}} = \frac{760 - \sum_{\text{all visible/discarded } v} v}{150 - |\text{all visible/discarded cards}|}.$$
     In 2-player Skyjo, tracking even a rough running count of high cards (`9–12`) vs. low cards (`-2..1`) tells you whether $\mu_{\mathcal{U}}$ has drifted meaningfully above or below `5.07`.

2. **One-turn discard versus stock, without replacement**
   - Let H be your highest exposed card, and let S and N be the sum and count of all unidentified cards. Compare the immediate raw-score change, assuming a swap or flip cannot complete a column. Taking a visible discard d gives an expected saving of max(H, S/N) − d.
   - After seeing stock card x, a hidden target averages (S−x)/(N−1). The best saving at that point is max(0, H−x, (S−x)/(N−1)−x). Average this expression over the remaining frequencies to get the stock option's value. The difference between max(H, S/N) and this value is the visible-discard indifference threshold.
   - As a numerical reference, using the full 150-card distribution and a highest exposed card of 0 gives a threshold of **3.2188**. The corresponding full-distribution reference thresholds for exposed highs of 6, 8, 10 and 12 are **3.6667, 4.4000, 4.8667 and 5.0667**. At the table, condition on the exposed cards and the visible discard. The [strategy guide](README.md) works through legal positions in which a visible 4 is either a take or a pass.

3. **Exact Value of Column Completion & Proof of Negative-Column Avoidance**
   - **Theorem:** Completing a column holding two revealed $v$'s and a third slot of value $c$ (or hidden $\mu_{\mathcal{U}}$) by placing a third $v$ yields exact expected score change $-(2v + c)$ (or $-(2v + \mu_{\mathcal{U}})$).
   - **Proof that completing negative columns is strictly dominated (ignoring closing tempo):** Placing a drawn $v < 0$ into a column of two $v$'s + one hidden card gives change $-2v - \mu_{\mathcal{U}}$, whereas placing $v$ into a different hidden slot that makes no triple gives change $v - \mu_{\mathcal{U}}$. The difference is $-3v > 0$: completing a `-1` column throws away **3 points**; completing a `-2` column throws away **6 points**. Furthermore, because clearing is **mandatory**, leaving the 3rd slot of a double-negative column unflipped creates an accidental-clear hazard whenever you flip it or at final reveal.

4. **Exact 2-Player "Bury" Mechanic from Official Image II**
   - **Fact (from Magilano EN p. 3 / DE p. 7 / FR p. 11 & Image II):** When completing a column via exchange, the replaced card is discarded *first* and the 3 matching cards go *on top*.
   - **2-Player Proof of Consequence:** Because only the top discard card is drawable, completing a column over an existing low card (e.g., `-1`, `0`, `1`) or a card your opponent needs to complete their own column **denies** that card when its value differs from the cleared column to your opponent on their immediately following turn.

5. **Exact 2-Player Doubling Payoff Discontinuity**
   - **Fact:** With closer score $S_A$ and opponent score $S_B$, the round score gap $(A - B)$ is:
     - $S_A - S_B$ if $S_A \le 0$ or $S_A < S_B$;
     - $2S_A - S_B$ if $S_A > 0$ and $S_A \ge S_B$.
   - **Exact Corollaries:**
     1. **Zero-risk close:** Any close with $S_A \le 0$ carries **zero doubling penalty** regardless of what the opponent does on their final turn or final reveal.
     2. **Discontinuous cliff at tie:** For $S_A > 0$, even tying ($S_B = S_A$) incurs a full $+S_A$ swing against the closer. The closer's safety cushion must account not only for the opponent's expected hidden-card sum ($k \cdot \mu_{\mathcal{U}}$), but for **downside tail variance** (opponent's 1 final turn + final-reveal column clear!).
     3. **Match-clinching override:** Entering a round with cumulative scores $C_A, C_B$, if closer A can guarantee $C_B + S_B \ge 100$ and $C_A + 2S_A < C_B + S_B$, then closing with a positive round score wins the **match** even if doubled.

6. **Exact Tempo Asymmetry of Actions**
   - **Fact:** Every legal turn changes your remaining hidden-card count $h$ by either `0` or `-1`:
     - `h → h` (**stall / tempo-neutral**): swap a draw-pile or discard-pile card into an *already face-up* slot.
     - `h → h - 1` (**advance clock**): discard a draw-pile card and flip a hidden slot, OR swap a drawn/discard card into a *hidden* slot.
   - Because there is only **one** opponent in 2-player Skyjo, you directly control half of the entire game's closing clock — and as long as you keep $h \ge 2$ (or have face-up cards you are willing to swap over when $h = 1$), you cannot be forced to close on a bad turn.

---

### Part B: Practical Two-Player Strategy — Observations & Heuristics (Unproven / Empirical)

These tactics are well-supported by 2-player structure, credible strategy literature (*Conscience Rationnelle*, *BoostYourPlay*, *Skyjo.co.uk*), and indexed video descriptions, but are **not** mathematically proven equilibrium strategies:

1. **Opening Reveal: Same Column vs. Different Columns**
   - *Observation:* Flipping your initial 2 cards in the **same column** gives immediate 2/3 information on one column (and a `6.26%` chance of an instant pair to build toward a clear). If you flip a natural pair of high/mid cards (e.g., two `8`s or `10`s), you have an immediate column target; if you flip a mismatch including a negative card, you know where your "negative-card parking column" lives. (Not proven optimal across all game trees, as spreading across 2 columns gives broader initial target coverage if you want to keep a column flexible, though same-column concentration is widely favored by experienced players.)

2. **Discard-Pile Warfare Is Direct 1-on-1**
   - *Observation:* In 4–8 players, your discard only reaches the player to your left while 2–6 other players change the board before your turn returns. In 2-player, **100% of your discards are offered directly to your sole opponent**, and **100% of their discards come directly to you**.
   - Practical habits:
     - Price the opponent’s potential clear against your own gain before offering the third matching card.
     - A low card often improves a hidden slot. With one card face down, check the closing penalty before making that exchange.
     - Exploit the **bury rule** (Image II): if you hold two `7`s in a column over a `1` or a card your opponent wants, waiting for a `7` lets you clear 15 points *and* bury the `1` safely under the `7`s.

3. **Two-Phase Risk Posture (Early High-Risk Column Hunting → Late Low-Risk Shedding)**
   - *Observation (echoing Conscience Rationnelle & BoostYourPlay):*
     - **Early round** (both players at $h \ge 5$): prioritize information (revealing cards via blind draws) and high-upside **high-card columns** (e.g., stacking `8–12` pairs when your opponent is visibly discarding those numbers to shed them!). High-card columns are much easier to complete in 2-player if you track which high values your opponent has already exposed and is trying to dump.
     - **Late round** (either player at $h \le 3$): abort speculative pairs of high cards (`9–12`) unless the opponent is clearly stalling or you have very high odds to finish; getting caught with two `11`s (`+22`) when the opponent closes is devastating.

4. **Clock Control & the "Chicken Game" at $h = 1$**
   - *Observation:* When both players approach $h = 1$ or $2$, 2-player Skyjo becomes an endgame duel over **who blinks first** and assumes the doubling risk:
     - **Keep a flip buffer ($h = 2$ or $3$)** when your score is positive and close to your opponent's, so a bad draw-pile card (`11`) doesn't force you to either swap it onto a low card or discard-and-close into a likely double.
     - **Stall when ahead in board quality while opponent is exposed:** If your opponent has high visible cards (or a risky unfinished high pair) and $h = 1$ or $2$, swap over your own face-up medium cards (`h → h`) to improve toward `≤ 0` while forcing them either to close into a double or waste turns digging.
     - **Snap-close ("blitz") when opponent has many hidden cards ($h \ge 4$) and you hold a very low or negative score:** Each hidden card on the opponent's board averages $\approx 5.07$ pts (high variance, but with $h \ge 4$ their expected hidden total alone is $\approx 20+$ pts, and they only get 1 final turn). Closing at `≤ 0` carries no doubling risk; closing at `2–6` against an opponent with `15+` visible or `4+` hidden cards often locks in a big round win before they can finish a column.

5. **Round-to-Round First-Player Control (Official Rule Leverage)**
   - *Observation:* Because the **closer of Round $k$ starts Round $k+1$**, closing doesn't just end the current round — it gives you first-mover initiative on the initial face-up discard card of the next round (relevant when the opening discard is `≤ 2`, though minor compared to round score).

6. **100-Point Match Awareness (Late-Match Asymmetry)**
   - *Observation:* Once either player passes ~70–75 cumulative points, **stop optimizing purely for round score and optimize for match-win probability**:
     - **If you are comfortably ahead** (e.g., you have `45`, opponent has `82`): play aggressively to **close fast** whenever the opponent's likely round score puts them $\ge 100$ while your score (even doubled!) stays safely below theirs.
     - **If you are behind and near 100** (e.g., you have `85`, opponent has `55`): you **cannot** let a normal round end with you crossing 100 while behind — you must take higher variance (hunt column clears and negative cards, stall while improving, or force your opponent to close and hope to double them into a huge swing).
