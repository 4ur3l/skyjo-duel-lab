// Interactive 1v1 Skyjo engine with live coach advice (JSON-line RPC over stdio).

#include "../engine.hpp"
#include "../policies/registry.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using namespace skyjo;

int pop_card(std::vector<int>& pile) {
    if (pile.empty()) throw std::logic_error("empty card pile");
    int card = pile.back();
    pile.pop_back();
    return card;
}

std::string json_escape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default: out.push_back(c); break;
        }
    }
    return out;
}

std::string fmt1(double x) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1) << x;
    return oss.str();
}

std::string fmt2(double x) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2) << x;
    return oss.str();
}

std::string slot_label(int slot) {
    if (slot < 0 || slot >= kBoardSize) return "none";
    return "Col " + std::to_string(slot / 3 + 1) + ", Row " + std::to_string(slot % 3 + 1);
}

std::string kind_str(Kind k) {
    switch (k) {
        case Kind::reveal: return "reveal";
        case Kind::take: return "take";
        case Kind::draw: return "draw";
        case Kind::exchange: return "exchange";
        case Kind::reject: return "reject";
    }
    return "draw";
}

bool parse_kind(const std::string& s, Kind& out) {
    if (s == "reveal") { out = Kind::reveal; return true; }
    if (s == "take") { out = Kind::take; return true; }
    if (s == "draw") { out = Kind::draw; return true; }
    if (s == "exchange") { out = Kind::exchange; return true; }
    if (s == "reject") { out = Kind::reject; return true; }
    return false;
}

// Tiny flat JSON string/int extractor for incoming RPC commands.
bool extract_json_string(const std::string& line, const std::string& key, std::string& out) {
    std::string pat = "\"" + key + "\"";
    size_t pos = line.find(pat);
    if (pos == std::string::npos) return false;
    pos = line.find(':', pos + pat.size());
    if (pos == std::string::npos) return false;
    pos = line.find('"', pos + 1);
    if (pos == std::string::npos) return false;
    size_t end = pos + 1;
    std::string val;
    while (end < line.size() && line[end] != '"') {
        if (line[end] == '\\' && end + 1 < line.size()) {
            ++end;
            val.push_back(line[end]);
        } else {
            val.push_back(line[end]);
        }
        ++end;
    }
    if (end >= line.size()) return false;
    out = val;
    return true;
}

bool extract_json_int64(const std::string& line, const std::string& key, int64_t& out) {
    std::string pat = "\"" + key + "\"";
    size_t pos = line.find(pat);
    if (pos == std::string::npos) return false;
    pos = line.find(':', pos + pat.size());
    if (pos == std::string::npos) return false;
    ++pos;
    while (pos < line.size() && (line[pos] == ' ' || line[pos] == '\t')) ++pos;
    if (pos >= line.size()) return false;
    char* endptr = nullptr;
    long long v = std::strtoll(line.c_str() + pos, &endptr, 10);
    if (endptr == line.c_str() + pos) return false;
    out = static_cast<int64_t>(v);
    return true;
}

struct MetaAdvice {
    Action action{Kind::draw, -1};
    std::string section;
    std::string rule_title;
    std::string phase_label;
    std::string headline;
    std::string explanation;
    std::string playbook_quote;
    int h = 0;
    int o = 0;
    int high_safe = kMinRank - 1;
    int target_h = 3;
    double my_est = 0.0;
    double opp_est = 0.0;
    double mu_hidden = kDeckMean;
    double mu_stock = kDeckMean;
    bool h2_buffer = false;
    bool opp_sprint = false;
    int quiet = 0;
};

