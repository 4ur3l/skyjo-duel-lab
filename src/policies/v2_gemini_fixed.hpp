#pragma once
// Clean v3 port of Gemini's V2 policy ("Patient Pair-Vault") fixing all 4 verified audit bugs:
//   (a) Final-reply units & scale mismatch (exact 15-rank stock EV over v.stock_counts on
//       match-end final replies; Priority 1 guaranteed match-win guard on both Phase::pile and
//       Phase::drawn; exact h==1 evaluation over v.hidden_counts & consistent 0.01 tie-break).
//   (b) Tactic 2 vault keeper bug: check old <= 2 (displaced card) instead of third <= 2.
//   (c) find_deny_bury_slot(): exclude a == x && b == x self-clears (which place x back on top).
//   (d) Safe-H feed-protection bypass: drop allow_feed=true fallback when a hidden slot exists.
//   (e) O(1) v.quiet instead of O(T^2) history scan, and full v.stock_size == 0 safety.

#include "../engine.hpp"

#include <algorithm>
#include <cmath>

namespace skyjo {
namespace v2_gemini_fixed {

constexpr double kHiddenEst = 5.0;

inline int exposed_sum(const Grid& g) {
    int s = 0;
    for (int x : g) {
        if (x < kHidden) s += x;
    }
    return s;
}

inline double est_total(const Grid& g) {
    double s = 0.0;
    for (int x : g) {
        if (x == kEmptySlot) continue;
        s += (x == kHidden) ? kHiddenEst : static_cast<double>(x);
    }
    return s;
}

inline int highest_exposed(const Grid& g) {
    int hi = kMinRank - 1;
    for (int x : g) {
        if (x < kHidden && x > hi) hi = x;
    }
    return hi;
}

struct PairInfo {
    bool has = false;
    int slot = -1;
    double clear_gain = 0.0;
    double odd_est = 0.0;
};

inline PairInfo find_pair(const Grid& g, int rank) {
    PairInfo best;
    for (int c = 0; c < kBoardSize; c += 3) {
        int a = g[c], b = g[c + 1], d = g[c + 2];
        if (a == kEmptySlot) continue;
        if ((a == rank) + (b == rank) + (d == rank) == 2) {
            int odd_slot = (a != rank) ? c : (b != rank ? c + 1 : c + 2);
            int odd_val = g[odd_slot];
            double oe = (odd_val == kHidden) ? kHiddenEst : static_cast<double>(odd_val);
            double gain = 2.0 * static_cast<double>(rank) + oe;
            if (!best.has || gain > best.clear_gain) {
                best = {true, odd_slot, gain, oe};
            }
        }
    }
    return best;
}

inline bool opp_has_pos_pair(const Grid& opp, int rank) {
    if (rank <= 0 || rank > kMaxRank) return false;
    for (int c = 0; c < kBoardSize; c += 3) {
        if (opp[c] == kEmptySlot) continue;
        if ((opp[c] == rank) + (opp[c + 1] == rank) + (opp[c + 2] == rank) == 2) return true;
    }
    return false;
}

inline double opp_feed_gain(const Grid& opp, int rank) {
    if (rank <= 0 || rank > kMaxRank) return 0.0;
    auto info = find_pair(opp, rank);
    return info.has ? info.clear_gain : 0.0;
}

inline bool is_in_own_pos_pair(const Grid& g, int slot) {
    int v = g[slot];
    if (v <= 0 || v >= kHidden) return false;
    int c = slot - slot % 3;
    int a = g[c + (slot % 3 + 1) % 3];
    int b = g[c + (slot % 3 + 2) % 3];
    return (a == v || b == v);
}

inline int replace_col_priority(const Grid& g, int slot) {
    int c = slot - slot % 3;
    int v = g[slot];
    int a = g[c + (slot % 3 + 1) % 3];
    int b = g[c + (slot % 3 + 2) % 3];
    int prio = 0;
    if ((a < kHidden && a <= 2) || (b < kHidden && b <= 2)) prio += 100;
    if ((a < kHidden && a != v) || (b < kHidden && b != v)) prio += 30;
    if (a < kHidden && b < kHidden && a != b) prio += 40;
    return prio;
}

inline int best_high_slot(const Grid& g, const Grid& opp, bool allow_break_pair, bool allow_feed,
                          int& out_rank) {
    int best_slot = -1;
    int best_rank = kMinRank - 1;
    int best_prio = -9999;
    for (int k = 0; k < kBoardSize; ++k) {
        int v = g[k];
        if (v >= kHidden) continue;
        if (!allow_break_pair && is_in_own_pos_pair(g, k)) continue;
        if (!allow_feed && opp_has_pos_pair(opp, v)) continue;
        int prio = replace_col_priority(g, k);
        if (v > best_rank || (v == best_rank && prio > best_prio)) {
            best_rank = v;
            best_prio = prio;
            best_slot = k;
        }
    }
    out_rank = best_rank;
    return best_slot;
}

inline int best_blind_slot(const Grid& g, int x) {
    int best = -1;
    int best_score = -100000;
    for (int k = 0; k < kBoardSize; ++k) {
        if (g[k] != kHidden) continue;
        int c = k - k % 3;
        int a = g[c + (k % 3 + 1) % 3];
        int b = g[c + (k % 3 + 2) % 3];
        int sc = 0;
        if (a < kHidden && a == b) {
            if (a < 0 && x == a) sc -= 50000;
            else if (a <= 0) sc -= 4000;
            else sc -= 2000;
        }
        if (x < 0 && (a == x || b == x)) sc -= 3000;

        int keepers = (a < kHidden && a <= 2) + (b < kHidden && b <= 2);
        int highs = (a < kHidden && a >= 4) + (b < kHidden && b >= 4);
        int meds = (a < kHidden && a == 3) + (b < kHidden && b == 3);
        if (keepers == 2) sc += 500;
        else if (keepers == 1 && highs == 0) sc += 350;
        else if (keepers == 1 && highs == 1) sc += 150;
        else if (highs == 2 && a != b) sc += 120;
        else if (meds > 0 && highs == 0) sc += 100;
        else if (keepers == 0 && highs == 0 && meds == 0) sc += 80;
        else sc += 10;

        if (sc > best_score) {
            best_score = sc;
            best = k;
        }
    }
    return best;
}

inline int best_flip_slot(const Grid& g) {
    int best = -1;
    int best_score = -100000;
    for (int k = 0; k < kBoardSize; ++k) {
        if (g[k] != kHidden) continue;
        int c = k - k % 3;
        int a = g[c + (k % 3 + 1) % 3];
        int b = g[c + (k % 3 + 2) % 3];
        int sc = 0;
        if (a < kHidden && a == b) {
            if (a < 0) sc -= 50000;
            else if (a == 0) sc -= 5000;
            else sc -= 2000;
        } else {
            int pos_sum = (a < kHidden && a > 0 ? a : 0) + (b < kHidden && b > 0 ? b : 0);
            bool has_neg = (a < kHidden && a < 0) || (b < kHidden && b < 0);
            int keepers = (a < kHidden && a <= 2) + (b < kHidden && b <= 2);
            sc += pos_sum * 12;
            if (keepers > 0 && pos_sum == 0) sc -= 20;
            if (has_neg) sc -= 10;
        }
        if (sc > best_score) {
            best_score = sc;
            best = k;
        }
    }
    return best;
}

inline Grid apply_exchange(Grid g, int slot, int x) {
    g[slot] = x;
    int c = slot - slot % 3;
    if (g[c] < kHidden && g[c] == g[c + 1] && g[c] == g[c + 2]) {
        g[c] = g[c + 1] = g[c + 2] = kEmptySlot;
    }
    return g;
}

inline double linear_dbl_prob(double margin, int hidden_cnt, bool is_blind) {
    double W = 6.0 + 2.0 * static_cast<double>(hidden_cnt) + (is_blind ? 3.0 : 0.0);
    return std::clamp(0.5 * (1.0 - margin / W), 0.0, 1.0);
}

inline double terminal_round_utility(int my_pts, int opp_pts, int my_m, int opp_m) {
    int o_pts = (opp_pts > 0 && opp_pts >= my_pts) ? 2 * opp_pts : opp_pts;
    int m_tot = my_m + my_pts;
    int o_tot = opp_m + o_pts;
    if (m_tot >= kMatchTarget || o_tot >= kMatchTarget) {
        if (m_tot < o_tot) return 1000.0 + static_cast<double>(o_tot - m_tot) * 0.01;
        if (m_tot == o_tot) return 0.0;
        return -1000.0 + static_cast<double>(o_tot - m_tot) * 0.01;
    }
    double lead = static_cast<double>(o_pts - my_pts);
    double rem_me = 100.0 - static_cast<double>(m_tot);
    double rem_opp = 100.0 - static_cast<double>(o_tot);
    if (rem_me < 25.0 && rem_me < rem_opp) lead -= (25.0 - rem_me) * 0.15;
    return lead;
}

// Fixed final_reply_eval: exact over hidden_counts when h <= 1; consistent 0.01 tie-break
// and bounded uncertain p_win when h >= 2 so uncertain moves never outrank guaranteed wins.
inline double final_reply_eval(const Grid& g, int opp_pts, int my_m, int opp_m,
                               const Counts& h_counts) {
    int h = count_hidden(g);
    int exp_s = exposed_sum(g);
    if (h == 0) return terminal_round_utility(exp_s, opp_pts, my_m, opp_m);

    if (h == 1) {
        int hslot = -1;
        for (int k = 0; k < kBoardSize; ++k) {
            if (g[k] == kHidden) {
                hslot = k;
                break;
            }
        }
        int c = hslot - hslot % 3;
        int a = g[c + (hslot % 3 + 1) % 3];
        int b = g[c + (hslot % 3 + 2) % 3];
        int total_n = count_sum(h_counts);
        if (total_n > 0) {
            double ev = 0.0;
            for (int i = 0; i < kNumRanks; ++i) {
                if (h_counts[i] <= 0) continue;
                int r = i - 2;
                int my_pts = exp_s + r - ((a == r && b == r) ? 3 * r : 0);
                ev += (static_cast<double>(h_counts[i]) / static_cast<double>(total_n)) *
                      terminal_round_utility(my_pts, opp_pts, my_m, opp_m);
            }
            return ev;
        }
    }

    if (h == 2) {
        int s0 = -1, s1 = -1;
        for (int k = 0; k < kBoardSize; ++k) {
            if (g[k] == kHidden) {
                if (s0 < 0) s0 = k;
                else s1 = k;
            }
        }
        int total_n = count_sum(h_counts);
        if (total_n >= 2) {
            int col0 = s0 - s0 % 3;
            int col1 = s1 - s1 % 3;
            bool same_col = (col0 == col1);
            int exp_same = kEmptyCard;
            int a0 = kEmptyCard, b0 = kEmptyCard;
            int a1 = kEmptyCard, b1 = kEmptyCard;
            if (same_col) {
                for (int j = 0; j < 3; ++j) {
                    int idx = col0 + j;
                    if (idx != s0 && idx != s1) exp_same = g[idx];
                }
            } else {
                a0 = g[col0 + (s0 % 3 + 1) % 3];
                b0 = g[col0 + (s0 % 3 + 2) % 3];
                a1 = g[col1 + (s1 % 3 + 1) % 3];
                b1 = g[col1 + (s1 % 3 + 2) % 3];
            }
            double ev = 0.0;
            double inv_denom = 1.0 / (static_cast<double>(total_n) * static_cast<double>(total_n - 1));
            for (int i = 0; i < kNumRanks; ++i) {
                int ci = h_counts[i];
                if (ci <= 0) continue;
                int r0 = i - 2;
                for (int j = 0; j < kNumRanks; ++j) {
                    int cj = (i == j) ? (ci - 1) : h_counts[j];
                    if (cj <= 0) continue;
                    int r1 = j - 2;
                    int my_pts = exp_s + r0 + r1;
                    if (same_col) {
                        if (r0 == exp_same && r1 == exp_same) my_pts -= 3 * exp_same;
                    } else {
                        if (a0 == r0 && b0 == r0) my_pts -= 3 * r0;
                        if (a1 == r1 && b1 == r1) my_pts -= 3 * r1;
                    }
                    ev += static_cast<double>(ci) * static_cast<double>(cj) * inv_denom *
                          terminal_round_utility(my_pts, opp_pts, my_m, opp_m);
                }
            }
            return ev;
        }
    }

    double mean_pts = static_cast<double>(exp_s) + static_cast<double>(h) * kHiddenEst;
    double W = 6.0 + 2.0 * static_cast<double>(h);
    double p_dbl = (opp_pts > 0)
                       ? std::clamp(0.5 * (1.0 + (static_cast<double>(opp_pts) + 0.5 - mean_pts) / W),
                                    0.0, 1.0)
                       : 0.0;
    double util = static_cast<double>(opp_pts) +
                  (opp_pts > 0 ? p_dbl * static_cast<double>(opp_pts) : 0.0) - mean_pts;

    if (opp_m + opp_pts >= kMatchTarget) {
        double target =
            static_cast<double>(opp_m + opp_pts) +
            (opp_pts > 0 ? p_dbl * static_cast<double>(opp_pts) : 0.0) - static_cast<double>(my_m);
        double p_win = std::clamp(0.5 * (1.0 + (target - mean_pts) / W), 0.001, 0.999);
        util = 2000.0 * (p_win - 0.5) + util * 0.01;
    } else if (opp_pts > 0 && opp_m + 2 * opp_pts >= kMatchTarget &&
               my_m + mean_pts < opp_m + 2 * opp_pts - 2.0) {
        util += p_dbl * 60.0;
    }
    return util;
}

// Check if an immediate board state guarantees a 100% match win over all remaining hidden cards.
inline bool is_guaranteed_match_win(const Grid& g, int opp_pts, int my_m, int opp_m,
                                    const Counts& h_counts, double& out_margin) {
    int h = count_hidden(g);
    int exp_s = exposed_sum(g);
    if (h == 0) {
        int o_pts = (opp_pts > 0 && opp_pts >= exp_s) ? 2 * opp_pts : opp_pts;
        int m_tot = my_m + exp_s;
        int o_tot = opp_m + o_pts;
        if ((m_tot >= kMatchTarget || o_tot >= kMatchTarget) && m_tot < o_tot) {
            out_margin = static_cast<double>(o_tot - m_tot);
            return true;
        }
        return false;
    }
    if (h == 1) {
        int hslot = -1;
        for (int k = 0; k < kBoardSize; ++k) {
            if (g[k] == kHidden) {
                hslot = k;
                break;
            }
        }
        int c = hslot - hslot % 3;
        int a = g[c + (hslot % 3 + 1) % 3];
        int b = g[c + (hslot % 3 + 2) % 3];
        int total_n = count_sum(h_counts);
        if (total_n <= 0) return false;
        double ev_margin = 0.0;
        for (int i = 0; i < kNumRanks; ++i) {
            if (h_counts[i] <= 0) continue;
            int r = i - 2;
            int my_pts = exp_s + r - ((a == r && b == r) ? 3 * r : 0);
            int o_pts = (opp_pts > 0 && opp_pts >= my_pts) ? 2 * opp_pts : opp_pts;
            int m_tot = my_m + my_pts;
            int o_tot = opp_m + o_pts;
            if (!((m_tot >= kMatchTarget || o_tot >= kMatchTarget) && m_tot < o_tot)) {
                return false;
            }
            ev_margin += (static_cast<double>(h_counts[i]) / static_cast<double>(total_n)) *
                         static_cast<double>(o_tot - m_tot);
        }
        out_margin = ev_margin;
        return true;
    }
    if (h == 2) {
        int s0 = -1, s1 = -1;
        for (int k = 0; k < kBoardSize; ++k) {
            if (g[k] == kHidden) {
                if (s0 < 0) s0 = k;
                else s1 = k;
            }
        }
        int total_n = count_sum(h_counts);
        if (total_n < 2) return false;
        int col0 = s0 - s0 % 3;
        int col1 = s1 - s1 % 3;
        bool same_col = (col0 == col1);
        int exp_same = kEmptyCard;
        int a0 = kEmptyCard, b0 = kEmptyCard;
        int a1 = kEmptyCard, b1 = kEmptyCard;
        if (same_col) {
            for (int j = 0; j < 3; ++j) {
                int idx = col0 + j;
                if (idx != s0 && idx != s1) exp_same = g[idx];
            }
        } else {
            a0 = g[col0 + (s0 % 3 + 1) % 3];
            b0 = g[col0 + (s0 % 3 + 2) % 3];
            a1 = g[col1 + (s1 % 3 + 1) % 3];
            b1 = g[col1 + (s1 % 3 + 2) % 3];
        }
        double ev_margin = 0.0;
        double inv_denom = 1.0 / (static_cast<double>(total_n) * static_cast<double>(total_n - 1));
        for (int i = 0; i < kNumRanks; ++i) {
            int ci = h_counts[i];
            if (ci <= 0) continue;
            int r0 = i - 2;
            for (int j = 0; j < kNumRanks; ++j) {
                int cj = (i == j) ? (ci - 1) : h_counts[j];
                if (cj <= 0) continue;
                int r1 = j - 2;
                int my_pts = exp_s + r0 + r1;
                if (same_col) {
                    if (r0 == exp_same && r1 == exp_same) my_pts -= 3 * exp_same;
                } else {
                    if (a0 == r0 && b0 == r0) my_pts -= 3 * r0;
                    if (a1 == r1 && b1 == r1) my_pts -= 3 * r1;
                }
                int o_pts = (opp_pts > 0 && opp_pts >= my_pts) ? 2 * opp_pts : opp_pts;
                int m_tot = my_m + my_pts;
                int o_tot = opp_m + o_pts;
                if (!((m_tot >= kMatchTarget || o_tot >= kMatchTarget) && m_tot < o_tot)) {
                    return false;
                }
                ev_margin += static_cast<double>(ci) * static_cast<double>(cj) * inv_denom *
                             static_cast<double>(o_tot - m_tot);
            }
        }
        out_margin = ev_margin;
        return true;
    }
    return false;
}

inline Action decide_final_reply(const View& v) {
    const Grid& g = v.me_board();
    int opp_pts = exposed_sum(v.opp_board());
    int my_m = v.me_score();
    int opp_m = v.opp_score();
    int h = count_hidden(g);
    bool is_drawn = (v.phase == Phase::drawn);
    int incoming = is_drawn ? v.drawn : v.top();

    // Priority 1 (both Phase::pile and Phase::drawn): lock in any 100% guaranteed match win!
    {
        Action best_win{Kind::draw, -1};
        double best_win_score = -1e18;
        for (int k = 0; k < kBoardSize; ++k) {
            if (g[k] == kEmptySlot) continue;
            Grid after = apply_exchange(g, k, incoming);
            double margin = 0.0;
            if (is_guaranteed_match_win(after, opp_pts, my_m, opp_m, v.hidden_counts, margin)) {
                // Prefer zero-uncertainty (h==0) slightly on ties, then larger margin.
                double sc = margin + (count_hidden(after) == 0 ? 1e-3 : 0.0);
                if (sc > best_win_score) {
                    best_win_score = sc;
                    best_win = {is_drawn ? Kind::exchange : Kind::take, k};
                }
            }
        }
        if (is_drawn && h > 0) {
            int flip_k = -1;
            for (int k = 0; k < kBoardSize; ++k) {
                if (g[k] == kHidden) {
                    flip_k = k;
                    break;
                }
            }
            double margin = 0.0;
            if (flip_k >= 0 &&
                is_guaranteed_match_win(g, opp_pts, my_m, opp_m, v.hidden_counts, margin)) {
                if (margin > best_win_score) {
                    best_win_score = margin;
                    best_win = {Kind::reject, flip_k};
                }
            }
        }
        if (best_win.slot >= 0) return best_win;
    }

    auto best_drawn_value = [&](int card, const Counts& h_counts, Action& out_act) -> double {
        Action best{Kind::exchange, -1};
        double best_v = -1e18;
        for (int k = 0; k < kBoardSize; ++k) {
            if (g[k] == kEmptySlot) continue;
            double val =
                final_reply_eval(apply_exchange(g, k, card), opp_pts, my_m, opp_m, h_counts);
            if (val > best_v) {
                best_v = val;
                best = {Kind::exchange, k};
            }
        }
        int flip_k = -1;
        for (int k = 0; k < kBoardSize; ++k) {
            if (g[k] == kHidden) {
                flip_k = k;
                break;
            }
        }
        if (flip_k >= 0) {
            double val = final_reply_eval(g, opp_pts, my_m, opp_m, h_counts);
            if (val > best_v) {
                best_v = val;
                best = {Kind::reject, flip_k};
            }
        }
        out_act = best;
        return best_v;
    };

    if (is_drawn) {
        Action best{Kind::exchange, -1};
        (void)best_drawn_value(v.drawn, v.hidden_counts, best);
        return best;
    }

    // Phase::pile on Final Reply
    int top = v.top();
    int best_slot = -1;
    double best_take_v = -1e18;
    for (int k = 0; k < kBoardSize; ++k) {
        if (g[k] == kEmptySlot) continue;
        double val =
            final_reply_eval(apply_exchange(g, k, top), opp_pts, my_m, opp_m, v.hidden_counts);
        if (val > best_take_v) {
            best_take_v = val;
            best_slot = k;
        }
    }
    if (v.stock_size <= 0) return {Kind::take, best_slot};

    // Match-end check: whenever match end is reachable (either player can hit 100),
    // compare best_take_v directly against exact 15-rank stock EV in identical units!
    int max_opp_pts = (opp_pts > 0) ? 2 * opp_pts : opp_pts;
    bool match_end_zone = (opp_m + max_opp_pts >= kMatchTarget) ||
                          (my_m + exposed_sum(g) + h * kMaxRank >= kMatchTarget);
    if (match_end_zone) {
        int s_n = count_sum(v.stock_counts);
        if (s_n > 0) {
            double stock_ev = 0.0;
            for (int i = 0; i < kNumRanks; ++i) {
                if (v.stock_counts[i] <= 0) continue;
                Counts next_h = v.hidden_counts;
                if (!v.recycled && next_h[i] > 0) --next_h[i];
                Action dummy{};
                double val = best_drawn_value(i - 2, next_h, dummy);
                stock_ev += (static_cast<double>(v.stock_counts[i]) / static_cast<double>(s_n)) * val;
            }
            if (best_take_v > stock_ev + 1e-9) return {Kind::take, best_slot};
            return {Kind::draw, -1};
        }
    }

    // Non-match-end Priority 1: At h == 1, lock in a guaranteed double on opp_pts >= 5
    if (h == 1 && best_slot >= 0 && g[best_slot] == kHidden) {
        int s_ex = exposed_sum(apply_exchange(g, best_slot, top));
        if (opp_pts >= 5 && s_ex <= opp_pts && top <= 5) {
            return {Kind::take, best_slot};
        }
    }
    // Priority 2: Immediate positive clear (rank >= 3)
    if (top >= 3 && find_pair(g, top).has) return {Kind::take, best_slot};

    // Priority 3: Take if net gain beats closed-form stock benchmark (points scale)
    double base_v = final_reply_eval(g, opp_pts, my_m, opp_m, v.hidden_counts);
    double T = std::max(static_cast<double>(highest_exposed(g)), kHiddenEst);
    double bench = std::max(1.8, (T - 3.5) * 0.80);
    if (opp_pts > 0 && std::abs(est_total(g) - static_cast<double>(opp_pts)) <= 8.0) bench *= 1.35;
    if (best_take_v - base_v >= bench) return {Kind::take, best_slot};
    return {Kind::draw, -1};
}

inline double closing_adjust(const View& v, double s_mean, bool is_blind, int d_out) {
    const Grid& opp = v.opp_board();
    int o = count_hidden(opp);
    double opp_est = est_total(opp);

    int h_opp = highest_exposed(opp);
    double reply_gain = std::max(3.0, static_cast<double>(h_opp) - 5.0);
    if (d_out >= -2 && d_out <= 2) {
        reply_gain = std::max(reply_gain,
                              std::max(static_cast<double>(h_opp), kHiddenEst) -
                                  static_cast<double>(d_out));
    }
    if (d_out > 0 && d_out <= kMaxRank) {
        double feed = opp_feed_gain(opp, d_out);
        if (feed > 0.0) reply_gain = std::max(reply_gain, feed);
    }

    double opp_after = opp_est - reply_gain;
    double p_dbl = (s_mean > 0.0) ? linear_dbl_prob(opp_after - s_mean, o, is_blind) : 0.0;
    double dbl_pen = 1.75 * p_dbl * std::max(0.0, s_mean);
    double tempo = -1.5 + (s_mean <= 0.0 ? 2.5 : 0.0);

    double match_adj = 0.0;
    int my_m = v.me_score();
    int opp_m = v.opp_score();
    if (opp_m + opp_after >= 100.0 && my_m + s_mean + dbl_pen < opp_m + opp_after - 3.0) {
        match_adj += 8.0;
    }
    if (s_mean > 0.0 && my_m + 2.0 * s_mean >= 100.0 && my_m + 2.0 * s_mean >= opp_m + opp_after) {
        match_adj -= p_dbl * 14.0;
    }
    if (my_m + s_mean >= 100.0 && my_m + s_mean >= opp_m + opp_after - 2.0) {
        match_adj -= 12.0;
    }

    return tempo - dbl_pen + match_adj;
}

inline Action decide_closing_h1(const View& v, int quiet) {
    const Grid& g = v.me_board();
    const Grid& opp = v.opp_board();
    bool is_drawn = (v.phase == Phase::drawn);
    int x = is_drawn ? v.drawn : v.top();
    int hslot = -1;
    for (int k = 0; k < kBoardSize; ++k) {
        if (g[k] == kHidden) {
            hslot = k;
            break;
        }
    }

    double stall_pen = 0.0;
    if (quiet >= 24) stall_pen = static_cast<double>(quiet - 24) * 0.6;
    if (quiet >= 56) stall_pen += 100.0;

    int base_exp = exposed_sum(g);
    int c_h = hslot - hslot % 3;
    int ha = g[c_h + (hslot % 3 + 1) % 3], hb = g[c_h + (hslot % 3 + 2) % 3];

    auto feed_cost = [&](int rank) -> double {
        if (rank <= 0 || rank > kMaxRank) return 0.0;
        double fg = opp_feed_gain(opp, rank);
        return fg > 4.0 ? 0.75 * (fg - 4.0) : 0.0;
    };

    int best_exp_slot = -1;
    double best_exp_val = -1e18;
    for (int k = 0; k < kBoardSize; ++k) {
        int old = g[k];
        if (old == kEmptySlot || k == hslot) continue;
        int c = k - k % 3;
        int a = g[c + (k % 3 + 1) % 3], b = g[c + (k % 3 + 2) % 3];
        bool clears = (a == x && b == x);
        double raw = static_cast<double>(old - x) + (clears ? 3.0 * x : 0.0);
        int d_out = clears ? x : old;
        double fcost = feed_cost(d_out);
        if (d_out <= 2) fcost += std::max(0.0, 2.5 - static_cast<double>(d_out));
        double pair_pen = (!clears && is_in_own_pos_pair(g, k)) ? 2.5 : 0.0;
        double val = raw - fcost - pair_pen - stall_pen;
        if (val > best_exp_val) {
            best_exp_val = val;
            best_exp_slot = k;
        }
    }

    bool close_clears = (ha == x && hb == x);
    double close_ex_raw = kHiddenEst - static_cast<double>(x) + (close_clears ? 3.0 * x : 0.0);
    int s_close = base_exp + x - (close_clears ? 3 * x : 0);
    double close_ex_val =
        close_ex_raw + closing_adjust(v, static_cast<double>(s_close), false,
                                      close_clears ? x : kEmptyCard);

    if (is_drawn) {
        double clear_raw =
            (ha == hb && ha > 0 && ha < kHidden) ? (0.06 * 3.0 * static_cast<double>(ha)) : 0.0;
        double flip_val =
            clear_raw +
            closing_adjust(v, static_cast<double>(base_exp) + kHiddenEst - clear_raw, true, x);

        if (best_exp_slot >= 0 && best_exp_val >= close_ex_val && best_exp_val >= flip_val) {
            return {Kind::exchange, best_exp_slot};
        }
        return (close_ex_val >= flip_val) ? Action{Kind::exchange, hslot}
                                          : Action{Kind::reject, hslot};
    }

    int H = kMinRank - 1;
    int H_slot = best_high_slot(g, opp, false, false, H);
    if (H_slot < 0) H_slot = best_high_slot(g, opp, true, false, H);

    if (best_exp_slot >= 0) {
        int c = best_exp_slot - best_exp_slot % 3;
        int a = g[c + (best_exp_slot % 3 + 1) % 3], b = g[c + (best_exp_slot % 3 + 2) % 3];
        if (x > 0 && a == x && b == x && best_exp_val >= 5.0) {
            return {Kind::take, best_exp_slot};
        }
    }

    double blind_close_base = closing_adjust(v, static_cast<double>(base_exp) + kHiddenEst, true, 6);
    double stock_bench = std::max(2.0, static_cast<double>(H) - 4.5);
    if (blind_close_base > -1.0) stock_bench = std::max(stock_bench, blind_close_base + 2.2);

    double best_take_val = std::max(best_exp_val, close_ex_val);
    int best_take_slot = (close_ex_val >= best_exp_val) ? hslot : best_exp_slot;

    if (best_take_slot >= 0 && best_take_val > stock_bench) {
        return {Kind::take, best_take_slot};
    }
    if (v.stock_size > 0) return {Kind::draw, -1};
    return {Kind::take, best_take_slot >= 0 ? best_take_slot : hslot};
}

// Fixed Bug (c): exclude a == x && b == x self-clears (which place x right back on top of discard)
// and evaluate out_feed on the actual card landing on top of the discard pile.
inline int find_deny_bury_slot(const Grid& g, const Grid& opp, int x) {
    double opp_gain = opp_feed_gain(opp, x);
    if (opp_gain < 12.0) return -1;
    double deny_val = 0.75 * (opp_gain - 4.0);

    int best_slot = -1;
    double best_net = 0.0;
    for (int k = 0; k < kBoardSize; ++k) {
        int old = g[k];
        if (old == kEmptySlot) continue;
        if (old < kHidden && is_in_own_pos_pair(g, k)) continue;
        int c = k - k % 3;
        int a = g[c + (k % 3 + 1) % 3];
        int b = g[c + (k % 3 + 2) % 3];
        if (a == x && b == x) continue;  // Self-clear leaves x on top of discard!
        double out_feed =
            (old < kHidden) ? 0.75 * std::max(0.0, opp_feed_gain(opp, old) - 4.0) : 0.0;
        double old_val = (old == kHidden) ? kHiddenEst : static_cast<double>(old);
        double pair_bonus = (a == x || b == x) ? 2.5 : 0.0;
        double net = deny_val + (old_val - static_cast<double>(x)) + pair_bonus - out_feed;
        if (net > best_net) {
            best_net = net;
            best_slot = k;
        }
    }
    return best_slot;
}

inline Action move_impl(const View& v) {
    // SECTION 1: OPENING (two different columns)
    if (v.phase == Phase::opening) {
        for (int k = 0; k < kBoardSize; ++k) {
            if (v.me_board()[k] != kHidden) return {Kind::reveal, 3};
        }
        return {Kind::reveal, 0};
    }

    // SECTION 5: FINAL REPLY
    if (v.closer >= 0) return decide_final_reply(v);

    const Grid& g = v.me_board();
    const Grid& opp = v.opp_board();
    const int h = count_hidden(g);
    const int o = count_hidden(opp);
    const int quiet = v.quiet;  // Fixed Bug (e): O(1) quiet directly from View

    // SECTION 4: CLOSING ZONE (h == 1)
    if (h == 1) return decide_closing_h1(v, quiet);

    // SECTION 3: ORDINARY & TACTICAL PLAY (h >= 2)
    bool is_drawn = (v.phase == Phase::drawn);
    int x = is_drawn ? v.drawn : v.top();
    double my_est = est_total(g);
    double opp_est = est_total(opp);

    // Anti-stall fallback at h >= 2
    if (quiet >= 56) {
        int fl = best_flip_slot(g);
        int bl = best_blind_slot(g, x);
        if (!is_drawn) {
            if (x <= 2) return {Kind::take, bl};
            if (v.stock_size > 0) return {Kind::draw, -1};
            return {Kind::take, bl};
        }
        return (x <= 2) ? Action{Kind::exchange, bl} : Action{Kind::reject, fl};
    }

    int blind_slot = best_blind_slot(g, x);
    int flip_slot = best_flip_slot(g);

    // Fixed Bug (d): do NOT fall back to allow_feed=true when a safe hidden slot exists!
    int H = kMinRank - 1;
    int H_slot = best_high_slot(g, opp, false, false, H);
    if (H_slot < 0 && blind_slot < 0) {
        H_slot = best_high_slot(g, opp, false, true, H);
    }

    // TACTIC 1: Immediate Positive Clear (3rd copy of r >= 1)
    if (x > 0) {
        auto my_pair = find_pair(g, x);
        if (my_pair.has) {
            bool good_clear =
                (x >= 3 && my_pair.clear_gain >= 6.0) || (x <= 2 && my_pair.clear_gain >= 10.0);
            if (good_clear) {
                auto opp_pair = find_pair(opp, x);
                if (!opp_pair.has) {
                    return {is_drawn ? Kind::exchange : Kind::take, my_pair.slot};
                }
                if (my_pair.odd_est >= opp_pair.odd_est + 2.0) {
                    return {is_drawn ? Kind::exchange : Kind::take, my_pair.slot};
                }
                if (is_drawn) {
                    if (my_pair.odd_est >= opp_pair.odd_est - 4.0) {
                        return {Kind::exchange, my_pair.slot};
                    }
                    int bury = find_deny_bury_slot(g, opp, x);
                    if (bury >= 0) return {Kind::exchange, bury};
                    return {Kind::exchange, my_pair.slot};
                }
            }
        }
    }

    // TACTIC 2: Pair Building (2nd copy of rank 3..12 in twin's column)
    bool opp_sprint = (o == 1 && opp_est <= my_est + 6.0) || (o == 2 && opp_est <= my_est + 2.0);
    if (!opp_sprint && x >= 3 && h >= 3 && !find_pair(g, x).has) {
        int max_cost = is_drawn ? 4 : 2;
        if (x >= 11) max_cost += 2;
        else if (x >= 9) max_cost += 1;
        if (opp_has_pos_pair(opp, x)) max_cost = 0;

        int pslot = -1;
        double best_sav = -1e9;
        for (int c = 0; c < kBoardSize; c += 3) {
            int a = g[c], b = g[c + 1], d = g[c + 2];
            if (a == kEmptySlot) continue;
            if ((a == x) + (b == x) + (d == x) != 1) continue;
            for (int j = 0; j < 3; ++j) {
                int k = c + j;
                int old = g[k];
                if (old == x || old == kEmptySlot) continue;
                if (old < kHidden && (is_in_own_pos_pair(g, k) || opp_has_pos_pair(opp, old))) {
                    continue;
                }
                // Fixed Bug (b): protect displaced vault keeper (old <= 2), not remaining third!
                if (old < kHidden && old <= 2) continue;
                double sav =
                    ((old == kHidden) ? kHiddenEst : static_cast<double>(old)) - static_cast<double>(x);
                if (sav >= -static_cast<double>(max_cost) && sav > best_sav) {
                    best_sav = sav;
                    pslot = k;
                }
            }
        }
        if (pslot >= 0) return {is_drawn ? Kind::exchange : Kind::take, pslot};
    }

    // PLACEMENT THRESHOLD: Exposed-first patience
    bool h2_buffer = (h == 2) && (o >= 2) && (my_est > 0.0) && (my_est + 8.0 >= opp_est);
    int target_h = 3;
    if (h2_buffer) target_h = 4;
    else if (opp_sprint) target_h = 5;
    else if (opp_est - my_est >= 6.0) target_h = 4;

    int place_slot = (H_slot >= 0 && H >= target_h) ? H_slot : blind_slot;

    // Protect 0-pairs and negative-pairs from accidental clears when a safe exposed target exists.
    if (x == 0 && place_slot >= 0) {
        int c = place_slot - place_slot % 3;
        int a = g[c + (place_slot % 3 + 1) % 3], b = g[c + (place_slot % 3 + 2) % 3];
        if (a == 0 && b == 0 && H_slot >= 0 && H_slot != place_slot && H >= 4) place_slot = H_slot;
    }
    if (x < 0 && place_slot >= 0) {
        int c = place_slot - place_slot % 3;
        int a = g[c + (place_slot % 3 + 1) % 3], b = g[c + (place_slot % 3 + 2) % 3];
        if (a == x && b == x && H_slot >= 0 && H_slot != place_slot) place_slot = H_slot;
    }

    // ORDINARY / BUFFER / SPRINT TABLE
    if (!is_drawn) {
        bool take = false;
        if (x <= 1) take = true;
        else if (x == 2 && H_slot >= 0 && H >= 9) { take = true; place_slot = H_slot; }
        else if (h2_buffer && H_slot >= 0 && x <= 2 && H >= 6) { take = true; place_slot = H_slot; }
        else if (opp_sprint && H_slot >= 0 && x <= 3 && H >= 8) { take = true; place_slot = H_slot; }

        if (take) return {Kind::take, place_slot};
        if (v.stock_size > 0) return {Kind::draw, -1};
        return {Kind::take, place_slot};
    } else {
        bool keep = false;
        if (x <= 2) keep = true;
        else if (x == 3 && H_slot >= 0 && H >= 9) { keep = true; place_slot = H_slot; }
        else if (h2_buffer && H_slot >= 0 && x <= 4 && H - x >= 5) { keep = true; place_slot = H_slot; }
        else if (opp_sprint && H_slot >= 0 && x <= H - 4) { keep = true; place_slot = H_slot; }

        if (keep) return {Kind::exchange, place_slot};

        // TACTIC 3: Anti-Feed Denial before rejecting
        int bury = find_deny_bury_slot(g, opp, x);
        if (bury >= 0) return {Kind::exchange, bury};

        return {Kind::reject, flip_slot};
    }
}

inline Action move(const View& v) {
    Action act = move_impl(v);
    if (!v.legal(act)) {
        auto legal = v.actions();
        if (legal.empty()) throw std::invalid_argument("v2_gemini_fixed::move: no legal actions");
        return legal.front();
    }
    return act;
}

inline Bot bot() {
    return [](const View& v) { return move(v); };
}

}  // namespace v2_gemini_fixed
}  // namespace skyjo
