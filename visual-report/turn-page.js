(() => {
  "use strict";
  const $ = (id) => document.getElementById(id),
    R = window.pocketRule,
    E = window.skyjoMeta;
  function quick() {
    const x = Number($("rank").value),
      h = Number($("highest").value);
    const target = h >= 7 ? "replace your " + h : "replace a hidden card";
    $("quick-visible").textContent = R.takeVisible(x, h)
      ? "Take it → " + target + "."
      : "Pass → draw from stock.";
    $("quick-stock").textContent = R.keepStock(x)
      ? "Keep it → " + target + "."
      : "Reject it → flip a hidden card.";
    document
      .querySelectorAll(".lookup tr[data-x]")
      .forEach((r) =>
        r.classList.toggle("highlight", Number(r.dataset.x) === x),
      );
  }
  $("rank").addEventListener("change", quick);
  $("highest").addEventListener("change", quick);
  quick();
  const examples = {
    quiet: [
      "7 ? ? / 1 ? ? / ? ? ? / ? ? ?",
      "4 ? ? / 8 ? ? / ? ? ? / ? ? ?",
      2,
      "",
      0,
      0,
    ],
    clear: [
      "9 9 11 / 3 ? ? / ? ? ? / ? ? ?",
      "10 ? ? / 5 ? ? / ? ? ? / ? ? ?",
      9,
      "",
      0,
      0,
    ],
    mirror: [
      "8 8 -1 / 3 1 ? / 7 ? ? / 0 ? ?",
      "8 8 12 / 5 0 ? / 10 ? ? / 1 ? ?",
      8,
      "",
      35,
      40,
    ],
    end: [
      "2 2 1 / 1 -2 6 / -2 -2 3 / 4 -1 ?",
      "-1 0 4 / 1 0 2 / -1 1 0 / 2 -2 2",
      4,
      "",
      84,
      94,
    ],
  };
  function parseNum(s) {
    const t = s.replaceAll("−", "-");
    if (!/^-?\d+$/.test(t) || Number(t) < -2 || Number(t) > 12)
      throw Error("Use printed values from −2 to 12.");
    return Number(t);
  }
  function grid(s) {
    const cols = s.trim().split("/");
    if (cols.length !== 4)
      throw Error("Enter four columns per board, separated by /.");
    return cols.flatMap((col) => {
      const values = col.trim().split(/[\s,]+/);
      if (values.length === 1 && /^[×x]$/i.test(values[0])) return [21, 21, 21];
      if (values.length !== 3)
        throw Error(
          "Each column needs three cards, or a single × for a removed column.",
        );
      const v = values.map((t) => (t === "?" ? 20 : parseNum(t)));
      if (v[0] !== 20 && v[0] === v[1] && v[1] === v[2])
        throw Error(
          "A fully exposed triple must clear first. Enter × for that column and include its cards with the other seen cards.",
        );
      return v;
    });
  }
  function signed(x) {
    return String(x).replace("-", "−");
  }
  function location(k) {
    return (
      "column " +
      (1 + Math.floor(k / 3)) +
      ", " +
      ["top", "middle", "bottom"][k % 3]
    );
  }
  function describe(g, x, m, source) {
    const loc = location(m.slot);
    if (m.flip)
      return [
        "Reject the " + signed(x) + " and flip " + loc + ".",
        "Put the drawn card on the discard pile before turning over that hidden card.",
      ];
    const target =
      g[m.slot] === 20 ? "the hidden card" : "your " + signed(g[m.slot]);
    const c = m.slot - (m.slot % 3),
      a = g[c + (((m.slot % 3) + 1) % 3)],
      b = g[c + (((m.slot % 3) + 2) % 3)];
    let why =
      a === x && b === x
        ? "This clears the column. Its rank goes on top of the discard pile."
        : g[m.slot] === 20
          ? "Commit to the hidden slot before looking. Its old card becomes the visible discard."
          : "Your " + signed(g[m.slot]) + " becomes the visible discard.";
    if (!(a === x && b === x) && (a === x || b === x))
      why += " You form a pair.";
    return [
      (source === "stock" ? "Keep" : "Take") +
        " the " +
        signed(x) +
        " and replace " +
        target +
        " in " +
        loc +
        ".",
      why,
    ];
  }
  function render() {
    const ans = $("board-answer");
    try {
      const g = grid($("own-grid").value),
        opp = grid($("opp-grid").value);
      const top = Number($("board-top").value),
        raw = $("board-stock").value,
        x = raw === "" ? null : Number(raw);
      const os = $("own-total").value,
        rs = $("opp-total").value,
        ot = Number(os),
        rt = Number(rs);
      if (
        !os ||
        !rs ||
        ![ot, rt].every((z) => Number.isSafeInteger(z) && z < 100)
      )
        throw Error(
          "Enter both running totals before the round, each below 100.",
        );
      if (!E.countHidden(g))
        throw Error(
          "Your board has no hidden cards. You have already finished.",
        );
      const counts = [5, 10, 15, ...Array(12).fill(10)],
        buried = $("buried").value.trim();
      const otherSeen = buried ? buried.split(/[\s,]+/).map(parseNum) : [];
      for (const v of [...g, ...opp, top, ...otherSeen])
        if (v < 20 && --counts[v + 2] < 0)
          throw Error(
            "There are too many copies of " +
              signed(v) +
              ". Check both boards and the buried cards.",
          );
      if (
        counts.reduce((a, b) => a + b, 0) <=
        E.countHidden(g) + E.countHidden(opp)
      )
        throw Error("At least one stock card must remain. Check your counts.");
      if (x !== null && !counts[x + 2])
        throw Error(
          "No unseen copy of the drawn rank remains. Do not include this draw among the other seen cards.",
        );
      const res = E.advise(g, opp, counts, top, ot, rt, true);
      let title,
        why,
        which = x !== null ? res.drawType?.[x + 2] : res.source;
      if (x === null && !res.take) {
        title = "Draw from stock.";
        why =
          "Leave the visible " +
          signed(top) +
          ". Once you see the draw, select its rank above to get a target or a flip.";
      } else
        [title, why] = describe(
          g,
          x === null ? top : x,
          x === null ? res.discard : res.stock[x + 2],
          x === null ? "visible" : "stock",
        );
      if (res.source === "exact") {
        const pct = (n) => (n * 100).toFixed(2) + "%";
        const heading = res.exactWin
          ? " Exact match win share"
          : " Estimated match equity (includes continuation rounds)";
        why +=
          heading +
          " given the entered counts: " +
          (x === null
            ? "visible " +
              pct(res.discard.win) +
              ", stock " +
              pct(res.draw.win) +
              "."
            : "this stock action " + pct(res.stock[x + 2].win) + ".");
      } else {
        const offered = x === null ? top : x;
        const chosen =
          x === null ? (res.take ? res.discard : null) : res.stock[x + 2];
        if (which === "table") {
          const highest = Math.max(-3, ...g.filter((card) => card < 20));
          if (x === null) {
            const limit = highest >= 9 ? 2 : 1;
            why += " On this board the visible cutoff is " + limit + ".";
          } else {
            why += " The ordinary stock cutoff is 2.";
          }
        } else if (
          E.hasPair(g, offered) &&
          E.hasPair(opp, offered) &&
          E.countHidden(opp) > 0
        ) {
          why +=
            " Both of you hold this pair. Clearing puts another " +
            offered +
            " on top for their reply.";
        } else if (
          res.tempo === -4 &&
          chosen &&
          !chosen.flip &&
          g[chosen.slot] < 20
        ) {
          why +=
            " An exposed exchange preserves your two hidden cards in this close round.";
        } else if (E.hasPair(opp, offered) && E.countHidden(opp) > 0) {
          why +=
            " Watch the discard you leave. Another " +
            offered +
            " lets them clear a column.";
        }
        if (E.countHidden(opp) === 0)
          why +=
            " This is your final reply. Check whether tying doubles their positive score.";
        else if (
          E.countHidden(g) === 1 &&
          (x !== null || res.take) &&
          (x === null ? res.discard : res.stock[x + 2]).slot === g.indexOf(20)
        )
          why += " This move closes the round. They have one reply.";
      }
      const head = document.createElement("strong"),
        p = document.createElement("p");
      head.textContent = title;
      p.textContent = why;
      ans.replaceChildren(head, p);
    } catch (error) {
      ans.textContent = error.message;
    }
  }
  $("board-form").addEventListener("submit", (e) => {
    e.preventDefault();
    render();
  });
  function loadExample(name) {
    const ids = [
      "own-grid",
      "opp-grid",
      "board-top",
      "board-stock",
      "own-total",
      "opp-total",
    ];
    ids.forEach((id, i) => ($(id).value = examples[name][i]));
    $("buried").value = "";
    render();
  }
  document
    .querySelectorAll("[data-case]")
    .forEach((b) =>
      b.addEventListener("click", () => loadExample(b.dataset.case)),
    );
  $("board-form").addEventListener("input", () => {
    $("board-answer").textContent =
      "Board changed. Select “Find my move” to recalculate.";
  });
  loadExample("quiet");
})();
