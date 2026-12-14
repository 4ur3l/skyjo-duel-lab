#pragma once

#include "v3_meta.hpp"

namespace skyjo::v4 {

// Count first visits to slots, including blind swaps. A final reply is compulsory,
// so it tells us little about the other player's preferred pace.
struct Opponent {
    int turns = 0;
    int reveals = 0;
    int previous_closer = -1;

    bool fast() const { return turns >= 10 && 4 * reveals >= 3 * turns; }
    bool patient() const { return turns >= 10 && 2 * reveals < turns; }
};

inline Opponent observe(const View& v) {
    Opponent style;
    std::array<bool, kBoardSize> seen{};
    bool closed = false;
    for (const auto& e : v.history) {
        if (e.type == EventType::deal) {
            seen.fill(false);
            closed = false;
        } else if (e.type == EventType::closing) {
            closed = true;
            style.previous_closer = e.actor;
        } else if (!closed && e.actor == 1 - v.me && is_rank(e.rank) &&
                   e.slot >= 0 && e.slot < kBoardSize) {
            if (e.type == EventType::move) {
                ++style.turns;
                if (!seen[e.slot]) ++style.reveals;
            }
            if (e.type == EventType::opening || e.type == EventType::move) seen[e.slot] = true;
        }
    }
    return style;
}

inline Action opening(const View& v) {
    const Grid& g = v.me_board();
    if (count_hidden(g) < kBoardSize - 1) throw std::invalid_argument("invalid opening board");
    for (int k = 0; k < kBoardSize; ++k) {
        if (!is_rank(g[k])) continue;
        // The previous closer starts. In round one only the first reveals
        // are public when choosing the second one.
        bool likely_first = v.round == 0 ? g[k] >= v3_meta::exposed_sum(v.opp_board())
                                         : observe(v).previous_closer == v.me;
        bool try_clear = likely_first && g[k] >= 8 && g[k] == v.top();
        int column = k - k % 3;
        int target = try_clear ? column + (k % 3 + 1) % 3 : (column == 0 ? 3 : 0);
        return {Kind::reveal, target};
    }
    return {Kind::reveal, 0};
}

// Value of the actual top discard after the move. Completing a column
// covers the displaced card with the three cleared cards.
inline double gift(const Grid& other, int rank, double mean) {
    auto pair = v3_meta::find_pair(other, rank, mean);
    double clear = pair.has ? std::max(0.0, pair.clear_gain - 4.0) : 0.0;
    return std::max(clear, v3_meta::low_card_feed_cost(other, rank, mean, 0.5));
}

inline double blind_gift(const View& v, double mean) {
    double cost = 0;
    for (int i = 0; i < kNumRanks; ++i) {
        cost += v.hidden_counts[i] * gift(v.opp_board(), i - 2, mean);
    }
    return cost / std::max(1, count_sum(v.hidden_counts));
}

// Roughly how many useful draws do we still have? This is a planning
// estimate. A stock draw and a card offered by the opponent are different
// opportunities, and a fast opponent leaves fewer of either.
inline double clear_chance(const View& v, int rank, int turns, const Opponent& style) {
    double density = static_cast<double>(v.stock_counts[rank_index(rank)]) /
                     std::max(1, count_sum(v.stock_counts));
    double chances = turns * (style.fast() ? 1.2 : style.patient() ? 2.2 : 1.8);
    return 1.0 - std::pow(1.0 - density, chances);
}

inline double useful_stock(const View& v, double mean) {
    int hits = 0;
    for (int i = 0; i < kNumRanks; ++i) {
        int rank = i - 2;
        auto pair = v3_meta::find_pair(v.me_board(), rank, mean);
        if (rank <= 1 || (pair.has && pair.clear_gain - gift(v.opp_board(), rank, mean) >= 8)) {
            hits += v.stock_counts[i];
        }
    }
    return static_cast<double>(hits) / std::max(1, count_sum(v.stock_counts));
}

inline Action middle(const View& v) {
    const Grid& g = v.me_board();
    const Grid& opp = v.opp_board();
    const Action base = v3_meta::move(v);
    if (v.quiet >= v3_meta::kDefaultParams.quiet_hard_limit) return base;
    const bool drawn = v.phase == Phase::drawn;
    const int x = drawn ? v.drawn : v.top();
    const Kind swap = drawn ? Kind::exchange : Kind::take;
    const int h = count_hidden(g);
    const int o = count_hidden(opp);
    const double mean = v.mean_hidden();
    const auto pair = v3_meta::find_pair(g, x, mean);
    const bool placing = base.kind == swap;
    // A larger positive clear already passed V3's shared-pair check.
    if (x >= 3 && pair.has && placing && base.slot == pair.slot) return base;
    const auto style = observe(v);
    const int horizon = std::min(h, o);
    const double mine = expected_board_sum(g, mean);
    const double theirs = expected_board_sum(opp, mean);
    const bool urgent = h == 2 && o <= 2 &&
                        (v.me_score() + mine >= kMatchTarget - 5 ||
                         v.opp_score() + theirs >= kMatchTarget - 5);
    const bool short_round = (o <= 2 && theirs <= mine + 6) || (style.fast() && o <= 3);

    // Price an expiring pair against cashing in one of its cards now.
    // A completed column covers its displaced card, so compare that option
    // separately from the swaps which release the displaced rank.
    int high = -1;
    double saving = -1e9;
    for (int k = 0; k < kBoardSize; ++k) {
        int old = g[k];
        if (!is_rank(old) || old <= x || old <= 2 || has_positive_pair(opp, old)) continue;
        if (pair.has && pair.slot == k) continue;
        double gain = old - x;
        if (v3_meta::is_in_own_pos_pair(g, k) && v.unseen[rank_index(old)] > 0) {
            if (!short_round && !urgent && v.unseen[rank_index(old)] > 2) continue;
            int col = k - k % 3;
            int a = g[col + (k + 1) % 3];
            int odd = a == old ? g[col + (k + 2) % 3] : a;
            double clear = 2 * old + (odd == kHidden ? mean : odd);
            gain -= clear * clear_chance(v, old, horizon, style);
        }
        if (gain > saving) {
            saving = gain;
            high = k;
        }
    }

    if (pair.has && x <= 2) {
        double clear = pair.clear_gain - gift(opp, x, mean);
        if (clear >= 4 && clear >= saving) return {swap, pair.slot};
        if (placing && base.slot == pair.slot && high >= 0 && saving > clear) {
            return {swap, high};
        }
    }

    if (placing && x >= 3 && !pair.has) {
        int col = base.slot - base.slot % 3;
        if (g[col] == x || g[col + 1] == x || g[col + 2] == x) {
            const auto built = v3_meta::find_pair(v3_meta::apply_exchange(g, base.slot, x), x, mean);
            const double gain = (g[base.slot] == kHidden ? mean : g[base.slot]) - x;
            double future = built.clear_gain * clear_chance(v, x, horizon, style);
            if (has_positive_pair(opp, x)) future = 0;
            if (high >= 0 && saving > gain + future + 1) return {swap, high};
            if (style.fast() && gain + future < 0 && !has_positive_pair(opp, x)) {
                if (!drawn && v.stock_size > 0) return {Kind::draw, -1};
                if (drawn) return {Kind::reject, v3_meta::best_flip_slot(g, v.hidden_counts)};
            }
        }
    }

    if (high >= 0 && v3_meta::is_in_own_pos_pair(g, high) && x <= 3) {
        double alternative = placing && is_rank(g[base.slot]) ? g[base.slot] - x : mean - x;
        if (saving > std::max(3.0, alternative)) return {swap, high};
    }

    // With one reply left before a possible match loss, bank a concrete
    // improvement or shed uncertainty if two unknowns could put us over 100.
    if (urgent && high >= 0 && x <= 4 && saving >= 4 && !pair.has) {
        if (v.me_score() + mine >= kMatchTarget && saving >= mean - x) return {swap, high};
        if (v.opp_score() + theirs >= kMatchTarget && v.me_score() + mine < kMatchTarget &&
            x <= 2 && g[high] < mean) {
            return {swap, v3_meta::best_blind_slot(g, x)};
        }
    }

    if (!drawn && (x == 2 || x == 3) && !pair.has && high >= 0 && v.stock_size > 0 &&
        (!placing || base.slot == high) && !urgent && !short_round) {
        double hits = useful_stock(v, mean);
        if (hits >= 0.36 && h >= 3) return {Kind::draw, -1};
        if (hits <= 0.24 && saving >= 6) return {Kind::take, high};
    }
    if (placing && x <= 2 && !pair.has) {
        // A 2 can be a poor investment when there is still time to turn up
        // a pair or a cheaper card. Preserve concrete late-game savings.
        int target = g[base.slot];
        if (drawn && x == 2 && h > 2 && !short_round && (target == kHidden || target < 9) &&
            !has_positive_pair(opp, x)) {
            return {Kind::reject, v3_meta::best_flip_slot(g, v.hidden_counts)};
        }
        if (target == kHidden || (target < 5 && !v3_meta::is_in_own_pos_pair(g, base.slot))) {
            double risk = blind_gift(v, mean);
            if (high >= 0 && risk >= 1.5 && saving >= mean - x - risk) return {swap, high};
            return {swap, v3_meta::best_blind_slot(g, x)};
        }
    }
    return base;
}

}  // namespace skyjo::v4