MetaAdvice explain_v3_meta(const View& v) {
    using namespace v3_meta;
    const Params& p = kDefaultParams;
    MetaAdvice adv;
    adv.action = v3_meta::move(v, p);
    const Grid& g = v.me_board();
    const Grid& opp = v.opp_board();
    const DeckStats st = compute_stats(v.hidden_counts, v.stock_counts);
    adv.h = count_hidden(g);
    adv.o = count_hidden(opp);
    adv.mu_hidden = st.mu_h;
    adv.mu_stock = st.mu_s;
    adv.my_est = expected_board_sum(g, st.mu_h);
    adv.opp_est = expected_board_sum(opp, st.mu_h);
    adv.quiet = v.quiet;

    int H = kMinRank - 1;
    int H_slot = best_high_slot(g, opp, v.unseen, false, false, H);
    adv.high_safe = H;

    // 1. Opening reveals (§6.1)
    if (v.phase == Phase::opening) {
        adv.section = "§6.1 Opening Reveals";
        adv.phase_label = "Opening";
        adv.rule_title = "Split-Column Opening (Two Different Columns)";
        adv.headline = "Reveal hidden card at " + slot_label(adv.action.slot);
        adv.explanation =
            "Reveal two cards in two different columns (slots Col 1 Row 1, then Col 2 Row 1). "
            "Splitting columns gives you two separate pair-building hooks right from Turn 1 instead of locking a single column early or risking an unwanted negative/zero pair. "
            "In held-out phase ablations, pairing split openings with v3-meta's copy-scaled mid-game adds +1.40 pp over same-column openings.";
        adv.playbook_quote =
            "§6.1: Reveal two cards in two different columns (slots 0 and 3) to open two live pair-building columns from Turn 1.";
        return adv;
    }

    bool is_drawn = (v.phase == Phase::drawn);
    int x = is_drawn ? v.drawn : v.top();
    std::string card_src = is_drawn ? ("drawn " + std::to_string(x)) : ("visible " + std::to_string(x));

    // 2. Final Reply (§6.5)
    if (v.closer >= 0) {
        adv.section = "§6.5 Closing Zone & Final Reply";
        adv.phase_label = "Final Reply";
        int opp_pts = exposed_sum(opp);
        int my_m = v.me_score();
        int opp_m = v.opp_score();

        bool guaranteed = false;
        double g_margin = 0.0;
        if (adv.action.kind == Kind::take || adv.action.kind == Kind::exchange) {
            Grid after = apply_exchange(g, adv.action.slot, x);
            guaranteed = is_guaranteed_match_win(after, opp_pts, my_m, opp_m, v.hidden_counts, g_margin);
        } else if (adv.action.kind == Kind::reject) {
            guaranteed = is_guaranteed_match_win(g, opp_pts, my_m, opp_m, v.hidden_counts, g_margin);
        }

        if (guaranteed) {
            bool dbl_trap = (opp_pts > 0 && opp_m + opp_pts < kMatchTarget &&
                             opp_m + 2 * opp_pts >= kMatchTarget);
            adv.rule_title = dbl_trap ? "Priority 1: Guaranteed Match Win (Double-to-100 Trap!)"
                                      : "Priority 1: 100% Guaranteed Match Win";
            if (adv.action.kind == Kind::reject) {
                adv.headline = "Reject " + card_src + " & flip " + slot_label(adv.action.slot) +
                               " (locks 100% match win)";
            } else {
                std::string old_desc =
                    (g[adv.action.slot] == kHidden) ? "hidden card" : ("exposed " + std::to_string(g[adv.action.slot]));
                adv.headline = (is_drawn ? "Place " : "Take ") + card_src + " onto " + old_desc +
                               " (" + slot_label(adv.action.slot) + ") — Guaranteed Match Win!";
            }
            adv.explanation =
                "Opponent closed on " + std::to_string(opp_pts) + " pts (match score " +
                std::to_string(my_m) + "–" + std::to_string(opp_m) + "). " +
                (dbl_trap
                     ? "Forcing a tie or lower doubles their positive closing score from " +
                           std::to_string(opp_pts) + " to " + std::to_string(2 * opp_pts) +
                           ", pushing them to " + std::to_string(opp_m + 2 * opp_pts) +
                           " (>= 100) and winning the match immediately! "
                     : "Across every possible hidden card remaining in the deck, this move guarantees ending the match with the lower total (expected winning margin +" +
                           fmt1(g_margin) + " pts). ");
            adv.playbook_quote =
                "§6.5 Priority 1: Lock in any 100% guaranteed match win immediately — never miss double-to-100 traps!";
            return adv;
        }

        adv.rule_title = "Final Reply — Exact 100-Point Scoreboard DP";
        if (adv.action.kind == Kind::draw) {
            adv.headline = "Draw from stock (pass visible " + std::to_string(x) + ")";
            adv.explanation =
                "Opponent already closed on " + std::to_string(opp_pts) + " pts (scoreboard " +
                std::to_string(my_m) + "–" + std::to_string(opp_m) + "). Exact final-reply DP over the " +
                std::to_string(v.stock_size) + "-card stock shows drawing gives higher 100-point match equity than taking the visible " +
                std::to_string(x) + " (accounting for final-reveal column clears and closer doubling).";
        } else if (adv.action.kind == Kind::reject) {
            adv.headline = "Reject drawn " + std::to_string(x) + " & flip " + slot_label(adv.action.slot);
            adv.explanation =
                "Opponent closed on " + std::to_string(opp_pts) + " pts (scoreboard " +
                std::to_string(my_m) + "–" + std::to_string(opp_m) +
                "). Rejecting the drawn " + std::to_string(x) + " and flipping preserves better expected final-reveal score and doubling equity (mean hidden card " +
                fmt2(st.mu_h) + ", including any (a, a, ?) natural clear chance).";
        } else {
            int k = adv.action.slot;
            int old = g[k];
            int c = k - k % 3;
            int a = g[c + (k % 3 + 1) % 3];
            int b = g[c + (k % 3 + 2) % 3];
            bool clears = (a == x && b == x);
            std::string old_desc = (old == kHidden) ? "hidden card" : ("exposed " + std::to_string(old));
            adv.headline = (is_drawn ? "Place " : "Take ") + card_src + " onto " + old_desc +
                           " (" + slot_label(k) + ")" + (clears ? " — clears column!" : "");
            adv.explanation =
                "Opponent closed on " + std::to_string(opp_pts) + " pts (scoreboard " +
                std::to_string(my_m) + "–" + std::to_string(opp_m) + "). " +
                (clears ? "Completing the triple of " + std::to_string(x) + "s clears the column immediately. "
                        : "") +
                "Under exact 100-point final-reply evaluation (with hidden mean " + fmt2(st.mu_h) +
                " and exact final-reveal clears), this placement maximizes your match equity and doubling leverage over the closer.";
        }
        adv.playbook_quote =
            "§6.5 Priorities 2–3: Account for (a, a, ?) final-reveal clears and play the 100-point scoreboard, not just raw round points.";
        return adv;
    }

    // 3. Closing Zone (h == 1) (§6.5)
    if (adv.h == 1) {
        adv.section = "§6.5 Closing Zone (h = 1)";
        adv.phase_label = "Closing (h = 1)";
        int hslot = -1;
        for (int k = 0; k < kBoardSize; ++k) {
            if (g[k] == kHidden) { hslot = k; break; }
        }
        int base_exp = exposed_sum(g);
        int c_h = hslot - hslot % 3;
        int ha = g[c_h + (hslot % 3 + 1) % 3];
        int hb = g[c_h + (hslot % 3 + 2) % 3];
        double opp_ev = 0.0;
        for (int col = 0; col < kBoardSize; col += 3) {
            opp_ev += final_column_ev(opp[col], opp[col + 1], opp[col + 2], v.hidden_counts, st.h_n, st.mu_h);
        }
        adv.opp_est = opp_ev;

        if (v.quiet >= p.quiet_hard_limit && adv.action.slot == hslot) {
            adv.rule_title = "Hard Anti-Stall Guard (quiet >= 56)";
            adv.headline = (adv.action.kind == Kind::reject
                                ? "Reject drawn " + std::to_string(x) + " & flip last hidden (" + slot_label(hslot) + ")"
                                : (is_drawn ? "Place " : "Take ") + card_src + " onto last hidden (" + slot_label(hslot) + ")");
            adv.explanation =
                "The round has reached " + std::to_string(v.quiet) +
                " consecutive non-revealing turns (hard limit 56). Exposed swaps are forbidden here to prevent a zero-credit stalemate — force round closure now.";
            adv.playbook_quote =
                "§6.5 Anti-Stall: At quiet >= 24 ramp closing urgency; at quiet >= 56 strictly forbid exposed swaps to prevent stalemates.";
            return adv;
        }

        if (adv.action.kind == Kind::draw) {
            adv.rule_title = "Closing Optionality Bias (Draw Stock at h = 1)";
            adv.headline = "Draw from stock (pass visible " + std::to_string(x) + ")";
            adv.explanation =
                "With 1 hidden card left (exposed sum " + std::to_string(base_exp) + " vs opponent expected " +
                fmt1(opp_ev) + "), drawing from stock preserves all three options: closing cleanly, making a safe exposed swap, or rejecting to blind-flip. "
                "Visible " + std::to_string(x) + " does not beat your 15-rank stock expectation by the ~1.5-pt continuation margin.";
            adv.playbook_quote =
                "§6.5 Closing Zone: On Phase::pile at h = 1, only take a visible discard when it beats stock EV by ~1.5 pts of optionality.";
            return adv;
        }

        if (adv.action.slot == hslot) {
            if (adv.action.kind == Kind::reject) {
                adv.rule_title = "Closing Zone — Reject & Blind-Flip to Close";
                adv.headline = "Reject drawn " + std::to_string(x) + " & blind-flip " + slot_label(hslot) + " to close";
                adv.explanation =
                    "Blind-flipping your last hidden card (mean " + fmt2(st.mu_h) +
                    ", expected closing total " + fmt1(base_exp + st.mu_h) + " vs opponent expected " +
                    fmt1(opp_ev) + ") outperforms both placing " + std::to_string(x) +
                    " to close and delaying via an exposed swap" +
                    (v.quiet >= p.quiet_ramp_start
                         ? " (including anti-stall urgency at quiet = " + std::to_string(v.quiet) + ")."
                         : ".");
            } else {
                bool clears = (ha == x && hb == x);
                int s_close = base_exp + x - (clears ? 3 * x : 0);
                adv.rule_title = (s_close <= 0)
                                     ? "Closing Zone — Doubling-Immune Close (Score <= 0!)"
                                     : "Closing Zone — Exact Doubling Equation Close";
                adv.headline = (is_drawn ? "Place " : "Take ") + card_src + " onto last hidden (" +
                               slot_label(hslot) + ") to close at " + std::to_string(s_close) + " pts";
                adv.explanation =
                    "Closing here locks your round score at exactly " + std::to_string(s_close) + " pts" +
                    (clears ? " (clearing the triple of " + std::to_string(x) + "s!)" : "") +
                    " against opponent's expected " + fmt1(opp_ev) + " pts before their final reply. " +
                    (s_close <= 0
                         ? "Because a non-positive score (<= 0) is completely immune to closer doubling, closing immediately is dominant!"
                         : "After pricing opponent's expected final-reply gain and doubling probability on " +
                               std::to_string(s_close) + " pts (scoreboard " + std::to_string(v.me_score()) +
                               "–" + std::to_string(v.opp_score()) + "), closing now beats delaying.");
            }
            adv.playbook_quote =
                "§6.5 Doubling Equation: Close aggressively at <= 0 (immune to doubling); at S > 0, compare S against opponent's post-reply score and 100-pt leverage.";
            return adv;
        }

        // Exposed swap at h == 1 (delay closing!)
        int k = adv.action.slot;
        int old = g[k];
        int c = k - k % 3;
        bool clears = (g[c + (k % 3 + 1) % 3] == x && g[c + (k % 3 + 2) % 3] == x);
        adv.rule_title = "Closing Zone — Delay Closing via Safe Exposed Swap";
        adv.headline = (is_drawn ? "Place " : "Take ") + card_src + " onto exposed " + std::to_string(old) +
                       " (" + slot_label(k) + ") — hold off closing";
        adv.explanation =
            "Instead of closing prematurely into doubling risk (exposed sum " + std::to_string(base_exp) +
            " vs opponent expected " + fmt1(opp_ev) + "), replacing exposed " + std::to_string(old) +
            " with " + std::to_string(x) +
            (clears ? " clears the column and " : " trims " + std::to_string(old - x) + " pts and ") +
            "keeps your last hidden card closed for a safer close next turn.";
        adv.playbook_quote =
            "§6.5 Closing Zone: Hold off closing when doubling risk or the 100-pt scoreboard makes trimming an exposed card safer.";
        return adv;
    }

    // 4. Mid-game (h >= 2)
    double mu = p.mid_hidden_est;
    double my_est_mid = expected_board_sum(g, mu);
    double opp_est_mid = expected_board_sum(opp, mu);
    adv.opp_sprint = (adv.o == 1 && opp_est_mid <= my_est_mid + 6.0) ||
                     (adv.o == 2 && opp_est_mid <= my_est_mid + 2.0);
    adv.h2_buffer = (adv.h == 2) && (adv.o >= 2) && (my_est_mid > 0.0) &&
                    (my_est_mid + 8.0 >= opp_est_mid);
    adv.target_h = 3;
    if (adv.h2_buffer) adv.target_h = 4;
    else if (adv.opp_sprint) adv.target_h = 5;
    else if (opp_est_mid - my_est_mid >= 6.0) adv.target_h = 4;

    if (adv.h2_buffer) adv.phase_label = "2-Hidden Buffer";
    else if (adv.opp_sprint) adv.phase_label = "Opponent Sprinting";
    else adv.phase_label = "Mid-Game";

    // Hard anti-stall at h >= 2
    if (v.quiet >= p.quiet_hard_limit) {
        adv.section = "§6.5 Closing Zone & Final Reply";
        adv.rule_title = "Hard Anti-Stall Guard (quiet >= 56)";
        if (adv.action.kind == Kind::draw) {
            adv.headline = "Draw from stock (anti-stall guard at quiet = " + std::to_string(v.quiet) + ")";
        } else if (adv.action.kind == Kind::reject) {
            adv.headline = "Reject drawn " + std::to_string(x) + " & flip " + slot_label(adv.action.slot);
        } else {
            adv.headline = (is_drawn ? "Place " : "Take ") + card_src + " onto hidden " + slot_label(adv.action.slot);
        }
        adv.explanation =
            "The round has reached " + std::to_string(v.quiet) +
            " consecutive non-revealing turns (>= 56). Force progress by revealing/replacing a hidden slot instead of cycling exposed swaps.";
        adv.playbook_quote =
            "§6.5 Anti-Stall: Break long non-revealing loops well before stalemate.";
        return adv;
    }

    // Check Tactic 1: Immediate Positive Clear / Shared Pair
    if (x > 0) {
        auto my_pair = find_pair(g, x, mu);
        if (my_pair.has) {
            double low_feed = low_card_feed_cost(opp, x, mu, p.low_feed_weight);
            double net_gain = my_pair.clear_gain - low_feed;
            bool good_clear = (x >= 3 && net_gain >= 6.0) || (x <= 2 && net_gain >= 10.0);
            if (good_clear) {
                auto opp_pair = find_pair(opp, x, mu);
                if ((adv.action.kind == Kind::take || adv.action.kind == Kind::exchange) &&
                    adv.action.slot == my_pair.slot) {
                    adv.section = "§6.3 Pair Building & Shared Pairs";
                    adv.rule_title = opp_pair.has ? "Tactic 1: Shared-Pair Third-Card Clear"
                                                  : "Tactic 1: Immediate Positive Column Clear";
                    adv.headline = (is_drawn ? "Place " : "Take ") + card_src + " at " +
                                   slot_label(my_pair.slot) + " to clear triple of " +
                                   std::to_string(x) + "s (save ~" + fmt1(my_pair.clear_gain) + " pts)";
                    adv.explanation =
                        "Completing three " + std::to_string(x) + "s removes ~" + fmt1(my_pair.clear_gain) +
                        " pts (net ~" + fmt1(net_gain) + " pts after low-card feed pricing). " +
                        (opp_pair.has
                             ? "Both players hold a pair of " + std::to_string(x) + "s — your third card (~" +
                                   fmt1(my_pair.odd_est) + ") vs opponent's (~" + fmt1(opp_pair.odd_est) +
                                   ") meets the §6.3 shared-pair threshold, so clearing is profitable even though " +
                                   std::to_string(x) + " lands on top of the discard pile."
                             : "Your opponent does not hold a pair of " + std::to_string(x) +
                                   "s, so clearing is clean and immediately trims your board.");
                    adv.playbook_quote =
                        "§6.3 Tactic 1: Clear positive triples when net gain >= 6 (>= 10 for 1–2); on shared pairs, compare third cards first.";
                    return adv;
                }
                if (!is_drawn && opp_pair.has && my_pair.odd_est < opp_pair.odd_est + 2.0 &&
                    adv.action.kind == Kind::draw) {
                    adv.section = "§6.3 Pair Building & Shared Pairs";
                    adv.rule_title = "Tactic 1: Shared-Pair Hold (Compare Third Cards!)";
                    adv.headline = "Draw from stock — do NOT clear shared pair of " + std::to_string(x) + "s";
                    adv.explanation =
                        "Both players hold a pair of " + std::to_string(x) + "s! Your odd third card (~" +
                        fmt1(my_pair.odd_est) + ") is NOT at least 2 pts worse than opponent's (~" +
                        fmt1(opp_pair.odd_est) + "). Clearing now would place " + std::to_string(x) +
                        " right on top of the discard pile and hand them an equal or bigger clear — draw stock and make them blink first.";
                    adv.playbook_quote =
                        "§6.3 Shared-Pair Rule: On a visible discard, only clear a shared pair if your odd third card is >= 2 pts worse than theirs.";
                    return adv;
                }
                if (is_drawn && opp_pair.has && my_pair.odd_est < opp_pair.odd_est - 4.0 &&
                    adv.action.kind == Kind::exchange && adv.action.slot != my_pair.slot) {
                    adv.section = "§6.4 Anti-Feed & Low-Card Denial";
                    adv.rule_title = "Shared-Pair Anti-Feed Burial";
                    adv.headline = "Bury drawn " + std::to_string(x) + " at " + slot_label(adv.action.slot) +
                                   " instead of clearing shared pair";
                    adv.explanation =
                        "Both players hold a pair of " + std::to_string(x) + "s, and opponent's third card (~" +
                        fmt1(opp_pair.odd_est) + ") is >4 pts worse than yours (~" + fmt1(my_pair.odd_est) +
                        "). Clearing would gift them a much bigger clear, so burying " + std::to_string(x) +
                        " denies them the triple without self-clearing.";
                    adv.playbook_quote =
                        "§6.3 / §6.4: If opponent's odd card in a shared pair is >4 pts worse on a drawn card, try burying x safely first.";
                    return adv;
                }
            }
        }
    }

    // Check Tactic 2: Copy- & Horizon-Scaled Pair Building
    bool allow_t2 = !adv.opp_sprint && x >= 3 && !find_pair(g, x, mu).has &&
                    (adv.h >= 3 || (adv.h == 2 && adv.o >= 3));
    if (allow_t2 && (adv.action.kind == Kind::take || adv.action.kind == Kind::exchange)) {
        int c = adv.action.slot - adv.action.slot % 3;
        int matches_in_col = (g[c] == x) + (g[c + 1] == x) + (g[c + 2] == x);
        if (matches_in_col == 1 && g[adv.action.slot] != x) {
            int old = g[adv.action.slot];
            double old_val = (old == kHidden) ? mu : static_cast<double>(old);
            double cost = static_cast<double>(x) - old_val;
            int rem_stock = v.stock_counts[rank_index(x)];
            int min_ho = std::min(adv.h, adv.o);
            bool opp_has = has_positive_pair(opp, x);
            adv.section = "§6.3 Pair Building & Shared Pairs";
            adv.rule_title = "Tactic 2: Copy- & Horizon-Scaled Pair Building";
            std::string old_desc = (old == kHidden) ? "hidden slot" : ("exposed " + std::to_string(old));
            adv.headline = (is_drawn ? "Keep " : "Take ") + card_src + " onto " + old_desc +
                           " (" + slot_label(adv.action.slot) + ") to build a pair of " +
                           std::to_string(x) + "s";
            adv.explanation =
                "You already have a single " + std::to_string(x) + " in Col " +
                std::to_string(adv.action.slot / 3 + 1) + ". With " + std::to_string(rem_stock) +
                " copies left in stock and min(h, o) = " + std::to_string(min_ho) +
                " turns of horizon" +
                (opp_has ? " (opponent already holds this pair, so only break-even cost <= 0 is allowed)"
                         : "") +
                ", paying " + (cost > 0 ? ("+" + fmt1(cost) + " pts now") : ("0 / saving " + fmt1(-cost) + " pts")) +
                " is within budget without displacing a <= 2 vault keeper or feeding opponent's pair.";
            adv.playbook_quote =
                "§6.3 Tactic 2: Scale pair-build budgets by remaining copies & horizon; never displace a <= 2 keeper or opponent's pair rank.";
            return adv;
        }
    }

    // Check Tactic 3: Anti-Feed Denial Burial on drawn card
    if (is_drawn && adv.action.kind == Kind::exchange) {
        int bury = find_deny_bury_slot(g, opp, x, mu, p);
        bool ordinary_keep = (x <= 2) ||
                             (x == 3 && H_slot >= 0 && H >= 9) ||
                             (adv.h2_buffer && H_slot >= 0 && x <= 4 && H - x >= 5) ||
                             (adv.opp_sprint && H_slot >= 0 && x <= H - 4);
        if (!ordinary_keep && bury == adv.action.slot) {
            double opp_gain = opp_feed_gain(opp, x, mu);
            int old = g[bury];
            std::string old_desc = (old == kHidden) ? "hidden slot" : ("exposed " + std::to_string(old));
            adv.section = "§6.4 Anti-Feed & Low-Card Denial";
            adv.rule_title = "Tactic 3: Anti-Feed Denial Burial";
            adv.headline = "Bury drawn " + std::to_string(x) + " onto " + old_desc +
                           " (" + slot_label(bury) + ") — deny opponent's ~" + fmt1(opp_gain) + "-pt clear!";
            adv.explanation =
                "Rejecting drawn " + std::to_string(x) + " onto the discard pile would hand your opponent a ~" +
                fmt1(opp_gain) + "-point triple clear! Swapping " + std::to_string(x) + " onto " + old_desc +
                " buries it safely (without self-clearing your own pair or feeding another pair) and beats rejecting.";
            adv.playbook_quote =
                "§6.4 Anti-Feed Denial: Bury drawn cards that would gift opponent a >= 12-pt clear, and never self-clear when burying.";
            return adv;
        }
    }

    // Ordinary / Buffer / Sprint Table (§6.2)
    adv.section = "§6.2 Ordinary Mid-Game";
    if (!is_drawn) {
        if (adv.action.kind == Kind::draw) {
            adv.rule_title = "Ordinary Pile Cutoff — Draw Stock";
            adv.headline = "Draw from stock (pass visible " + std::to_string(x) + ")";
            adv.explanation =
                "Your highest safe exposed card is " +
                (H_slot >= 0 ? ("H = " + std::to_string(H)) : std::string("none (no safe exposed card)")) +
                ". Visible " + std::to_string(x) + " is above the §6.2 visible-discard cutoff (" +
                (adv.opp_sprint ? "take <= 1, or <= 3 onto H >= 8 vs sprinting opponent"
                                : (adv.h2_buffer ? "take <= 1, or 2 onto H >= 6 in 2-hidden buffer"
                                                 : "take <= 1, or 2 onto H >= 9")) +
                ") and triggers no profitable pair clear/build — draw from stock for a better card.";
            adv.playbook_quote =
                "§6.2 Visible Cutoff: Take -2..1 (or 2 onto H >= 9, H >= 6 in buffer, <= 3 onto H >= 8 vs sprint); otherwise draw stock.";
            return adv;
        }
        // Take discard
        int k = adv.action.slot;
        bool is_hidden_slot = (g[k] == kHidden);
        adv.rule_title = is_hidden_slot
                             ? "Exposed-First Patience & Vault-Packing Blind Swap"
                             : ("Exposed-First Patience (target_h = " + std::to_string(adv.target_h) + ")");
        adv.headline = "Take visible " + std::to_string(x) + " → " +
                       (is_hidden_slot ? "pack into hidden slot (" + slot_label(k) + ")"
                                       : "replace exposed " + std::to_string(g[k]) + " (" + slot_label(k) + ")");
        if (is_hidden_slot) {
            adv.explanation =
                "Visible " + std::to_string(x) + " is a strong keeper. Because you have no safe exposed card >= target_h (" +
                std::to_string(adv.target_h) +
                (H_slot < 0 ? "; any exposed high card either feeds opponent's pair or sits in a live pair"
                            : "; your highest safe exposed card is H = " + std::to_string(H)) +
                "), pack " + std::to_string(x) + " into hidden slot " + slot_label(k) +
                " (vault-packing alongside low keepers while avoiding accidental negative/zero clears).";
        } else {
            adv.explanation =
                "Visible " + std::to_string(x) + " passes the §6.2 take threshold" +
                (adv.h2_buffer ? " (2-hidden buffer active)"
                               : (adv.opp_sprint ? " (opponent sprinting)" : "")) +
                ". Replacing safe exposed " + std::to_string(g[k]) + " (H = " + std::to_string(H) +
                " >= target_h " + std::to_string(adv.target_h) + ") locks in " +
                std::to_string(g[k] - x) + " pts of guaranteed savings while keeping your hidden cards intact.";
        }
        adv.playbook_quote =
            "§6.2 Patience: Replace safe exposed H >= target_h (3 normally, 4 ahead/buffer, 5 vs sprint) to preserve hidden cards.";
        return adv;
    }

    // Drawn phase (§6.2)
    if (adv.action.kind == Kind::exchange) {
        int k = adv.action.slot;
        bool is_hidden_slot = (g[k] == kHidden);
        adv.rule_title = is_hidden_slot
                             ? "Keep Keeper — Vault-Packing Blind Swap"
                             : (adv.h2_buffer ? "2-Hidden Buffer — Keep Exposed Swap"
                                              : (adv.opp_sprint ? "Opponent Sprint — Keep Exposed Swap"
                                                                : "Keep Drawn Card — Exposed-First Patience"));
        adv.headline = "Keep drawn " + std::to_string(x) + " → " +
                       (is_hidden_slot ? "pack into hidden slot (" + slot_label(k) + ")"
                                       : "replace exposed " + std::to_string(g[k]) + " (" + slot_label(k) + ")");
        if (is_hidden_slot) {
            adv.explanation =
                "Drawn " + std::to_string(x) + " is an automatic keeper (<= 2). With no safe exposed card >= target_h (" +
                std::to_string(adv.target_h) +
                "), vault-pack it into hidden slot " + slot_label(k) +
                " beside existing keepers without feeding opponent's pair or clearing negatives.";
        } else {
            adv.explanation =
                "Keep drawn " + std::to_string(x) + " onto safe exposed " + std::to_string(g[k]) +
                " (saves " + std::to_string(g[k] - x) + " pts)" +
                (adv.h2_buffer ? " — protects your 2-hidden buffer without flipping down to h = 1."
                               : (adv.opp_sprint ? " — trims high points fast while opponent is sprinting to close."
                                                 : " — preserves hidden cards while trimming exposed H >= " +
                                                       std::to_string(adv.target_h) + "."));
        }
        adv.playbook_quote =
            "§6.2 Drawn Cutoff: Keep -2..2, 3 onto H >= 9, <= 4 saving >= 5 in 2-hidden buffer, or H - x >= 4 vs sprint.";
        return adv;
    }

    // Reject & Smart-Flip (§6.2)
    int k = adv.action.slot;
    int c = k - k % 3;
    int a = g[c + (k % 3 + 1) % 3];
    int b = g[c + (k % 3 + 2) % 3];
    int pos_neighbor = -1;
    if (a < kHidden && a > 0 && b >= kHidden) pos_neighbor = a;
    else if (b < kHidden && b > 0 && a >= kHidden) pos_neighbor = b;

    adv.rule_title = "Reject & Smart-Flip (hidden_counts Weighted)";
    adv.headline = "Reject drawn " + std::to_string(x) + " & smart-flip " + slot_label(k);
    adv.explanation =
        "Drawn " + std::to_string(x) + " is too high to keep (safe H = " +
        (H_slot >= 0 ? std::to_string(H) : std::string("none")) +
        ") and does not threaten a >= 12-pt anti-feed clear for opponent. " +
        (pos_neighbor > 0
             ? "Smart-flip Col " + std::to_string(k / 3 + 1) +
                   " because it holds a single positive " + std::to_string(pos_neighbor) + " with " +
                   std::to_string(v.hidden_counts[rank_index(pos_neighbor)]) +
                   " copies still in hidden_counts — maximizing your chance of pairing/clearing it while avoiding flipping under existing pairs."
             : "Smart-flip " + slot_label(k) +
                   " while avoiding flipping the third card under an existing face-up pair.");
    adv.playbook_quote =
        "§6.2 Smart-Flip: Never flip under an existing face-up pair when another hidden slot exists; target a single high card with many hidden_counts copies.";
    return adv;
}

