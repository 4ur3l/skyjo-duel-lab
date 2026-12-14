#pragma once

// Table version of V4. No draw probabilities, hidden-card counts by rank,
// rollouts or calls to the research bot. The coach uses the same decision.
#include "v2_gemini_fixed.hpp"
#include "v4_middle.hpp"

#include <string>

namespace skyjo::v4 {
namespace human_detail {

namespace board = v2_gemini_fixed;

struct Decision {
    Action action;
    const char* reason;
};

inline int value(int card) {
    return card == kHidden ? 5 : card;
}

inline int estimate(const Grid& g) {
    return static_cast<int>(expected_board_sum(g, 5));
}

inline bool clears(const Grid& g, int slot, int x) {
    int col = slot - slot % 3;
    return g[col + (slot + 1) % 3] == x && g[col + (slot + 2) % 3] == x;
}

inline int saving(const Grid& g, int slot, int x) {
    return value(g[slot]) - x + (clears(g, slot, x) ? 3 * x : 0);
}

// After a close, taking a slightly worse card can guarantee the match.
// Charging 12 per remaining hidden card gives a conservative upper bound
// even if three negative cards end up clearing.
inline Decision reply(const View& v, int x, bool drawn) {
    const Grid& g = v.own();
    const int theirs = board::exposed_sum(v.opp());
    const int mine = estimate(g);
    const int hidden = count_hidden(g);
    auto doubling = [&](int score) { return theirs > 0 && score <= theirs ? theirs : 0; };
    auto grade = [&](int score, int left) {
        int extra = doubling(score);
        int our_total = v.me_score() + score;
        int their_total = v.opp_score() + theirs + extra;
        int gain = mine - score + extra;
        if (their_total >= kMatchTarget && our_total < their_total) gain += 30;
        if (our_total >= kMatchTarget && our_total >= their_total) gain -= 30;
        if (left == 0 && extra) gain += 3;
        return gain;
    };

    const Kind place = drawn ? Kind::exchange : Kind::take;
    const int stand = grade(mine, hidden);
    int best = drawn ? stand : -1000;
    int target = -1;
    for (int k = 0; k < kBoardSize; ++k) {
        if (g[k] == kEmptySlot) continue;
        int score = mine - saving(g, k, x);
        int left = hidden - (g[k] == kHidden);
        int worst = score + 7 * left;
        int their_total = v.opp_score() + theirs + doubling(worst);
        if (their_total >= kMatchTarget && v.me_score() + worst < their_total) {
            return {{place, k}, "This wins the match even counting every remaining hidden card as 12."};
        }
        int gain = grade(score, left);
        if (gain > best) {
            best = gain;
            target = k;
        }
    }
    if (!drawn && v.stock_size && best - stand < std::max(2, board::highest_exposed(g) - 4)) {
        return {{Kind::draw, -1}, "The discard saves too little on this last turn. Draw for a lower finish or a clear."};
    }
    if (target < 0) {
        return {{Kind::reject, board::best_flip_slot(g)}, "Keeping this draw offers no better projected finish. All hidden cards turn up now."};
    }
    int saved = saving(g, target, x);
    if (doubling(mine - saved)) {
        return {{place, target}, "At five per hidden card, this ties or beats their positive close and doubles it."};
    }
    if (drawn && theirs > 0 && saved <= 3) {
        int col = target - target % 3;
        int pair = std::min({g[col], g[col + 1], g[col + 2]});
        for (int k = col; k < col + 3; ++k) {
            if (g[k] == kHidden && pair >= 8 && is_rank(pair) && clears(g, k, pair) &&
                mine - (2 * pair + 5) <= theirs) {
                return {{Kind::reject, k}, "Keep the high pair. The small swap still trails, while a matching flip could double their score."};
            }
        }
    }
    return {{place, target}, "This gives the best estimated finish with the offered card. Check both totals against 100."};
}

// Compare the points saved by closing with the best exposed exchange.
// Give the opponent a seven-point reply or the larger play we hand them.
inline int closing_gain(const View& v, int saved, int outgoing) {
    int reply = 7;
    if (is_rank(outgoing)) {
        int high = std::max(5, board::highest_exposed(v.opp()));
        int clear = static_cast<int>(board::find_pair(v.opp(), outgoing).clear_gain);
        reply = std::max({reply, high - outgoing, clear});
    }
    const int score = estimate(v.own()) - saved;
    const int theirs = estimate(v.opp()) - reply;
    const int lead = theirs - score;
    const int other_total = v.opp_score() + theirs;
    int gain = saved;
    if (score <= 0) gain += 2;
    else if (lead <= 0) gain -= 2 * score;
    else if (lead <= 7) gain -= score / 2;
    if (v.me_score() + score >= std::max(kMatchTarget, other_total)) gain -= 12;
    if (score > 0 && lead <= 7 && v.me_score() + 2 * score >= std::max(kMatchTarget, other_total)) {
        gain -= 7;
    }
    return gain;
}

inline Decision last_card(const View& v, int x, bool drawn) {
    const Grid& g = v.own();
    const Kind place = drawn ? Kind::exchange : Kind::take;
    const int last = board::best_blind_slot(g, x);
    int best = closing_gain(v, saving(g, last, x), clears(g, last, x) ? x : kEmptyCard);
    Action choice{place, last};
    if (drawn) {
        int flip = closing_gain(v, 0, x);
        if (flip > best) {
            best = flip;
            choice = {Kind::reject, last};
        }
    }
    int high = 0;
    if (v.quiet < 56) {
        for (int k = 0; k < kBoardSize; ++k) {
            if (!is_rank(g[k])) continue;
            bool pair = board::is_in_own_pos_pair(g, k);
            if (!pair && !has_positive_pair(v.opp(), g[k])) high = std::max(high, g[k]);
            bool clear = clears(g, k, x);
            int outgoing = clear ? x : g[k];
            int gift = static_cast<int>(board::find_pair(v.opp(), outgoing).clear_gain);
            int gain = saving(g, k, x) - std::max({0, gift - 4, 3 - outgoing});
            if (!clear && pair) gain -= 3;
            if (gain > best) {
                best = gain;
                choice = {place, k};
            }
        }
    }
    const int needed = x <= 2 ? 1 : std::max(3, high - 2);
    if (!drawn && v.stock_size && best < needed) {
        return {{Kind::draw, -1}, "The discard leaves too little upside. Draw and compare an exposed swap with closing."};
    }
    if (choice.slot != last) {
        // A small swap can forfeit a large lead. This is the at-table
        // exception suggested by comparing close and wait rollouts.
        if (drawn && x <= 4 && board::highest_exposed(g) <= 4 && !clears(g, choice.slot, x)) {
            int finish = estimate(g) - saving(g, last, x);
            if (estimate(v.opp()) - finish >= 8 && v.me_score() + 2 * finish < kMatchTarget) {
                return {{place, last}, "Close at least eight ahead before their reply. Even doubling leaves you below 100."};
            }
        }
        return {choice, "Keep your last card hidden. This exposed swap beats closing after allowing for their reply."};
    }
    if (choice.kind == Kind::reject) {
        return {choice, "Flip to close. Counting the last card as five, this beats keeping the draw."};
    }
    return {choice, "Set a known closing score. Allow for their last turn and a possible double on a positive tie."};
}

// Prefer a near substitute when the obvious discard would build their pair.
// Reconsider a high pair of our own if time is short.
inline int exposed_target(const Grid& g, const Grid& opp, bool urgent) {
    int high;
    int slot = board::best_high_slot(g, opp, false, false, high);
    if (high >= 3 && matches_exposed(opp, high)) {
        int substitute = -1;
        for (int k = 0; k < kBoardSize; ++k) {
            if (!is_rank(g[k]) || g[k] < high - 4 || matches_exposed(opp, g[k])) continue;
            if (board::is_in_own_pos_pair(g, k)) continue;
            if (substitute < 0 || g[k] > g[substitute]) substitute = k;
        }
        if (substitute >= 0) slot = substitute;
    }
    if (urgent) {
        int threshold = std::max(8, (slot >= 0 ? g[slot] : 0) + 4);
        for (int k = 0; k < kBoardSize; ++k) {
            if (!is_rank(g[k]) || g[k] < threshold || has_positive_pair(opp, g[k])) continue;
            slot = k;
            threshold = g[k] + 1;
        }
    }
    return slot;
}

inline int build_pair(const Grid& g, const Grid& opp, int x, bool early, bool drawn, int high) {
    int best = -1;
    for (int k = 0; k < kBoardSize; ++k) {
        if (g[k] == kEmptySlot || g[k] <= 2 || g[k] == x) continue;
        int col = k - k % 3;
        int a = g[col + (k + 1) % 3], b = g[col + (k + 2) % 3];
        if (a != x && b != x) continue;
        if (has_positive_pair(opp, g[k]) || board::is_in_own_pos_pair(g, k)) continue;
        int old = value(g[k]);
        if (x > old + (early ? 7 : 0)) continue;
        if (drawn && x == 3 && high >= 9 && high - old > 3) continue;
        if (best < 0 || old > value(g[best])) best = k;
    }
    return best;
}

inline Decision middle(const View& v, int x, bool drawn) {
    const Grid& g = v.own();
    const Grid& opp = v.opp();
    const Kind place = drawn ? Kind::exchange : Kind::take;
    const int h = count_hidden(g), o = count_hidden(opp);
    const int blind = board::best_blind_slot(g, x);
    if (v.quiet >= 56) {
        if (x <= 2 || (!drawn && !v.stock_size)) {
            return {{place, blind}, "Break the exchange loop by using a hidden card."};
        }
        if (!drawn) return {{Kind::draw, -1}, "Draw to break the long run of exposed exchanges."};
        return {{Kind::reject, board::best_flip_slot(g)}, "End the exchange loop by revealing a card."};
    }
    const int lead = estimate(opp) - estimate(g);
    const bool urgent = (o == 1 && lead <= 6) || (o == 2 && lead <= 2);
    const int target = exposed_target(g, opp, urgent);
    const int high = target < 0 ? kMinRank - 1 : g[target];
    const auto mine = board::find_pair(g, x);
    const auto theirs = board::find_pair(opp, x);
    if (mine.has && mine.clear_gain >= (x >= 3 ? 6 : 10) &&
        (!theirs.has || mine.odd_est >= theirs.odd_est + (drawn ? -4 : 2))) {
        return {{place, mine.slot}, "Clear this column. The three matching cards cover the displaced card on the pile."};
    }
    if (!urgent && x >= 3 && !mine.has) {
        bool early = h >= 7 && o >= 7 && !theirs.has;
        int pair = build_pair(g, opp, x, early, drawn, high);
        if (pair >= 0) {
            return {{place, pair}, early ? "Both boards still have seven or more hidden cards. Build the pair while there is time to complete it."
                                          : "This makes a pair without paying extra points, counting a hidden card as five."};
        }
    }

    if (x <= 1) {
        int threshold = h == 2 ? 4 : o == 1 ? 3 : 5;
        if (high >= threshold || (x < 0 && clears(g, blind, x) && target >= 0)) {
            return {{place, target}, "Keep the low card and preserve your hidden cards with a face-up swap."};
        }
        return {{place, blind}, "Keep this low card in a hidden spot. The exposed alternatives offer too little or help your opponent."};
    }
    if ((x <= (drawn ? 3 : 2) && high >= 10) ||
        (h == 2 && x <= (drawn ? 4 : 2) && high - x >= 5) ||
        (urgent && (drawn ? high - x >= 4 : x <= 3 && high >= 8))) {
        return {{place, target}, "Take the large point saving while keeping your hidden cards for later."};
    }
    if (!drawn) {
        if (v.stock_size) return {{Kind::draw, -1}, "The discard misses the cut for a swap, a clear or a useful pair. Try the stock."};
        return {{place, blind}, "With no stock available, take the discard into a hidden spot."};
    }
    if (theirs.has && theirs.clear_gain >= 12) {
        if (high >= 5 && !clears(g, target, x)) {
            return {{place, target}, "Rejecting would offer them a large clear. Keep this card on an exposed spot."};
        }
        // Clearing a shared pair hands the same rank straight back.
        for (int k = 0; k < kBoardSize; ++k) {
            int slot = (blind + k) % kBoardSize;
            if (g[slot] == kHidden && !clears(g, slot, x)) {
                return {{place, slot}, "Keep this draw to deny their clear. The hidden card goes to the pile."};
            }
        }
    }
    return {{Kind::reject, board::best_flip_slot(g)}, "Pass on the draw. Prefer flipping beside high cards with room for a pair."};
}

inline Decision decide(const View& v) {
    if (v.phase == Phase::opening) {
        Action action = opening(v);
        auto column = v.own().begin() + action.slot / 3 * 3;
        bool same = std::any_of(column, column + 3, is_rank);
        return {action, same ? "The opening discard matches your high card. Try for a pair and an immediate clear if you start."
                             : "Open two different columns to leave room for pairs."};
    }
    bool drawn = v.phase == Phase::drawn;
    int x = drawn ? v.drawn : v.top();
    if (v.closer >= 0) return reply(v, x, drawn);
    int hidden = count_hidden(v.own());
    if (!hidden) throw std::invalid_argument("No hidden cards on an open board");
    if (hidden == 1) return last_card(v, x, drawn);
    return middle(v, x, drawn);
}

}  // namespace human_detail

inline Action human_move(const View& v, std::string* why = nullptr) {
    const auto decision = human_detail::decide(v);
    if (!v.legal(decision.action)) throw std::invalid_argument("No legal human strategy action");
    if (why) *why = decision.reason;
    return decision.action;
}

inline Bot human_bot() {
    return [](const View& v) { return human_move(v); };
}

}  // namespace skyjo::v4
