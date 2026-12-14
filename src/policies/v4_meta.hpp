#pragma once

#include "v4_close.hpp"
#include "v4_middle.hpp"
#include "v4_search.hpp"

namespace skyjo::v4 {

// Price exposed exchanges that keep a hidden card in reserve.
inline Action wait_move(const View& v, int card) {
    const Grid& g = v.me_board();
    const double mean = v.mean_hidden();
    double best = -1e9;
    int slot = -1;
    for (int k = 0; k < kBoardSize; ++k) {
        if (!is_rank(g[k])) continue;
        bool clear = v3_meta::apply_exchange(g, k, card)[k] == kEmptySlot;
        int out = clear ? card : g[k];
        double gain = g[k] - card + (clear ? 3 * card : 0);
        gain -= gift(v.opp_board(), out, mean);
        if (!clear && v3_meta::is_in_own_pos_pair(g, k)) gain -= 2;
        if (gain > best) {
            best = gain;
            slot = k;
        }
    }
    return {v.phase == Phase::drawn ? Kind::exchange : Kind::take, slot};
}

inline Action closing(const View& v, int samples) {
    const bool drawn = v.phase == Phase::drawn;
    const int x = drawn ? v.drawn : v.top();
    const Grid& g = v.me_board();
    const int last = v3_meta::best_blind_slot(g, x);
    const int other = count_hidden(v.opp_board());
    const Action baseline = v3_meta::move(v);
    if (v.quiet >= v3_meta::kDefaultParams.quiet_ramp_start) return baseline;
    Action close{drawn ? Kind::exchange : Kind::take, last};
    const Action wait = wait_move(v, x);
    if (!v.legal(wait)) return baseline;
    bool high_offer = baseline.kind == Kind::draw && x > 4 && !v3_meta::find_pair(g, x, 5).has;
    Action stay = baseline.kind == Kind::draw ? baseline : wait;
    if (baseline.slot == last) close = baseline;
    if (other <= 2) {
        // Solve both ways to close against the best final response. Only
        // the branch that can keep the round alive needs to be sampled.
        double finish = close_value(v, close);
        if (drawn) {
            Action second{close.kind == Kind::reject ? Kind::exchange : Kind::reject, last};
            double alternative = close_value(v, second);
            if (alternative > finish) {
                finish = alternative;
                close = second;
            }
        }
        if (finish >= 1.0 - 1e-12) return close;
        Action fallback = baseline.slot == last ? close : baseline;
        if (!samples || high_offer) return fallback;
        auto result = search(v, stay, stay, samples);
        if (std::abs(finish - result.baseline_mean) <= 0.5 * result.baseline_se) return fallback;
        return finish > result.baseline_mean ? close : stay;
    }
    if (!samples || high_offer) return baseline;
    if (drawn && x > 5 && close.kind != Kind::reject && !v3_meta::find_pair(g, x, 5).has) {
        close = {Kind::reject, last};
    }
    auto result = search(v, stay, close, samples);
    return std::abs(result.gain) > result.se ? result.action : baseline;
}

// At two or three hidden cards, compare taking a concrete saving with
// keeping the stock option, or keeping a draw with rejecting and flipping.
inline Action late_choice(const View& v, Action base, int samples) {
    bool drawn = v.phase == Phase::drawn;
    int x = drawn ? v.drawn : v.top();
    Action other;
    if (base.kind == Kind::take) {
        other = {Kind::draw, -1};
    } else if (base.kind == Kind::exchange) {
        other = {Kind::reject, v3_meta::best_flip_slot(v.me_board(), v.hidden_counts)};
    } else {
        if (!drawn && x > 4) return base;
        other = wait_move(v, x);
        if (other.slot < 0 || v.me_board()[other.slot] < (drawn ? x : 5)) {
            other = {drawn ? Kind::exchange : Kind::take, v3_meta::best_blind_slot(v.me_board(), x)};
        }
    }
    if (!v.legal(other)) return base;
    auto result = search(v, base, other, samples);
    return result.gain > result.se ? other : base;
}

inline Action move(const View& v, int samples = 64) {
    if (v.phase == Phase::opening) return opening(v);
    if (v.closer >= 0) return final_reply(v);
    int h = count_hidden(v.me_board());
    if (h == 1) return closing(v, samples);
    Action base = middle(v);
    if (samples && h <= 3 && count_hidden(v.opp_board()) <= 3 && v.quiet < 20) {
        return late_choice(v, base, samples);
    }
    return base;
}

inline Bot bot() {
    return [](const View& v) { return move(v); };
}

}  // namespace skyjo::v4