std::string action_headline(const View& v, Action action) {
    std::string where = slot_label(action.slot);
    switch (action.kind) {
        case Kind::reveal: return "Reveal " + where;
        case Kind::draw: return "Draw from the stock";
        case Kind::reject: return "Discard " + std::to_string(v.drawn) + " and flip " + where;
        case Kind::take: return "Take " + std::to_string(v.top()) + " for " + where;
        case Kind::exchange: return "Place " + std::to_string(v.drawn) + " at " + where;
    }
    throw std::logic_error("unknown action");
}

// State the consequences of the research move. A different action with
// search enabled is evidence that lookahead changed the recommendation.
std::string research_explanation(const View& v, Action action, Action baseline) {
    std::ostringstream out;
    if (action != baseline) {
        out << "Monte Carlo lookahead changed the move. Without it, V4 recommends “"
            << action_headline(v, baseline) << "”. ";
    }
    if (v.closer >= 0) {
        out << "Compare possible finishes after all hidden cards turn up. ";
        int score = v3_meta::exposed_sum(v.opp());
        if (score > 0) out << "Finish at " << score << " or lower to double their score to " << 2 * score << ".";
        else out << "Their score cannot double, so aim for the lowest total.";
    } else if (action.kind == Kind::draw) {
        out << "Pass on the " << v.top() << " and keep the option to reject your draw.";
    } else if (action.kind == Kind::reject) {
        out << "Give up the " << v.drawn << " to reveal a hidden card.";
        if (count_hidden(v.own()) == 1) out << " This closes the round and gives them one last turn.";
    } else {
        int card = action.kind == Kind::take ? v.top() : v.drawn;
        const Grid after = v3_meta::apply_exchange(v.own(), action.slot, card);
        if (after[action.slot] == kEmptySlot) {
            out << "Clear this column. The " << card << " stays on top of the discard pile.";
        } else if (v.own()[action.slot] == kHidden) {
            out << "Replace a hidden card worth " << fmt1(v.mean_hidden()) << " on average with a known " << card << ".";
        } else {
            out << "Replace the " << v.own()[action.slot] << " and keep " << count_hidden(after)
                << (count_hidden(after) == 1 ? " card hidden." : " cards hidden.");
        }
        if (count_hidden(after) == 0) out << " Close at " << v3_meta::exposed_sum(after) << " before their final turn.";
    }
    return out.str();
}

