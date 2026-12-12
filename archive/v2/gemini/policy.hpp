#pragma once
// Frozen V2 Human-Playable 1v1 Classic Skyjo Policy ("Patient Pair-Vault")
// Single translation unit. Helpers live in namespace gemini; entry point is global ::gemini_move.
// Uses ZERO card counting (constant hidden estimate = 5.0), ZERO erf(), ZERO 15-rank stock loops.

#include "../arena.hpp"
#include <algorithm>
#include <array>
#include <cmath>

namespace gemini {

constexpr double H_EST = 5.0; // Constant human estimate for any face-down card.

inline int count_hidden(const Grid& g) {
    int c = 0;
    for (int x : g) if (x == hidden) ++c;
    return c;
}

inline int exposed_sum(const Grid& g) {
    int s = 0;
    for (int x : g) if (x < hidden) s += x;
    return s;
}

inline double est_total(const Grid& g) {
    double s = 0.0;
    for (int x : g) {
        if (x == empty_slot) continue;
        s += (x == hidden) ? H_EST : double(x);
    }
    return s;
}

inline int highest_exposed(const Grid& g) {
    int hi = -3;
    for (int x : g) if (x < hidden && x > hi) hi = x;
    return hi;
}

// Track consecutive non-revealing moves in the current round from public history (anti-stall).
inline int current_quiet(const arena::View& v) {
    std::array<std::array<bool, 12>, 2> rev{};
    int quiet = 0;
    for (const auto& e : v.history) {
        if (e.round != v.round) continue;
        if (e.type == arena::EventType::opening) {
            if (e.actor >= 0 && e.slot >= 0) rev[e.actor][e.slot] = true;
        } else if (e.type == arena::EventType::move) {
            if (e.actor >= 0 && e.slot >= 0) {
                if (!rev[e.actor][e.slot]) {
                    rev[e.actor][e.slot] = true;
                    quiet = 0;
                } else {
                    ++quiet;
                }
            }
        }
    }
    return quiet;
}

struct PairInfo {
    bool has = false;
    int slot = -1;
    double clear_gain = 0.0;
    double odd_est = 0.0;
};

// Best column holding exactly two exposed copies of `rank`.
inline PairInfo find_pair(const Grid& g, int rank) {
    PairInfo best;
    for (int c = 0; c < 12; c += 3) {
        int a = g[c], b = g[c + 1], d = g[c + 2];
        if (a == empty_slot) continue;
        if ((a == rank) + (b == rank) + (d == rank) == 2) {
            int odd_slot = (a != rank) ? c : (b != rank ? c + 1 : c + 2);
            int odd_val = g[odd_slot];
            double oe = (odd_val == hidden) ? H_EST : double(odd_val);
            double gain = 2.0 * double(rank) + oe;
            if (!best.has || gain > best.clear_gain) {
                best = {true, odd_slot, gain, oe};
            }
        }
    }
    return best;
}

inline bool opp_has_pos_pair(const Grid& opp, int rank) {
    if (rank <= 0 || rank > 12) return false;
    for (int c = 0; c < 12; c += 3) {
        if (opp[c] == empty_slot) continue;
        if ((opp[c] == rank) + (opp[c + 1] == rank) + (opp[c + 2] == rank) == 2) return true;
    }
    return false;
}

inline double opp_feed_gain(const Grid& opp, int rank) {
    if (rank <= 0 || rank > 12) return 0.0;
    auto info = find_pair(opp, rank);
    return info.has ? info.clear_gain : 0.0;
}

inline bool is_in_own_pos_pair(const Grid& g, int slot) {
    int v = g[slot];
    if (v <= 0 || v >= hidden) return false;
    int c = slot - slot % 3;
    int a = g[c + (slot % 3 + 1) % 3];
    int b = g[c + (slot % 3 + 2) % 3];
    return (a == v || b == v);
}

// Tie-break among equal highest exposed cards: prefer replacing cards in dead/mixed columns
// so clean [H, ?, ?] columns stay open for pair building.
inline int replace_col_priority(const Grid& g, int slot) {
    int c = slot - slot % 3;
    int v = g[slot];
    int a = g[c + (slot % 3 + 1) % 3];
    int b = g[c + (slot % 3 + 2) % 3];
    int prio = 0;
    if ((a < hidden && a <= 2) || (b < hidden && b <= 2)) prio += 100;
    if ((a < hidden && a != v) || (b < hidden && b != v)) prio += 30;
    if (a < hidden && b < hidden && a != b) prio += 40;
    return prio;
}

// Highest exposed card safe to discard (avoids breaking own positive pairs and feeding opp pairs).
inline int best_high_slot(const Grid& g, const Grid& opp, bool allow_break_pair, bool allow_feed, int& out_rank) {
    int best_slot = -1;
    int best_rank = -3;
    int best_prio = -9999;
    for (int k = 0; k < 12; ++k) {
        int v = g[k];
        if (v >= hidden) continue;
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

// Vault placement for a kept low card into a hidden slot:
// Pack keepers (-2..2) together without pairing identical negatives and without spoiling positive pairs.
inline int best_blind_slot(const Grid& g, int x) {
    int best = -1;
    int best_score = -100000;
    for (int k = 0; k < 12; ++k) {
        if (g[k] != hidden) continue;
        int c = k - k % 3;
        int a = g[c + (k % 3 + 1) % 3];
        int b = g[c + (k % 3 + 2) % 3];
        int sc = 0;
        if (a < hidden && a == b) {
            if (a < 0 && x == a) sc -= 50000;
            else if (a <= 0) sc -= 4000;
            else sc -= 2000;
        }
        if (x < 0 && (a == x || b == x)) sc -= 3000;

        int keepers = (a < hidden && a <= 2) + (b < hidden && b <= 2);
        int highs   = (a < hidden && a >= 4) + (b < hidden && b >= 4);
        int meds    = (a < hidden && a == 3) + (b < hidden && b == 3);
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

// Smart flip on stock reject:
// NEVER flip the 3rd slot of any existing pair (negative, zero, or positive);
// prefer flipping next to the largest sum of positive neighbors to create new pairs.
inline int best_flip_slot(const Grid& g) {
    int best = -1;
    int best_score = -100000;
    for (int k = 0; k < 12; ++k) {
        if (g[k] != hidden) continue;
        int c = k - k % 3;
        int a = g[c + (k % 3 + 1) % 3];
        int b = g[c + (k % 3 + 2) % 3];
        int sc = 0;
        if (a < hidden && a == b) {
            if (a < 0) sc -= 50000;
            else if (a == 0) sc -= 5000;
            else sc -= 2000;
        } else {
            int pos_sum = (a < hidden && a > 0 ? a : 0) + (b < hidden && b > 0 ? b : 0);
            bool has_neg = (a < hidden && a < 0) || (b < hidden && b < 0);
            int keepers = (a < hidden && a <= 2) + (b < hidden && b <= 2);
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
    if (g[c] < hidden && g[c] == g[c + 1] && g[c] == g[c + 2]) {
        g[c] = g[c + 1] = g[c + 2] = empty_slot;
    }
    return g;
}

// Simple human linear doubling chance: cushion width W = 6 + 2*hidden (+3 if blind flip).
inline double linear_dbl_prob(double margin, int hidden_cnt, bool is_blind) {
    double W = 6.0 + 2.0 * double(hidden_cnt) + (is_blind ? 3.0 : 0.0);
    return std::clamp(0.5 * (1.0 - margin / W), 0.0, 1.0);
}

// Terminal round utility (used for exact 0-hidden final replies and 100-point match-end checks).
inline double terminal_round_utility(int my_pts, int opp_pts, int my_m, int opp_m) {
    int o_pts = (opp_pts > 0 && opp_pts >= my_pts) ? 2 * opp_pts : opp_pts;
    int m_tot = my_m + my_pts;
    int o_tot = opp_m + o_pts;
    if (m_tot >= 100 || o_tot >= 100) {
        if (m_tot < o_tot) return 1000.0 + double(o_tot - m_tot) * 0.01;
        if (m_tot == o_tot) return 0.0;
        return -1000.0 + double(o_tot - m_tot) * 0.01;
    }
    double lead = double(o_pts - my_pts);
    double rem_me = 100.0 - double(m_tot);
    double rem_opp = 100.0 - double(o_tot);
    if (rem_me < 25.0 && rem_me < rem_opp) lead -= (25.0 - rem_me) * 0.15;
    return lead;
}

// --- SECTION 5: FINAL REPLY (opponent has already closed with exact score opp_pts) ---
inline double final_reply_eval(const Grid& g, int opp_pts, int my_m, int opp_m) {
    int h = count_hidden(g);
    int exp_s = exposed_sum(g);
    if (h == 0) return terminal_round_utility(exp_s, opp_pts, my_m, opp_m);

    double mean_pts = double(exp_s) + double(h) * H_EST;
    double W = 6.0 + 2.0 * double(h);
    double p_dbl = (opp_pts > 0) ? std::clamp(0.5 * (1.0 + (double(opp_pts) + 0.5 - mean_pts) / W), 0.0, 1.0) : 0.0;
    double util = double(opp_pts) + (opp_pts > 0 ? p_dbl * double(opp_pts) : 0.0) - mean_pts;

    if (opp_m + opp_pts >= 100) {
        double target = double(opp_m + opp_pts + (opp_pts > 0 ? int(p_dbl * opp_pts) : 0) - my_m);
        double p_win = std::clamp(0.5 * (1.0 + (target - mean_pts) / W), 0.0, 1.0);
        util = 2000.0 * (p_win - 0.5) + util * 0.1;
    } else if (opp_pts > 0 && opp_m + 2 * opp_pts >= 100 && my_m + mean_pts < opp_m + 2 * opp_pts - 2.0) {
        util += p_dbl * 60.0;
    }
    return util;
}

inline arena::Action decide_final_reply(const arena::View& v) {
    const Grid& g = v.own();
    int opp_pts = exposed_sum(v.opp());
    int my_m = v.scores[v.me];
    int opp_m = v.scores[1 - v.me];
    int h = count_hidden(g);

    if (v.phase == arena::Phase::drawn) {
        int x = v.drawn;
        arena::Action best{arena::Kind::exchange, -1};
        double best_v = -1e18;
        for (int k = 0; k < 12; ++k) {
            if (g[k] == empty_slot) continue;
            double val = final_reply_eval(apply_exchange(g, k, x), opp_pts, my_m, opp_m);
            if (val > best_v) { best_v = val; best = {arena::Kind::exchange, k}; }
        }
        int flip_k = -1;
        for (int k = 0; k < 12; ++k) if (g[k] == hidden) { flip_k = k; break; }
        if (flip_k >= 0) {
            double val = final_reply_eval(g, opp_pts, my_m, opp_m);
            if (val > best_v) { best_v = val; best = {arena::Kind::reject, flip_k}; }
        }
        return best;
    }

    // Phase::pile on Final Reply
    int top = v.top();
    int best_slot = -1;
    double best_take_v = -1e18;
    for (int k = 0; k < 12; ++k) {
        if (g[k] == empty_slot) continue;
        double val = final_reply_eval(apply_exchange(g, k, top), opp_pts, my_m, opp_m);
        if (val > best_take_v) { best_take_v = val; best_slot = k; }
    }
    if (v.stock_size <= 0) return {arena::Kind::take, best_slot};

    // Priority 1: At h == 1, lock in a guaranteed match win or guaranteed double on opp_pts >= 5!
    if (h == 1 && best_slot >= 0 && g[best_slot] == hidden) {
        int s_ex = exposed_sum(apply_exchange(g, best_slot, top));
        int o_eff = (opp_pts > 0 && s_ex <= opp_pts) ? 2 * opp_pts : opp_pts;
        if ((opp_m + o_eff >= 100 || my_m + s_ex >= 100) && my_m + s_ex < opp_m + o_eff) {
            return {arena::Kind::take, best_slot};
        }
        if (opp_pts >= 5 && s_ex <= opp_pts && top <= 5) {
            return {arena::Kind::take, best_slot};
        }
    }
    // Priority 2: Immediate positive clear (rank >= 3)
    if (top >= 3 && find_pair(g, top).has) return {arena::Kind::take, best_slot};

    // Priority 3: Take if net gain beats closed-form stock benchmark
    double base_v = final_reply_eval(g, opp_pts, my_m, opp_m);
    double T = std::max(double(highest_exposed(g)), H_EST);
    double bench = std::max(1.8, (T - 3.5) * 0.80);
    if (opp_pts > 0 && std::abs(est_total(g) - double(opp_pts)) <= 8.0) bench *= 1.35;
    if (best_take_v - base_v >= bench) return {arena::Kind::take, best_slot};
    return {arena::Kind::draw, -1};
}

// --- SECTION 4: CLOSING ZONE (h == 1 hidden card remaining) ---
inline double closing_adjust(const arena::View& v, double s_mean, bool is_blind, int d_out) {
    const Grid& opp = v.opp();
    int o = count_hidden(opp);
    double opp_est = est_total(opp);

    int h_opp = highest_exposed(opp);
    double reply_gain = std::max(3.0, double(h_opp) - 5.0);
    if (d_out >= -2 && d_out <= 2) {
        reply_gain = std::max(reply_gain, std::max(double(h_opp), H_EST) - double(d_out));
    }
    if (d_out > 0 && d_out <= 12) {
        double feed = opp_feed_gain(opp, d_out);
        if (feed > 0.0) reply_gain = std::max(reply_gain, feed);
    }

    double opp_after = opp_est - reply_gain;
    double p_dbl = (s_mean > 0.0) ? linear_dbl_prob(opp_after - s_mean, o, is_blind) : 0.0;
    double dbl_pen = 1.75 * p_dbl * std::max(0.0, s_mean);
    double tempo = -1.5 + (s_mean <= 0.0 ? 2.5 : 0.0);

    double match_adj = 0.0;
    int my_m = v.scores[v.me];
    int opp_m = v.scores[1 - v.me];
    if (opp_m + opp_after >= 100.0 && my_m + s_mean + dbl_pen < opp_m + opp_after - 3.0) match_adj += 8.0;
    if (s_mean > 0.0 && my_m + 2.0 * s_mean >= 100.0 && my_m + 2.0 * s_mean >= opp_m + opp_after) match_adj -= p_dbl * 14.0;
    if (my_m + s_mean >= 100.0 && my_m + s_mean >= opp_m + opp_after - 2.0) match_adj -= 12.0;

    return tempo - dbl_pen + match_adj;
}

inline arena::Action decide_closing_h1(const arena::View& v, int quiet) {
    const Grid& g = v.own();
    const Grid& opp = v.opp();
    bool is_drawn = (v.phase == arena::Phase::drawn);
    int x = is_drawn ? v.drawn : v.top();
    int hslot = -1;
    for (int k = 0; k < 12; ++k) if (g[k] == hidden) { hslot = k; break; }

    // Smooth anti-stall ramp starting at 24 quiet turns; hard close by 56 (well under 96 limit).
    double stall_pen = 0.0;
    if (quiet >= 24) stall_pen = double(quiet - 24) * 0.6;
    if (quiet >= 56) stall_pen += 100.0;

    int base_exp = exposed_sum(g);
    int c_h = hslot - hslot % 3;
    int ha = g[c_h + (hslot % 3 + 1) % 3], hb = g[c_h + (hslot % 3 + 2) % 3];

    auto feed_cost = [&](int rank) -> double {
        if (rank <= 0 || rank > 12) return 0.0;
        double fg = opp_feed_gain(opp, rank);
        return fg > 4.0 ? 0.75 * (fg - 4.0) : 0.0;
    };

    // Option A: Best exposed swap (stays at h == 1 without closing)
    int best_exp_slot = -1;
    double best_exp_val = -1e18;
    for (int k = 0; k < 12; ++k) {
        int old = g[k];
        if (old == empty_slot || k == hslot) continue;
        int c = k - k % 3;
        int a = g[c + (k % 3 + 1) % 3], b = g[c + (k % 3 + 2) % 3];
        bool clears = (a == x && b == x);
        double raw = double(old - x) + (clears ? 3.0 * x : 0.0);
        int d_out = clears ? x : old;
        double fcost = feed_cost(d_out);
        if (d_out <= 2) fcost += std::max(0.0, 2.5 - double(d_out));
        double pair_pen = (!clears && is_in_own_pos_pair(g, k)) ? 2.5 : 0.0;
        double val = raw - fcost - pair_pen - stall_pen;
        if (val > best_exp_val) { best_exp_val = val; best_exp_slot = k; }
    }

    // Option B: Close by exchanging x into the last hidden slot (exact score!)
    bool close_clears = (ha == x && hb == x);
    double close_ex_raw = H_EST - double(x) + (close_clears ? 3.0 * x : 0.0);
    int s_close = base_exp + x - (close_clears ? 3 * x : 0);
    double close_ex_val = close_ex_raw + closing_adjust(v, double(s_close), false, close_clears ? x : -99);

    if (is_drawn) {
        // Option C: Close by rejecting x and blind-flipping the last hidden slot
        double clear_raw = (ha == hb && ha > 0 && ha < hidden) ? (0.06 * 3.0 * double(ha)) : 0.0;
        double flip_val = clear_raw + closing_adjust(v, double(base_exp) + H_EST - clear_raw, true, x);

        if (best_exp_slot >= 0 && best_exp_val >= close_ex_val && best_exp_val >= flip_val) {
            return {arena::Kind::exchange, best_exp_slot};
        }
        return (close_ex_val >= flip_val) ? arena::Action{arena::Kind::exchange, hslot}
                                          : arena::Action{arena::Kind::reject, hslot};
    }

    // Phase::pile at h == 1: compare taking `top` against simple stock benchmark
    int H = -3;
    int H_slot = best_high_slot(g, opp, false, false, H);
    if (H_slot < 0) H_slot = best_high_slot(g, opp, true, false, H);

    if (best_exp_slot >= 0) {
        int c = best_exp_slot - best_exp_slot % 3;
        int a = g[c + (best_exp_slot % 3 + 1) % 3], b = g[c + (best_exp_slot % 3 + 2) % 3];
        if (x > 0 && a == x && b == x && best_exp_val >= 5.0) {
            return {arena::Kind::take, best_exp_slot};
        }
    }

    double blind_close_base = closing_adjust(v, double(base_exp) + H_EST, true, 6);
    double stock_bench = std::max(2.0, double(H) - 4.5);
    if (blind_close_base > -1.0) stock_bench = std::max(stock_bench, blind_close_base + 2.2);

    double best_take_val = std::max(best_exp_val, close_ex_val);
    int best_take_slot = (close_ex_val >= best_exp_val) ? hslot : best_exp_slot;

    if (best_take_slot >= 0 && best_take_val > stock_bench) {
        return {arena::Kind::take, best_take_slot};
    }
    if (v.stock_size > 0) return {arena::Kind::draw, -1};
    return {arena::Kind::take, best_take_slot >= 0 ? best_take_slot : hslot};
}

// Bury a drawn card that would feed opponent's positive pair (>= 12 pt clear) if rejected.
inline int find_deny_bury_slot(const Grid& g, const Grid& opp, int x) {
    double opp_gain = opp_feed_gain(opp, x);
    if (opp_gain < 12.0) return -1;
    double deny_val = 0.75 * (opp_gain - 4.0);

    int best_slot = -1;
    double best_net = 0.0;
    for (int k = 0; k < 12; ++k) {
        int old = g[k];
        if (old == empty_slot) continue;
        if (old < hidden && is_in_own_pos_pair(g, k)) continue;
        double out_feed = (old < hidden) ? 0.75 * std::max(0.0, opp_feed_gain(opp, old) - 4.0) : 0.0;
        double old_val = (old == hidden) ? H_EST : double(old);
        int c = k - k % 3;
        int a = g[c + (k % 3 + 1) % 3], b = g[c + (k % 3 + 2) % 3];
        double pair_bonus = (a == x || b == x) ? 2.5 : 0.0;
        double net = deny_val + (old_val - double(x)) + pair_bonus - out_feed;
        if (net > best_net) {
            best_net = net;
            best_slot = k;
        }
    }
    return best_slot;
}

// --- MAIN POLICY ENTRY ---
inline arena::Action move_impl(const arena::View& v) {
    // SECTION 1: OPENING (reveal two cards in two different columns)
    if (v.phase == arena::Phase::opening) {
        for (int k = 0; k < 12; ++k) {
            if (v.own()[k] != hidden) return {arena::Kind::reveal, 3};
        }
        return {arena::Kind::reveal, 0};
    }

    // SECTION 5: FINAL REPLY
    if (v.closer >= 0) return decide_final_reply(v);

    const Grid& g = v.own();
    const Grid& opp = v.opp();
    const int h = count_hidden(g);
    const int o = count_hidden(opp);
    const int quiet = current_quiet(v);

    // SECTION 4: CLOSING ZONE (h == 1)
    if (h == 1) return decide_closing_h1(v, quiet);

    // SECTION 3: ORDINARY & TACTICAL PLAY (h >= 2)
    bool is_drawn = (v.phase == arena::Phase::drawn);
    int x = is_drawn ? v.drawn : v.top();
    double my_est = est_total(g);
    double opp_est = est_total(opp);

    // Anti-stall fallback at h >= 2
    if (quiet >= 56) {
        int fl = best_flip_slot(g);
        int bl = best_blind_slot(g, x);
        if (!is_drawn) {
            if (x <= 2) return {arena::Kind::take, bl};
            if (v.stock_size > 0) return {arena::Kind::draw, -1};
            return {arena::Kind::take, bl};
        }
        return (x <= 2) ? arena::Action{arena::Kind::exchange, bl} : arena::Action{arena::Kind::reject, fl};
    }

    int H = -3;
    int H_slot = best_high_slot(g, opp, false, false, H);
    if (H_slot < 0) H_slot = best_high_slot(g, opp, false, true, H);

    int blind_slot = best_blind_slot(g, x);
    int flip_slot = best_flip_slot(g);

    // TACTIC 1: Immediate Positive Clear (3rd copy of r >= 1)
    if (x > 0) {
        auto my_pair = find_pair(g, x);
        if (my_pair.has) {
            bool good_clear = (x >= 3 && my_pair.clear_gain >= 6.0) || (x <= 2 && my_pair.clear_gain >= 10.0);
            if (good_clear) {
                auto opp_pair = find_pair(opp, x);
                if (!opp_pair.has) {
                    return {is_drawn ? arena::Kind::exchange : arena::Kind::take, my_pair.slot};
                }
                if (my_pair.odd_est >= opp_pair.odd_est + 2.0) {
                    return {is_drawn ? arena::Kind::exchange : arena::Kind::take, my_pair.slot};
                }
                if (is_drawn) {
                    if (my_pair.odd_est >= opp_pair.odd_est - 4.0) {
                        return {arena::Kind::exchange, my_pair.slot};
                    }
                    int bury = find_deny_bury_slot(g, opp, x);
                    if (bury >= 0) return {arena::Kind::exchange, bury};
                    return {arena::Kind::exchange, my_pair.slot};
                }
            }
        }
    }

    // TACTIC 2: Pair Building (2nd copy of rank 3..12 in twin's column, outside vault columns)
    bool opp_sprint = (o == 1 && opp_est <= my_est + 6.0) || (o == 2 && opp_est <= my_est + 2.0);
    if (!opp_sprint && x >= 3 && h >= 3 && !find_pair(g, x).has) {
        int max_cost = is_drawn ? 4 : 2;
        if (x >= 11) max_cost += 2;
        else if (x >= 9) max_cost += 1;
        // If opponent already holds a pair of x, only mirror-build if break-even or better.
        if (opp_has_pos_pair(opp, x)) max_cost = 0;

        int pslot = -1;
        double best_sav = -1e9;
        for (int c = 0; c < 12; c += 3) {
            int a = g[c], b = g[c + 1], d = g[c + 2];
            if (a == empty_slot) continue;
            if ((a == x) + (b == x) + (d == x) != 1) continue;
            for (int j = 0; j < 3; ++j) {
                int k = c + j;
                int old = g[k];
                if (old == x || old == empty_slot) continue;
                if (old < hidden && (is_in_own_pos_pair(g, k) || opp_has_pos_pair(opp, old))) continue;
                int third = (g[c + (j + 1) % 3] == x) ? g[c + (j + 2) % 3] : g[c + (j + 1) % 3];
                if (third < hidden && third <= 2) continue; // Don't build inside a vault column!
                double sav = ((old == hidden) ? H_EST : double(old)) - double(x);
                if (sav >= -double(max_cost) && sav > best_sav) {
                    best_sav = sav;
                    pslot = k;
                }
            }
        }
        if (pslot >= 0) return {is_drawn ? arena::Kind::exchange : arena::Kind::take, pslot};
    }

    // PLACEMENT THRESHOLD: Exposed-first patience (preserve hidden cards!)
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

        if (take) return {arena::Kind::take, place_slot};
        if (v.stock_size > 0) return {arena::Kind::draw, -1};
        return {arena::Kind::take, place_slot};
    } else {
        bool keep = false;
        if (x <= 2) keep = true;
        else if (x == 3 && H_slot >= 0 && H >= 9) { keep = true; place_slot = H_slot; }
        else if (h2_buffer && H_slot >= 0 && x <= 4 && H - x >= 5) { keep = true; place_slot = H_slot; }
        else if (opp_sprint && H_slot >= 0 && x <= H - 4) { keep = true; place_slot = H_slot; }

        if (keep) return {arena::Kind::exchange, place_slot};

        // TACTIC 3: Anti-Feed Denial before rejecting
        int bury = find_deny_bury_slot(g, opp, x);
        if (bury >= 0) return {arena::Kind::exchange, bury};

        return {arena::Kind::reject, flip_slot};
    }
}

}  // namespace gemini

inline arena::Action gemini_move(const arena::View& v) {
    arena::Action act = gemini::move_impl(v);
    if (!v.legal(act)) {
        auto legal = v.actions();
        return legal.front();
    }
    return act;
}
