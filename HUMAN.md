# V4 at the table

The goal of V4 is a **META strategy a person can play** in two-player Skyjo. Remember **5 for each hidden card, 7 hidden to invest in a pair, and one last reply before scoring**. When either match total reaches 100, lower wins.

The [V4 Human coach](src/policies/v4_human.hpp) earned **51.86% win share against V3** across 40,000 matches. This tests consistent execution by a bot. Use the rules below to practice. You can leave the card counter closed.

### Practice the midgame first

In a [separate test](results/v4/human_phases.csv), V3 using just these midgame rules scored **52.43%** against V3. Start with the first two examples while both players still have at least three hidden cards. The third shows where the match score changes a close.

1. **Can you bury a dangerous discard?** You hold **0 · 0 · 11**, they have two 11s and a zero is available. Take it. Your score drops by 11 and the three zeros cover the 11 on the pile.
2. **What does a new pair cost?** You draw a 3 with **3 · 6 · −2** and **12 · ? · ?**. Replacing the 6 saves three points. Even clearing those 3s later would save just four more. Replace the 12 and bank nine now.
3. **Can you afford to close?** You have **4 · 3 · ?** left and draw a 2. They show **10 · 2 · ?**, about 17 points. Close at 9 instead of replacing the 4 if a double is safe. At a match score of 82, doubling would take you to 100. Swap out the 4 and keep the round open.

### Opening

Reveal in two columns. Try the same column when your first card is **8 or higher**, it matches the opening discard and you expect to start. A second match sets up an immediate clear. In round one, use the higher first reveal as a clue. After that, the previous closer starts.

### Two or more hidden cards

First check for a clear, then a pair, then an ordinary swap.

- **Clear** for at least six points, or ten if the matching card is 2 or lower. Count the two matching cards and the odd card already in that column. If you both have the same pair, take a visible third copy when your odd card is at least two higher. On a stock draw, allow yours to be up to four lower.
- **Pair** 3s or higher. With seven or more hidden on both boards, pay up to seven points. Otherwise, or if they hold the same pair, require a break-even swap or better. Preserve cards of 2 or lower. If pairing a drawn 3 gives up more than three points versus replacing a 9 or higher, skip that pair and use the swap table.
- **Swap** over your highest safe card. Protect positive pairs on your board and avoid completing theirs. If they have a single copy, prefer an alternative within four points that they lack.

| Incoming | Visible discard | Stock draw |
|---|---|---|
| −2 through 1 | Take | Keep |
| 2 | Take over 10 or higher | Keep over 10 or higher |
| 3 | Draw | Keep over 10 or higher |
| 4 through 12 | Draw | Reject and flip |

Put cards up to 1 over a safe **5 or higher**, or into a hidden spot near other low cards. Lower that threshold to 4 with two hidden, or to 3 if you have more than two and they have one. Avoid clearing negatives. Flip beside high cards with room to build. If rejecting would hand them a clear worth 12 or more, try an exposed 5 or higher or a hidden spot that keeps the rank off the pile.

**With two hidden**, take a 2 or keep a drawn 3–4 when it saves five points. **If they can finish soon**, stop building pairs. Consider breaking an 8+ pair for four extra points of saving. Accept a visible 2–3 over 8+ or a draw saving four. Use this pace when they have one hidden and trail by at most six, or two hidden and trail by at most two. A lead of theirs also qualifies.

### Your last hidden card

Compare finishing now with buying a turn. Give them **seven points of improvement** on their reply, or more when you offer a larger saving.

- A positive tie doubles your closing score. Aim to stay eight ahead after their reply. With a narrower lead, allow half your close for risk. If they catch you, favor a face-up swap. Zero or below is immune.
- Take a visible 2 or lower for a positive saving after allowing for risk. When your draw and **all your exposed cards are 4 or lower**, skip a small face-up swap that makes no clear. **Close instead** if you finish at least eight ahead of their current estimate and even doubling keeps you below 100.
- You show 9 and draw a 2. Closing at 11 against their estimated 16 risks doubling to 22 after their reply. Taking out an exposed 8 saves six and buys a turn.

### They closed first

**Lock in a match win** if possible. Charge 12 per hidden card for a conservative check. At 95 against 85, tying their positive 15 doubles it. You win **110 to 115**.

Otherwise compare the saving including any double. Draw if the visible play saves under two points or less than your highest exposed card minus four. If breaking **12 · 12 · ?** saves only a couple of points and still leaves you behind, preserve the pair when a clear could double their score. All hidden cards turn up now.

### Practice locally

Run `make play` and choose **V4 Human** in the coach. Leave the opponent on **V3 META**. Turn off highlighting, pick your move mentally, then compare it with the coach’s explanation. Press **M** to follow the suggestion. Reuse the same seed to try the other move.

The [live coach policy](src/policies/v4_human.hpp) supplies exact tie-breaks, risk weights and a forced reveal after 56 turns of exposed exchanges. The [V4 study](results/v4/README.md) explains the ten experiments and how Monte Carlo informed the playbook.