// Show the arithmetic behind the table rule without using the actual hidden ranks.
std::string human_estimate(const View& v, Action action) {
    using namespace v4::human_detail;
    int mine = estimate(v.own());
    const int theirs = estimate(v.opp());
    std::ostringstream out;
    if (v.phase == Phase::opening) return "Count each hidden card as 5 when comparing boards.";
    if (action.kind == Kind::take || action.kind == Kind::exchange) {
        int card = action.kind == Kind::take ? v.top() : v.drawn;
        mine -= saving(v.own(), action.slot, card);
    }
    if (v.closer >= 0) {
        if (theirs > 0) {
            out << "Finish at " << theirs << " or lower to double their score to " << 2 * theirs << ".";
        } else {
            out << "Their " << theirs << " cannot double.";
        }
        if (action.kind != Kind::draw) {
            out << " Estimated match totals after this play are " << v.me_score() + mine
                << " for you and " << v.opp_score() + (theirs > 0 && mine <= theirs ? 2 * theirs : theirs)
                << " for them.";
        }
    } else if (count_hidden(v.own()) == 1 && action.kind != Kind::draw && v.own()[action.slot] == kHidden) {
        out << (action.kind == Kind::reject ? "Estimated close of " : "Close at ") << mine
            << " against their estimated " << theirs << " before their reply.";
        if (mine > 0) out << " A tie or loss would cost you " << 2 * mine << " this round.";
    } else {
        out << "Counting each hidden card as 5, your board "
            << (action.kind == Kind::take || action.kind == Kind::exchange ? "would be " : "is ")
            << mine << " against their " << theirs << ".";
    }
    return out.str();
}

