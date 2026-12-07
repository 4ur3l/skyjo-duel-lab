(() => {
  "use strict";
  const element = (id) => document.getElementById(id);
  const HIDDEN = 20,
    REMOVED = 21;
  const labels = ["top", "middle", "bottom"];
  const signed = (x) => String(x).replace("-", "−");
  function card(s) {
    const raw = s.trim().replaceAll("−", "-");
    if (!/^-?\d+$/.test(raw) || +raw < -2 || +raw > 12)
      throw Error("Enter a printed number from −2 through 12.");
    return +raw;
  }
  function grid(raw) {
    const groups = raw.trim().split("/");
    if (groups.length !== 4)
      throw Error("Enter four vertical columns per player, separated by /.");
    return groups.flatMap((col) => {
      if (/^[×x]$/i.test(col.trim())) return [REMOVED, REMOVED, REMOVED];
      const cells = col
        .trim()
        .split(/[\s,]+/)
        .map((t) => (t === "?" ? HIDDEN : card(t)));
      if (cells.length !== 3)
        throw Error(
          "Use three cards in each column, or × for a column already cleared.",
        );
      if (cells[0] !== HIDDEN && cells.every((n) => n === cells[0]))
        throw Error(
          "An exposed triple clears immediately. Use × for that column and count the triple in the discard pile.",
        );
      return cells;
    });
  }
  function whole(v, label) {
    if (!v.trim() || !Number.isSafeInteger(+v))
      throw Error("Enter a whole number for " + label + ".");
    return +v;
  }
  const badInput = () => {
    throw Error(
      "The strategy could not evaluate this position. Check the entered board.",
    );
  };
  const unavailable = () => 8;
  const imports = {
    env: { __cxa_allocate_exception: badInput, __cxa_throw: badInput },
    wasi_snapshot_preview1: {
      fd_close: unavailable,
      fd_seek: unavailable,
      fd_write: unavailable,
      fd_prestat_get: unavailable,
      fd_prestat_dir_name: unavailable,
      clock_time_get: () => 52,
      proc_exit: badInput,
    },
  };
  let engine;
  async function load() {
    if (!engine) {
      engine = (async () => {
        const response = await fetch("v2-policy.wasm");
        if (!response.ok)
          throw Error("The strategy module could not be loaded.");
        const { instance } = await WebAssembly.instantiate(
          await response.arrayBuffer(),
          imports,
        );
        instance.exports._initialize();
        return instance.exports;
      })().catch((err) => {
        engine = undefined;
        throw err;
      });
    }
    return engine;
  }
  function describe(action, own, incoming) {
    if (action < 0)
      throw Error("There is no legal recommendation for those entries.");
    const type = Math.floor(action / 16),
      slot = (action % 16) - 1;
    if (type === 2)
      return [
        "Draw from stock.",
        "After seeing the card, select its rank to find the best destination or flip.",
      ];
    const where =
      "column " + (Math.floor(slot / 3) + 1) + ", " + labels[slot % 3];
    if (type === 0)
      return ["Reveal " + where + ".", "This is an opening reveal."];
    if (type === 4)
      return [
        "Reject the " + signed(incoming) + " and flip " + where + ".",
        "The drawn rank goes onto the discard pile. Turn up the hidden card already in that cell.",
      ];
    const before = own[slot],
      c = slot - (slot % 3);
    const clear = [0, 1, 2].every(
      (j) => c + j === slot || own[c + j] === incoming,
    );
    return [
      (type === 1 ? "Take" : "Keep") +
        " the " +
        signed(incoming) +
        " over " +
        (before === HIDDEN ? "the hidden card" : "your " + signed(before)) +
        " in " +
        where +
        ".",
      clear
        ? "The triple clears. Its rank becomes the top discard."
        : before === HIDDEN
          ? "Choose this slot before revealing its card."
          : "The " + signed(before) + " becomes the next visible discard.",
    ];
  }
  let generation = 0;
  async function render() {
    const revision = ++generation,
      output = element("v2-answer");
    try {
      const own = grid(element("v2-own").value),
        opp = grid(element("v2-opp").value);
      const top = card(element("v2-top").value),
        raw = element("v2-stock").value;
      const x = raw === "" ? null : card(raw),
        policy = +element("v2-player").value;
      const ownTotal = whole(element("v2-own-total").value, "your score");
      const otherTotal = whole(element("v2-other-total").value, "their score");
      if (ownTotal >= 100 || otherTotal >= 100)
        throw Error(
          "Enter cumulative scores before this round, both below 100.",
        );
      if (!own.includes(HIDDEN)) throw Error("Your board has already closed.");
      const old = element("v2-pile").value.trim();
      const discards = old ? old.split(/[\s,]+/).map(card) : [];
      discards.push(top);
      const counts = [5, 10, 15, ...Array(12).fill(10)];
      for (const n of [...own, ...opp, ...discards, ...(x === null ? [] : [x])])
        if (n < 20 && --counts[n + 2] < 0)
          throw Error(
            "There are too many copies of " +
              signed(n) +
              ". Check the board and discard history.",
          );
      const holes = [...own, ...opp].filter((n) => n === HIDDEN).length;
      const stockSize = counts.reduce((a, n) => a + n, 0) - holes;
      if (stockSize < 0 || (x === null && stockSize === 0))
        throw Error(
          "Check the stock count and recycle the discards if the stock is empty.",
        );
      const extra = element("v2-history")?.value.trim();
      const events = extra ? JSON.parse(extra) : [];
      if (
        !Array.isArray(events) ||
        events.length > 100000 ||
        events.some(
          (row) =>
            !Array.isArray(row) ||
            row.length !== 9 ||
            !row.every(Number.isSafeInteger),
        )
      )
        throw Error(
          "History must be a list of nine-integer public event rows.",
        );
      const lastRound = events.length ? events[events.length - 1][1] : 0;
      const turn =
        1 + events.filter((row) => row[1] === lastRound && row[0] === 3).length;
      const e = await load();
      if (revision !== generation) return;
      const hptr = e.events_ptr(events.length);
      const write = (ptr, values) =>
        new Int32Array(e.memory.buffer, ptr, values.length).set(values);
      write(hptr, events.flat());
      write(e.boards_ptr(), [...own, ...opp]);
      write(e.counts_ptr(), counts);
      write(e.discards_ptr(), discards);
      const encoded = e.move(
        policy,
        x === null ? 1 : 2,
        ownTotal,
        otherTotal,
        lastRound,
        turn,
        opp.includes(HIDDEN) ? -1 : 1,
        stockSize,
        x === null ? -99 : x,
        discards.length,
      );
      const [heading, details] = describe(encoded, own, x === null ? top : x);
      const b = document.createElement("strong"),
        p = document.createElement("p");
      b.textContent = heading;
      p.textContent = details;
      output.replaceChildren(b, p);
      const table = element("v2-rank-rows");
      if (table) {
        const pool = counts.slice();
        pool[top + 2]++;
        if (x !== null) pool[x + 2]++;
        const cells = [];
        for (let rank = -2; rank <= 12; rank++) {
          const tr = document.createElement("tr"),
            th = document.createElement("th");
          th.scope = "row";
          th.textContent = signed(rank);
          tr.append(th);
          for (const afterDraw of [false, true]) {
            const td = document.createElement("td"),
              remaining = pool.slice(),
              stack = discards.slice();
            stack[stack.length - 1] = afterDraw ? top : rank;
            remaining[stack[stack.length - 1] + 2]--;
            if (afterDraw) remaining[rank + 2]--;
            const left = remaining.reduce((a, n) => a + n, 0) - holes;
            if (remaining.some((n) => n < 0) || left < (afterDraw ? 0 : 1)) {
              td.textContent = "No copy available";
            } else {
              write(e.counts_ptr(), remaining);
              write(e.discards_ptr(), stack);
              const move = e.move(
                policy,
                afterDraw ? 2 : 1,
                ownTotal,
                otherTotal,
                lastRound,
                turn,
                opp.includes(HIDDEN) ? -1 : 1,
                left,
                afterDraw ? rank : -99,
                stack.length,
              );
              td.textContent = describe(move, own, rank)[0];
            }
            tr.append(td);
          }
          cells.push(tr);
        }
        table.replaceChildren(...cells);
      }
    } catch (error) {
      if (revision === generation) {
        output.textContent = error.message;
        element("v2-rank-rows")?.replaceChildren();
      }
    }
  }
  const form = element("v2-form");
  if (!form) return;
  const presets = {
    ordinary: [
      "7 ? ? / 1 ? ? / ? ? ? / ? ? ?",
      "4 ? ? / 8 ? ? / ? ? ? / ? ? ?",
      2,
      "",
      0,
      0,
    ],
    shared: [
      "8 8 -1 / 3 1 ? / 7 ? ? / 0 ? ?",
      "8 8 12 / 5 0 ? / 10 ? ? / 1 ? ?",
      8,
      "",
      35,
      40,
    ],
    reply: [
      "2 2 1 / 1 -2 6 / -2 -2 3 / 4 -1 ?",
      "-1 0 4 / 1 0 2 / -1 1 0 / 2 -2 2",
      4,
      "",
      84,
      94,
    ],
  };
  document.querySelectorAll("[data-v2-case]").forEach((button) =>
    button.addEventListener("click", () => {
      const values = presets[button.dataset.v2Case];
      [
        "v2-own",
        "v2-opp",
        "v2-top",
        "v2-stock",
        "v2-own-total",
        "v2-other-total",
      ].forEach((id, i) => (element(id).value = values[i]));
      element("v2-pile").value = "";
      if (element("v2-history")) element("v2-history").value = "";
      render();
    }),
  );
  form.addEventListener("submit", (event) => {
    event.preventDefault();
    render();
  });
  form.addEventListener("input", () => {
    generation++;
    element("v2-rank-rows")?.replaceChildren();
    element("v2-answer").textContent =
      "Board changed. Select Find my move to recalculate.";
  });
  render();
})();
