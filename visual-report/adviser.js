/* Public-information evaluator. Cell indexing follows the simulator: three cells per column. */
(() => {
  "use strict";
  const hidden = 20,
    empty = 21,
    ranks = Array.from({ length: 15 }, (_, i) => i - 2);
  const clamp = (x, lo, hi) => Math.min(hi, Math.max(lo, x));
  const countHidden = (g) => g.filter((x) => x === hidden).length;
  const known = (x) => x < hidden;
  function neighbors(g, k) {
    const c = k - (k % 3);
    return [g[c + (((k % 3) + 1) % 3)], g[c + (((k % 3) + 2) % 3)]];
  }
  function hasPair(g, x) {
    return x > 0 && g.some((v, k) => v === x && neighbors(g, k).includes(x));
  }
  function anyPair(g) {
    return g.some((v, k) => known(v) && neighbors(g, k).includes(v));
  }
  function bestMove() {
    return { score: -Infinity, slot: -1, flip: false };
  }
  function offer(m, score, slot, flip = false) {
    if (score > m.score) {
      m.score = score;
      m.slot = slot;
      m.flip = flip;
    }
  }
  function roundSum(g, mu) {
    return g.reduce((s, x) => s + (x === hidden ? mu : x === empty ? 0 : x), 0);
  }
  function tactical(g, opp, counts, top) {
    const remaining = counts.reduce((s, n) => s + n, 0);
    const sum = ranks.reduce((s, x, i) => s + x * counts[i], 0),
      mu = sum / remaining;
    const h = countHidden(g),
      oh = countHidden(opp),
      reply = oh === 0;
    const own = roundSum(g, mu),
      other = roundSum(opp, mu);
    const tempo =
      !reply && h === 2 && oh >= 2 && own > 0 && own + 8 >= other ? -4 : 0;
    const feed = Array(15).fill(0);
    if (!reply)
      opp.forEach((v, k) => {
        const [a, b] = neighbors(opp, k);
        if (a === b && known(a))
          feed[a + 2] = Math.max(
            feed[a + 2],
            0.7 * ((v === hidden ? mu : v) + 2 * a - 4),
          );
      });
    const blindFeed = counts.reduce(
      (s, n, i) => s + (n * feed[i]) / remaining,
      0,
    );
    const close = (isClose, after) => {
      if (!isClose || reply) return 0;
      const margin = other - 5 - after;
      return (
        clamp(0.7 * margin, -12, 8) -
        clamp(after, 0, 12) * clamp((6 - margin) / 12, 0, 1)
      );
    };
    const discard = bestMove(),
      stock = ranks.map(bestMove);
    g.forEach((old, k) => {
      if (old === empty) return;
      const blind = old === hidden,
        closes = blind && h === 1,
        [a, b] = neighbors(g, k);
      const pair = (v) =>
        !reply && known(v) && v > 0 && (v === a || v === b)
          ? (0.27 * (2 * v + mu) * counts[v + 2]) / 10
          : 0;
      const gain = (x, fromStock) => {
        const base = blind
          ? fromStock && remaining > 1
            ? (sum - x) / (remaining - 1)
            : mu
          : old;
        const clear = a === x && b === x,
          raw = base - x + (clear ? 3 * x : 0);
        const cost = clear ? feed[x + 2] : blind ? blindFeed : feed[old + 2];
        return (
          raw +
          (blind ? tempo : 0) +
          (!clear && !closes ? pair(x) : 0) -
          pair(old) -
          cost +
          close(closes, own - raw)
        );
      };
      offer(discard, gain(top, false), k);
      ranks.forEach((x, i) => {
        if (!counts[i]) return;
        offer(stock[i], gain(x, true), k);
        if (!blind) return;
        let raw = 0,
          cost = feed[i],
          bonus = 0;
        if (a === b && known(a) && remaining > 1) {
          const p = (counts[a + 2] - Number(x === a)) / (remaining - 1);
          raw = p * 3 * a;
          cost += (feed[a + 2] - cost) * p;
        }
        if (!closes && a !== b && remaining > 1) {
          for (const v of [a, b])
            if (known(v))
              bonus +=
                (pair(v) * (counts[v + 2] - Number(x === v))) / (remaining - 1);
        }
        offer(
          stock[i],
          tempo + raw + bonus - cost + close(closes, own - raw),
          k,
          true,
        );
      });
    });
    const value = stock.reduce(
      (s, m, i) => s + (counts[i] ? (m.score * counts[i]) / remaining : 0),
      0,
    );
    return {
      take: discard.score > value + 1e-9,
      discard,
      stock,
      mu,
      h,
      oh,
      tempo,
      source: "tactical",
    };
  }
  function exact(g, opp, counts, top, ownTotal, oppTotal) {
    const hiddenSlot = g.indexOf(hidden),
      rawOpp = roundSum(opp, 0);
    let allTerminal = true;
    function value(x, k, stock) {
      let win = 0,
        rawSum = 0,
        n = 0,
        exactMove = true;
      for (const y of ranks) {
        const ways = counts[y + 2] - Number(stock && y === x);
        if (!ways) continue;
        const cells = g.slice();
        cells[hiddenSlot] = y;
        if (k !== 12) cells[k] = x;
        let raw = 0;
        for (let c = 0; c < 12; c += 3)
          if (
            cells[c] !== empty &&
            (cells[c] !== cells[c + 1] || cells[c] !== cells[c + 2])
          )
            raw += cells[c] + cells[c + 1] + cells[c + 2];
        const a = ownTotal + raw,
          b = oppTotal + rawOpp * (rawOpp > 0 && raw <= rawOpp ? 2 : 1);
        const term = a >= 100 || b >= 100;
        if (!term) {
          exactMove = false;
          allTerminal = false;
        }
        const eq = term
          ? a < b
            ? 1
            : a === b
              ? 0.5
              : 0
          : 0.5 + 0.49 * Math.tanh((b - a) / 35);
        win += ways * eq;
        rawSum += ways * raw;
        n += ways;
      }
      return {
        win: win / n,
        raw: rawSum / n,
        slot: k === 12 ? hiddenSlot : k,
        flip: k === 12,
        exact: exactMove,
      };
    }
    const better = (a, b) =>
      !b ||
      a.win > b.win + 1e-12 ||
      (Math.abs(a.win - b.win) < 1e-12 && a.raw < b.raw - 1e-12);
    function best(x, stock) {
      let m = null;
      for (let k = 0; k < (stock ? 13 : 12); k++)
        if (k === 12 || g[k] !== empty) {
          const a = value(x, k, stock);
          if (better(a, m)) m = a;
        }
      return m;
    }
    const discard = best(top, false),
      stock = ranks.map((x) => (counts[x + 2] ? best(x, true) : null));
    const n = counts.reduce((a, b) => a + b, 0);
    const draw = stock.reduce(
      (a, m, i) => ({
        win: a.win + (m ? (m.win * counts[i]) / n : 0),
        raw: a.raw + (m ? (m.raw * counts[i]) / n : 0),
        exact: a.exact && (!m || m.exact),
      }),
      { win: 0, raw: 0, exact: true },
    );
    return {
      source: "exact",
      exactWin: allTerminal,
      take: better(discard, draw),
      discard,
      stock,
      draw,
    };
  }
  function slots(g, other, wide) {
    const high = Math.max(-3, ...g.filter(known));
    let best = -1,
      blind = -1,
      flip = -1,
      highSlot = -1;
    g.forEach((v, k) => {
      const [a, b] = neighbors(g, k);
      if (
        v === high &&
        highSlot < 0 &&
        (!wide || (a !== v && b !== v && !hasPair(other, v)))
      )
        highSlot = k;
      if (v === hidden && (!wide || a !== b || a === hidden)) {
        if (blind < 0) blind = k;
        const score =
          (known(a) ? Math.max(0, a) : 0) + (known(b) ? Math.max(0, b) : 0);
        if (score > best) {
          best = score;
          flip = k;
        }
      }
    });
    return {
      high,
      highSlot,
      blind,
      flip,
      safe: blind >= 0 && (high === -3 || highSlot >= 0),
    };
  }
  function advise(g, opp, counts, top, ownTotal, oppTotal, wide = true) {
    const rawOpp = roundSum(opp, 0);
    if (
      countHidden(g) === 1 &&
      countHidden(opp) === 0 &&
      (oppTotal + rawOpp >= 100 || (rawOpp > 0 && oppTotal + 2 * rawOpp >= 100))
    )
      return exact(g, opp, counts, top, ownTotal, oppTotal);
    const res = tactical(g, opp, counts, top);
    res.drawType = ranks.map(() => "tactical");
    if (
      res.h < 3 ||
      res.oh < 3 ||
      (!wide && (anyPair(g) || anyPair(opp) || g.includes(top)))
    )
      return res;
    const s = slots(g, opp, wide);
    if (!s.safe) return res;
    const plain = (x) => !g.includes(x) && (!wide || !hasPair(opp, x));
    if (plain(top)) {
      res.take = window.pocketRule.takeVisible(top, s.high);
      res.discard = { slot: s.high >= 7 ? s.highSlot : s.blind, flip: false };
      res.source = "table";
    }
    ranks.forEach((x, i) => {
      if (!plain(x)) return;
      res.drawType[i] = "table";
      if (window.pocketRule.keepStock(x))
        res.stock[i] = {
          slot: s.high >= 7 ? s.highSlot : s.blind,
          flip: false,
        };
      else res.stock[i] = { slot: s.flip, flip: true };
    });
    return res;
  }
  window.skyjoMeta = {
    tactical,
    exact,
    advise,
    countHidden,
    roundSum,
    hasPair,
  };
})();