class InteractiveMatch {
  public:
    std::string opponent_name = "v3-meta";
    Bot opponent_bot = make_policy("v3-meta");
    uint64_t seed = 1001;
    SplitMix64 rng{mix64(1001)};
    Limits limits{};

    std::string stage = "idle";  // playing | round_over | match_over | stalled_round | stalled_match
    int round = 0;
    int turn_id = 0;
    int opening_step = 0;  // 0, 1 (during opening), 2 (active turns)
    int side = 0;          // 0 = human, 1 = AI
    int starter = -1;      // next round starter (-1 for R0)
    int closer = -1;
    int quiet = 0;
    bool recycled = false;
    Phase phase = Phase::opening;
    int drawn_card = kEmptyCard;

    std::array<int, 2> scores{0, 0};
    std::array<int, 2> round_points{0, 0};
    std::array<int, 2> round_raw_points{0, 0};
    bool closer_doubled = false;
    int last_round_closer = -1;

    std::array<Grid, 2> faces{};
    std::array<Grid, 2> boards{};
    std::array<int, 2> openings{0, 0};
    std::vector<int> stock;
    std::vector<int> discards;
    Counts hidden_counts{};
    Counts stock_counts{};
    Counts unseen{};
    std::vector<Event> history;
    std::vector<std::string> log;

    int last_actor = -1;
    std::string last_action_text;
    int last_slot = -1;
    int last_cleared_col = -1;

    void new_game(const std::string& opp, uint64_t new_seed) {
        opponent_bot = make_policy(opp);
        opponent_name = opp;
        seed = new_seed;
        rng = SplitMix64(mix64(seed));
        scores = {0, 0};
        round = 0;
        starter = -1;
        history.clear();
        log.clear();
        start_round();
    }

    void set_opponent(const std::string& opp) {
        opponent_bot = make_policy(opp);
        opponent_name = opp;
        log.push_back("Opponent strategy switched to " + opp + ".");
    }

    void start_round() {
        if (round >= limits.max_rounds) {
            stage = "stalled_match";
            return;
        }
        stage = "playing";
        turn_id = 0;
        opening_step = 0;
        closer = -1;
        quiet = 0;
        recycled = false;
        phase = Phase::opening;
        drawn_card = kEmptyCard;
        openings = {0, 0};
        round_points = {0, 0};
        round_raw_points = {0, 0};
        closer_doubled = false;
        last_round_closer = -1;
        last_actor = -1;
        last_slot = -1;
        last_cleared_col = -1;

        stock.clear();
        stock.reserve(kDeckSize);
        Counts full = skyjo::full_counts();
        for (int i = 0; i < kNumRanks; ++i) {
            for (int c = 0; c < full[i]; ++c) stock.push_back(i - 2);
        }
        rng.shuffle(stock);

        for (int s = 0; s < 2; ++s) {
            boards[s].fill(kHidden);
            for (int k = 0; k < kBoardSize; ++k) {
                faces[s][k] = pop_card(stock);
            }
        }
        discards.clear();
        hidden_counts = full;
        stock_counts = full;
        unseen = full;

        history.push_back({EventType::deal, round});

        // Official Magilano setup: flip initial discard BEFORE opening reveals.
        int open_discard = pop_card(stock);
        discards.push_back(open_discard);
        {
            int idx = rank_index(open_discard);
            --hidden_counts[idx];
            --stock_counts[idx];
            --unseen[idx];
        }

        side = 0;
        last_action_text = "Round " + std::to_string(round + 1) +
                           " dealt. Initial discard is " + std::to_string(open_discard) +
                           ". Pick 2 cards to reveal.";
        log.push_back(last_action_text);
    }

