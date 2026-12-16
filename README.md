# Skyjo Duel Lab

**V5 META earned 55.14% win share against V4 META in 100,000 matches.** Try the experimental V5 coaches in the [live arena](https://skyjo.nubiqo.tech/), learn the [three new rules you can play at the table](results/v5/README.md#three-rules-to-try), or start with the [V4 Human guide](HUMAN.md).

When you have one face-down card left in Skyjo, should you flip it and end the round? Your opponent gets one last turn. If they tie or beat your score, your positive round score doubles. Sometimes the best move is to leave that last card alone.

I built Skyjo Duel Lab to study decisions like this in two-player classic Skyjo. It’s a playable game, a C++ simulator for testing strategies on the same deals, and a playbook drawn from those experiments.

[V5 experiments and results](results/v5/README.md) · [V4 experiments and results](results/v4/README.md) · [V3 research report](REPORT.md)

## At the table

Choose an opponent and play a match to 100 points. The lower score wins. The **META Coach** starts on **V4 Human**. It counts each hidden card as five, shows the arithmetic behind a move and explains when to protect a pair or close. Try your own move or press **M** to play the suggestion.

Switch the coach to **V4 META** for Monte Carlo lookahead, **V4 No Search** to see what changes without simulations, or **V3 META** for the previous strategy. You can compare the same position without spending a turn. The opponent selector is independent.

Choose **V5 Human** to practice opening untouched columns and deciding when to pass on a 2. Choose **V5 META** for the research version, which also considers who starts the next round. Both are available as coaches and opponents online and locally.

Want to try the other move on the same deal? Enter a number in the seed field, start a new game, and reuse that seed for the rematch. Refreshing the page resumes your current game.

## How I studied the game

I ran each test deal twice, swapping the strategies’ seats on the second run so both got to play each side of the deal. The bots make decisions using only information available to a player. I reserved a separate set of deals for the final evaluation.

1. **First I tested rules a person could remember.** I compared replacing high exposed cards, revealing unknown cards, and holding a pair for a possible three-card column clear. An early simulator forced progress after long sequences of swaps. Removing that shortcut revealed that two patient strategies could keep waiting each other out. [First experiments](archive/v1/README.md)
2. **Then I ran a tournament.** Two independent AI research tracks, Gemini and Sol, developed competing strategies. I froze their code before the final matches and counted stalled games as zero credit. Both finalists are still playable in the arena. [Tournament protocol](archive/v2/PROTOCOL.md)
3. **I studied where the gains came from.** I audited the rules and earlier strategies, corrected how the bots count cards after the discard pile is recycled, and built a strategy that considers the opponent’s final reply and the score of the whole match. I then swapped individual phases of play into an older bot to measure their effects. [Research report](REPORT.md) · [V3 strategy](src/policies/v3_meta.hpp)
4. **I tested which improvements people can use.** V4 adds ten changes and Monte Carlo lookahead. The separate [human strategy](src/policies/v4_human.hpp) plays by visible cues without simulations or remembering exact card counts. Both played the same fresh deals against V3.
5. **I looked for ways to beat V4 META.** After sampling 1,000 decisions from V4 self-play, I tested wider search, defensive discards, three rules for early turns and a new way to value closing. I froze the V5 strategies before evaluating them against V4 on fresh deals. [V5 report](results/v5/README.md)

Across the first three generations, the study recorded **15,347,700 match attempts**. It also tested **14,163,776 continuations from individual positions** to explore what happens after a particular choice. Section 3 of the V3 report documents which runs contribute to each count.

## What I found

Against `v4-meta`, **V5 META earned 55.14% win share** (95% interval 54.86–55.43%). The largest individual gain in a separate test of the human rules came from flipping in a fresh column after rejecting a draw. That one change gained **2.07 percentage points** against V4 Human. [V5 results and methods](results/v5/README.md)

Against `v3-meta`, **V4 Human earned 51.86% win share** (95% interval 51.44–52.29%). Full V4 earned **56.28%** (55.87–56.70%). Each played 40,000 matches with no stalls. These results measure bots applying their rules consistently. Real players have yet to be tested. [V4 results and methods](results/v4/README.md)

The biggest improvement in my phase experiment came near the end of a round. I took the earlier `v1-voluntary` strategy and changed only its late-game decisions. Against the same `patient` opponent, its win share rose from **62.85% to 72.43%**. Changing only its opening reveals moved it to **62.94%**. Each version played 20,000 matches on the same test deals. [Phase experiment](results/v3/phases.csv)

In direct matchups, `v3-meta` earned **77.55% win share** against `patient`, my baseline that looks one move ahead, and **55.28%** against the original Gemini tournament winner. Each matchup used 60,000 held-out matches and recorded zero stalls. A win earns one point and a tie earns half. These figures describe play against the named bots in two-player Skyjo. [Matchup results and 95% confidence intervals](results/v3/matchups.csv)

## Run it locally

From the repository root, build and start the arena with Make, a C++17 compiler supporting 128-bit integers (such as GCC or Clang on a 64-bit system), and Python 3.9 or newer.

```sh
make play
```

Open [the local arena](http://127.0.0.1:8765/). The Python server serves the board and talks to the same C++ policies used in the experiments.

### Optional analytics

The game runs without PostHog or any account. When a host configures PostHog, visit and gameplay analytics start automatically. Players can opt out through Privacy. Session replay requires a separate opt-in. See the [PostHog setup and dashboard guide](ANALYTICS.md) for the event definitions, privacy controls and instructions for forks.

### Run your own matchup

```sh
make build/runner
./build/runner --list
./build/runner v5-meta v4-meta 100 42000
```

The last command compares two strategies on 100 deals starting at seed `42000`, for 200 matches with seats swapped. Change either strategy name to try another opponent. Reusing the seed lets you compare changes on the same deals.

| To explore further | Command |
| --- | --- |
| Run the engine, policy, and web interface checks | `make test` (also requires Node.js) |
| Check the V5 strategies and research tools | `make test-v5` |
| Reproduce the V5 studies, including the 320,000 head-to-head matches | `make bench-v5` (rewrites seven CSVs in `results/v5/`) |
| Reproduce the 160,000 V4 match attempts, including the search and phase comparisons | `make bench-v4` (rewrites three CSVs in `results/v4/`) |
| Verify the archived tournament finalists | `make verify-archive` |
| Reproduce the 980,000-match-attempt v3 evaluation | `make bench` (rewrites the three evaluation CSVs in `results/v3/`) |
| Open the historical v2 visual report and turn adviser | `python3 -m http.server 8000 --directory visual-report`, then visit [localhost:8000](http://localhost:8000/) |

<details>
<summary>Hosted simulator and deployment</summary>

The live arena runs on one Railway instance, with DNS on Cloudflare. It keeps up to 64 browser sessions in memory. A game expires after 30 minutes of inactivity or when the service restarts.

From a checkout linked to the Skyjo Railway project, deploy with `railway up --service skyjo --environment production`. Railway builds the root Dockerfile, supplies the listening port through `PORT`, and checks `/api/health` before routing traffic.

</details>

## License and credits

The simulator code and its documentation use the [MIT License](LICENSE).

I supplied a Gemini-generated sprite sheet for the arena. The 15 numbered card faces and the card back were cropped from that sheet. A separate reuse license for the illustrations has not been specified. [Card artwork](play/assets/cards/)

The visual report uses Bricolage Grotesque and DM Sans under the SIL Open Font License 1.1. [Bricolage Grotesque license](visual-report/fonts/bricolagegrotesque-license.txt) · [DM Sans license](visual-report/fonts/dmsans-license.txt)
