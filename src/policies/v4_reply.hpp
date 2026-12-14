#pragma once

// Final reply after the other player closes. A column like [12, 12, ?]
// can score 0 or 22..35, a gap that matters at the doubling and match cutoffs.
#include "v3_meta.hpp"

#include <array>
#include <cstdint>
#include <type_traits>

namespace skyjo::v4 {
namespace reply_detail {

constexpr int kMinPoints = kMinRank * kBoardSize;
constexpr int kRange = kMaxRank - kMinRank;
constexpr int kScores = kRange * kBoardSize + 1;

// A subset count fits in 64 bits (150 choose 12). Assigning those cards to
// labeled slots can take 87 bits (150 permute 12). Keep counts integral until
// the expectation, so even the rarest possible miss rules out a certain win.
// The closing search frequently prices a reply with just one or two cards.
// Specializing the same recurrence keeps these tables small.
template<int Limit>
struct Scores {
    using Ways = std::conditional_t<(Limit <= 2), int, __int128_t>;
    std::array<Ways, kScores> weight{};
    int first = 0;
    int last = 0;

    void move(int from, int to, Ways mass) {
        weight[from] -= mass;
        weight[to] += mass;
        first = std::min(first, to);
        last = std::max(last, to);
    }
};

template<int Limit>
class RevealCounts {
    using Distribution = Scores<Limit>;
    using Ways = typename Distribution::Ways;
    Counts remaining;
    // Row h counts h-card subsets by sum, offsetting each rank by -kMinRank.
    // Remove a physical card by undoing the add recurrence in ascending order.
    std::array<std::array<uint64_t, kRange * Limit + 1>, Limit + 1> sums{};

    // First count all unadjusted sums. For each possible three-of-a-kind,
    // move the mass of its matching deals from score S to S - 3 * rank.
    // Those deals already include all later clear corrections recursively,
    // handling simultaneous clears and competing copies of the same rank.
    void fill(const Grid& board, int first_col, int hidden, int exposed, Distribution& scores) {
        int orders = 1;
        for (int n = 2; n <= hidden; ++n) orders *= n;
        scores.first = exposed + hidden * kMinRank - kMinPoints;
        scores.last = scores.first + hidden * kRange;
        for (int i = scores.first; i <= scores.last; ++i) {
            scores.weight[i] = static_cast<Ways>(sums[hidden][i - scores.first]) * orders;
        }
        if (hidden == 0) return;
        for (int col = first_col; col < kBoardSize; col += 3) {
            if (board[col] == kEmptySlot) continue;
            int slots = 0;
            int lo = kMinRank;
            int hi = kMaxRank;
            for (int k = col; k < col + 3; ++k) {
                if (board[k] == kHidden) {
                    ++slots;
                } else {
                    lo = std::max(lo, board[k]);
                    hi = std::min(hi, board[k]);
                }
            }
            if (!slots) continue;  // Any immediate clear is already applied.
            for (int rank = lo; rank <= hi; ++rank) {
                int available = remaining[rank_index(rank)];
                if (rank == 0 || available < slots) continue;
                int assigned = 1;
                for (int j = 0; j < slots; ++j) assigned *= available - j;
                int rest = hidden - slots;
                int fixed = exposed + slots * rank;
                if (rest == 0) {
                    scores.move(fixed - kMinPoints, fixed - 3 * rank - kMinPoints, assigned);
                    continue;
                }
                for (int j = 0; j < slots; ++j) remove(rank, rest);
                Distribution matched{};
                fill(board, col + 3, rest, fixed, matched);
                for (int j = 0; j < slots; ++j) add(rank, rest);
                for (int i = matched.first; i <= matched.last; ++i) {
                    if (matched.weight[i]) scores.move(i, i - 3 * rank, matched.weight[i] * assigned);
                }
            }
        }
    }

public:
    RevealCounts(const Counts& counts, int hidden) : remaining{} {
        sums[0][0] = 1;
        for (int rank = kMinRank; rank <= kMaxRank; ++rank) {
            for (int j = 0; j < counts[rank_index(rank)]; ++j) add(rank, hidden);
        }
    }

    void add(int rank, int hidden) {
        int i = rank_index(rank);
        ++remaining[i];
        for (int h = hidden; h >= 1; --h) {
            for (int s = 0; s <= (h - 1) * kRange; ++s) sums[h][s + i] += sums[h - 1][s];
        }
    }

    void remove(int rank, int hidden) {
        int i = rank_index(rank);
        --remaining[i];
        for (int h = 1; h <= hidden; ++h) {
            for (int s = 0; s <= (h - 1) * kRange; ++s) sums[h][s + i] -= sums[h - 1][s];
        }
    }

    Distribution distribution(const Grid& board) {
        Distribution scores{};
        fill(board, 0, count_hidden(board), v3_meta::exposed_sum(board), scores);
        return scores;
    }
};

struct Choice {
    Action action;
    double equity = -2.0;
    bool certain_win = false;
};

// The responder does not start the next round. A continuation is valued
// from that player's perspective on the same [-1, 1] scale as a match.
using Future = double (*)(int, int);

inline double v4_future(int mine, int theirs) {
    return v3_meta::match_equity_from_totals(mine, theirs, v3_meta::kDefaultParams) / 1000.0;
}

struct Payoffs {
    std::array<double, kScores> value{};
    std::array<bool, kScores> win{};

