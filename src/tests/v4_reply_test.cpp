// Independent enumerations of physical hidden deals and last-turn choices.
#include "../policies/v4_reply.hpp"

#include <cmath>
#include <initializer_list>
#include <iostream>
#include <stdexcept>

namespace {
using namespace skyjo;
namespace reply = v4::reply_detail;

void check(bool pass, const char* message) {
    if (!pass) throw std::runtime_error(message);
}

// Deliberately slow oracle. Fill each slot, then score complete columns directly.
using Histogram = std::array<uint64_t, reply::kScores>;

void enumerate(Grid& g, Counts& pool, int slot, uint64_t ways, Histogram& out) {
    while (slot < kBoardSize && g[slot] != kHidden) ++slot;
    if (slot == kBoardSize) {
        int score = 0;
        for (int j = 0; j < kBoardSize; j += 3) {
            if (g[j] == kEmptySlot || (g[j] == g[j + 1] && g[j] == g[j + 2])) continue;
            score += g[j] + g[j + 1] + g[j + 2];
        }
        out[score - reply::kMinPoints] += ways;
        return;
    }
    for (int i = 0; i < kNumRanks; ++i) {
        if (!pool[i]) continue;
        g[slot] = i + kMinRank;
        int copies = pool[i]--;
        enumerate(g, pool, slot + 1, ways * copies, out);
        ++pool[i];
    }
    g[slot] = kHidden;
}

Histogram brute(Grid g, Counts pool) {
    Histogram out{};
    enumerate(g, pool, 0, 1, out);
    return out;
}

void check_histogram(const Grid& g, std::initializer_list<int> cards) {
    Counts pool{};
    for (int r : cards) ++pool[rank_index(r)];
    auto expected = brute(g, pool);
    reply::RevealCounts<kBoardSize> counts(pool, count_hidden(g));
    auto result = counts.distribution(g);
    for (int i = 0; i < reply::kScores; ++i) {
        check(result.weight[i] == expected[i], "wrong count for a final score");
    }
}

void check_large_pool() {
    // Three fully hidden columns and a pair. The number of ordered deals
    // exceeds 64 bits, even though the subset table still fits in uint64_t.
    Grid g{};
    g.fill(kHidden);
    g[0] = g[1] = 11;
    Counts pool = full_counts();
    pool[rank_index(11)] -= 2;
    reply::RevealCounts<kBoardSize> counts(pool, 10);
    auto result = counts.distribution(g);
    reply::Scores<kBoardSize>::Ways expected = 1;
    for (int i = 0; i < 10; ++i) expected *= count_sum(pool) - i;
    for (auto mass : result.weight) {
        check(mass >= 0, "negative mass after clear correction");
        expected -= mass;
    }
    check(expected == 0, "lost ordered deals in a large pool");
}

double oracle_card(const View& v, int card, bool drawn, const Counts& pool) {
    double best = -2;
    int closer = v3_meta::exposed_sum(v.opp_board());
    for (int k = drawn ? -1 : 0; k < kBoardSize; ++k) {
        Grid g = v.me_board();
        if (k >= 0) {
            if (g[k] == kEmptySlot) continue;
            g[k] = card;
        }
        auto scores = brute(g, pool);
        double sum = 0, mass = 0;
        for (int i = 0; i < reply::kScores; ++i) {
            if (!scores[i]) continue;
            double payoff = v3_meta::reply_terminal_equity(i + reply::kMinPoints, closer,
                v.me_score(), v.opp_score(), v3_meta::kDefaultParams);
            sum += scores[i] * std::clamp(payoff / 1000, -1.0, 1.0);
            mass += scores[i];
        }
        best = std::max(best, sum / mass);
    }
    return best;
}

void check_stock_conditioning() {
    std::vector<int> discards{7};
    std::vector<Event> history;
    std::array<Grid, 2> boards{};
    boards[0] = {6, 6, 7, kEmptySlot, kEmptySlot, kEmptySlot,
                 kEmptySlot, kEmptySlot, kEmptySlot, kEmptySlot, kEmptySlot, kEmptySlot};
    for (int h = 1; h <= 4; ++h) {
        boards[1] = {9, 9, 0, 2, 2, 0, 3, 0, 0, 0, 1, 0};
        Counts hidden{}, pile{};
        for (int i = 0; i < h; ++i) {
            boards[1][3 * i + 2] = kHidden;
            ++hidden[rank_index(std::array<int, 4>{9, -2, 2, 1}[i])];
        }
        for (int r : {-2, 9, 9, 2, 11}) ++pile[rank_index(r)];
        Counts shared = hidden;
        for (int i = 0; i < kNumRanks; ++i) shared[i] += pile[i];
        for (bool recycled : {false, true}) {
            const Counts& pool = recycled ? hidden : shared;
            const Counts& stock = recycled ? pile : shared;
            View v{boards, pool, stock, shared, discards, history, {67, 81}, 1, 4, 25, 0,
                   count_sum(pile), kEmptyCard, Phase::pile, recycled, 0};
            double take = oracle_card(v, v.top(), false, pool);
            double draw = 0;
            for (int i = 0; i < kNumRanks; ++i) {
                if (!stock[i]) continue;
                Counts rest = pool;
                if (!recycled) --rest[i];
                draw += stock[i] * oracle_card(v, i + kMinRank, true, rest);
            }
            draw /= count_sum(stock);
            auto best = reply::best_reply(v);
            check(v.legal(best.action), "illegal stock or discard choice");
            check(std::abs(best.equity - std::max(take, draw)) < 1e-12,
                  "wrong conditional stock or discard equity");
            if (std::abs(take - draw) > 1e-12) {
                check((best.action.kind == Kind::draw) == (draw > take), "wrong pile choice");
            }
        }
    }
}

void check_pair_rescue() {
    // V3 self-play, paired seed 2700000003. Breaking the 12s saves 0.33 points on
    // average but rules out doubling the closer. A natural clear rescues 38,980
    // of the 108 * 107 * 106 equally likely ordered deals.
    std::array<Grid, 2> boards{};
    boards[0] = {12, 12, kHidden, 1, -1, 1, 1, 2, 0, 2, kHidden, kHidden};
    boards[1] = {-1, 12, 0, 0, 12, 0, -2, -1, 0, 1, -1, -1};
    Counts c{4, 5, 10, 6, 7, 7, 7, 8, 10, 8, 5, 8, 8, 10, 5};
    std::vector<int> discards{8, 7, 5, 8, 4, 4, 8, 2, 7, 8, 9, 5, 3, 8, 4, 3, 3, 10, 12, 9};
    std::vector<Event> history;
    View v{boards, c, c, c, discards, history, {57, 51}, 0, 3, 23, 1, 105, 10,
           Phase::drawn, false, 0};
    auto scores = brute(boards[0], c);
    uint64_t doubles = 0;
    for (int i = 0; i + reply::kMinPoints <= 19; ++i) doubles += scores[i];
    check(doubles == 38980, "wrong rescue probability");
    check(v3_meta::move(v) == Action{Kind::exchange, 0}, "V3 counterexample changed");
    check(v4::final_reply(v) == Action{Kind::reject, 2}, "missed live 12 rescue");
    check(std::abs(reply::best_reply(v).equity - oracle_card(v, 10, true, c)) < 1e-12,
          "wrong expected value of rescue");
}

void check_guaranteed_win() {
    std::array<Grid, 2> boards{};
    boards[0] = {12, 12, kHidden, 1, -1, kHidden, 1, 2, 0, 2, kHidden, kHidden};
    boards[1] = {6, 6, 7, kEmptySlot, kEmptySlot, kEmptySlot,
                 kEmptySlot, kEmptySlot, kEmptySlot, kEmptySlot, kEmptySlot, kEmptySlot};
    Counts c = full_counts();
    for (const auto& g : boards) {
        for (int r : g) {
            if (is_rank(r)) --c[rank_index(r)];
        }
    }
    --c[rank_index(12)];
    std::vector<int> discards{12};
    std::vector<Event> history;
    View v{boards, c, c, c, discards, history, {58, 81}, 0, 4, 20, 1, count_sum(c) - 4,
           kEmptyCard, Phase::pile, false, 0};
    auto win = reply::best_reply(v);
    check(win.certain_win && win.action == Action{Kind::take, 2}, "missed sure win with 3 hidden");
    ++v.scores[0];
    check(!reply::best_reply(v).certain_win, "possible 100–100 tie treated as a win");
}
}  // namespace

int main() {
    constexpr int h = skyjo::kHidden;
    check_histogram({12, 12, h, 12, 12, h, -2, -2, h, -1, h, h},
                    {12, 12, 12, -2, -1, -1, 4, 3});
    check_histogram({h, h, h, 7, h, h, 7, 7, h, 4, 3, 2}, {7, 7, 7, 7, 7, 7, 0, 2});
    check_histogram({h, h, h, h, h, h, h, h, h, 1, 2, h}, {4, 4, 4, 4, 4, 4, -1, -1, -1, -1});
    check_large_pool();
    check_stock_conditioning();
    check_pair_rescue();
    check_guaranteed_win();
    std::cout << "v4_reply_test: exact final-reveal distributions and choices passed\n";
}
