# Skyjo analytics with PostHog

**The game runs with `make play` and no PostHog account.** Analytics is an optional feature for people hosting the arena. The hosted dashboard lives inside PostHog. There is no admin page in the game.

## Your first five minutes

1. Sign in to [PostHog](https://app.posthog.com/) and open the project connected to the live arena. In **Dashboards**, choose **Skyjo · Players, matches and META Coach**. The generic starter dashboard expects automatic click tracking. Skyjo uses its own named events.
2. Open the hosted arena in a fresh browser profile. Standard analytics starts automatically. Open **Privacy** to check your setting or opt out. Replay stays off unless you check the replay box and choose **Enable analytics**.
3. Reveal both cards. Try a manual move, play a suggestion with **M**, and open **Cards & Log**. Finish five human turns. Stay for at least 30 seconds to see an active-time update.
4. In PostHog, open **Activity → Events** and filter by `human_decision`. Expand a row. You should see the action, the input method, whether it matched the coach, and the cumulative number of human turns. Events are batched and dashboard results can be cached. Give ingestion a few minutes and refresh the dashboard.
5. Back in the game, open **Privacy**. Choose **No analytics** to stop future collection. Changing an active setting reloads the page. The game normally resumes from the server's session cookie.

The dashboard includes only `$host = skyjo.nubiqo.tech` and events where `skyjo_test` is unset. Activity and Replay can still show earlier tests. In **Activity → Events**, filter **Host** (`$host`) to **equals** `skyjo.nubiqo.tech` to see live-site events. Add **skyjo_test → is not set** to exclude the labeled production check too. Normal visits to production count by default.

## What the numbers mean

An **event** is something that happened. A **property** describes that event. For example, a player presses M to draw a card. PostHog receives a `human_decision` with `source = coach_keyboard`, `action = draw`, and `completed_turn = false`. The player then rejects the card and flips a hidden one. The second decision completes one turn.

| Unit | How to read it |
| --- | --- |
| Visitor | A pseudonymous browser ID. Two devices can count twice. Clearing storage creates a new identity. Several people sharing one browser may count once. |
| Visit | A PostHog session, grouped by `$session_id`. A visit can include several matches and page refreshes. |
| Match | Starts at the first accepted opening reveal. A random `match_id` links decisions and rounds. This ID is separate from the game session cookie. |
| Round | One deal. A match can take multiple rounds to reach the 100-point limit. |
| Human turn | A successful `take`, `exchange`, or `reject`. Opening reveals, stock draws and AI actions add zero to this count. The turn number on the table includes the AI and resets every round. |
| Active time | Seconds while the page is visible, pausing after 60 seconds without a pointer press, key press or scroll. Updates every 30 seconds and on hiding or leaving the page. A sudden browser close can lose the last interval. |

**Coverage matters.** The dashboard describes browsers that delivered events. It misses visitors who opt out, send a browser privacy signal, block the SDK or leave before it loads. Old visits cannot be reconstructed from Railway HTTP requests. Site traffic and PostHog visitor counts will differ.

## Read the dashboard in order

The hosted dashboard has 16 panels. Start with the first three questions.

### 1. Are visitors playing?

- **Visitors in the last 5 minutes** counts recent browser activity. A player has made at least one human decision in that window. Refresh for a new estimate. This is not an exact count of open connections.
- **Returning visitors** counts browsers with multiple visits during the window. Repeat players started multiple matches, possibly in the same visit.
- **Engagement per visit** averages active minutes, turns and rounds across observed visits, including visits with zero moves.
- **Visitors and players per day** shows how many distinct browsers arrived and played. **Matches started and finished** counts games. A match can finish on a later day than it started.

### 2. Where do people stop?

The **funnel** counts browsers reaching successive steps in order within 24 hours.

```text
Visit → First reveal → One human turn → Five human turns
      → Finish a round → Finish a match → Start another match
```

Click a step to inspect the transition from the previous one. A big drop before the first reveal is a reason to check whether the opening instructions are clear. Watch a few consented replays before drawing conclusions. The funnel can span matches in one browser. It measures player progression, not the completion rate of a single deal.

**Players who come back each week** groups players by their first week of play and checks for later human decisions. Allow a full week before interpreting the next column.

**When players leave unfinished matches** groups games by the last observed human turn. It includes explicit restarts and games without a recorded finish or stall after 30 minutes without a tracked match event. A restart of the service, a lost event, or a player opting out can look like abandonment. Turn zero includes people who only tried the opening.

### 3. Are players using the coach?

- **Starting opponents** counts matches by the opponent in place on the first reveal.
- **Completed matches by AI** shows player win percentage, turns and rounds per finished match. Ties count in the denominator. The table excludes matches observed only in part and matches with an opponent switch.
- **Coach agreement and decision time** separates manual choices, the coach button and the M shortcut. Agreement compares the action and destination slot with the suggestion. For independent choices, read the `manual` rows. The shortcut should agree almost every time. Even manual agreement does not prove that a player read the advice. Decision time measures active time from the decision becoming available to sending the command, excluding AI time. A stock draw and the following placement are separate decisions.

### 4. Where are the usability problems?

**Buttons, cards and tabs** shows which controls people use. **Game errors by command** counts failed game requests without sending the error message. Check **Visitors by country**, **Where visitors came from**, and **Devices and browsers** for context. Country is approximate. A missing referrer appears as `direct` and may reflect browser privacy settings.

Open **Heatmaps** in PostHog and select the arena URL to see click locations. On a changing card table, the same position can represent many different cards. Use the event properties to interpret the move. In **Session replay**, filter for the site and the time of interest. A replay reconstructs the page and interactions. It requires separate permission and may be unavailable for a short visit. Keep recordings private.

The trend charts start at 30 days. The SQL tables use the fixed windows in their titles, independent of dashboard date controls. The hosted project uses UTC. Check the project timezone when comparing results with local time.

## Build your first insight

To answer “How often do players complete a turn?” open **Product analytics → New insight → Trends**. Select `human_decision`, add an event property filter for `completed_turn = true`, and choose **Total count**. Break down by `action` to compare taking the discard, exchanging, and rejecting. Switch to **Unique users** to count browsers that made each move. One browser may appear in several groups.

To compare coaches, filter `human_decision` by `source = manual` and break down by `coach`. Compare `matched_advice` within the same phase and Highlight META setting. The coach is the strategy giving advice when the player submits a move. The opponent is the strategy playing against them. Older decisions without a coach appear as **Unknown** in the dashboard.

## Event reference

| Event | When it fires or what to inspect |
| --- | --- |
| `$pageview` | Once when analytics starts on the page. Includes `referral_host` and SDK browser properties. |
| `active_time` | Sum `seconds` for active time. Each event contains only the additional seconds. |
| `control_clicked` | `control` is a button ID, tab name, or `card`. Card positions use `slot` from 0 to 11. Keyboard shortcuts may skip clicks. |
| `coach_selected` | A change in the coach dropdown. The new `coach` is `v4-human`, `v4-meta`, `v4-no-search`, or `v3-meta`. The initial selection counts on each decision even if the player never changes it. |
| `coach_highlight`, `speed_selected` | Highlight changes include `coach` and `enabled`. Speed changes report the AI animation delay. |
| `match_started`, `match_resumed` | First tracked human action of a new match or one already underway when collection began. Refreshing a tracked match does not start a new match. |
| `human_decision` | `phase`, `action`, `source`, `coach`, `highlighted`, `matched_advice`, `decision_ms`, `completed_turn`, `human_turns`, `opponent`, `round_number` and `match_id`. |
| `opponent_selected` | An accepted opponent change during play. |
| `round_finished`, `match_finished` | A scoring transition from a human or AI action. `result` is win, loss or tie from the human perspective. |
| `match_restarted`, `match_stalled` | An unfinished tracked match was replaced or reached a game engine stall limit. |
| `game_error` | Failed API operation, grouped by `command`. |

## How to run a fork

No extra Python packages, npm dependencies, analytics account or environment file are required. Run `make test` and `make play` as usual. To opt into analytics on your own host, create a separate PostHog project and set these two runtime variables in the hosting service.

| Variable | Value |
| --- | --- |
| `POSTHOG_PROJECT_TOKEN` | Project token from Project settings. Begins with `phc_`. Browsers can read this public ingestion token. |
| `POSTHOG_REGION` | `us` for US Cloud or `eu` for EU Cloud. Match the project region. |

Enable heatmaps, session replay and IP anonymization in the project's settings if you want the same setup. A new project has its own dashboards. The hosted Skyjo dashboard is not installed by cloning the code. To disable analytics, remove either variable and restart the server. Open tabs need a reload.

**Never put a personal API key in the game, Railway variables, a public issue or a commit.** A personal key beginning with `phx_` can manage data and settings. Revoke temporary setup keys under personal settings after use. The running game only uses the project token. A public ingestion token can be copied, so treat the metrics as estimates, especially with low traffic.

### Data flow and privacy

1. The game fetches `/api/analytics` from its own server. Missing or invalid configuration returns `null`. With no configuration the Privacy button stays hidden and there are no PostHog requests.
2. When configured, standard analytics and heatmaps start on a first visit without a prompt. Saved opt-outs, Global Privacy Control and Do Not Track suppress loading. Players can change the local setting under **Privacy**. Replay requires an explicit opt-in. Check whether your deployment requires prior consent before enabling analytics.
3. The browser requests game events via the `X-Skyjo-Analytics` header. The Python server derives match events under the game engine lock after accepted commands. The browser adds timing and coach context, then forwards the events. There is no server upload queue or persistent analytics database in the game.
4. The SDK uses local browser storage. PostHog receives network requests and can derive location from IP. Enable IP anonymization in the project. The app avoids sending the game cookie, seed, board snapshot or move log as custom event properties. Replays can show the visible board and move log. The seed field is blocked, inputs are masked, and console logging and recording of network bodies and headers are disabled.
5. The **Privacy** control changes future collection. Withdrawal does not erase earlier events. Review PostHog retention, billing limits, access permissions, privacy disclosures and any deletion requests separately. Railway request logs are independent of this choice.

### Troubleshooting

- **No Privacy button** — inspect `/api/analytics` on your own host, check the region and token type, browser storage, privacy signals and any saved choice under **Privacy**.
- **Empty dashboard** — check Activity first, then the project, hostname, date range, privacy setting and browser blocking. Use the Skyjo dashboard. A generic starter funnel looking for `$autocapture` will miss the named controls.
- **Replay missing** — verify the project setting and the replay checkbox. Standard analytics alone never enables recording in the game.
- **Unexpected spikes** — inspect Railway HTTP logs for automated requests and errors. In a linked checkout, `railway logs --http --method GET --path / --since 24h` shows page requests and `railway logs --http --path /api/cmd --since 1h` shows game API requests. Those requests include state loads and AI steps. Keep raw logs private because they can include IP addresses.

See [PostHog product analytics](https://posthog.com/docs/product-analytics), [heatmaps](https://posthog.com/docs/toolbar/heatmaps), and [session replay](https://posthog.com/docs/session-replay) for more.
