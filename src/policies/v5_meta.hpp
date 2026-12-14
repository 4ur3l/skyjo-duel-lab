#pragma once

#include "v4_meta.hpp"
#include "v5_equity.hpp"
#include "v5_human.hpp"

namespace skyjo::v5 {

// Preserve the reference search once both players have at most three hidden.
inline Action table_move(const View& v, std::string* why = nullptr,
                         const Action* cached_v4 = nullptr) {
    Action base = cached_v4 ? *cached_v4 : v4::move(v);
    if (why) *why = "V5 follows the V4 META recommendation in this position.";
    if (count_hidden(v.own()) <= 3 && count_hidden(v.opp()) <= 3) return base;
    return table_rule(v, base, why);
}

inline double reply_future(int mine, int theirs) {
    // The closer, not the player making this final reply, starts next.
    return 2 * match_share(mine, theirs, false) - 1;
}

// One hidden card against at most two. As in V4, enumerate the closing
// card and the response. Use the same starter-aware value for waiting.
// Taking a discard and drawing may BOTH keep the last card in reserve.
inline Action closing(const View& v, std::string* why) {
    const bool drawn = v.phase == Phase::drawn;
    const int x = drawn ? v.drawn : v.top();
    const int last = v3_meta::best_blind_slot(v.own(), x);
    const Action baseline = v3_meta::move(v);
    const Action wait = v4::wait_move(v, x);
    Action close{drawn ? Kind::exchange : Kind::take, last};
    double finish = v4::close_value(v, close, reply_future);
    if (drawn) {
        const Action flip{Kind::reject, last};
        const double other = v4::close_value(v, flip, reply_future);
        if (other > finish) {
            close = flip;
            finish = other;
        }
    }
    if (finish >= 1.0 - 1e-12) {
        if (why) *why = "Close now. This gives the highest possible estimated match value.";
        return close;
    }
    const Action fallback = baseline.slot == last ? close : baseline;
    if (!v.legal(wait) ||
        (baseline.kind == Kind::draw && x > 4 && !v3_meta::find_pair(v.own(), x, 5).has)) {
        if (why) *why = "Keep the stock option or the best available finish under the V4 closing rule.";
        return fallback;
    }
    Action stay = baseline.kind == Kind::draw ? baseline : wait;
    Action other = stay.kind == Kind::draw ? wait : Action{Kind::draw, -1};
    if (drawn || !v.legal(other) || (other.kind == Kind::take && v.own()[other.slot] <= x)) {
        other = stay;
    }
    const auto result = v4::search_with(v, stay, other, 64, match_share);
    const bool switch_move = result.gain > 0.8 * result.se;
    if (switch_move) stay = other;
    const double estimate = switch_move ? result.alternative_mean : result.baseline_mean;
    const double se = switch_move ? result.alternative_se : result.baseline_se;
    if (std::abs(finish - estimate) <= 0.5 * se) {
        if (why) *why = "Closing and waiting are close in the simulations. Follow the fallback move.";
        return fallback;
    }
    if (why) *why = finish > estimate
        ? "Close now. The estimate includes their last reply and the advantage of starting the next round."
        : "Keep the option to continue. Its simulated value beats closing even after crediting the next start.";
    return finish > estimate ? close : stay;
}

inline Action move(const View& v, std::string* why = nullptr, const Action* cached_v4 = nullptr) {
    if (v.closer >= 0) {
        if (why) *why = "Compare the final scores, including possible doubles. They start if the match continues.";
        return v4::reply_detail::best_reply(v, reply_future).action;
    }
    if (v.phase != Phase::opening && count_hidden(v.own()) == 1 && count_hidden(v.opp()) <= 2 &&
        v.quiet < v3_meta::kDefaultParams.quiet_ramp_start) {
        return closing(v, why);
    }
    return table_move(v, why, cached_v4);
}

}  // namespace skyjo::v5