    View make_view(int seat, Phase ph, int drawn_val = kEmptyCard) const {
        return View{boards,
                    hidden_counts,
                    stock_counts,
                    unseen,
                    discards,
                    history,
                    scores,
                    seat,
                    round,
                    turn_id,
                    closer,
                    static_cast<int>(stock.size()),
                    drawn_val,
                    ph,
                    recycled,
                    quiet};
    }

    int reveal_cell(int s, int k) {
        if (boards[s][k] == kHidden) {
            int val = faces[s][k];
            boards[s][k] = val;
            int idx = rank_index(val);
            --hidden_counts[idx];
            if (!recycled) --stock_counts[idx];
            --unseen[idx];
        }
        return boards[s][k];
    }

    bool clear_column(int s, int col) {
        int val = boards[s][col];
        if (val >= kHidden || val != boards[s][col + 1] || val != boards[s][col + 2]) return false;
        for (int i = col; i < col + 3; ++i) {
            discards.push_back(val);
            boards[s][i] = kEmptySlot;
        }
        history.push_back({EventType::clear, round, s, col, val});
        last_cleared_col = col / 3;
        return true;
    }

    void ensure_stock() {
        if (!stock.empty()) return;
        if (discards.size() <= 1) {
            throw std::logic_error("cannot recycle with <= 1 discard");
        }
        int top_card = pop_card(discards);
        stock.swap(discards);
        discards.push_back(top_card);
        stock_counts.fill(0);
        for (int r : stock) ++stock_counts[rank_index(r)];
        recycled = true;
        for (int i = 0; i < kNumRanks; ++i) {
            unseen[i] = hidden_counts[i] + stock_counts[i];
        }
        rng.shuffle(stock);
        history.push_back({EventType::recycle, round});
        log.push_back("Draw pile emptied — discard pile reshuffled into a new " +
                      std::to_string(stock.size()) + "-card stock.");
    }

    void finish_round() {
        for (int s = 0; s < 2; ++s) {
            for (int k = 0; k < kBoardSize; ++k) {
                if (boards[s][k] == kHidden) {
                    int val = reveal_cell(s, k);
                    history.push_back({EventType::final_flip, round, s, k, val});
                }
            }
            for (int col = 0; col < kBoardSize; col += 3) {
                clear_column(s, col);
            }
        }
        for (int s = 0; s < 2; ++s) {
            int sum = 0;
            for (int v : boards[s]) {
                if (v < kHidden) sum += v;
            }
            round_raw_points[s] = sum;
            round_points[s] = sum;
        }
        last_round_closer = closer;
        closer_doubled = (closer >= 0 && round_points[closer] > 0 &&
                          round_points[closer] >= round_points[1 - closer]);
        if (closer_doubled) {
            round_points[closer] *= 2;
        }
        scores[0] += round_points[0];
        scores[1] += round_points[1];
        history.push_back({EventType::score, round, closer, -1, 0, 0, Kind::reveal, round_points});

        std::string summary =
            "Round " + std::to_string(round + 1) + " finished: You +" +
            std::to_string(round_points[0]) + ", " + opponent_name + " +" +
            std::to_string(round_points[1]) +
            (closer_doubled
                 ? (closer == 0 ? " (Your closing score was DOUBLED!)"
                                : " (" + opponent_name + "'s closing score was DOUBLED!)")
                 : "") +
            " → Total " + std::to_string(scores[0]) + "–" + std::to_string(scores[1]) + ".";
        last_action_text = summary;
        log.push_back(summary);

        starter = closer;
        ++round;
        if (std::max(scores[0], scores[1]) >= kMatchTarget) {
            stage = "match_over";
        } else {
            stage = "round_over";
        }
    }

    void complete_turn_after_placement(int s, int slot, bool was_hidden, const std::string& desc) {
        if (was_hidden) quiet = 0;
        else ++quiet;

        last_cleared_col = -1;
        bool cleared = clear_column(s, slot - slot % 3);
        last_actor = s;
        last_slot = slot;
        last_action_text = desc + (cleared ? (" (Cleared Col " + std::to_string(slot / 3 + 1) + "!)") : "");
        log.push_back(last_action_text);

        if (closer >= 0 && s == 1 - closer) {
            finish_round();
            return;
        }
        if (closer < 0 && count_hidden(boards[s]) == 0) {
            closer = s;
            history.push_back({EventType::closing, round, s});
            log.push_back((s == 0 ? "You" : opponent_name) +
                          " revealed all cards — final reply turn!");
        } else if (closer < 0 && quiet >= limits.max_quiet_turns) {
            stage = "stalled_round";
            last_action_text = "Round stalled after " + std::to_string(quiet) + " non-revealing turns.";
            log.push_back(last_action_text);
            return;
        }

        side = 1 - s;
        phase = Phase::pile;
        drawn_card = kEmptyCard;
        ++turn_id;
        ensure_stock();
    }

    void apply_human_action(Action act) {
        if (stage != "playing") throw std::runtime_error("game is not in playing state");
        if (side != 0) throw std::runtime_error("not human's turn");

        View v = make_view(0, phase, drawn_card);
        if (!v.legal(act)) throw std::runtime_error("illegal action");

        if (phase == Phase::opening) {
            // Simultaneous opening reveal: AI also picks its opening card from the same pre-reveal view.
            View ai_v = make_view(1, Phase::opening);
            Action ai_act = opponent_bot(ai_v);
            if (!ai_v.legal(ai_act)) ai_act = ai_v.actions().front();

            int hv = reveal_cell(0, act.slot);
            int av = reveal_cell(1, ai_act.slot);
            openings[0] += hv;
            openings[1] += av;
            history.push_back({EventType::opening, round, 0, act.slot, hv});
            history.push_back({EventType::opening, round, 1, ai_act.slot, av});
            last_actor = 0;
            last_slot = act.slot;
            last_cleared_col = -1;
            ++opening_step;

            std::string msg = "Opening reveal " + std::to_string(opening_step) + "/2: You flipped " +
                              std::to_string(hv) + " (" + slot_label(act.slot) + "); " +
                              opponent_name + " flipped " + std::to_string(av) + " (" +
                              slot_label(ai_act.slot) + ").";
            log.push_back(msg);

            if (opening_step == 2) {
                side = (starter >= 0)
                           ? starter
                           : (openings[0] == openings[1] ? static_cast<int>(rng.uniform(2))
                                                         : static_cast<int>(openings[1] > openings[0]));
                history.push_back({EventType::first_player, round, side, -1, discards.back()});
                phase = Phase::pile;
                turn_id = 1;
                ensure_stock();
                msg += " " + std::string(side == 0 ? "You start!" : (opponent_name + " starts!"));
                log.push_back(side == 0
                                  ? "Opening sums " + std::to_string(openings[0]) + " vs " +
                                        std::to_string(openings[1]) + " — You go first."
                                  : "Opening sums " + std::to_string(openings[0]) + " vs " +
                                        std::to_string(openings[1]) + " — " + opponent_name +
                                        " goes first.");
            }
            last_action_text = msg;
            return;
        }

        if (phase == Phase::pile) {
            if (act.kind == Kind::take) {
                int card = pop_card(discards);
                bool was_hidden = (boards[0][act.slot] == kHidden);
                int old = was_hidden ? reveal_cell(0, act.slot) : boards[0][act.slot];
                boards[0][act.slot] = card;
                discards.push_back(old);
                history.push_back({EventType::move, round, 0, act.slot, card, old, Kind::take});
                complete_turn_after_placement(
                    0, act.slot, was_hidden,
                    "You took visible " + std::to_string(card) + " onto " +
                        (was_hidden ? "hidden (" + std::to_string(old) + ")" : std::to_string(old)) +
                        " at " + slot_label(act.slot) + ".");
            } else {
                ensure_stock();
                drawn_card = pop_card(stock);
                int idx = rank_index(drawn_card);
                if (!recycled) --hidden_counts[idx];
                --stock_counts[idx];
                --unseen[idx];
                phase = Phase::drawn;
                last_actor = 0;
                last_slot = -1;
                last_cleared_col = -1;
                last_action_text = "You drew " + std::to_string(drawn_card) +
                                   " from stock. Place it on a card or reject & flip.";
            }
            return;
        }

        // Phase::drawn
        if (act.kind == Kind::exchange) {
            int card = drawn_card;
            bool was_hidden = (boards[0][act.slot] == kHidden);
            int old = was_hidden ? reveal_cell(0, act.slot) : boards[0][act.slot];
            boards[0][act.slot] = card;
            discards.push_back(old);
            history.push_back({EventType::move, round, 0, act.slot, card, old, Kind::exchange});
            complete_turn_after_placement(
                0, act.slot, was_hidden,
                "You kept drawn " + std::to_string(card) + " onto " +
                    (was_hidden ? "hidden (" + std::to_string(old) + ")" : std::to_string(old)) +
                    " at " + slot_label(act.slot) + ".");
        } else {
            int card = drawn_card;
            discards.push_back(card);
            int val = reveal_cell(0, act.slot);
            history.push_back({EventType::move, round, 0, act.slot, card, val, Kind::reject});
            complete_turn_after_placement(
                0, act.slot, true,
                "You rejected drawn " + std::to_string(card) + " and flipped " +
                    std::to_string(val) + " at " + slot_label(act.slot) + ".");
        }
    }

