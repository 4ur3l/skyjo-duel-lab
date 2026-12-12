#pragma once
// Clean v3 port of Sol's V2 policy fixing all 4 verified audit bugs:
//   (a) Replace broken (0, 7) 2-point approximation in LateRound::stock_merit() with exact
//       15-rank expectation over v.stock_counts.
//   (b) Fix early_move() unconditional +30 clear priority: require incoming >= 0 and compare
//       clear merit directly against ordinary swaps.
//   (c) Fix safe-H feed protection: check high_merit >= 4 instead of printed board[high] >= 4.
//   (d) Fix take_certain_match_win(): handle double-to-100 guaranteed match wins (and positive-
//       only doubling), use v.hidden_counts, guard v.stock_size > 0, and use O(1) v.quiet.

#include "../engine.hpp"

#include <algorithm>
#include <array>

namespace skyjo {
namespace v2_sol_fixed {

struct Column {
    int old, a, b;
};

inline Column column(const Grid& board, int slot) {
    int start = slot - slot % 3;
    return {board[slot], board[start + (slot % 3 + 1) % 3],
            board[start + (slot % 3 + 2) % 3]};
}

inline int estimated(int rank) { return rank == kHidden ? 5 : rank; }

inline bool same_exposed(int a, int b) { return a == b && a < kHidden; }

inline int opponent_clear(const Grid& board, int rank) {
    if (rank < 0) return 0;
    int gain = 0;
    for (int slot = 0; slot < kBoardSize; ++slot) {
        const auto [old, a, b] = column(board, slot);
        if (a == rank && b == rank) gain = std::max(gain, estimated(old) + 2 * rank);
    }
    return gain;
}

inline int ordinary_feed(const Grid& opponent, int rank) {
    return std::max(0, opponent_clear(opponent, rank) - 5);
}

inline Action early_move(const View& v) {
    const auto& board = v.me_board();
    const auto& opponent = v.opp_board();
    bool stock = (v.phase == Phase::drawn);
    int incoming = stock ? v.drawn : v.top();
    int high = -1, blind = -1, flip = -1;
    int high_merit = -100, blind_merit = -1000, flip_merit = -100;
    for (int slot = 0; slot < kBoardSize; ++slot) {
        const auto [old, a, b] = column(board, slot);
        if (old == kEmptySlot) continue;
        if (old == kHidden) {
            bool pair = same_exposed(a, b);
            int place = pair ? -60 : 0;
            // Account for actual column-clear delta when placing incoming into this hidden slot.
            if (a == incoming && b == incoming) {
                if (incoming < 0) place = -200 + 3 * incoming;
                else if (incoming == 0) place = -120;
            }
            if (place > blind_merit) {
                blind = slot;
                blind_merit = place;
            }
            int reveal = (a < kHidden ? std::max(0, a) : 0) + (b < kHidden ? std::max(0, b) : 0);
            if (pair) reveal -= (a >= 0 ? 40 : 80);
            if (reveal > flip_merit) {
                flip = slot;
                flip_merit = reveal;
            }
        } else if (a != old && b != old) {
            int merit = old - ordinary_feed(opponent, old);
            if (merit > high_merit) {
                high = slot;
                high_merit = merit;
            }
        }
    }

    // Fixed Bug (c): check high_merit >= 4 (feed-adjusted) instead of printed board[high] >= 4!
    int ordinary = -1;
    if (incoming <= (stock ? 2 : 1)) {
        ordinary = (high >= 0 && high_merit >= 4) ? high : blind;
        if (ordinary >= 0) {
            auto [old, a, b] = column(board, ordinary);
            if (old == kHidden && incoming < 0 && a == incoming && b == incoming && high >= 0 &&
                high_merit >= 0) {
                ordinary = high;
            }
        }
    }

    // Fixed Bug (b): require incoming >= 0 for clears and remove unconditional +30 override;
    // compare clear merit, pair-building merit, and ordinary swap merit on the exact same scale.
    int target = ordinary;
    double best = -1e9;
    if (ordinary >= 0) {
        const auto [old, a, b] = column(board, ordinary);
        bool clears = (a == incoming && b == incoming);
        best = static_cast<double>(estimated(old) - incoming) +
               (clears ? 3.0 * static_cast<double>(incoming) : 0.0) -
               (old == kHidden ? 0.0 : static_cast<double>(ordinary_feed(opponent, old)));
    }
    for (int slot = 0; slot < kBoardSize; ++slot) {
        const auto [old, a, b] = column(board, slot);
        if (old == kEmptySlot || old == incoming) continue;
        if (incoming >= 0 && a == incoming && b == incoming) {
            double merit = static_cast<double>(estimated(old) + 2 * incoming -
                                               ordinary_feed(opponent, incoming));
            if (merit >= 4.0 && merit > best) {
                best = merit;
                target = slot;
            }
        } else if ((a == incoming || b == incoming) && incoming >= 0 &&
                   estimated(old) >= incoming && (old == kHidden || (a != old && b != old))) {
            double merit = static_cast<double>(estimated(old) - incoming) +
                           0.35 * static_cast<double>(2 * incoming + 5) -
                           (old == kHidden ? 0.0 : static_cast<double>(ordinary_feed(opponent, old)));
            if (merit >= 1.0 && merit > best) {
                best = merit;
                target = slot;
            }
        }
    }
    if (target >= 0) return {stock ? Kind::exchange : Kind::take, target};
    if (stock) return {Kind::reject, flip};
    if (v.stock_size > 0) return {Kind::draw, -1};
    return {Kind::take, blind >= 0 ? blind : (high >= 0 ? high : 0)};
}

struct RatedAction {
    Action action{Kind::draw, -1};
    double merit = -1e20;

