#pragma once

#include "v4_human.hpp"
#include "v4_meta.hpp"
#include "v5_equity.hpp"

namespace skyjo::v5::wide {

// Reference policies are available independently for ablation. Search starts
// from a legal table move and spends its budget on different ways to play it.
struct Options {
    bool starter = true;
    bool wider = true;
};

inline double reply_future(int mine, int theirs) {
    return 2 * match_share(mine, theirs, false) - 1;
}

namespace detail {

// All simulated decisions use the same visible board as a real player. In
// particular, observing the sampled face of a hidden card is never allowed.
// These fast continuations don't recursively launch a second search.
inline Action play(const View& v) {
    if (v.closer < 0 && count_hidden(v.own()) == 1) return v2_gemini_fixed::decide_closing_h1(v, v.quiet);
    return v4::human_move(v);
}

struct Choices {
    std::array<Action, 6> moves{};
    int size = 0;
    void add(const View& v, Action a) {
        if (!v.legal(a)) return;
        for (int i = 0; i < size; ++i) if (moves[i] == a) return;
        if (size == static_cast<int>(moves.size())) throw std::logic_error("too many V5 candidates");
        moves[size++] = a;
    }
};

struct Estimate {
    double sum = 0;
    double squares = 0;
    void add(double x) {
        sum += x;
        squares += x * x;
    }
    double lower(int n, double penalty) const {
        double variance = std::max(0.0, squares - sum * sum / n) / (n - 1);
        return sum / n - penalty * std::sqrt(variance / n);
    }
};

// Evaluate every challenger against move zero on common sampled deals. When
// move zero is a solved close its value is constant, avoiding sampling noise.
inline Action select(const View& v, const Choices& choices, int n, double penalty,
                     bool starter, double solved = -1) {
    if (choices.size == 1 || solved >= 1.0 - 1e-12) return choices.moves[0];
    SplitMix64 rng(mix64(v4::rollout::seed(v) ^ 0x8c9ad426a61be453ULL));
    std::vector<int> scratch;
    scratch.reserve(kDeckSize);
    std::array<Estimate, 6> margins{};
    auto score = starter ? match_share : v4::rollout::score_share;
    for (int j = 0; j < n; ++j) {
        const auto deal = v4::rollout::sample(v, rng);
        auto trial = [&](int k) {
            return v4::rollout::simulate_with(v, choices.moves[k], deal, scratch, play, score);
        };
        const double base = solved >= 0 ? solved : trial(0);
        for (int k = 1; k < choices.size; ++k) margins[k].add(trial(k) - base);
    }
    int best = 0;
    double target = 0;
    for (int k = 1; k < choices.size; ++k) {
        const double gain = margins[k].lower(n, penalty);
        if (gain > target) {
            best = k;
            target = gain;
        }
    }
    return choices.moves[best];
}

// V4 generally chooses only one way to stay open. Price both drawing and
// taking for an exposed exchange, even if V3's initial preference was to close.
inline Action closing(const View& v, Options options) {
    const bool drawn = v.phase == Phase::drawn;
    const int x = drawn ? v.drawn : v.top();
    const int last = v3_meta::best_blind_slot(v.own(), x);
    const int other = count_hidden(v.opp());
    const auto pair = v3_meta::find_pair(v.own(), x, 5);
    if (v.quiet >= v3_meta::kDefaultParams.quiet_ramp_start) return v3_meta::move(v);
    if (!drawn && v.stock_size && x > 5 && !pair.has && v3_meta::highest_exposed(v.own()) <= x) {
        return {Kind::draw, -1};
    }
    Action close{drawn ? Kind::exchange : Kind::take, last};
    Action flip{Kind::reject, last};
    double solved = -1;
    if (other <= 2) {
        auto value = options.starter ? reply_future : v4::reply_detail::v4_future;
        solved = v4::close_value(v, close, value);
        if (drawn) {
            double alternate = v4::close_value(v, flip, value);
            if (alternate > solved) {
                solved = alternate;
                close = flip;
            }
        }
    }
    Choices choices;
    choices.add(v, close);
    if (solved < 0 && drawn) choices.add(v, flip);
    choices.add(v, {Kind::draw, -1});
    const auto wait = v4::wait_move(v, x);
    if (drawn || pair.has || (wait.slot >= 0 && v.own()[wait.slot] > x)) choices.add(v, wait);
    return select(v, choices, 64, 0.35, options.starter, solved);
}

// Include a blind placement, the best face-up saving and a pass. Model the
// chance of an opponent closing even if our own board is still far from done.
inline Choices alternatives(const View& v, Action base) {
    const bool drawn = v.phase == Phase::drawn;
    const int x = drawn ? v.drawn : v.top();
    const Kind keep = drawn ? Kind::exchange : Kind::take;
    const auto& g = v.own();
    Choices choices;
    choices.add(v, base);
    const auto pair = v3_meta::find_pair(g, x, 5);
    if (pair.has && x >= 0) choices.add(v, {keep, pair.slot});
    if (drawn) choices.add(v, {Kind::reject, v3_meta::best_flip_slot(g, v.hidden_counts)});
    else choices.add(v, {Kind::draw, -1});
    const Action swap = v4::wait_move(v, x);
    if (swap.slot >= 0 && g[swap.slot] >= (drawn ? x - 1 : x + 1)) choices.add(v, swap);
    if (x <= (drawn ? 4 : 2)) choices.add(v, {keep, v3_meta::best_blind_slot(g, x)});
    choices.add(v, v4::human_move(v));
    return choices;
}

}  // namespace detail

inline Action move(const View& v, Options options = {}) {
    if (v.phase == Phase::opening) return v4::opening(v);
    if (v.closer >= 0) {
        return options.starter ? v4::reply_detail::best_reply(v, reply_future).action : v4::final_reply(v);
    }
    const int h = count_hidden(v.own()), o = count_hidden(v.opp());
    if (h == 1) return detail::closing(v, options);
    if (!options.wider) return v4::move(v);
    Action base = v4::middle(v);
    if (v.quiet >= 20) return base;
    const bool late = std::min(h, o) <= 3;
    const bool drawn = v.phase == Phase::drawn;
    const int x = drawn ? v.drawn : v.top();
    if (!late && (std::min(h, o) > 5 || (!drawn && base.kind == Kind::draw && x >= 3))) return base;
    if (base.kind == Kind::draw && x > 5) return base;
    const auto choices = detail::alternatives(v, base);
    return detail::select(v, choices, late ? 48 : 24, late ? 0.8 : 1.2, options.starter);
}

}  // namespace skyjo::v5::wide
