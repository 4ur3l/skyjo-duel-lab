#include "../policies/registry.hpp"

#include <cassert>
#include <cmath>
#include <iostream>

namespace {

using namespace skyjo;
constexpr int H = kHidden, E = kEmptySlot;

struct State {
    std::array<Grid, 2> boards;
    Counts pool = skyjo::full_counts();
    std::vector<int> discards;
    std::vector<Event> history;
    View view{boards, pool, pool, pool, discards, history};

    State(Grid ours, Grid other, int top, int draw = kEmptyCard)
        : boards{ours, other}, discards{top} {
        for (const auto& g : boards) {
            for (int x : g) if (is_rank(x)) --pool[rank_index(x)];
        }
        --pool[rank_index(top)];
        if (is_rank(draw)) --pool[rank_index(draw)];
        view.phase = is_rank(draw) ? Phase::drawn : Phase::pile;
        view.drawn = draw;
        view.stock_size = count_sum(pool) - count_hidden(ours) - count_hidden(other);
    }
};

void drawn_two() {
    // First turn at 0-0. Both generations reject this 2. The highlighted
    // slot is the card to turn over, not the destination of the 2.
    State s({2,H,H, 5,H,H, H,H,H, H,H,H}, {4,H,H, 1,H,H, H,H,H, H,H,H}, 8, 2);
    s.view.turn = 1;
    const Action beside_five{Kind::reject, 4}, untouched{Kind::reject, 6};
    assert(v4::human_move(s.view) == beside_five);
    assert(v4::move(s.view) == beside_five);
    assert(v5::human_move(s.view) == untouched);
    assert(v5::move(s.view) == untouched);
}

void final_turns() {
    State close({0,1,H, E,E,E, E,E,E, E,E,E}, {8,9,10, 6,7,H, E,E,E, E,E,E}, 8);
    close.view.scores = {90,74};
    const Action lock{Kind::take, 2};
    assert(v4::close_value(close.view, lock, v5::reply_future) == 1);
    assert(v5::move(close.view) == lock);
    close.view.scores[1] = 73;
    assert(v4::close_value(close.view, lock, v5::reply_future) < 1);
    close.view.quiet = 56;
    assert(v5::move(close.view) == v4::move(close.view));

    State reply({11,3,0, 0,0,H, E,E,E, E,E,E}, {6,5,4, E,E,E, E,E,E, E,E,E}, 8, 1);
    reply.view.scores = {95,85};
    reply.view.closer = 1;
    assert((v5::move(reply.view) == Action{Kind::exchange, 5}));
    assert(v5::reply_future(85,85) < 0);
    assert(std::abs(v5::reply_future(85,75) + 2 * v5::match_share(75,85,true) - 1) < 1e-12);
}

// Same terminal pose from either perspective. Only one remaining hidden
// face can affect the result. Check both the starter flag and the marginal
// uncertainty of the alternative used by the new waiting comparison.
void search_values() {
    State reply({11,3,0, 0,0,H, E,E,E, E,E,E}, {6,5,4, E,E,E, E,E,E, E,E,E}, 8, 1);
    reply.view.scores = {35,45};
    reply.view.closer = 1;
    const Action a{Kind::exchange, 0}, b{Kind::exchange, 5};
    auto first = v4::search_with(reply.view, a, b, 128, v5::match_share);
    auto reverse = v4::search_with(reply.view, b, a, 128, v5::match_share);
    assert(first.baseline_se > 0 && first.alternative_se == 0);
    assert(first.alternative_se == reverse.baseline_se && first.baseline_se == reverse.alternative_se);
    // Covering the hidden card gives 15, doubling their close to 30.
    assert(std::abs(first.alternative_mean - v5::match_share(50,75,false)) < 1e-12);
    State closer({1,0,H, E,E,E, E,E,E, E,E,E}, {5,7,H, E,E,E, E,E,E, E,E,E}, 8, 0);
    auto credit = [](int, int, bool starts) { return starts ? 1.0 : 0.0; };
    auto lock = v4::search_with(closer.view, {Kind::exchange,2}, {Kind::reject,2}, 10, credit);
    assert(lock.baseline_mean == 1 && lock.alternative_mean == 1);
}

void live_and_cached() {
    int changes = 0, late_changes = 0;
    auto check = [&](const View& v) {
        const Action v4_move = v4::move(v);
        std::string reason;
        auto a = v5::move(v, &reason, &v4_move);
        assert(v.legal(a) && v5::move(v) == a && !reason.empty());
        if (v.closer == -1 && a != v4_move) {
            ++changes;
            if (count_hidden(v.own()) == 1) ++late_changes;
        }
        return a;
    };
    for (int i = 0; i < 5; ++i) {
        assert(match(check, v4::human_bot(), mix64(5010000000ULL + i)).status == Status::finished);
    }
    assert(changes && late_changes);
    for (const auto& name : policy_names()) {
        if (name.find("v5-") != 0) continue;
        auto r = match(make_policy(name), v4::human_bot(), mix64(5010000010ULL));
        assert(r.status == Status::finished);
    }
}

}  // namespace

int main() {
    drawn_two();
    final_turns();
    search_values();
    live_and_cached();
    std::cout << "V5 META checks passed\n";
}