    void consider(Action next, double value) {
        if (value > merit + 1e-9) {
            action = next;
            merit = value;
        }
    }
};

class LateRound {
    const View& v;
    bool forced;
    int own_hidden = 0, opp_hidden = 0;
    int own_total = 0, opp_total = 0;
    double average_feed = 0.0;
    std::array<double, kNumRanks> feed{};

    static double pair_value(Column s, int rank) {
        if (rank < 0 || rank >= kHidden || (s.a != rank && s.b != rank)) return 0.0;
        return 0.15 * static_cast<double>(2 * rank + (s.a == rank ? estimated(s.b) : estimated(s.a)));
    }

    double reveal_value() const {
        if (forced || v.closer >= 0) return 0.0;
        if (own_hidden == 2 && opp_hidden >= 2 && own_total > 0 && own_total + 8 >= opp_total) {
            return -3.0;
        }
        return 0.0;
    }

    double close_value(double after) const {
        double margin = static_cast<double>(opp_total) - 5.0 - after;
        double doubling = std::clamp((6.0 - margin) / 12.0, 0.0, 1.0);
        return std::clamp(0.7 * margin, -12.0, 8.0) - std::clamp(after, 0.0, 30.0) * doubling;
    }

    double reply_value(double after, int remaining_hidden) const {
        if (opp_total <= 0) return 0.0;
        double chance = remaining_hidden
                            ? std::clamp(0.5 + 0.5 * (static_cast<double>(opp_total) + 0.5 - after) /
                                                   static_cast<double>(6 + remaining_hidden),
                                         0.0, 1.0)
                            : static_cast<double>(after <= static_cast<double>(opp_total));
        return 0.65 * static_cast<double>(opp_total) * chance;
    }

    RatedAction best(int incoming, bool stock) const {
        RatedAction result;
        for (int slot = 0; slot < kBoardSize; ++slot) {
            const auto s = column(v.me_board(), slot);
            if (s.old == kEmptySlot || (forced && s.old != kHidden)) continue;
            bool blind = (s.old == kHidden);
            bool clears = (s.a == incoming && s.b == incoming);
            bool closes = blind && own_hidden == 1 && v.closer < 0;
            double saving = static_cast<double>(estimated(s.old) - incoming) +
                            (clears ? 3.0 * static_cast<double>(incoming) : 0.0);
            double cost = clears ? feed[rank_index(incoming)]
                                 : (blind ? average_feed : feed[rank_index(s.old)]);
            double merit = saving - cost + (blind ? reveal_value() : 0.0);
            if (v.closer >= 0) {
                merit += reply_value(static_cast<double>(own_total) - saving,
                                     own_hidden - static_cast<int>(blind));
            } else if (closes) {
                merit += close_value(static_cast<double>(own_total) - saving);
            } else {
                merit += (clears ? 0.0 : pair_value(s, incoming)) - pair_value(s, s.old);
            }
            result.consider({stock ? Kind::exchange : Kind::take, slot}, merit);
            if (!stock || !blind) continue;

            constexpr double hit = 0.0666667;
            bool natural_clear = same_exposed(s.a, s.b);
            double gain = natural_clear ? 3.0 * static_cast<double>(s.a) * hit : 0.0;
            double discarded = natural_clear
                                   ? (1.0 - hit) * feed[rank_index(incoming)] +
                                         hit * feed[rank_index(s.a)]
                                   : feed[rank_index(incoming)];
            double flip_merit = gain - discarded + reveal_value();
            if (v.closer >= 0) {
                flip_merit += reply_value(static_cast<double>(own_total) - gain, own_hidden);
            } else if (closes) {
                flip_merit += close_value(static_cast<double>(own_total) - gain);
            } else if (!natural_clear) {
                flip_merit += hit * (pair_value(s, s.a) + pair_value(s, s.b));
            }
            result.consider({Kind::reject, slot}, flip_merit);
        }
        return result;
    }

