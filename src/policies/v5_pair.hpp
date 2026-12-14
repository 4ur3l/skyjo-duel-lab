#pragma once

#include "v3_meta.hpp"

namespace skyjo::v5 {
namespace pair_detail {

// Planning estimate for a pair our discard would let them build. Allow
// roughly three stock draws per two reveals before either side can close.
// Count only stock draws: once we see their pair we can withhold that rank.
// The horizon is an estimate, the miss probability for that many draws is
// without replacement. After a recycle the stock has its own composition.
inline double hit_chance(const View& v, int rank, int horizon) {
    const int pool = count_sum(v.stock_counts);
    const int copies = v.stock_counts[rank_index(rank)];
    const int draws = std::min({v.stock_size, pool, (3 * horizon) / 2});
    double miss = 1;
    for (int n = 0; n < draws; ++n) {
        if (pool - n <= copies) return 1;
        miss *= 1.0 - static_cast<double>(copies) / (pool - n);
    }
    return 1 - miss;
}

// Estimate their best pair over a replaceable card. They pass up a stock
// draw to form the pair and use another turn to cash it in. Charge three
// points of ordinary improvement for each of those opportunities.
inline double pair_offer(const View& v, int rank, int our_hidden, int their_hidden) {
    const Grid& other = v.opp();
    if (rank < 3 || !matches_exposed(other, rank) || has_positive_pair(other, rank)) return 0;
    const double mean = v.mean_hidden();
    const double turn_cost = 3.0;
    double best = 0;
    for (int k = 0; k < kBoardSize; ++k) {
        const int old = other[k];
        if (old == kEmptySlot || old <= 2 || old == rank) continue;
        const int col = k - k % 3;
        const int a = other[col + (k + 1) % 3], b = other[col + (k + 2) % 3];
        if (a != rank && b != rank) continue;
        if (v3_meta::is_in_own_pos_pair(other, k) || has_positive_pair(v.own(), old)) continue;
        const int odd = a == rank ? b : a;
        const int horizon = std::min(our_hidden, their_hidden - (old == kHidden));
        const double chance = hit_chance(v, rank, horizon);
        const double now = (old == kHidden ? mean : old) - rank;
        const double later = 2 * rank + (odd == kHidden ? mean : odd);
        best = std::max(best, now - turn_cost + chance * (later - turn_cost));
    }
    return best;
}

}  // namespace pair_detail

// Protect against a profitable second copy, one turn before ordinary
// three-of-a-kind denial would apply. Keep the base policy's own pair
// investments, clears, blind exchanges, late search and stall escape.
inline Action pair_move(const View& v, Action base) {
    if (v.closer >= 0 || (v.phase != Phase::pile && v.phase != Phase::drawn) ||
        base.kind == Kind::draw || v.quiet >= v3_meta::kDefaultParams.quiet_ramp_start ||
        v.stock_size <= 0) return base;
    const Grid& g = v.own();
    const int h = count_hidden(g), o = count_hidden(v.opp());
    if (h < 3 || o < 3 || (h == 3 && o == 3)) return base;
    const int x = v.phase == Phase::drawn ? v.drawn : v.top();
    const bool reject = base.kind == Kind::reject;
    const int outgoing = reject ? x : g[base.slot];
    if (!is_rank(outgoing) || outgoing < 3) return base;
    const int col = base.slot - base.slot % 3;
    const int a = g[col + (base.slot + 1) % 3], b = g[col + (base.slot + 2) % 3];
    if (reject ? (is_rank(a) && a == b)
               : (a == x || b == x || v3_meta::is_in_own_pos_pair(g, base.slot))) return base;

    const double value = pair_detail::pair_offer(v, outgoing, h, o);
    if (value < 2) return base;
    // Hedge the estimated benefit: pay at most half of it, capped at four.
    // For a rejected draw, require a point saving on the exposed exchange.
    const double budget = std::min(4.0, 0.5 * value);
    int best = -1;
    for (int k = 0; k < kBoardSize; ++k) {
        const int old = g[k];
        if (!is_rank(old) || old <= 2 || old <= x || matches_exposed(v.opp(), old)) continue;
        if (!reject && outgoing - old > budget) continue;
        if (v3_meta::is_in_own_pos_pair(g, k)) continue;
        // A clear would put the incoming rank back on the discard pile.
        const int c = k - k % 3;
        if (g[c + (k + 1) % 3] == x && g[c + (k + 2) % 3] == x) continue;
        if (best < 0 || old > g[best]) best = k;
    }
    if (best < 0) return base;
    return {v.phase == Phase::pile ? Kind::take : Kind::exchange, best};
}

}  // namespace skyjo::v5
