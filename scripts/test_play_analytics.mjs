// Exercise analytics defaults and privacy controls offline. No browser package or PostHog account needed.
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { runInNewContext } from "node:vm";

const source = readFileSync(new URL("../play/analytics.js", import.meta.url), "utf8");
const config = { region: "eu", token: "test" };

async function setup({ project = config, navigator = {}, saved = null, blockedStorage = false, optedOut = false } = {}) {
  const controls = new Map();
  const events = [];
  const scripts = [];
  const listeners = {};
  const test = { events, scripts, now: 100, optedOut: false };
  const document = {
    getElementById(id) {
      if (!controls.has(id)) controls.set(id, {
        classList: { toggle() {}, remove() {} }, setAttribute() {},
        addEventListener(name, callback) { this[name] = callback; },
      });
      return controls.get(id);
    },
    createElement: () => ({}),
    head: { appendChild: (script) => scripts.push(script) },
    addEventListener(name, callback) { listeners[name] = callback; },
  };
  const window = {
    addEventListener() {},
    posthog: {
      init(token, options) { test.options = options; },
      has_opted_out_capturing: () => optedOut,
      opt_in_capturing() { test.optedIn = true; },
      opt_out_capturing() { test.optedOut = true; },
      capture(name, properties) { events.push({ name, properties }); },
    },
  };
  runInNewContext(source, {
    document, window, navigator, performance: { now: () => test.now },
    localStorage: { getItem() { if (blockedStorage) throw Error("blocked"); return saved; }, setItem(key, value) { saved = value; } },
    location: { reload() { test.reloaded = true; } },
    fetch: async () => ({ json: async () => project }),
    setInterval(callback) { test.flush = callback; },
  });
  await new Promise(setImmediate);
  return { test, document, control: document.getElementById, listeners, analytics: window.skyjoAnalytics };
}

for (const options of [
  { project: null }, { saved: "off" }, { saved: "unknown" }, { blockedStorage: true },
  { navigator: { globalPrivacyControl: true } },
  { saved: "replay", navigator: { globalPrivacyControl: true } },
  { saved: "analytics", navigator: { doNotTrack: "1" } },
]) {
  const { test, analytics } = await setup(options);
  assert.equal(test.scripts.length, 0);
  assert.equal(analytics.enabled(), false);
}

const { test, control, analytics, document, listeners } = await setup();
assert.equal(test.scripts.length, 1);
assert.equal(control("allow-replay").checked, false);
assert.match(control("privacy-status").textContent, /analytics only/);
assert.equal(test.scripts[0].src, "https://eu-assets.i.posthog.com/static/array.js");
analytics.accepted({ events: [["match_started", {}]] });
test.scripts[0].onload();
assert.equal(test.options.disable_session_recording, true);
assert.equal(test.options.autocapture, false);
assert.deepEqual(test.events.map(e => e.name), ["$pageview", "match_started"]);

// The user can switch coaches while the engine is accepting the previous move.
const selector = control("coach-select");
selector.value = "v4-human";
const action = { kind: "take", slot: 3 };
const state = { phase: "pile", meta_advice: { action } };
for (const [source, next] of [
  ["manual", "v4-meta"], ["coach_button", "v4-no-search"], ["coach_keyboard", "v3-meta"],
]) {
  const previous = selector.value;
  const decision = analytics.begin({ cmd: "action", ...action }, state, source);
  selector.value = next;
  selector.change();
  assert.equal(test.events.at(-1).name, "coach_selected");
  assert.equal(test.events.at(-1).properties.coach, next);
  analytics.accepted({ events: [["human_decision", { opponent: "patient" }]] }, decision);
  const move = test.events.at(-1).properties;
  assert.equal(move.coach, previous);
  assert.equal(move.opponent, "patient");
  assert.equal(move.source, source);
  assert.equal(move.matched_advice, true);
}
control("meta-highlight-toggle").change();
assert.equal(test.events.at(-1).name, "coach_highlight");
assert.equal(test.events.at(-1).properties.coach, "v3-meta");

test.now += 90_000;
test.flush();
assert.equal(test.events.at(-1).properties.seconds, 60);
document.hidden = true;
listeners.visibilitychange();
test.now += 120_000;
document.hidden = false;
listeners.visibilitychange();
test.now += 4_000;
test.flush();
assert.equal(test.events.at(-1).properties.seconds, 4);
control("privacy-decline").onclick();
assert.ok(test.optedOut && test.reloaded);

const sdkOptOut = await setup({ optedOut: true });
sdkOptOut.test.scripts[0].onload();
assert.equal(sdkOptOut.analytics.enabled(), false);
assert.equal(sdkOptOut.test.events.length, 0);
assert.ok(!sdkOptOut.test.optedIn);

const reenable = await setup({ saved: "off", optedOut: true });
reenable.control("privacy-accept").onclick();
reenable.test.scripts[0].onload();
assert.ok(reenable.test.optedIn);
assert.equal(reenable.test.options.disable_session_recording, true);

const replay = await setup({ saved: "replay" });
replay.test.scripts[0].onload();
assert.equal(replay.test.options.disable_session_recording, false);
assert.equal(replay.test.options.session_recording.maskAllInputs, true);
assert.equal(replay.test.options.session_recording.recordBody, false);

const blocked = await setup({ saved: "analytics" });
blocked.test.scripts[0].onerror();
assert.equal(blocked.analytics.enabled(), false);
console.log("Analytics defaults, privacy and active-time checks passed.");
