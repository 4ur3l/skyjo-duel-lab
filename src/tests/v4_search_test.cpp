#include "../policies/v4_search.hpp"

#include <cassert>
#include <iostream>

using namespace skyjo;

namespace {

Grid column(int a, int b, int c) {
    Grid g;
    g.fill(kEmptySlot);
    g[0] = a;
    g[1] = b;
    g[2] = c;
    return g;
}

bool near(double a, double b) { return std::abs(a - b) < 1e-10; }

void test_paired_sampling() {
    // Closing player has 15, making 100 without a double. Replacing 11
    // wins on a hidden zero and loses on a 12. Covering the hidden card
    // scores 15, doubling the closer and winning on both deals.
    std::array<Grid, 2> boards{column(11, 3, 0), column(6, 5, 4)};
    boards[0][3] = boards[0][4] = 0;
    boards[0][5] = kHidden;
    Counts pool{};
    pool[rank_index(0)] = pool[rank_index(12)] = 1;
    std::vector<int> discards{8};
    std::vector<Event> history;
    View v{boards, pool, pool, pool, discards, history, {95, 85}, 0, 2, 20, 1, 1,
           1, Phase::drawn};
    Action gamble{Kind::exchange, 0};
    Action lock{Kind::exchange, 5};
    constexpr int samples = 4096;
    auto result = v4::search(v, gamble, lock, samples);
    assert(result.action == lock);
    assert(std::abs(result.baseline_mean - 0.5) < 0.03);
    assert(near(result.alternative_mean, 1.0));
    assert(near(result.gain, 1.0 - result.baseline_mean));
    assert(near(result.baseline_se, result.se));
    assert(near(result.se, std::sqrt(result.baseline_mean * result.gain / (samples - 1))));

    auto reverse = v4::search(v, lock, gamble, samples);
    assert(reverse.action == lock && reverse.gain == -result.gain && reverse.se == result.se);
    auto same = v4::search(v, gamble, gamble, samples);
    assert(same.gain == 0.0 && same.se == 0.0 && same.baseline_mean == result.baseline_mean);
    assert(discards == std::vector<int>{8} && boards[0][5] == kHidden && count_sum(pool) == 2);

    std::swap(boards[0], boards[1]);
    std::swap(v.scores[0], v.scores[1]);
    v.me = 1;
    v.closer = 0;
    auto swapped = v4::search(v, gamble, lock, samples);
    assert(swapped.gain == result.gain && swapped.se == result.se);

    // Before recycling there is just one copy of each rank to share.
    SplitMix64 rng(15);
    for (int i = 0; i < 32; ++i) {
        auto deal = v4::rollout::sample(v, rng);
        assert(count_sum(deal.stock) == 1);
        assert(deal.stock[rank_index(deal.faces[1][5])] == 0);
    }
}

void test_recycled_pile() {
    std::array<Grid, 2> boards{column(1, 2, kHidden), column(6, 5, 4)};
    Counts hidden{}, stock{}, unseen{};
    hidden[rank_index(12)] = 1;
    stock[rank_index(-2)] = 1;
    unseen[rank_index(12)] = unseen[rank_index(-2)] = 1;
    std::vector<int> discards{11};
    std::vector<Event> history;
    View v{boards, hidden, stock, unseen, discards, history, {99, 76}, 0, 2, 40, 1, 1,
           kEmptyCard, Phase::pile, true};
    // Taking the 11 scores 113–106. Drawing the only -2 wins 100–106.
    Action draw{Kind::draw, -1};
    auto r = v4::search(v, {Kind::take, 2}, draw, 8);
    assert(r.action == draw && r.gain == 1.0 && r.se == 0.0);
}

void test_same_hidden_deal() {
    auto mine = column(12, 12, kHidden);
    mine[3] = mine[4] = 0;
    mine[5] = kHidden;
    std::array<Grid, 2> boards{mine, column(4, 3, 2)};
    Counts pool{};
    pool[rank_index(12)] = pool[rank_index(0)] = 1;
    std::vector<int> discards{2};
    std::vector<Event> history;
    View v{boards, pool, pool, pool, discards, history, {0, 0}, 0, 0, 5, 1, 0, 7, Phase::drawn};
    // Flipping either slot first gives the same final result for a fixed deal.
    // Which slot contains the 12 still changes the result across deals.
    Action a{Kind::reject, 2};
    Action b{Kind::reject, 5};
    auto r = v4::search(v, a, b, 64);
    assert(r.action == a && r.gain == 0 && r.se == 0 && r.baseline_se > 0);
}

void test_automatic_final_clears() {
    std::array<Grid, 2> boards{column(12, kHidden, kHidden), column(3, 1, 2)};
    boards[0][3] = boards[0][4] = 10;
    boards[0][5] = kHidden;
    Counts hidden{}, stock{};
    hidden[rank_index(12)] = 2;
    hidden[rank_index(10)] = 1;
    std::vector<int> discards{2};
    std::vector<Event> history;
    View v{boards, hidden, stock, hidden, discards, history, {99, 90}, 0, 2, 41, 1, 0,
           7, Phase::drawn, true};
    v4::rollout::Sample deal{};
    deal.faces[0][1] = deal.faces[0][2] = 12;
    deal.faces[0][5] = 10;
    std::vector<int> scratch;
    // Rejecting flips the 10 immediately. Two hidden 12s clear on the forced reveal.
    assert(v4::rollout::simulate(v, {Kind::reject, 5}, deal, scratch) == 1.0);
    assert(scratch == (std::vector<int>{2, 7, 10, 10, 10}));
}

void test_last_reply_and_doubling() {
    std::array<Grid, 2> boards{column(3, 1, kHidden), column(3, 1, kHidden)};
    Counts hidden{}, stock{};
    hidden[rank_index(10)] = hidden[rank_index(1)] = 1;
    std::vector<int> discards{11};
    std::vector<Event> history;
    View v{boards, hidden, stock, hidden, discards, history, {0, 0}, 0, 0, 10, -1, 0,
           1, Phase::drawn, true};
    v4::rollout::Sample deal{};
    deal.faces[0][2] = 10;
    deal.faces[1][2] = 1;
    std::vector<int> scratch;
    double p = v4::rollout::simulate(v, {Kind::exchange, 2}, deal, scratch);
    // The 10 stays on top, the 11 recycles and is rejected. A 5–5 tie doubles us.
    assert(scratch == (std::vector<int>{10, 11}));
    double expected = v3_meta::match_equity_from_totals(10, 5, v3_meta::kDefaultParams);
    assert(near(p, 0.5 + expected / 2000.0));

    boards = {column(-2, 0, kHidden), column(-1, 0, kHidden)};
    hidden[rank_index(1)] = 0;
    hidden[rank_index(-2)] = 1;
    deal.faces[1][2] = -2;
    v.drawn = -1;
    // A -3 tie is immune to doubling.
    assert(near(v4::rollout::simulate(v, {Kind::exchange, 2}, deal, scratch), 0.5));
}

}  // namespace

int main() {
    test_paired_sampling();
    test_recycled_pile();
    test_same_hidden_deal();
    test_automatic_final_clears();
    test_last_reply_and_doubling();
    std::cout << "V4 search checks passed\n";
}