    // Fixed Bug (a): exact 15-rank stock expectation over v.stock_counts instead of (0, 7) pair!
    double stock_merit() const {
        int s_n = count_sum(v.stock_counts);
        if (s_n <= 0) return -1e20;
        double ev = 0.0;
        for (int i = 0; i < kNumRanks; ++i) {
            if (v.stock_counts[i] <= 0) continue;
            ev += (static_cast<double>(v.stock_counts[i]) / static_cast<double>(s_n)) *
                  best(i - 2, true).merit;
        }
        return ev;
    }

public:
    LateRound(const View& view, bool force) : v(view), forced(force) {
        for (int slot = 0; slot < kBoardSize; ++slot) {
            int old = v.me_board()[slot];
            int theirs = v.opp_board()[slot];
            own_hidden += (old == kHidden);
            opp_hidden += (theirs == kHidden);
            if (old != kEmptySlot) own_total += estimated(old);
            if (theirs != kEmptySlot) opp_total += estimated(theirs);
        }
        if (v.closer >= 0) return;
        for (int i = 0; i < kNumRanks; ++i) {
            feed[i] = 0.70 * static_cast<double>(std::max(0, opponent_clear(v.opp_board(), i - 2) - 4));
            average_feed += feed[i] * (i == 0 ? 0.033333 : (i == 2 ? 0.10 : 0.0666667));
        }
    }

    Action move() const {
        if (v.phase == Phase::drawn) return best(v.drawn, true).action;
        auto take = best(v.top(), false);
        if (v.stock_size <= 0) return take.action;
        return (take.merit > stock_merit() + 2.0) ? take.action : Action{Kind::draw, -1};
    }
};

inline int finished_score(Grid board, int blind, int rank, Action action, int incoming) {
    board[blind] = rank;
    if (action.kind != Kind::reject) board[action.slot] = incoming;
    int points = 0;
    for (int start = 0; start < kBoardSize; start += 3) {
        int a = board[start], b = board[start + 1], c = board[start + 2];
        if (a != kEmptySlot && !(a == b && b == c)) points += a + b + c;
    }
    return points;
}

// Fixed Bug (d): handle double-to-100 guaranteed match wins (and positive-only doubling),
// iterate over v.hidden_counts instead of merged v.unseen.
inline Action take_certain_match_win(const View& v, Action fallback) {
    if (v.closer < 0 || count_hidden(v.me_board()) != 1) return fallback;
    int rival = 0;
    for (int rank : v.opp_board()) {
        if (rank != kEmptySlot) rival += rank;
    }
    int max_their_pts = (rival > 0) ? 2 * rival : rival;
    int my_m = v.me_score();
    int opp_m = v.opp_score();
    // Quick bail only if neither player can possibly reach 100 even with doubling.
    if (opp_m + max_their_pts < kMatchTarget && my_m + 144 < kMatchTarget) return fallback;

    int blind = -1;
    for (int k = 0; k < kBoardSize; ++k) {
        if (v.me_board()[k] == kHidden) {
            blind = k;
            break;
        }
    }
    bool stock = (v.phase == Phase::drawn);
    int incoming = stock ? v.drawn : v.top();
    RatedAction best;
    auto check = [&](Action action) {
        double score = 0.0;
        bool any = false;
        for (int i = 0; i < kNumRanks; ++i) {
            if (v.hidden_counts[i] <= 0) continue;
            any = true;
            int own = finished_score(v.me_board(), blind, i - 2, action, incoming);
            int their_pts = (rival > 0 && own <= rival) ? 2 * rival : rival;
            int my_tot = my_m + own;
            int their_tot = opp_m + their_pts;
            if ((my_tot < kMatchTarget && their_tot < kMatchTarget) || my_tot >= their_tot) {
                return;
            }
            score += static_cast<double>(v.hidden_counts[i]) * static_cast<double>(own);
        }
        if (any) best.consider(action, -score);
    };
    for (int slot = 0; slot < kBoardSize; ++slot) {
        if (v.me_board()[slot] != kEmptySlot) {
            check({stock ? Kind::exchange : Kind::take, slot});
        }
    }
    if (stock) check({Kind::reject, blind});
    return best.merit > -1e20 ? best.action : fallback;
}

inline Action move(const View& v) {
    if (v.phase == Phase::opening) {
        for (int first = 0; first < kBoardSize; ++first) {
            if (v.me_board()[first] == kHidden) return {Kind::reveal, first};
        }
        throw std::invalid_argument("v2_sol_fixed::move: no hidden slot during opening");
    }
    bool force = (v.closer < 0 && v.quiet >= 24);
    Action act{};
    if (v.closer < 0 && !force && count_hidden(v.me_board()) >= 3 &&
        count_hidden(v.opp_board()) >= 3) {
        act = early_move(v);
    } else {
        act = take_certain_match_win(v, LateRound(v, force).move());
    }
    if (!v.legal(act)) {
        auto legal = v.actions();
        if (legal.empty()) throw std::invalid_argument("v2_sol_fixed::move: no legal actions");
        return legal.front();
    }
    return act;
}

inline Bot bot() {
    return [](const View& v) { return move(v); };
}

}  // namespace v2_sol_fixed
}  // namespace skyjo