    explicit Payoffs(const View& v, Future future = v4_future) {
        int closer = v3_meta::exposed_sum(v.opp_board());
        for (int i = 0; i < kScores; ++i) {
            int points = i + kMinPoints;
            int mine = v.me_score() + points;
            int theirs = v.opp_score() + (closer > 0 && closer >= points ? 2 * closer : closer);
            if (std::max(mine, theirs) >= kMatchTarget) {
                win[i] = mine < theirs;
                value[i] = (mine < theirs) - (mine > theirs);
            } else {
                value[i] = future(mine, theirs);
            }
        }
    }

    template<int Limit>
    Choice best_for_card(const Grid& g, int card, bool drawn, RevealCounts<Limit>& counts) const {
        Choice best{};
        auto consider = [&](Action action, const Grid& after) {
            auto scores = counts.distribution(after);
            double sum = 0.0;
            double mass = 0.0;
            bool certain = true;
            for (int i = scores.first; i <= scores.last; ++i) {
                if (!scores.weight[i]) continue;
                double weight = static_cast<double>(scores.weight[i]);
                sum += weight * value[i];
                mass += weight;
                if (!win[i]) certain = false;
            }
            if (mass > 0 && (certain || sum / mass > best.equity)) {
                best = {action, sum / mass, certain};
            }
        };

        int flip = -1;
        int exposed_slot = -1;
        int largest_drop = 0;
        Kind swap = drawn ? Kind::exchange : Kind::take;
        for (int k = 0; k < kBoardSize; ++k) {
            if (g[k] == kEmptySlot) continue;
            if (g[k] == kHidden && flip < 0) flip = k;
            // Identical targets in a column are interchangeable on the last turn.
            int col = k - k % 3;
            if ((k > col && g[col] == g[k]) || (k > col + 1 && g[col + 1] == g[k])) continue;
            // All swaps in fully revealed columns leave the same random part.
            // A lower fixed total is at least as good for every possible reveal.
            int a = g[col + (k + 1) % 3], b = g[col + (k + 2) % 3];
            if (g[k] != kHidden && a != kHidden && b != kHidden) {
                int drop = g[k] - card + (a == card && b == card ? 3 * card : 0);
                if (exposed_slot < 0 || drop > largest_drop) {
                    largest_drop = drop;
                    exposed_slot = k;
                }
                continue;
            }
            consider({swap, k}, v3_meta::apply_exchange(g, k, card));
            if (best.certain_win) return best;
        }
        if (exposed_slot >= 0 && (!drawn || flip < 0 || largest_drop > 0)) {
            consider({swap, exposed_slot}, v3_meta::apply_exchange(g, exposed_slot, card));
        }
        // Rejecting leaves the same board for the mandatory final reveal,
        // regardless of which hidden card is flipped first.
        if (drawn && flip >= 0) consider({Kind::reject, flip}, g);
        return best;
    }
};

template<int Limit>
inline Choice choose(const View& v, int hidden, Future future = v4_future) {
    const Grid& g = v.me_board();
    RevealCounts<Limit> counts(v.hidden_counts, hidden);
    Payoffs payoffs(v, future);
    if (v.phase == Phase::drawn) return payoffs.best_for_card(g, v.drawn, true, counts);
    auto take = payoffs.best_for_card(g, v.top(), false, counts);
    int stock_pool = count_sum(v.stock_counts);
    if (take.certain_win || v.stock_size <= 0 || stock_pool == 0) return take;

    double draw_sum = 0.0;
    bool draw_wins = true;
    for (int rank = kMinRank; rank <= kMaxRank; ++rank) {
        int copies = v.stock_counts[rank_index(rank)];
        if (!copies) continue;
        // Before a recycle, stock and covered cards draw from a shared pool.
        if (!v.recycled) counts.remove(rank, hidden);
        auto draw = payoffs.best_for_card(g, rank, true, counts);
        draw_sum += copies * draw.equity;
        draw_wins = draw_wins && draw.certain_win;
        if (!v.recycled) counts.add(rank, hidden);
    }
    if (take.equity > draw_sum / stock_pool + 1e-12) return take;
    return {{Kind::draw, -1}, draw_sum / stock_pool, draw_wins};
}

// Value from the replying player's seat, -1 for a loss through +1 for a win.
// Also used when the closer wants to price the other player's best response.
inline Choice best_reply(const View& v, Future future = v4_future) {
    int hidden = count_hidden(v.me_board());
    return hidden <= 2 ? choose<2>(v, hidden, future) : choose<kBoardSize>(v, hidden, future);
}

}  // namespace reply_detail

inline Action final_reply(const View& v) {
    if (count_hidden(v.me_board()) <= 2) {
        return v3_meta::decide_final_reply(v, v3_meta::kDefaultParams);
    }
    return reply_detail::best_reply(v).action;
}

}  // namespace skyjo::v4
