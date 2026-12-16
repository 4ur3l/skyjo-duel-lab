(() => {
  "use strict";

  const HIDDEN = 20;
  const EMPTY = 21;
  const EMPTY_CARD = -99;

  const $ = (id) => document.getElementById(id);

  let state = null;
  let busy = false;
  let aiTimer = null;
  let uiMode = "default"; // "default" | "taking_discard" | "rejecting_drawn"
  let inspectingBoards = false;

  const coaches = {
    "v4-human": { field: "human_advice", table: true, description: "Practice the rules you can use at the table." },
    "v4-meta": { field: "v4_advice", description: "Monte Carlo lookahead on selected late turns." },
    "v4-no-search": { field: "v4_no_search_advice", description: "V4 card counts and final replies without simulations." },
    "v3-meta": { field: "meta_advice", description: "V3 uses card counts and a model of the final reply." },
    "v5-human": { field: "v5_human_advice", table: true, description: "Experimental table rules for opening up columns and building pairs." },
    "v5-meta": { field: "v5_advice", description: "Experimental lookahead that also considers who starts the next round." },
  };

  function coachAdvice() {
    return state?.[coaches[$("coach-select").value].field];
  }

  function playSuggestion(source) {
    const action = coachAdvice()?.action;
    if (action) sendHumanAction(action.kind, action.slot, source);
  }

  function boardEstimate(side) {
    return coaches[$("coach-select").value].table
      ? state.visible_sums[side] + 5 * state.hidden_left[side]
      : state.expected_sums[side].toFixed(1);
  }

  function cardSrc(val) {
    if (val === HIDDEN || val === EMPTY_CARD) return "assets/cards/card_back.png";
    return `assets/cards/card_${val}.png`;
  }

  function cardAlt(val) {
    if (val === HIDDEN) return "Hidden card";
    if (val === EMPTY) return "Cleared column slot";
    return `Skyjo card ${val}`;
  }

  async function apiCmd(payload, source = "manual") {
    const analytics = window.skyjoAnalytics;
    const decision = analytics?.begin(payload, { meta_advice: coachAdvice(), phase: state?.phase }, source);
    const headers = { "Content-Type": "application/json" };
    if (analytics?.enabled()) headers["X-Skyjo-Analytics"] = "yes";
    try {
      const res = await fetch("/api/cmd", {
        method: "POST",
        headers,
        body: JSON.stringify(payload),
      });
      const data = await res.json();
      if (!data.ok) {
        throw new Error(data.error || "Engine error");
      }
      analytics?.accepted(data, decision);
      return data;
    } catch (error) {
      analytics?.capture("game_error", { command: payload.cmd });
      throw error;
    }
  }

  function clearAiTimer() {
    if (aiTimer !== null) {
      clearTimeout(aiTimer);
      aiTimer = null;
    }
  }

  function scheduleAiIfNeeded() {
    clearAiTimer();
    if (!state || state.stage !== "playing" || state.side !== 1) return;
    const delay = Number($("speed-select").value) || 650;
    aiTimer = setTimeout(async () => {
      aiTimer = null;
      if (!state || state.stage !== "playing" || state.side !== 1) return;
      try {
        busy = true;
        state = await apiCmd({ cmd: "ai_step" });
        busy = false;
        render();
        scheduleAiIfNeeded();
      } catch (err) {
        busy = false;
        $("status-banner").textContent = `AI step error: ${err.message}`;
      }
    }, delay);
  }

  async function sendHumanAction(kind, slot = -1, source = "manual") {
    if (busy || !state || state.stage !== "playing" || state.side !== 0) return;
    try {
      busy = true;
      uiMode = "default";
      state = await apiCmd({ cmd: "action", kind, slot }, source);
      busy = false;
      inspectingBoards = false;
      render();
      scheduleAiIfNeeded();
    } catch (err) {
      busy = false;
      $("status-banner").textContent = `Move error: ${err.message}`;
    }
  }

  async function startNewGame() {
    if (busy) return;
    clearAiTimer();
    uiMode = "default";
    inspectingBoards = false;
    const opponent = $("opponent-select").value;
    const seedStr = $("seed-input").value.trim();
    const payload = { cmd: "new_game", opponent };
    if (seedStr !== "") {
      const parsed = Number(seedStr);
      if (Number.isInteger(parsed) && parsed >= 0) {
        payload.seed = parsed;
      } else {
        $("status-banner").textContent = "Seed must be a non-negative integer (or leave blank for random).";
        return;
      }
    }
    try {
      busy = true;
      state = await apiCmd(payload);
      busy = false;
      render();
      scheduleAiIfNeeded();
    } catch (err) {
      busy = false;
      $("status-banner").textContent = `Failed to start match: ${err.message}`;
    }
  }

  async function advanceRound() {
    if (busy || !state) return;
    if (state.stage === "match_over" || state.stage === "stalled_round" || state.stage === "stalled_match") {
      await startNewGame();
      return;
    }
    try {
      busy = true;
      uiMode = "default";
      inspectingBoards = false;
      state = await apiCmd({ cmd: "next_round" });
      busy = false;
      render();
      scheduleAiIfNeeded();
    } catch (err) {
      busy = false;
      $("status-banner").textContent = `Next round error: ${err.message}`;
    }
  }

  function isLegal(kind, slot = -1) {
    if (!state || !state.legal_actions) return false;
    return state.legal_actions.some((a) => a.kind === kind && a.slot === slot);
  }

  function wouldCompleteTriple(board, slot, incoming) {
    if (incoming === EMPTY_CARD || board[slot] === EMPTY) return false;
    const col = slot - (slot % 3);
    const a = board[col + ((slot % 3) + 1) % 3];
    const b = board[col + ((slot % 3) + 2) % 3];
    return a === incoming && b === incoming;
  }

  function renderBoard(container, grid, isHuman) {
    container.replaceChildren();
    const highlightMeta = $("meta-highlight-toggle").checked;
    const adv = coachAdvice();
    const myTurn = state.stage === "playing" && state.side === 0;

    let incomingForPreview = EMPTY_CARD;
    if (isHuman && myTurn) {
      if (state.phase === "drawn" && uiMode !== "rejecting_drawn") {
        incomingForPreview = state.drawn;
      } else if (state.phase === "pile" && uiMode === "taking_discard") {
        incomingForPreview = state.top_discard;
      }
    }

    for (let slot = 0; slot < 12; slot++) {
      const val = grid[slot];
      const btn = document.createElement("button");
      btn.type = "button";
      btn.className = "card-slot";
      btn.dataset.slot = String(slot);

      if (val === EMPTY) {
        btn.classList.add("cleared");
        btn.disabled = true;
        btn.textContent = "CLEARED";
        container.appendChild(btn);
        continue;
      }

      const img = document.createElement("img");
      img.src = cardSrc(val);
      img.alt = cardAlt(val);
      btn.appendChild(img);

      // Highlight opponent or human last-moved slot
      if (state.last_slot === slot && ((isHuman && state.last_actor === 0) || (!isHuman && state.last_actor === 1))) {
        btn.classList.add("last-moved");
      }

      if (isHuman && myTurn) {
        let clickableKind = null;
        if (state.phase === "opening" && isLegal("reveal", slot)) {
          clickableKind = "reveal";
        } else if (state.phase === "pile" && uiMode === "taking_discard" && isLegal("take", slot)) {
          clickableKind = "take";
        } else if (state.phase === "drawn") {
          if (uiMode === "rejecting_drawn") {
            if (isLegal("reject", slot)) {
              clickableKind = "reject";
              btn.classList.add("reject-target");
            }
          } else if (isLegal("exchange", slot)) {
            clickableKind = "exchange";
          }
        }

        if (clickableKind) {
          btn.classList.add("interactive");
          btn.addEventListener("click", () => sendHumanAction(clickableKind, slot));
          if (
            (clickableKind === "take" || clickableKind === "exchange") &&
            wouldCompleteTriple(grid, slot, incomingForPreview)
          ) {
            const tag = document.createElement("span");
            tag.className = "clear-preview-tag";
            tag.textContent = "CLEAR!";
            btn.appendChild(tag);
          }
        } else {
          btn.disabled = true;
        }

        // META suggestion highlight on board slots
        if (highlightMeta && adv && adv.action.slot === slot) {
          const k = adv.action.kind;
          const showBadge =
            k === "reveal" ||
            k === "exchange" ||
            k === "reject" ||
            (k === "take" && (uiMode === "taking_discard" || state.phase === "pile"));
          if (showBadge) {
            btn.classList.add("meta-suggested");
            const badge = document.createElement("span");
            badge.className = "meta-badge";
            badge.textContent = k === "reject" ? "FLIP" : "META";
            btn.appendChild(badge);
          }
        }
      } else {
        btn.disabled = true;
      }

      container.appendChild(btn);
    }
  }

  function renderPiles() {
    const myTurn = state.stage === "playing" && state.side === 0;
    const highlightMeta = $("meta-highlight-toggle").checked;
    const adv = coachAdvice();

    const stockBtn = $("stock-btn");
    const discardBtn = $("discard-btn");
    const stockBadge = $("stock-meta-badge");
    const discardBadge = $("discard-meta-badge");

    $("stock-count").textContent = String(state.stock_size);
    $("discard-count").textContent = String(state.discard_size);
    $("discard-img").src = cardSrc(state.top_discard);
    $("discard-img").alt = state.top_discard === EMPTY_CARD ? "Empty discard" : `Top discard ${state.top_discard}`;

    stockBtn.classList.remove("meta-suggested");
    discardBtn.classList.remove("meta-suggested", "selected");
    stockBadge.classList.add("hidden");
    discardBadge.classList.add("hidden");

    const canDraw = myTurn && state.phase === "pile" && isLegal("draw", -1);
    const canTake = myTurn && state.phase === "pile" && state.legal_actions.some((a) => a.kind === "take");
    const canReject = myTurn && state.phase === "drawn" && state.legal_actions.some((a) => a.kind === "reject");

    stockBtn.disabled = !canDraw;
    discardBtn.disabled = !(canTake || canReject);

    if (uiMode === "taking_discard") {
      discardBtn.classList.add("selected");
    }

    if (highlightMeta && adv && myTurn && state.phase === "pile") {
      if (adv.action.kind === "draw") {
        stockBtn.classList.add("meta-suggested");
        stockBadge.classList.remove("hidden");
      } else if (adv.action.kind === "take") {
        discardBtn.classList.add("meta-suggested");
        discardBadge.classList.remove("hidden");
      }
    }

    // Center Drawn Stage
    const placeholder = $("drawn-placeholder");
    const drawnWrap = $("drawn-card-wrap");
    const drawnActions = $("drawn-actions");
    const takeCancelWrap = $("take-cancel-wrap");
    const promptHint = $("prompt-hint");
    const drawnCaption = $("drawn-caption");

    drawnActions.classList.add("hidden");
    takeCancelWrap.classList.add("hidden");

    if (myTurn && state.phase === "drawn" && state.drawn !== EMPTY_CARD) {
      drawnCaption.textContent = "Your Drawn Card";
      placeholder.classList.add("hidden");
      drawnWrap.classList.remove("hidden");
      $("drawn-card-img").src = cardSrc(state.drawn);
      $("drawn-card-img").alt = `Drawn card ${state.drawn}`;
      drawnActions.classList.remove("hidden");

      const placeBtn = $("mode-place-btn");
      const rejectBtn = $("mode-reject-btn");
      rejectBtn.disabled = !canReject;
      placeBtn.classList.toggle("btn-active", uiMode !== "rejecting_drawn");
      rejectBtn.classList.toggle("btn-active", uiMode === "rejecting_drawn");
    } else if (myTurn && state.phase === "pile" && uiMode === "taking_discard") {
      drawnCaption.textContent = `Taking Visible ${state.top_discard}`;
      placeholder.classList.remove("hidden");
      drawnWrap.classList.add("hidden");
      promptHint.textContent = `Click any card on your board to replace it with ${state.top_discard}.`;
      takeCancelWrap.classList.remove("hidden");
    } else {
      drawnCaption.textContent = "Table Action";
      placeholder.classList.remove("hidden");
      drawnWrap.classList.add("hidden");
      if (state.stage !== "playing") {
        promptHint.textContent = state.stage === "match_over" ? "Match complete!" : "Round complete!";
      } else if (state.side === 1) {
        promptHint.textContent = `${state.opponent} is thinking…`;
      } else if (state.phase === "opening") {
        promptHint.textContent = `Click a hidden card on your board (${state.opening_step}/2 revealed).`;
      } else {
        promptHint.textContent = `Click Discard (${state.top_discard}) to take it, or Draw Stock.`;
      }
    }
  }

  function renderMetaCoach() {
    const waiting = $("advice-waiting");
    const active = $("advice-active");
    const phaseChip = $("meta-phase-chip");

    const coach = $("coach-select").value;
    const v3 = coach === "v3-meta";
    const v5 = coach.startsWith("v5-");
    const human = coaches[coach].table;
    const adv = coachAdvice();
    $("coach-description").textContent = coaches[coach].description;
    $("v3-playbook").classList.toggle("hidden", !v3);
    $("human-playbook").classList.toggle("hidden", v3);
    $("research-playbook").classList.toggle("hidden", human || v3 || v5);
    $("v4-swaps").classList.toggle("hidden", v5);
    $("v5-swaps").classList.toggle("hidden", !v5);
    $("v5-research-note").classList.toggle("hidden", coach !== "v5-meta");
    if (state.stage !== "playing" || state.side !== 0 || !adv) {
      waiting.classList.remove("hidden");
      active.classList.add("hidden");
      if (state.stage === "playing" && state.side === 1) {
        phaseChip.textContent = "Opponent Turn";
        $("advice-waiting-text").textContent = `${state.opponent} is taking its turn…`;
      } else {
        phaseChip.textContent = state.stage === "match_over" ? "Match Over" : "Round Over";
        $("advice-waiting-text").textContent = "Start the next round or a new match for live META advice.";
      }
      return;
    }

    waiting.classList.add("hidden");
    active.classList.remove("hidden");

    const h = state.hidden_left[0];
    const phase = state.phase === "opening" ? "Opening" : state.closer >= 0 ? "Final reply"
      : h === 1 ? "Closing" : h === 2 ? "Two hidden" : "Midgame";
    phaseChip.textContent = v3 ? adv.phase_label : phase;
    $("meta-section").textContent = v3 ? adv.section : human ? "At the table" : v5 ? "V5 research" : "V4 research";
    $("meta-headline").textContent = adv.headline;
    $("meta-rule-title").textContent = v3 ? adv.rule_title
      : `Face up · You ${state.visible_sums[0]} / Opponent ${state.visible_sums[1]}`;
    $("meta-explanation").textContent = adv.explanation;
    $("meta-quote").textContent = v3 ? adv.playbook_quote : adv.estimate;
    $("v3-metrics").classList.toggle("hidden", !v3);

    // Thumbnail matching the suggested move
    let thumbCard = HIDDEN;
    if (adv.action.kind === "take") thumbCard = state.top_discard;
    else if (adv.action.kind === "exchange" && state.drawn !== EMPTY_CARD) thumbCard = state.drawn;
    else if (adv.action.kind === "draw" || adv.action.kind === "reveal" || adv.action.kind === "reject") {
      thumbCard = HIDDEN;
    }
    $("meta-action-thumb").src = cardSrc(thumbCard);

    if (!v3) return;
    const m = adv.metrics;
    $("t-high-target").textContent =
      m.high_safe >= -2 ? `H = ${m.high_safe} / target ${m.target_h}` : `none / target ${m.target_h}`;
    $("t-est").textContent = `${m.my_est.toFixed(1)} / ${m.opp_est.toFixed(1)}`;
    $("t-mu").textContent = state.recycled
      ? `hid ${m.mu_hidden.toFixed(2)} · stk ${m.mu_stock.toFixed(2)}`
      : `${m.mu_hidden.toFixed(2)}`;

    let modeStr = "Standard";
    if (state.closer >= 0) modeStr = "Final Reply DP";
    else if (m.h === 1) modeStr = m.quiet >= 24 ? `Closing (quiet ${m.quiet})` : "Closing Zone";
    else if (m.h2_buffer) modeStr = "2-Hidden Buffer";
    else if (m.opp_sprint) modeStr = "Opp Sprinting";
    $("t-mode").textContent = modeStr;
  }

  function renderCounterAndLog() {
    const grid = $("rank-counter");
    grid.replaceChildren();
    $("counter-mode-note").textContent = state.recycled
      ? "Recycled! (hidden / stock)"
      : "Unseen (hidden + stock)";

    for (let i = 0; i < 15; i++) {
      const rank = i - 2;
      const cell = document.createElement("div");
      const hCount = state.hidden_counts[i];
      const sCount = state.stock_counts[i];
      const uCount = state.unseen[i];
      cell.className = "rank-cell" + (uCount === 0 ? " zero" : "");
      const rk = document.createElement("span");
      rk.className = "rk";
      rk.textContent = String(rank);
      const ct = document.createElement("span");
      ct.className = "ct";
      ct.textContent = state.recycled ? `${hCount}/${sCount}` : `${uCount}`;
      cell.append(rk, ct);
      grid.appendChild(cell);
    }

    const logEl = $("move-log");
    logEl.replaceChildren();
    for (const entry of state.log) {
      const li = document.createElement("li");
      li.textContent = entry;
      logEl.appendChild(li);
    }
  }

  function renderOverlay() {
    const overlay = $("round-overlay");
    const inspectBar = $("inspect-bar");
    const ended = state.stage !== "playing";

    if (!ended) {
      overlay.classList.add("hidden");
      inspectBar.classList.add("hidden");
      return;
    }

    if (inspectingBoards) {
      overlay.classList.add("hidden");
      inspectBar.classList.remove("hidden");
      $("inspect-text").textContent = state.last_action_text;
      $("inspect-continue-btn").textContent =
        state.stage === "round_over" ? "Start Next Round" : "Start New Match";
      return;
    }

    inspectBar.classList.add("hidden");
    overlay.classList.remove("hidden");

    const isMatchEnd = state.stage === "match_over";
    const isStall = state.stage === "stalled_round" || state.stage === "stalled_match";

    if (isStall) {
      $("overlay-eyebrow").textContent = "Stall Limit Reached";
      $("overlay-title").textContent = "Match Stalled (0 Credit)";
      $("overlay-desc").textContent = state.last_action_text;
      $("overlay-next-btn").textContent = "Play New Match";
    } else if (isMatchEnd) {
      $("overlay-eyebrow").textContent = "100-Point Match Complete";
      const [sy, so] = state.scores;
      $("overlay-title").textContent =
        sy < so ? "You Won the Match!" : sy > so ? `${state.opponent} Won the Match` : "Match Tied!";
      $("overlay-desc").textContent = `Final score after ${state.round} rounds: You ${sy} – ${so} ${state.opponent} (lower score wins).`;
      $("overlay-next-btn").textContent = "Play Again";
    } else {
      $("overlay-eyebrow").textContent = `Round ${state.round} Complete`;
      $("overlay-title").textContent =
        state.round_points[0] < state.round_points[1]
          ? "You Won the Round!"
          : state.round_points[0] > state.round_points[1]
            ? `${state.opponent} Won the Round`
            : "Round Tied";
      $("overlay-desc").textContent = state.last_action_text;
      $("overlay-next-btn").textContent = `Start Round ${state.round + 1}`;
    }

    $("ov-opp-name").textContent = state.opponent;
    $("ov-round-you").textContent = `${state.round_points[0] >= 0 ? "+" : ""}${state.round_points[0]}`;
    $("ov-round-opp").textContent = `${state.round_points[1] >= 0 ? "+" : ""}${state.round_points[1]}`;
    $("ov-total-you").textContent = `Match total: ${state.scores[0]}`;
    $("ov-total-opp").textContent = `Match total: ${state.scores[1]}`;

    const dbl = $("overlay-doubled");
    if (state.closer_doubled) {
      dbl.classList.remove("hidden");
      const who = state.last_round_closer === 0 ? "Your" : `${state.opponent}'s`;
      const raw = state.round_raw_points[state.last_round_closer];
      dbl.textContent = `DOUBLED (×2)! ${who} positive closing score (${raw}) was not strictly lowest → doubled to ${raw * 2}.`;
    } else {
      dbl.classList.add("hidden");
    }
  }

  function render() {
    if (!state) return;

    $("score-you").textContent = String(state.scores[0]);
    $("score-opp").textContent = String(state.scores[1]);
    $("opp-name-label").textContent = state.opponent;
    $("opp-board-title").textContent = state.opponent;

    $("board-est-you").textContent = `vis ${state.visible_sums[0]} · est ~${boardEstimate(0)}`;
    $("board-est-opp").textContent = `vis ${state.visible_sums[1]} · est ~${boardEstimate(1)}`;
    $("human-board-meta").textContent = `${state.hidden_left[0]} hidden · vis ${state.visible_sums[0]}`;
    $("opp-board-meta").textContent = `${state.hidden_left[1]} hidden · vis ${state.visible_sums[1]}`;

    $("round-pill").textContent = `Round ${state.round}`;
    $("turn-pill").textContent =
      state.phase === "opening" ? `Opening ${state.opening_step}/2` : `Turn ${state.turn}`;
    $("quiet-pill").textContent = `Quiet ${state.quiet}`;
    $("recycled-pill").classList.toggle("hidden", !state.recycled);
    $("closing-pill").classList.toggle("hidden", state.closer < 0 || state.stage !== "playing");
    $("status-banner").textContent = state.last_action_text;

    renderBoard($("ai-board"), state.ai_board, false);
    renderBoard($("human-board"), state.human_board, true);
    renderPiles();
    renderMetaCoach();
    renderCounterAndLog();
    renderOverlay();
  }

  // Event bindings
  $("new-game-btn").addEventListener("click", startNewGame);

  $("opponent-select").addEventListener("change", async () => {
    const opp = $("opponent-select").value;
    if (!state || state.stage !== "playing") {
      await startNewGame();
      return;
    }
    try {
      state = await apiCmd({ cmd: "set_opponent", opponent: opp });
      render();
      scheduleAiIfNeeded();
    } catch (err) {
      $("status-banner").textContent = `Could not switch opponent: ${err.message}`;
    }
  });

  $("meta-highlight-toggle").addEventListener("change", () => render());
  $("coach-select").addEventListener("change", render);

  $("stock-btn").addEventListener("click", () => {
    if (state && state.stage === "playing" && state.side === 0 && state.phase === "pile") {
      sendHumanAction("draw", -1);
    }
  });

  $("discard-btn").addEventListener("click", () => {
    if (!state || state.stage !== "playing" || state.side !== 0) return;
    if (state.phase === "pile") {
      uiMode = uiMode === "taking_discard" ? "default" : "taking_discard";
      render();
    } else if (state.phase === "drawn" && state.legal_actions.some((a) => a.kind === "reject")) {
      uiMode = "rejecting_drawn";
      render();
    }
  });

  $("cancel-take-btn").addEventListener("click", () => {
    uiMode = "default";
    render();
  });

  $("mode-place-btn").addEventListener("click", () => {
    uiMode = "default";
    render();
  });

  $("mode-reject-btn").addEventListener("click", () => {
    uiMode = "rejecting_drawn";
    render();
  });

  $("play-meta-btn").addEventListener("click", () => playSuggestion("coach_button"));

  $("overlay-next-btn").addEventListener("click", advanceRound);
  $("inspect-continue-btn").addEventListener("click", advanceRound);
  $("overlay-close-btn").addEventListener("click", () => {
    inspectingBoards = true;
    render();
  });

  // Tabs inside META Coach window
  document.querySelectorAll(".tab-btn").forEach((btn) => {
    btn.addEventListener("click", () => {
      const target = btn.dataset.tab;
      document.querySelectorAll(".tab-btn").forEach((b) => {
        const active = b === btn;
        b.classList.toggle("active", active);
        b.setAttribute("aria-selected", String(active));
      });
      document.querySelectorAll(".tab-pane").forEach((pane) => {
        pane.classList.toggle("active", pane.id === `tab-${target}`);
      });
    });
  });

  // Keyboard shortcut: 'M' plays META suggestion, 'Escape' cancels take/reject mode
  document.addEventListener("keydown", (ev) => {
    if (ev.target && (ev.target.tagName === "INPUT" || ev.target.tagName === "SELECT")) return;
    if (ev.key === "m" || ev.key === "M") {
      playSuggestion("coach_keyboard");
    } else if (ev.key === "Escape") {
      if (uiMode !== "default") {
        uiMode = "default";
        render();
      }
    }
  });

  async function loadGame() {
    busy = true;
    try {
      state = await apiCmd({ cmd: "state" });
      $("opponent-select").value = state.opponent;
      render();
      scheduleAiIfNeeded();
    } catch (err) {
      $("status-banner").textContent = `Failed to load match: ${err.message}`;
    } finally {
      busy = false;
    }
  }

  loadGame();
})();