    void apply_ai_step() {
        if (stage != "playing") throw std::runtime_error("game is not in playing state");
        if (side != 1) throw std::runtime_error("not AI's turn");

        if (phase == Phase::pile) {
            View v = make_view(1, Phase::pile);
            Action act = opponent_bot(v);
            if (!v.legal(act)) act = v.actions().front();

            if (act.kind == Kind::take) {
                int card = pop_card(discards);
                bool was_hidden = (boards[1][act.slot] == kHidden);
                int old = was_hidden ? reveal_cell(1, act.slot) : boards[1][act.slot];
                boards[1][act.slot] = card;
                discards.push_back(old);
                history.push_back({EventType::move, round, 1, act.slot, card, old, Kind::take});
                complete_turn_after_placement(
                    1, act.slot, was_hidden,
                    opponent_name + " took visible " + std::to_string(card) + " onto " +
                        (was_hidden ? "hidden (" + std::to_string(old) + ")" : std::to_string(old)) +
                        " at " + slot_label(act.slot) + ".");
            } else {
                ensure_stock();
                drawn_card = pop_card(stock);
                int idx = rank_index(drawn_card);
                if (!recycled) --hidden_counts[idx];
                --stock_counts[idx];
                --unseen[idx];
                phase = Phase::drawn;
                last_actor = 1;
                last_slot = -1;
                last_cleared_col = -1;
                last_action_text = opponent_name + " drew a card from stock...";
            }
            return;
        }

        // AI Phase::drawn
        View v = make_view(1, Phase::drawn, drawn_card);
        Action act = opponent_bot(v);
        if (!v.legal(act)) act = v.actions().front();

        if (act.kind == Kind::exchange) {
            int card = drawn_card;
            bool was_hidden = (boards[1][act.slot] == kHidden);
            int old = was_hidden ? reveal_cell(1, act.slot) : boards[1][act.slot];
            boards[1][act.slot] = card;
            discards.push_back(old);
            history.push_back({EventType::move, round, 1, act.slot, card, old, Kind::exchange});
            complete_turn_after_placement(
                1, act.slot, was_hidden,
                opponent_name + " kept drawn " + std::to_string(card) + " onto " +
                    (was_hidden ? "hidden (" + std::to_string(old) + ")" : std::to_string(old)) +
                    " at " + slot_label(act.slot) + ".");
        } else {
            int card = drawn_card;
            discards.push_back(card);
            int val = reveal_cell(1, act.slot);
            history.push_back({EventType::move, round, 1, act.slot, card, val, Kind::reject});
            complete_turn_after_placement(
                1, act.slot, true,
                opponent_name + " rejected drawn " + std::to_string(card) + " and flipped " +
                    std::to_string(val) + " at " + slot_label(act.slot) + ".");
        }
    }

