#pragma once

#include "v4_reply.hpp"

namespace skyjo::v4 {

// Exchange or flip our last card. The revealed rank changes the other
// player's beliefs even when a triple immediately covers that discard.
// Integrate the best public reply separately for every possible reveal.
inline double close_value(const View& v, Action action,
                          reply_detail::Future future = reply_detail::v4_future) {
    int incoming = v.phase == Phase::drawn ? v.drawn : v.top();
    double total = 0;
    auto boards = v.boards;
    std::vector<int> discards;
    discards.reserve(kDeckSize);
    for (int i = 0; i < kNumRanks; ++i) {
        if (!v.hidden_counts[i]) continue;
        int placed = action.kind == Kind::reject ? i - 2 : incoming;
        int discarded = action.kind == Kind::reject ? incoming : i - 2;
        boards[v.me] = v3_meta::apply_exchange(v.me_board(), action.slot, placed);
        discards = v.discards;
        if (action.kind == Kind::take) discards.pop_back();
        discards.push_back(discarded);
        if (boards[v.me][action.slot] == kEmptySlot) discards.insert(discards.end(), 3, placed);

        Counts hidden = v.hidden_counts;
        --hidden[i];
        Counts stock = v.stock_counts;
        if (!v.recycled) --stock[i];
        Counts unseen = v.unseen;
        --unseen[i];
        int stock_size = v.stock_size;
        bool recycled = v.recycled;
        if (stock_size == 0 && discards.size() > 1) {
            int top = discards.back();
            stock.fill(0);
            for (int r : discards) ++stock[rank_index(r)];
            --stock[rank_index(top)];
            stock_size = static_cast<int>(discards.size()) - 1;
            discards.assign(1, top);
            for (int j = 0; j < kNumRanks; ++j) unseen[j] = hidden[j] + stock[j];
            recycled = true;
        }
        int next_turn = v.turn < std::numeric_limits<int>::max() ? v.turn + 1 : v.turn;
        View reply{boards, hidden, stock, unseen, discards, v.history, v.scores, 1 - v.me,
                   v.round, next_turn, v.me, stock_size, kEmptyCard, Phase::pile, recycled, 0};
        total += v.hidden_counts[i] * (0.5 - 0.5 * reply_detail::best_reply(reply, future).equity);
    }
    return total / count_sum(v.hidden_counts);
}

}  // namespace skyjo::v4
