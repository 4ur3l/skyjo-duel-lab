#pragma once
// Skyjo V3 META Champion Policy ("Exact-Count Pair-Vault & Endgame DP")
// Frozen after multi-opponent development tuning on disjoint dev seeds (3000000000..3099999999).
//
// Clean, modular, human-explainable 1v1 Skyjo strategy:
//   1. Exact card counting from v.hidden_counts and v.stock_counts (dynamic hidden/stock means
//      and variances, post-recycle stock separation, copy- & horizon-scaled pair-building
//      budgets, copy-weighted blind flips, and dead-pair rescue when 0 copies remain unseen).
//   2. Exact 1-step h <= 2 final-reply DP over actual remaining hidden/stock card counts using
//      a unified continuous 100-point match-equity function on [-1000, +1000], exact (a,a,?)
//      and (a,?,?) final-reveal column-clear math, Priority 1 guaranteed match-win guard, and
//      exact 15-rank Phase::pile stock EV over v.stock_counts.
//   3. Exact h == 1 closing zone: exact 15-rank blind-flip expectation over v.hidden_counts,
//      exact 1-ply opponent final-reply gain model over v.stock_counts, exact opponent
//      final_column_ev, opponent-aware low-card discard denial, exact 15-rank Phase::pile
//      stock EV with continuation bias, and smooth anti-stall ramp (0 stalls guaranteed).
//   4. Mid-game (h >= 2) low-card (-2..1) and pair discard denial with all 4 V2 audit fixes.

#include "../engine.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace skyjo {
namespace v3_meta {

// ============================================================================
// Named strategic constants (frozen from disjoint dev block 3000000000+)
// ============================================================================

struct Params {
    // Unified 100-point scoreboard match-equity model
    double sigma_one_round = 22.0;
    double pts_per_round = 25.0;
    double logistic_k = 1.702;

    // Mid-game pair-building & low-card denial
    double mid_hidden_est = 5.0;          // Stable mid-game ordinary-table reference
    double pair_ref_copies = 7.0;         // Reference remaining stock copies
    double pair_horizon_div = 5.0;        // Remaining-turn horizon divisor min(h, o) / 5
    double pair_horizon_min = 0.50;       // Late mid-game horizon floor
    double pair_horizon_max = 1.80;       // Early-game abundant-copy horizon cap
    double pair_scale_min = 0.25;         // Minimum budget multiplier when >= 1 copy remains
    double pair_scale_max = 2.25;         // Maximum budget multiplier
    double low_feed_weight = 0.45;        // Mid-game low-card (-2..1) discard denial weight

    // Closing zone (h == 1)
    double close_dbl_weight = 1.75;       // Doubling risk penalty multiplier
    double close_tempo_base = -0.5;       // Base closing tempo adjustment
    double close_tempo_nonpos = 2.5;      // Bonus when closing <= 0 (immune to doubling)
    double close_pile_draw_bias = 1.5;    // Continuation/optionality bias for drawing at h==1
    double close_low_feed_weight = 0.50;  // Opponent-aware low-card discard denial at h==1