    std::string to_json() const {
        std::ostringstream os;
        os << std::fixed << std::setprecision(2);
        os << "{";
        os << "\"ok\":true";
        os << ",\"stage\":\"" << stage << "\"";
        os << ",\"opponent\":\"" << json_escape(opponent_name) << "\"";
        os << ",\"seed\":" << seed;
        os << ",\"round\":" << (stage == "round_over" || stage == "match_over" ? round : round + 1);
        os << ",\"turn\":" << turn_id;
        os << ",\"side\":" << side;
        os << ",\"phase\":\""
           << (phase == Phase::opening ? "opening" : (phase == Phase::pile ? "pile" : "drawn"))
           << "\"";
        os << ",\"opening_step\":" << opening_step;
        os << ",\"closer\":" << closer;
        os << ",\"quiet\":" << quiet;
        os << ",\"recycled\":" << (recycled ? "true" : "false");
        os << ",\"stock_size\":" << stock.size();
        os << ",\"discard_size\":" << discards.size();
        os << ",\"top_discard\":" << (discards.empty() ? kEmptyCard : discards.back());
        // Never leak AI's private drawn card before AI resolves its drawn phase!
        int public_drawn = (stage == "playing" && side == 0 && phase == Phase::drawn) ? drawn_card : kEmptyCard;
        os << ",\"drawn\":" << public_drawn;
        os << ",\"scores\":[" << scores[0] << "," << scores[1] << "]";
        os << ",\"round_points\":[" << round_points[0] << "," << round_points[1] << "]";
        os << ",\"round_raw_points\":[" << round_raw_points[0] << "," << round_raw_points[1] << "]";
        os << ",\"closer_doubled\":" << (closer_doubled ? "true" : "false");
        os << ",\"last_round_closer\":" << last_round_closer;

        auto write_grid = [&](const Grid& g) {
            os << "[";
            for (int i = 0; i < kBoardSize; ++i) {
                if (i) os << ",";
                os << g[i];
            }
            os << "]";
        };
        os << ",\"human_board\":";
        write_grid(boards[0]);
        os << ",\"ai_board\":";
        write_grid(boards[1]);

        // The AI knows its pending draw. The public counter and estimates
        // must still include it until it is placed or discarded.
        Counts public_hidden = hidden_counts, public_stock = stock_counts, public_unseen = unseen;
        if (stage == "playing" && side == 1 && phase == Phase::drawn) {
            const int i = rank_index(drawn_card);
            ++public_stock[i];
            ++public_unseen[i];
            if (!recycled) ++public_hidden[i];
        }
        auto write_counts = [&](const Counts& c) {
            os << "[";
            for (int i = 0; i < kNumRanks; ++i) {
                if (i) os << ",";
                os << c[i];
            }
            os << "]";
        };
        os << ",\"hidden_counts\":";
        write_counts(public_hidden);
        os << ",\"stock_counts\":";
        write_counts(public_stock);
        os << ",\"unseen\":";
        write_counts(public_unseen);

        // Visible sums & expected sums
        double mu_h = mean_counts(public_hidden);
        int h_vis = 0, a_vis = 0;
        for (int v : boards[0]) if (v < kHidden) h_vis += v;
        for (int v : boards[1]) if (v < kHidden) a_vis += v;
        os << ",\"visible_sums\":[" << h_vis << "," << a_vis << "]";
        os << ",\"expected_sums\":[" << expected_board_sum(boards[0], mu_h) << ","
           << expected_board_sum(boards[1], mu_h) << "]";
        os << ",\"hidden_left\":[" << count_hidden(boards[0]) << "," << count_hidden(boards[1]) << "]";

        os << ",\"last_actor\":" << last_actor;
        os << ",\"last_slot\":" << last_slot;
        os << ",\"last_cleared_col\":" << last_cleared_col;
        os << ",\"last_action_text\":\"" << json_escape(last_action_text) << "\"";

        // Recent log (last 20 entries)
        os << ",\"log\":[";
        size_t log_start = log.size() > 24 ? log.size() - 24 : 0;
        for (size_t i = log_start; i < log.size(); ++i) {
            if (i > log_start) os << ",";
            os << "\"" << json_escape(log[i]) << "\"";
        }
        os << "]";

        // All coaches see the same public view. Switching does not consume a turn.
        if (stage == "playing" && side == 0) {
            View hv = make_view(0, phase, drawn_card);
            auto legal = hv.actions();
            os << ",\"legal_actions\":[";
            for (size_t i = 0; i < legal.size(); ++i) {
                if (i) os << ",";
                os << "{\"kind\":\"" << kind_str(legal[i].kind) << "\",\"slot\":" << legal[i].slot << "}";
            }
            os << "]";

            std::string why;
            Action human = v4::human_move(hv, &why);
            auto write_advice = [&](const char* field, Action action, const std::string& explanation,
                                    const std::string& estimate) {
                os << ",\"" << field << "\":{\"action\":{\"kind\":\"" << kind_str(action.kind)
                   << "\",\"slot\":" << action.slot << "}"
                   << ",\"headline\":\"" << json_escape(action_headline(hv, action))
                   << "\",\"estimate\":\"" << json_escape(estimate)
                   << "\",\"explanation\":\"" << json_escape(explanation) << "\"}";
            };
            write_advice("human_advice", human, why, human_estimate(hv, human));
            const Action baseline = v4::move(hv, 0);
            const Action full = v4::move(hv);
            auto research = [&](const char* field, Action action) {
                const std::string comparison = action == human ? "V4 Human agrees. " + why
                    : "V4 Human recommends “" + action_headline(hv, human) + "”. " + why;
                write_advice(field, action, phase == Phase::opening ? human_estimate(hv, human)
                                                                   : research_explanation(hv, action, baseline),
                             comparison);
            };
            research("v4_advice", full);
            research("v4_no_search_advice", baseline);

            // Reuse V4's lookahead when both coaches evaluate the same position.
            std::string table_reason, research_reason;
            const Action table5 = v5::human_move(hv, &table_reason);
            const Action meta5 = v5::move(hv, &research_reason, &full);
            if (phase == Phase::opening) {
                research_reason = table_reason;
            } else if (meta5 == full && hv.closer < 0 && count_hidden(hv.own()) > 1) {
                research_reason += " " + research_explanation(hv, meta5, baseline);
            }
            std::string estimate5 = human_estimate(hv, table5);
            if (table5 != human) {
                estimate5 += " V4 Human recommends “" + action_headline(hv, human) + "”.";
            }
            write_advice("v5_human_advice", table5, table_reason, estimate5);
            const std::string comparison5 = meta5 == table5
                ? "V5 Human agrees. " + estimate5
                : "V5 Human recommends “" + action_headline(hv, table5) + "”. " + table_reason;
            write_advice("v5_advice", meta5, research_reason, comparison5);

            MetaAdvice adv = explain_v3_meta(hv);
            os << ",\"meta_advice\":{";
            os << "\"action\":{\"kind\":\"" << kind_str(adv.action.kind)
               << "\",\"slot\":" << adv.action.slot << "}";
            os << ",\"section\":\"" << json_escape(adv.section) << "\"";
            os << ",\"rule_title\":\"" << json_escape(adv.rule_title) << "\"";
            os << ",\"phase_label\":\"" << json_escape(adv.phase_label) << "\"";
            os << ",\"headline\":\"" << json_escape(adv.headline) << "\"";
            os << ",\"explanation\":\"" << json_escape(adv.explanation) << "\"";
            os << ",\"playbook_quote\":\"" << json_escape(adv.playbook_quote) << "\"";
            os << ",\"metrics\":{";
            os << "\"h\":" << adv.h << ",\"o\":" << adv.o;
            os << ",\"high_safe\":" << adv.high_safe << ",\"target_h\":" << adv.target_h;
            os << ",\"my_est\":" << adv.my_est << ",\"opp_est\":" << adv.opp_est;
            os << ",\"mu_hidden\":" << adv.mu_hidden << ",\"mu_stock\":" << adv.mu_stock;
            os << ",\"h2_buffer\":" << (adv.h2_buffer ? "true" : "false");
            os << ",\"opp_sprint\":" << (adv.opp_sprint ? "true" : "false");
            os << ",\"quiet\":" << adv.quiet;
            os << "}}";
        } else {
            os << ",\"legal_actions\":[],\"meta_advice\":null,\"human_advice\":null"
               << ",\"v4_advice\":null,\"v4_no_search_advice\":null"
               << ",\"v5_human_advice\":null,\"v5_advice\":null";
        }

        os << "}";
        return os.str();
    }
};

}  // namespace

int main() {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);

    InteractiveMatch game;
    uint64_t default_seed =
        static_cast<uint64_t>(std::chrono::high_resolution_clock::now().time_since_epoch().count());
    game.new_game("v3-meta", default_seed);

    std::string line;
    while (std::getline(std::cin, line)) {
        if (line.empty()) continue;
        try {
            std::string cmd;
            if (!extract_json_string(line, "cmd", cmd)) {
                std::cout << "{\"ok\":false,\"error\":\"missing cmd\"}\n" << std::flush;
                continue;
            }
            if (cmd == "policies") {
                std::cout << "{\"ok\":true,\"policies\":[";
                auto names = skyjo::policy_names();
                for (size_t i = 0; i < names.size(); ++i) {
                    if (i) std::cout << ",";
                    std::cout << "\"" << json_escape(names[i]) << "\"";
                }
                std::cout << "]}\n" << std::flush;
            } else if (cmd == "state") {
                std::cout << game.to_json() << "\n" << std::flush;
            } else if (cmd == "new_game") {
                std::string opp = game.opponent_name;
                (void)extract_json_string(line, "opponent", opp);
                int64_t s_val = -1;
                uint64_t use_seed =
                    static_cast<uint64_t>(
                        std::chrono::high_resolution_clock::now().time_since_epoch().count());
                if (extract_json_int64(line, "seed", s_val) && s_val >= 0) {
                    use_seed = static_cast<uint64_t>(s_val);
                }
                game.new_game(opp, use_seed);
                std::cout << game.to_json() << "\n" << std::flush;
            } else if (cmd == "set_opponent") {
                std::string opp;
                if (!extract_json_string(line, "opponent", opp)) {
                    throw std::runtime_error("missing opponent");
                }
                game.set_opponent(opp);
                std::cout << game.to_json() << "\n" << std::flush;
            } else if (cmd == "action") {
                std::string ks;
                if (!extract_json_string(line, "kind", ks)) {
                    throw std::runtime_error("missing action kind");
                }
                Kind k{};
                if (!parse_kind(ks, k)) throw std::runtime_error("unknown action kind: " + ks);
                int64_t slot = -1;
                (void)extract_json_int64(line, "slot", slot);
                game.apply_human_action({k, static_cast<int>(slot)});
                std::cout << game.to_json() << "\n" << std::flush;
            } else if (cmd == "ai_step") {
                game.apply_ai_step();
                std::cout << game.to_json() << "\n" << std::flush;
            } else if (cmd == "next_round") {
                if (game.stage != "round_over") {
                    throw std::runtime_error("cannot advance round unless stage == round_over");
                }
                game.start_round();
                std::cout << game.to_json() << "\n" << std::flush;
            } else {
                std::cout << "{\"ok\":false,\"error\":\"unknown cmd: " << json_escape(cmd)
                          << "\"}\n"
                          << std::flush;
            }
        } catch (const std::exception& e) {
            std::cout << "{\"ok\":false,\"error\":\"" << json_escape(e.what()) << "\"}\n"
                      << std::flush;
        }
    }
    return 0;
}
