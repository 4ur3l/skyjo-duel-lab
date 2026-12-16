(() => {
  "use strict";

  const $ = (id) => document.getElementById(id);
  const preference = "skyjo.privacy.v1";
  const idleMs = 60_000;
  let sdk = null;
  let choice = "off";
  let unavailable = "";
  let pending = null;
  const enabled = () => !!(sdk || pending);
  let lastTick = 0;
  let lastInput = 0;
  let activeMs = 0;
  let sentMs = 0;
  let decisionStart = null;

  function capture(name, properties) {
    // A blocked or broken SDK must never turn a successful move into an error.
    if (pending && pending.length < 40) pending.push([name, properties]);
    try { sdk?.capture(name, properties); } catch { /* best effort */ }
  }

  function tick() {
    const now = performance.now();
    if (lastTick && !document.hidden) {
      activeMs += Math.max(0, Math.min(now, lastInput + idleMs) - lastTick);
    }
    lastTick = now;
  }

  function flush() {
    tick();
    const seconds = Math.floor((activeMs - sentMs) / 1000);
    if (seconds > 0) {
      capture("active_time", { seconds });
      sentMs += seconds * 1000;
    }
  }

  function measure() {
    lastInput = lastTick = performance.now();
    for (const event of ["pointerdown", "keydown", "scroll"]) {
      document.addEventListener(event, () => {
        tick();
        lastInput = lastTick;
      }, { passive: true });
    }
    document.addEventListener("visibilitychange", () => {
      if (document.hidden) {
        // Credit time up to the transition, then pause until visible again.
        activeMs += Math.max(0, Math.min(performance.now(), lastInput + idleMs) - lastTick);
        flush();
      } else {
        lastInput = lastTick = performance.now();
      }
    });
    window.addEventListener("pagehide", flush);
    setInterval(flush, 30_000);

    document.addEventListener("click", (event) => {
      const button = event.target.closest("button");
      if (!button || button.closest(".ph-no-capture")) return;
      const control = button.dataset.tab || button.id || "card";
      capture("control_clicked", { control, slot: button.dataset.slot });
    }, true);
    $("speed-select").addEventListener("change", () => capture("speed_selected", {
      delay_ms: Number($("speed-select").value),
    }));
    $("coach-select")?.addEventListener("change", () => capture("coach_selected", {
      coach: $("coach-select").value,
    }));
    $("meta-highlight-toggle").addEventListener("change", () => capture("coach_highlight", {
      coach: $("coach-select")?.value, enabled: $("meta-highlight-toggle").checked,
    }));
  }

  window.skyjoAnalytics = {
    enabled,
    capture,
    begin(payload, state, source) {
      if (!enabled() || payload.cmd !== "action") return;
      tick();
      const advice = state.meta_advice?.action;
      return {
        source, phase: state.phase, coach: $("coach-select")?.value,
        highlighted: $("meta-highlight-toggle").checked,
        matched_advice: advice && advice.kind === payload.kind && advice.slot === payload.slot,
        decision_ms: decisionStart === null ? undefined : Math.round(activeMs - decisionStart),
      };
    },
    accepted(data, decision) {
      if (!enabled()) return;
      tick();
      decisionStart = data.meta_advice ? activeMs : null;
      for (const [event, properties] of data.events || []) {
        capture(event, event === "human_decision" ? { ...properties, ...decision } : properties);
      }
    },
  };

  function show(open) {
    $("privacy").classList.toggle("hidden", !open);
    $("privacy-btn").setAttribute("aria-expanded", String(open));
    $("allow-replay").checked = choice === "replay";
    $("privacy-status").textContent = unavailable || "Current setting — " + {
      off: "no analytics", analytics: "analytics only", replay: "analytics and replay",
    }[choice];
  }

  function load({ region, token }) {
    pending = [];
    measure();
    decisionStart = activeMs;
    const script = document.createElement("script");
    script.onerror = () => {
      pending = null;
      unavailable = "Analytics could not load in this browser.";
      $("privacy-status").textContent = unavailable;
    };
    script.async = true;
    script.src = `https://${region}-assets.i.posthog.com/static/array.js`;
    script.referrerPolicy = "no-referrer";
    script.onload = () => {
      if (choice === "off") return;
      const ph = window.posthog;
      if (!ph?.init) { script.onerror(); return; }
      ph.init(token, {
        api_host: `https://${region}.i.posthog.com`,
        ui_host: `https://${region}.posthog.com`,
        persistence: "localStorage", cross_subdomain_cookie: false,
        person_profiles: "never", respect_dnt: true,
        autocapture: false, capture_heatmaps: true, capture_pageview: false, capture_pageleave: false,
        capture_exceptions: false, capture_performance: false, capture_dead_clicks: false,
        disable_surveys: true, disable_product_tours: true, disable_conversations: true,
        save_campaign_params: false, save_referrer: false, disable_capture_url_hashes: true,
        disable_session_recording: choice !== "replay", enable_recording_console_log: false,
        session_recording: {
          maskAllInputs: true, blockSelector: ".ph-no-capture",
          recordHeaders: false, recordBody: false,
          maskCapturedNetworkRequestFn: ({ name }) => ({ name: name?.split(/[?#]/)[0] }),
        },
        before_send(event) {
          const props = event.properties;
          for (const key of ["$current_url", "$initial_current_url", "$session_entry_url"]) {
            if (typeof props[key] === "string") props[key] = props[key].split(/[?#]/)[0];
          }
          delete props.$referrer;
          delete props.$initial_referrer;
          if (props.$heatmap_data) {
            props.$heatmap_data = Object.fromEntries(Object.entries(props.$heatmap_data)
              .map(([url, points]) => [url.split(/[?#]/)[0], points]));
          }
          return event;
        },
      });
      if (ph.has_opted_out_capturing()) {
        // A fresh default must never override an existing SDK opt-out.
        if (localStorage.getItem(preference) !== choice) {
          pending = null;
          choice = "off";
          return;
        }
        ph.opt_in_capturing();
      }
      sdk = ph;
      const buffered = pending;
      pending = null;
      capture("$pageview", { referral_host: document.referrer ? new URL(document.referrer).hostname : "direct" });
      for (const [name, properties] of buffered) capture(name, properties);
    };
    document.head.appendChild(script);
  }

  async function setup() {
    const config = await (await fetch("/api/analytics", { cache: "no-store" })).json();
    if (!config || !["us", "eu"].includes(config.region)) return;
    $("privacy-region").textContent = config.region === "eu" ? "the EU" : "the US";
    $("privacy-btn").classList.remove("hidden");
    $("privacy-btn").onclick = () => show($("privacy").classList.contains("hidden"));

    if (navigator.globalPrivacyControl || navigator.doNotTrack === "1" || window.doNotTrack === "1") {
      unavailable = "Analytics is off because of your browser’s privacy signal.";
    } else {
      try {
        const saved = localStorage.getItem(preference);
        // Only a first visit defaults to analytics. Replay always requires an explicit choice.
        if (saved === null || saved === "analytics") choice = "analytics";
        if (saved === "replay") choice = "replay";
      } catch {
        unavailable = "Analytics is off because browser storage is unavailable.";
      }
    }
    if (unavailable) {
      $("privacy-accept").disabled = $("privacy-decline").disabled = $("allow-replay").disabled = true;
      return;
    }

    function choose(value) {
      try {
        localStorage.setItem(preference, value);
      } catch {
        $("privacy-status").textContent = "Your browser could not save the setting.";
        if (value === "off") {
          choice = "off";
          pending = null;
          sdk?.opt_out_capturing();
          sdk = null;
        }
        return;
      }
      const previous = choice;
      choice = value;
      show(false);
      if (previous === value) return;
      if (previous === "analytics" || previous === "replay") {
        // Tear down all SDK extensions. The game resumes via its HTTP-only cookie.
        try {
          if (value === "off") sdk?.opt_out_capturing();
        } finally {
          location.reload();
        }
      } else if (value !== "off") {
        load(config);
      }
    }

    $("privacy-accept").onclick = () => choose($("allow-replay").checked ? "replay" : "analytics");
    $("privacy-decline").onclick = () => choose("off");
    window.addEventListener("storage", (event) => {
      if (event.key === preference && event.newValue !== choice) location.reload();
    });
    show(false);
    if (choice !== "off") load(config);
  }

  setup().catch(() => {}); // No configuration or browser storage means no analytics.
})();