    // Anti-stall ramp (0 stalls well below 96-turn limit)
    int quiet_ramp_start = 24;
    double quiet_ramp_slope = 0.6;
    int quiet_hard_limit = 56;
};

constexpr Params kDefaultParams{};

// ============================================================================
// Card-counting statistics & board helpers
// ============================================================================

struct DeckStats {
    double mu_h = kDeckMean;
    double var_h = 16.0;
    double mu_s = kDeckMean;
    int h_n = 0;
    int s_n = 0;
};

inline DeckStats compute_stats(const Counts& h_counts, const Counts& s_counts) {
    DeckStats st;
    int hn = 0;
    double hsum = 0.0;
    double hsum2 = 0.0;
    for (int i = 0; i < kNumRanks; ++i) {
        int c = h_counts[i];
        if (c <= 0) continue;
        double r = static_cast<double>(i - 2);
        hn += c;
        hsum += c * r;
        hsum2 += c * r * r;
    }
    st.h_n = hn;
    if (hn > 0) {
        st.mu_h = hsum / static_cast<double>(hn);
        st.var_h = std::max(1.0, (hsum2 / static_cast<double>(hn)) - st.mu_h * st.mu_h);
    }
    int sn = 0;
    double ssum = 0.0;
    for (int i = 0; i < kNumRanks; ++i) {
        int c = s_counts[i];
        if (c <= 0) continue;
        sn += c;
        ssum += c * static_cast<double>(i - 2);
    }
    st.s_n = sn;
    st.mu_s = (sn > 0) ? (ssum / static_cast<double>(sn)) : st.mu_h;
    return st;
}

inline int exposed_sum(const Grid& g) {
    int s = 0;
    for (int x : g) {
        if (x < kHidden) s += x;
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

inline Grid apply_exchange(Grid g, int slot, int x) {
    g[slot] = x;
    int c = slot - slot % 3;
    if (g[c] < kHidden && g[c] == g[c + 1] && g[c] == g[c + 2]) {
        g[c] = g[c + 1] = g[c + 2] = kEmptySlot;
    }
    return g;
}

struct PairInfo {
    bool has = false;
    int slot = -1;
    double clear_gain = 0.0;
    double odd_est = 0.0;
};

inline PairInfo find_pair(const Grid& g, int rank, double mu_h) {
    PairInfo best;
    for (int c = 0; c < kBoardSize; c += 3) {
        int a = g[c], b = g[c + 1], d = g[c + 2];
        if (a == kEmptySlot) continue;
        if ((a == rank) + (b == rank) + (d == rank) == 2) {
            int odd_slot = (a != rank) ? c : (b != rank ? c + 1 : c + 2);
            int odd_val = g[odd_slot];
            double oe = (odd_val == kHidden) ? mu_h : static_cast<double>(odd_val);
            double gain = 2.0 * static_cast<double>(rank) + oe;
            if (!best.has || gain > best.clear_gain) {
                best = {true, odd_slot, gain, oe};
            }
        }
    }
    return best;
}

inline double opp_feed_gain(const Grid& opp, int rank, double mu_h) {
    if (rank <= 0 || rank > kMaxRank) return 0.0;
    auto info = find_pair(opp, rank, mu_h);
    return info.has ? info.clear_gain : 0.0;
}

inline double low_card_feed_cost(const Grid& opp, int rank, double mu_h, double weight) {
    if (rank > 1 || rank < kMinRank) return 0.0;
    double opp_hi = std::max(static_cast<double>(highest_exposed(opp)), mu_h);
    double opp_saving = std::max(0.0, opp_hi - static_cast<double>(rank) - 3.5);
    return weight * opp_saving;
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

// Highest exposed card safe to discard (avoids live own pairs and opponent pairs;
// allows breaking a dead own pair when 0 unseen copies remain).
inline int best_high_slot(const Grid& g, const Grid& opp, const Counts& unseen,
                          bool allow_break_pair, bool allow_feed, int& out_rank) {
    int best_slot = -1;
    int best_rank = kMinRank - 1;
    int best_prio = -9999;
    for (int k = 0; k < kBoardSize; ++k) {
        int val = g[k];
        if (val >= kHidden) continue;
        if (!allow_break_pair && is_in_own_pos_pair(g, k) && unseen[rank_index(val)] > 0) {
            continue;
        }
        if (!allow_feed && has_positive_pair(opp, val)) continue;
        int prio = replace_col_priority(g, k);
        if (val > best_rank || (val == best_rank && prio > best_prio)) {
            best_rank = val;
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

// Copy-weighted smart flip: never flip under an existing pair when avoidable;
// prefer flipping beside positive neighbors with higher rank * remaining hidden copies.
inline int best_flip_slot(const Grid& g, const Counts& h_counts) {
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
            int pos_w = 0;
            if (a < kHidden && a > 0) pos_w += a * (2 + h_counts[rank_index(a)]);
            if (b < kHidden && b > 0) pos_w += b * (2 + h_counts[rank_index(b)]);
            bool has_neg = (a < kHidden && a < 0) || (b < kHidden && b < 0);
            int keepers = (a < kHidden && a <= 2) + (b < kHidden && b <= 2);
            sc += pos_w * 2;
            if (keepers > 0 && pos_w == 0) sc -= 200;
            if (has_neg) sc -= 100;
        }
        if (sc > best_score) {
            best_score = sc;
            best = k;
        }
    }
    return best;
}

// ============================================================================
// Unified 100-point scoreboard match equity on [-1000, +1000]
// ============================================================================

inline double match_equity_from_totals(int m_tot, int o_tot, const Params& p) {
    if (m_tot >= kMatchTarget || o_tot >= kMatchTarget) {
        if (m_tot < o_tot) return 1000.0 + static_cast<double>(o_tot - m_tot) * 0.001;
        if (m_tot == o_tot) return 0.0;
        return -1000.0 + static_cast<double>(o_tot - m_tot) * 0.001;
    }
    double diff = static_cast<double>(o_tot - m_tot);
    double rem_min = static_cast<double>(std::min(kMatchTarget - m_tot, kMatchTarget - o_tot));
    double rem_rounds = 1.0 + std::max(0.0, rem_min - 15.0) / p.pts_per_round;
    double sigma = p.sigma_one_round * std::sqrt(rem_rounds);
    double p_win = 1.0 / (1.0 + std::exp(-p.logistic_k * diff / sigma));
    return 2000.0 * (p_win - 0.5);
}

inline double reply_terminal_equity(int my_pts, int opp_pts, int my_m, int opp_m, const Params& p) {
    int o_pts = (opp_pts > 0 && opp_pts >= my_pts) ? 2 * opp_pts : opp_pts;
    return match_equity_from_totals(my_m + my_pts, opp_m + o_pts, p);
}

inline double normal_cdf(double z) {
    return 0.5 * std::erfc(-z * 0.7071067811865475244);
}

// ============================================================================
// SECTION 5: EXACT FINAL-REPLY DP (h == 0, h == 1, h == 2 exact over hidden_counts)
// ============================================================================

inline double final_reply_eval(const Grid& g, int opp_pts, int my_m, int opp_m,
                               const Counts& h_counts, const Params& p) {
    int hidden_slots[kBoardSize];
    int h = 0;
    int exp_s = 0;
    for (int k = 0; k < kBoardSize; ++k) {
        if (g[k] == kHidden) {
            hidden_slots[h++] = k;
        } else if (g[k] != kEmptySlot) {
            exp_s += g[k];
        }
    }

    if (h == 0) return reply_terminal_equity(exp_s, opp_pts, my_m, opp_m, p);

    int h_n = count_sum(h_counts);
    if (h == 1 && h_n > 0) {
        int s0 = hidden_slots[0];
        int c = s0 - s0 % 3;
        int a = g[c + (s0 % 3 + 1) % 3];
        int b = g[c + (s0 % 3 + 2) % 3];
        double ev = 0.0;
        double inv_n = 1.0 / static_cast<double>(h_n);
        for (int i = 0; i < kNumRanks; ++i) {
            int cnt = h_counts[i];
            if (cnt <= 0) continue;
            int r = i - 2;
            int my_pts = exp_s + r - ((a == r && b == r) ? 3 * r : 0);
            ev += (static_cast<double>(cnt) * inv_n) *
                  reply_terminal_equity(my_pts, opp_pts, my_m, opp_m, p);
        }
        return ev;
    }

    if (h == 2 && h_n >= 2) {
        int s0 = hidden_slots[0];
        int s1 = hidden_slots[1];
        int c0 = s0 - s0 % 3;
        int c1 = s1 - s1 % 3;
        bool same_col = (c0 == c1);
        int exp_in_same = kEmptyCard;
        int a0 = kEmptyCard, b0 = kEmptyCard;
        int a1 = kEmptyCard, b1 = kEmptyCard;
        if (same_col) {
            for (int j = 0; j < 3; ++j) {
                int idx = c0 + j;
                if (idx != s0 && idx != s1) exp_in_same = g[idx];
            }
        } else {
            a0 = g[c0 + (s0 % 3 + 1) % 3];
            b0 = g[c0 + (s0 % 3 + 2) % 3];
            a1 = g[c1 + (s1 % 3 + 1) % 3];
            b1 = g[c1 + (s1 % 3 + 2) % 3];
        }

        double ev = 0.0;
        double inv_denom = 1.0 / (static_cast<double>(h_n) * static_cast<double>(h_n - 1));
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
                    if (r0 == exp_in_same && r1 == exp_in_same) my_pts -= 3 * exp_in_same;
                } else {
                    if (a0 == r0 && b0 == r0) my_pts -= 3 * r0;
                    if (a1 == r1 && b1 == r1) my_pts -= 3 * r1;
                }
                double prob = static_cast<double>(ci) * static_cast<double>(cj) * inv_denom;
                ev += prob * reply_terminal_equity(my_pts, opp_pts, my_m, opp_m, p);
            }
        }
        return ev;
    }

    // h >= 3: exact column EV (incl. final-reveal clears) + 7-point Gaussian quadrature
    DeckStats st = compute_stats(h_counts, h_counts);
    double mean_pts = 0.0;
    for (int col = 0; col < kBoardSize; col += 3) {
        mean_pts += final_column_ev(g[col], g[col + 1], g[col + 2], h_counts, st.h_n, st.mu_h);
    }
    double sigma = std::sqrt(static_cast<double>(h) * st.var_h);

    static constexpr double kOffsets[7] = {-1.80, -1.15, -0.55, 0.0, 0.55, 1.15, 1.80};
    static constexpr double kWeights[7] = {0.055, 0.125, 0.200, 0.240, 0.200, 0.125, 0.055};
    double ev = 0.0;
    for (int q = 0; q < 7; ++q) {
        int sample_pts = static_cast<int>(std::lround(mean_pts + kOffsets[q] * sigma));
        ev += kWeights[q] * reply_terminal_equity(sample_pts, opp_pts, my_m, opp_m, p);
    }
    return std::clamp(ev, -999.5, 999.5);
}

// Fast precomputed 1D distribution of the 2 hidden slots' net contribution when h == 2.
// Full reachable support: two [12,12,?] clears give -24 + -24 = -48; two 12s without clear give +24.
struct HiddenPairDist {
    static constexpr int kMinVal = -48;
    static constexpr int kMaxVal = 30;
    static constexpr int kSize = kMaxVal - kMinVal + 1;
    std::array<double, kSize> prob{};
    int s0 = -1, s1 = -1;
    int col0 = -1, col1 = -1;
    bool valid = false;

    void build(const Grid& g, const Counts& h_counts) {
        prob.fill(0.0);
        valid = false;
        int h = 0;
        for (int k = 0; k < kBoardSize; ++k) {
            if (g[k] == kHidden) {
                if (h == 0) s0 = k;
                else if (h == 1) s1 = k;
                ++h;
            }
        }
        int h_n = count_sum(h_counts);
        if (h != 2 || h_n < 2) return;
        col0 = s0 - s0 % 3;
        col1 = s1 - s1 % 3;
        bool same_col = (col0 == col1);
        int exp_in_same = kEmptyCard;
        int a0 = kEmptyCard, b0 = kEmptyCard;
        int a1 = kEmptyCard, b1 = kEmptyCard;
        if (same_col) {
            for (int j = 0; j < 3; ++j) {
                int idx = col0 + j;
                if (idx != s0 && idx != s1) exp_in_same = g[idx];
            }
        } else {
            a0 = g[col0 + (s0 % 3 + 1) % 3];
            b0 = g[col0 + (s0 % 3 + 2) % 3];
            a1 = g[col1 + (s1 % 3 + 1) % 3];
            b1 = g[col1 + (s1 % 3 + 2) % 3];
        }
        double inv_denom = 1.0 / (static_cast<double>(h_n) * static_cast<double>(h_n - 1));
        for (int i = 0; i < kNumRanks; ++i) {
            int ci = h_counts[i];
            if (ci <= 0) continue;
            int r0 = i - 2;
            for (int j = 0; j < kNumRanks; ++j) {
                int cj = (i == j) ? (ci - 1) : h_counts[j];
                if (cj <= 0) continue;
                int r1 = j - 2;
                int contrib = r0 + r1;
                if (same_col) {
                    if (r0 == exp_in_same && r1 == exp_in_same) contrib -= 3 * exp_in_same;
                } else {
                    if (a0 == r0 && b0 == r0) contrib -= 3 * r0;
                    if (a1 == r1 && b1 == r1) contrib -= 3 * r1;
                }
                int idx = contrib - kMinVal;
                if (idx < 0 || idx >= kSize) {
                    throw std::logic_error("HiddenPairDist contribution out of bounds");
                }
                prob[idx] += static_cast<double>(ci) * static_cast<double>(cj) * inv_denom;
            }
        }
        valid = true;
    }

    double eval_with_exposed_sum(int exp_s, int opp_pts, int my_m, int opp_m,
                                 const Params& p) const {
        double ev = 0.0;
        for (int i = 0; i < kSize; ++i) {
            if (prob[i] <= 0.0) continue;
            ev += prob[i] * reply_terminal_equity(exp_s + (i + kMinVal), opp_pts, my_m, opp_m, p);
        }
        return ev;
    }
};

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
            if (!((m_tot >= kMatchTarget || o_tot >= kMatchTarget) && m_tot < o_tot)) return false;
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

inline Action decide_final_reply(const View& v, const Params& p) {
    const Grid& g = v.me_board();
    int opp_pts = exposed_sum(v.opp_board());
    int my_m = v.me_score();
    int opp_m = v.opp_score();
    int h = count_hidden(g);
    bool is_drawn = (v.phase == Phase::drawn);
    int incoming = is_drawn ? v.drawn : v.top();

    // Priority 1: Lock in any 100% guaranteed match win immediately (pile or drawn).
    {
        Action best_win{Kind::draw, -1};
        double best_win_score = -1e18;
        for (int k = 0; k < kBoardSize; ++k) {
            if (g[k] == kEmptySlot) continue;
            Grid after = apply_exchange(g, k, incoming);
            double margin = 0.0;
            if (is_guaranteed_match_win(after, opp_pts, my_m, opp_m, v.hidden_counts, margin)) {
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

    auto eval_best_for_card = [&](int card, bool allow_reject, const Counts& h_counts,
                                  Action& out_act) -> double {
        HiddenPairDist pair_dist;
        if (h == 2) pair_dist.build(g, h_counts);

        Action best{allow_reject ? Kind::exchange : Kind::take, -1};
        double best_v = -1e18;
        for (int k = 0; k < kBoardSize; ++k) {
            if (g[k] == kEmptySlot) continue;
            Grid after = apply_exchange(g, k, card);
            double val = 0.0;
            int col = k - k % 3;
            if (pair_dist.valid && g[k] != kHidden && col != pair_dist.col0 &&
                col != pair_dist.col1) {
                val = pair_dist.eval_with_exposed_sum(exposed_sum(after), opp_pts, my_m, opp_m, p);
            } else {
                val = final_reply_eval(after, opp_pts, my_m, opp_m, h_counts, p);
            }
            if (val > best_v) {
                best_v = val;
                best = {allow_reject ? Kind::exchange : Kind::take, k};
            }
        }
        if (allow_reject) {
            int flip_k = -1;
            for (int k = 0; k < kBoardSize; ++k) {
                if (g[k] == kHidden) {
                    flip_k = k;
                    break;
                }
            }
            if (flip_k >= 0) {
                double val = pair_dist.valid
                                 ? pair_dist.eval_with_exposed_sum(exposed_sum(g), opp_pts, my_m,
                                                                   opp_m, p)
                                 : final_reply_eval(g, opp_pts, my_m, opp_m, h_counts, p);
                if (val > best_v) {
                    best_v = val;
                    best = {Kind::reject, flip_k};
                }
            }
        }
        out_act = best;
        return best_v;
    };

    if (is_drawn) {
        Action best{};
        (void)eval_best_for_card(v.drawn, true, v.hidden_counts, best);
        return best;
    }

    // Phase::pile on Final Reply: exact 15-rank stock EV over v.stock_counts
    Action best_take{};
    double best_take_v = eval_best_for_card(v.top(), false, v.hidden_counts, best_take);
    if (v.stock_size <= 0) return best_take;

    int s_n = count_sum(v.stock_counts);
    if (s_n <= 0) return best_take;

    double stock_ev = 0.0;
    double inv_sn = 1.0 / static_cast<double>(s_n);
    for (int i = 0; i < kNumRanks; ++i) {
        int sc = v.stock_counts[i];
        if (sc <= 0) continue;
        Counts next_h = v.hidden_counts;
        if (!v.recycled && next_h[i] > 0) --next_h[i];
        Action dummy{};
        double val = eval_best_for_card(i - 2, true, next_h, dummy);
        stock_ev += (static_cast<double>(sc) * inv_sn) * val;
    }

    if (best_take_v > stock_ev + 1e-9) return best_take;
    return {Kind::draw, -1};
}

// ============================================================================
// SECTION 4: EXACT CLOSING ZONE (h == 1 hidden card remaining)
// ============================================================================

// Exact 1-card raw improvement opponent gets on final reply from receiving card `r`,
// comparing exact before-and-after column expected scores under `h_counts`.
inline double opp_reply_card_gain(const Grid& opp, int r, const Counts& h_counts, int h_n,
                                  double mu_h) {
    double best = 0.0;
    for (int col = 0; col < kBoardSize; col += 3) {
        if (opp[col] == kEmptySlot) continue;
        double before_ev =
            final_column_ev(opp[col], opp[col + 1], opp[col + 2], h_counts, h_n, mu_h);
        for (int j = 0; j < 3; ++j) {
            int c0 = (j == 0) ? r : opp[col];
            int c1 = (j == 1) ? r : opp[col + 1];
            int c2 = (j == 2) ? r : opp[col + 2];
            double after_ev = final_column_ev(c0, c1, c2, h_counts, h_n, mu_h);
            double gain = before_ev - after_ev;
            if (gain > best) best = gain;
        }
    }
    return best;
}

inline double compute_opp_draw_reply_gain(const Grid& opp, const Counts& s_counts, int s_n,
                                          const Counts& h_counts, bool recycled) {
    if (s_n <= 0) return 0.0;
    double ev = 0.0;
    double inv = 1.0 / static_cast<double>(s_n);
    int base_hn = count_sum(h_counts);
    double base_mu = mean_counts(h_counts);
    for (int i = 0; i < kNumRanks; ++i) {
        if (s_counts[i] <= 0) continue;
        double gain = 0.0;
        if (!recycled && h_counts[i] > 0) {
            Counts next_h = h_counts;
            --next_h[i];
            int next_hn = base_hn - 1;
            double next_mu = mean_counts(next_h);
            gain = opp_reply_card_gain(opp, i - 2, next_h, next_hn, next_mu);
        } else {
            gain = opp_reply_card_gain(opp, i - 2, h_counts, base_hn, base_mu);
        }
        ev += (static_cast<double>(s_counts[i]) * inv) * gain;
    }
    return ev;
}

inline double closing_adjust_exact(const View& v, double s_exact, int d_out, const Counts& h_counts,
                                   const DeckStats& st, double opp_est, double opp_draw_gain,
                                   const Params& p) {
    const Grid& opp = v.opp_board();
    int o = count_hidden(opp);

    double take_g = (d_out >= kMinRank && d_out <= kMaxRank)
                        ? opp_reply_card_gain(opp, d_out, h_counts, st.h_n, st.mu_h)
                        : 0.0;
    double reply_gain = std::max(opp_draw_gain, take_g);
    double opp_after = opp_est - reply_gain;

    double sigma_opp = std::sqrt(static_cast<double>(o) * st.var_h + 16.0);
    double p_dbl = (s_exact > 0.0) ? normal_cdf((s_exact + 0.5 - opp_after) / sigma_opp) : 0.0;
    double dbl_pen = p.close_dbl_weight * p_dbl * std::max(0.0, s_exact);
    double tempo = p.close_tempo_base + (s_exact <= 0.0 ? p.close_tempo_nonpos : 0.0);

    double match_adj = 0.0;
    int my_m = v.me_score();
    int opp_m = v.opp_score();
    if (opp_m + opp_after >= 100.0 && my_m + s_exact + dbl_pen < opp_m + opp_after - 3.0) {
        match_adj += 8.0;
    }
    if (s_exact > 0.0 && my_m + 2.0 * s_exact >= 100.0 &&
        my_m + 2.0 * s_exact >= opp_m + opp_after) {
        match_adj -= p_dbl * 14.0;
    }
    if (my_m + s_exact >= 100.0 && my_m + s_exact >= opp_m + opp_after - 2.0) {
        match_adj -= 12.0;
    }
    return tempo - dbl_pen + match_adj;
}

inline Action decide_closing_h1(const View& v, const DeckStats& st, const Params& p) {
    const Grid& g = v.me_board();
    const Grid& opp = v.opp_board();
    int hslot = -1;
    for (int k = 0; k < kBoardSize; ++k) {
        if (g[k] == kHidden) {
            hslot = k;
            break;
        }
    }

    double stall_pen = 0.0;
    if (v.quiet >= p.quiet_ramp_start) {
        stall_pen = static_cast<double>(v.quiet - p.quiet_ramp_start) * p.quiet_ramp_slope;
    }
    if (v.quiet >= p.quiet_hard_limit) stall_pen += 100.0;

    int base_exp = exposed_sum(g);
    int c_h = hslot - hslot % 3;
    int ha = g[c_h + (hslot % 3 + 1) % 3];
    int hb = g[c_h + (hslot % 3 + 2) % 3];
    int opp_hi = highest_exposed(opp);

    auto feed_cost = [&](int rank, double mu_h) -> double {
        double cost = 0.0;
        if (rank > 0 && rank <= kMaxRank) {
            double fg = opp_feed_gain(opp, rank, mu_h);
            if (fg > 4.0) cost += 0.75 * (fg - 4.0);
        }
        if (rank <= 2 && rank >= kMinRank) {
            double hi = std::max(static_cast<double>(opp_hi), mu_h);
            double opp_save = std::max(0.0, hi - static_cast<double>(rank) - 3.0);
            cost += std::max(2.5 - static_cast<double>(rank), p.close_low_feed_weight * opp_save);
        }
        return cost;
    };

    auto eval_h1_card = [&](int card, bool allow_reject, const Counts& h_counts,
                            const Counts& s_counts, const DeckStats& cur_st, double opp_est,
                            double opp_dg, Action& out_act) -> double {
        // Option A: Best exposed swap (stays at h == 1 without closing).
        // Hard guard at quiet >= quiet_hard_limit forbids exposed swaps so h==1 always closes.
        int best_exp_slot = -1;
        double best_exp_val = -1e18;
        if (v.quiet < p.quiet_hard_limit) {
            for (int k = 0; k < kBoardSize; ++k) {
                int old = g[k];
                if (old == kEmptySlot || k == hslot) continue;
                int c = k - k % 3;
                int a = g[c + (k % 3 + 1) % 3];
                int b = g[c + (k % 3 + 2) % 3];
                bool clears = (a == card && b == card);
                double raw = static_cast<double>(old - card) +
                             (clears ? 3.0 * static_cast<double>(card) : 0.0);
                int d_out = clears ? card : old;
                double fcost = feed_cost(d_out, cur_st.mu_h);
                double pair_pen = (!clears && is_in_own_pos_pair(g, k)) ? 2.5 : 0.0;
                double val = raw - fcost - pair_pen - stall_pen;
                if (val > best_exp_val) {
                    best_exp_val = val;
                    best_exp_slot = k;
                }
            }
        }

        // Option B: Close by exchanging card into hslot (exact closing score + outgoing rank dist)
        bool close_clears = (ha == card && hb == card);
        double close_ex_raw = cur_st.mu_h - static_cast<double>(card) +
                              (close_clears ? 3.0 * static_cast<double>(card) : 0.0);
        int s_close = base_exp + card - (close_clears ? 3 * card : 0);
        double close_ex_adj = 0.0;
        if (cur_st.h_n <= 0) {
            close_ex_adj = closing_adjust_exact(v, static_cast<double>(s_close),
                                                close_clears ? card : kEmptyCard, h_counts, cur_st,
                                                opp_est, opp_dg, p);
        } else {
            double inv_n = 1.0 / static_cast<double>(cur_st.h_n);
            for (int i = 0; i < kNumRanks; ++i) {
                int cnt = h_counts[i];
                if (cnt <= 0) continue;
                int out_r = close_clears ? card : (i - 2);
                Counts rem_h = h_counts;
                --rem_h[i];
                Counts rem_s = s_counts;
                if (!v.recycled && rem_s[i] > 0) --rem_s[i];
                DeckStats rem_st = compute_stats(rem_h, rem_s);
                double rem_opp_est = 0.0;
                for (int col = 0; col < kBoardSize; col += 3) {
                    rem_opp_est += final_column_ev(opp[col], opp[col + 1], opp[col + 2], rem_h,
                                                   rem_st.h_n, rem_st.mu_h);
                }
                double rem_opp_dg =
                    compute_opp_draw_reply_gain(opp, rem_s, rem_st.s_n, rem_h, v.recycled);
                close_ex_adj +=
                    (static_cast<double>(cnt) * inv_n) *
                    closing_adjust_exact(v, static_cast<double>(s_close), out_r, rem_h, rem_st,
                                         rem_opp_est, rem_opp_dg, p);
            }
        }
        double close_ex_val = close_ex_raw + close_ex_adj;

        double best_val = close_ex_val;
        out_act = {allow_reject ? Kind::exchange : Kind::take, hslot};
        if (best_exp_slot >= 0 && best_exp_val > best_val) {
            best_val = best_exp_val;
            out_act = {allow_reject ? Kind::exchange : Kind::take, best_exp_slot};
        }

        // Option C (drawn): Reject card and blind-flip hslot (exact 15-rank expectation)
        if (allow_reject) {
            double flip_val = 0.0;
            if (cur_st.h_n > 0) {
                double inv_n = 1.0 / static_cast<double>(cur_st.h_n);
                for (int i = 0; i < kNumRanks; ++i) {
                    int cnt = h_counts[i];
                    if (cnt <= 0) continue;
                    int r = i - 2;
                    bool nat = (ha == r && hb == r);
                    double raw_r = cur_st.mu_h - static_cast<double>(r) +
                                   (nat ? 3.0 * static_cast<double>(r) : 0.0);
                    int s_r = base_exp + r - (nat ? 3 * r : 0);
                    int d_out = nat ? r : card;
                    Counts rem_h = h_counts;
                    --rem_h[i];
                    Counts rem_s = s_counts;
                    if (!v.recycled && rem_s[i] > 0) --rem_s[i];
                    DeckStats rem_st = compute_stats(rem_h, rem_s);
                    double rem_opp_est = 0.0;
                    for (int col = 0; col < kBoardSize; col += 3) {
                        rem_opp_est += final_column_ev(opp[col], opp[col + 1], opp[col + 2], rem_h,
                                                       rem_st.h_n, rem_st.mu_h);
                    }
                    double rem_opp_dg =
                        compute_opp_draw_reply_gain(opp, rem_s, rem_st.s_n, rem_h, v.recycled);
                    flip_val += (static_cast<double>(cnt) * inv_n) *
                                (raw_r + closing_adjust_exact(v, static_cast<double>(s_r), d_out,
                                                              rem_h, rem_st, rem_opp_est,
                                                              rem_opp_dg, p));
                }
            } else {
                flip_val = closing_adjust_exact(v, static_cast<double>(base_exp) + cur_st.mu_h,
                                                card, h_counts, cur_st, opp_est, opp_dg, p);
            }
            if (flip_val > best_val) {
                best_val = flip_val;
                out_act = {Kind::reject, hslot};
            }
        }
        return best_val;
    };

    double opp_est_now = 0.0;
    for (int col = 0; col < kBoardSize; col += 3) {
        opp_est_now +=
            final_column_ev(opp[col], opp[col + 1], opp[col + 2], v.hidden_counts, st.h_n, st.mu_h);
    }
    double opp_dg_now =
        compute_opp_draw_reply_gain(opp, v.stock_counts, st.s_n, v.hidden_counts, v.recycled);

    if (v.phase == Phase::drawn) {
        Action best{};
        (void)eval_h1_card(v.drawn, true, v.hidden_counts, v.stock_counts, st, opp_est_now,
                           opp_dg_now, best);
        return best;
    }

    // Phase::pile at h == 1: exact 15-rank stock EV over v.stock_counts + continuation bias
    Action best_take{};
    double best_take_val = eval_h1_card(v.top(), false, v.hidden_counts, v.stock_counts, st,
                                        opp_est_now, opp_dg_now, best_take);
    if (v.stock_size <= 0 || st.s_n <= 0) return best_take;

    double stock_ev = 0.0;
    double inv_sn = 1.0 / static_cast<double>(st.s_n);
    for (int i = 0; i < kNumRanks; ++i) {
        int sc = v.stock_counts[i];
        if (sc <= 0) continue;
        Counts next_h = v.hidden_counts;
        Counts next_s = v.stock_counts;
        if (!v.recycled && next_h[i] > 0) --next_h[i];
        if (next_s[i] > 0) --next_s[i];
        DeckStats next_st = compute_stats(next_h, next_s);
        double next_opp_est = opp_est_now;
        if (!v.recycled) {
            next_opp_est = 0.0;
            for (int col = 0; col < kBoardSize; col += 3) {
                next_opp_est += final_column_ev(opp[col], opp[col + 1], opp[col + 2], next_h,
                                                next_st.h_n, next_st.mu_h);
            }
        }
        double next_opp_dg =
            compute_opp_draw_reply_gain(opp, next_s, next_st.s_n, next_h, v.recycled);
        Action dummy{};
        stock_ev += (static_cast<double>(sc) * inv_sn) *
                    eval_h1_card(i - 2, true, next_h, next_s, next_st, next_opp_est, next_opp_dg,
                                 dummy);
    }

    if (best_take_val > stock_ev + p.close_pile_draw_bias + 1e-9) return best_take;
    return {Kind::draw, -1};
}

// ============================================================================
// TACTIC 3: ANTI-FEED DENIAL BURY (self-clear excluded + low-card feed priced)
// ============================================================================

inline int find_deny_bury_slot(const Grid& g, const Grid& opp, int x, double mu_h,
                               const Params& p) {
    double opp_gain = opp_feed_gain(opp, x, mu_h);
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
        if (a == x && b == x) continue;  // Never self-clear: puts x right back on top!
        double out_feed = 0.0;
        if (old < kHidden) {
            out_feed += 0.75 * std::max(0.0, opp_feed_gain(opp, old, mu_h) - 4.0);
            out_feed += low_card_feed_cost(opp, old, mu_h, p.low_feed_weight);
        }
        double old_val = (old == kHidden) ? mu_h : static_cast<double>(old);
        double pair_bonus = (a == x || b == x) ? 2.5 : 0.0;
        double net = deny_val + (old_val - static_cast<double>(x)) + pair_bonus - out_feed;
        if (net > best_net) {
            best_net = net;
            best_slot = k;
        }
    }
    return best_slot;
}

// ============================================================================
// MAIN V3 META ENTRY POINT
// ============================================================================

inline Action move_impl(const View& v, const Params& p) {
    // SECTION 1: OPENING (reveal two cards in two different columns)
    if (v.phase == Phase::opening) {
        for (int k = 0; k < kBoardSize; ++k) {
            if (v.me_board()[k] != kHidden) return {Kind::reveal, 3};
        }
        return {Kind::reveal, 0};
    }

    // SECTION 5: EXACT FINAL REPLY
    if (v.closer >= 0) return decide_final_reply(v, p);

    const Grid& g = v.me_board();
    const Grid& opp = v.opp_board();
    const int h = count_hidden(g);
    const int o = count_hidden(opp);
    const DeckStats st = compute_stats(v.hidden_counts, v.stock_counts);

    // SECTION 4: EXACT CLOSING ZONE (h == 1)
    if (h == 1) return decide_closing_h1(v, st, p);

    // SECTION 3: CARD-COUNT-AWARE MID-GAME (h >= 2)
    bool is_drawn = (v.phase == Phase::drawn);
    int x = is_drawn ? v.drawn : v.top();
    double mu = p.mid_hidden_est;
    double my_est = expected_board_sum(g, mu);
    double opp_est = expected_board_sum(opp, mu);

    // Hard anti-stall fallback at h >= 2
    if (v.quiet >= p.quiet_hard_limit) {
        int fl = best_flip_slot(g, v.hidden_counts);
        int bl = best_blind_slot(g, x);
        if (!is_drawn) {
            if (x <= 2) return {Kind::take, bl};
            if (v.stock_size > 0) return {Kind::draw, -1};
            return {Kind::take, bl};
        }
        return (x <= 2) ? Action{Kind::exchange, bl} : Action{Kind::reject, fl};
    }

    int blind_slot = best_blind_slot(g, x);
    int flip_slot = best_flip_slot(g, v.hidden_counts);

    // Safe H (never bypass feed protection while a hidden slot exists; rescue dead pairs)
    int H = kMinRank - 1;
    int H_slot = best_high_slot(g, opp, v.unseen, false, false, H);
    if (H_slot < 0 && blind_slot < 0) {
        H_slot = best_high_slot(g, opp, v.unseen, false, true, H);
    }

    // TACTIC 1: Immediate Positive Clear (with low-card discard denial on 1s and 2s)
    if (x > 0) {
        auto my_pair = find_pair(g, x, mu);
        if (my_pair.has) {
            double low_feed = low_card_feed_cost(opp, x, mu, p.low_feed_weight);
            double net_gain = my_pair.clear_gain - low_feed;
            bool good_clear = (x >= 3 && net_gain >= 6.0) || (x <= 2 && net_gain >= 10.0);
            if (good_clear) {
                auto opp_pair = find_pair(opp, x, mu);
                if (!opp_pair.has || my_pair.odd_est >= opp_pair.odd_est + 2.0) {
                    return {is_drawn ? Kind::exchange : Kind::take, my_pair.slot};
                }
                if (is_drawn) {
                    if (my_pair.odd_est >= opp_pair.odd_est - 4.0) {
                        return {Kind::exchange, my_pair.slot};
                    }
                    int bury = find_deny_bury_slot(g, opp, x, mu, p);
                    if (bury >= 0) return {Kind::exchange, bury};
                    return {Kind::exchange, my_pair.slot};
                }
            }
        }
    }

    // TACTIC 2: Copy-Scaled & Horizon-Scaled Pair Building
    bool opp_sprint = (o == 1 && opp_est <= my_est + 6.0) || (o == 2 && opp_est <= my_est + 2.0);
    bool allow_t2 = !opp_sprint && x >= 3 && !find_pair(g, x, mu).has &&
                    (h >= 3 || (h == 2 && o >= 3));
    if (allow_t2) {
        double max_cost = is_drawn ? 4.0 : 2.0;
        if (x >= 11) max_cost += 2.0;
        else if (x >= 9) max_cost += 1.0;
        if (h == 2) max_cost = 0.0;  // Break-even only at h == 2

        if (has_positive_pair(opp, x)) {
            max_cost = 0.0;
        } else {
            int rem_unseen = v.unseen[rank_index(x)];
            int rem_stock = v.stock_counts[rank_index(x)];
            if (rem_unseen == 0) {
                max_cost = 0.0;  // Dead rank: never overpay for an unclearable pair
            } else {
                double copy_ratio = static_cast<double>(rem_stock) / p.pair_ref_copies;
                double density_boost =
                    (st.s_n > 0 && st.s_n < 100) ? std::min(1.25, 100.0 / static_cast<double>(st.s_n))
                                                 : 1.0;
                int min_ho = std::min(h, o);
                double horizon = std::clamp(static_cast<double>(min_ho) / p.pair_horizon_div,
                                            p.pair_horizon_min, p.pair_horizon_max);
                double scale = std::clamp(copy_ratio * std::sqrt(density_boost) * horizon,
                                          p.pair_scale_min, p.pair_scale_max);
                max_cost *= scale;
            }
        }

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
                if (old < kHidden && (is_in_own_pos_pair(g, k) || has_positive_pair(opp, old))) {
                    continue;
                }
                if (old < kHidden && old <= 2) continue;  // Protect vault keepers (-2..2)
                double sav =
                    ((old == kHidden) ? mu : static_cast<double>(old)) - static_cast<double>(x);
                if (sav >= -max_cost && sav > best_sav) {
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
        int bury = find_deny_bury_slot(g, opp, x, mu, p);
        if (bury >= 0) return {Kind::exchange, bury};

        return {Kind::reject, flip_slot};
    }
}

inline Action move(const View& v, const Params& p = kDefaultParams) {
    Action act = move_impl(v, p);
    if (!v.legal(act)) {
        auto legal = v.actions();
        if (legal.empty()) throw std::invalid_argument("v3_meta::move: no legal actions");
        return legal.front();
    }
    return act;
}

inline Bot bot(const Params& p = kDefaultParams) {
    return [p](const View& v) { return move(v, p); };
}

}  // namespace v3_meta
}  // namespace skyjo
