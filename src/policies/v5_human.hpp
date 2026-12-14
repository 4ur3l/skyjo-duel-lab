#pragma once

#include "v4_human.hpp"

namespace skyjo::v5 {

// The opening reveals seed separate columns. Extend that idea to the first
// few turns, giving future draws more ranks they can turn into live pairs.
inline Action table_rule(const View& v, Action base, std::string* why = nullptr) {
    if (v.closer >= 0 || v.quiet >= 30 ||
        (v.phase != Phase::drawn && v.phase != Phase::pile)) return base;
    const auto& g = v.own();
    const int remaining = std::min(count_hidden(g), count_hidden(v.opp()));
    if (remaining < 3) return base;

    if (base.kind == Kind::reject) {
        for (int col = 0; col < kBoardSize; col += 3) {
            if (g[col] != kHidden || g[col + 1] != kHidden || g[col + 2] != kHidden) continue;
            if (why && col != base.slot) {
                *why = "Discard the draw and flip in an untouched column. A new rank there has two places to build a pair.";
            }
            return {Kind::reject, col};
        }
        return base;
    }
    if (base.kind != Kind::exchange && base.kind != Kind::take) return base;

    const int x = v.phase == Phase::drawn ? v.drawn : v.top();
    const int col = base.slot - base.slot % 3;
    const int a = g[col + (base.slot + 1) % 3], b = g[col + (base.slot + 2) % 3];
    if (a == x || b == x) return base;  // Preserve pair builds and clears.
    if (base.kind == Kind::take && x == 2 && v.stock_size > 0 &&
        !has_positive_pair(v.opp(), x)) {
        if (why) *why = "Pass on the visible 2. With three or more hidden on both boards, draw for a lower card or a match.";
        return {Kind::draw, -1};
    }
    if (x <= 1 && remaining >= 8 && is_rank(g[base.slot]) && g[base.slot] >= 4) {
        const int k = v2_gemini_fixed::best_blind_slot(g, x);
        if (!v4::human_detail::clears(g, k, x)) {
            if (why) *why = "Both boards have at least eight hidden cards. Put this low card in a hidden spot and keep the high card available for a pair.";
            return {base.kind, k};
        }
    }
    return base;
}

inline Action human_move(const View& v, std::string* why = nullptr) {
    const auto base = v4::human_move(v, why);
    return table_rule(v, base, why);
}

}  // namespace skyjo::v5
