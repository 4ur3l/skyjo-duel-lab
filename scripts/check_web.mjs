// Verify a compiled WASM module against native web_check --emit-jsonl fixtures
// and check malformed-input rejection across the WASM C-ABI boundary.
// Usage: build/web_check --emit-jsonl | node scripts/check_web.mjs path/to/policy.wasm

import { readFileSync } from "node:fs";
import { createInterface } from "node:readline";

if (!process.argv[2]) {
  console.error("usage: node scripts/check_web.mjs PATH_TO_WASM");
  process.exit(2);
}

const fail = () => {
  throw new Error("Unexpected strategy exception inside WASM");
};
const unavailable = () => 8;

const { instance } = await WebAssembly.instantiate(readFileSync(process.argv[2]), {
  env: { __cxa_allocate_exception: fail, __cxa_throw: fail },
  wasi_snapshot_preview1: {
    fd_close: unavailable,
    fd_seek: unavailable,
    fd_write: unavailable,
    fd_prestat_get: unavailable,
    fd_prestat_dir_name: unavailable,
    clock_time_get: () => 52,
    proc_exit: fail,
  },
});

const e = instance.exports;
if (typeof e._initialize === "function") e._initialize();

function write(ptr, ints) {
  new Int32Array(e.memory.buffer, ptr, ints.length).set(ints);
}

let rows = 0;
let checks = 0;
const phases = [0, 0, 0];

for await (const line of createInterface({ input: process.stdin })) {
  if (!line.trim()) continue;
  const r = JSON.parse(line);
  rows++;
  phases[r.phase]++;

  if (typeof e.set_recycled === "function") {
    e.set_recycled(r.recycled ? 1 : 0);
  }
  write(e.boards_ptr(), [...r.own, ...r.opp]);
  write(e.counts_ptr(), r.hidden_counts);
  if (r.recycled && typeof e.stock_counts_ptr === "function") {
    write(e.stock_counts_ptr(), r.stock_counts);
  }
  if (r.pile.length > 0) {
    write(e.discards_ptr(), r.pile);
  }
  write(e.events_ptr(r.history.length), r.history.flat());

  for (let i = 0; i < r.player_ids.length; i++) {
    const pid = r.player_ids[i];
    const actual = e.move(
      pid,
      r.phase,
      r.scores[0],
      r.scores[1],
      r.round,
      r.turn,
      r.closer,
      r.stock_size,
      r.drawn,
      r.pile.length,
      -1,
    );
    if (actual !== r.expected[i]) {
      throw new Error(
        `WASM mismatch (history) on row ${rows}, player ${pid}: got ${actual}, expected ${r.expected[i]}`,
      );
    }
    checks++;
  }

  // Manual form check with empty history, explicit quiet_hint, and turn=0 (clamping check).
  e.events_ptr(0);
  for (let i = 0; i < r.player_ids.length; i++) {
    const pid = r.player_ids[i];
    const actual = e.move(
      pid,
      r.phase,
      r.scores[0],
      r.scores[1],
      r.round,
      0,
      r.closer,
      r.stock_size,
      r.drawn,
      r.pile.length,
      r.quiet,
    );
    const expected = (r.manual ?? r.expected)[i];
    if (actual !== expected) {
      throw new Error(
        `WASM mismatch (manual) on row ${rows}, player ${pid}: got ${actual}, expected ${expected}`,
      );
    }
    checks++;
  }
}

if (!rows || phases.includes(0)) {
  throw new Error(`Incomplete phase coverage: ${phases.join("/")}`);
}

// Verify malformed-input rejection on the WASM export as well.
if (e.move(99, 1, 0, 0, 0, 1, -1, 100, -99, 1, 0) >= 0) {
  throw new Error("WASM failed to reject unknown player id");
}
if (e.move(0, 9, 0, 0, 0, 1, -1, 100, -99, 1, 0) >= 0) {
  throw new Error("WASM failed to reject invalid phase");
}

console.log(
  `${rows} public states, ${checks} WASM-to-native decisions agree. Opening/pile/drawn: ${phases.join("/")}`,
);
