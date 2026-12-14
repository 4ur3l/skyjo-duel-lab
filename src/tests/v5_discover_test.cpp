#include "../v5_discovery.hpp"

#include <cassert>
#include <iostream>

namespace {

using namespace skyjo;
using namespace skyjo::v5_discovery;

void sampling() {
    std::array<Grid, 2> boards;
    for (auto& g : boards) g.fill(kHidden);
    Counts pool = full_counts();
    std::vector<int> discards{3};
    std::vector<Event> history;
    View v{boards, pool, pool, pool, discards, history};
    v.stock_size = 125;
    Reservoir reservoir(42, 2);
    reservoir.consider(v, {Kind::reveal, 0}, 42);
    v.phase = Phase::pile;
    for (v.turn = 1; v.turn <= 20; ++v.turn) {
        reservoir.consider(v, {Kind::draw, -1}, 42);
    }
    v.phase = Phase::drawn;
    v.drawn = 2;
    reservoir.consider(v, {Kind::exchange, 1}, 42);
    boards[0].fill(4);
    boards[0][0] = boards[0][1] = kHidden;
    assert(stage(v) == Stage::late);
    boards[0][1] = 3;
    assert(stage(v) == Stage::closing);
    v.closer = 1;
    assert(stage(v) == Stage::reply);
    discards.push_back(7);
    history.push_back({EventType::deal});
    pool.fill(0);
    const auto& pile = reservoir.buckets[0];
    assert(pile.visits == 20 && pile.positions.size() == 2);
    assert(pile.positions[0].turn != pile.positions[1].turn);
    assert(reservoir.buckets[1].visits == 1);
    View snapshot = reservoir.buckets[1].positions.front().view();
    assert(snapshot.drawn == 2 && snapshot.top() == 3 && snapshot.history.empty());
    assert(count_hidden(snapshot.own()) == 12 && snapshot.hidden_counts == full_counts());
}

void paired_validation() {
    // Final reply. Replacing the 11 wins when the hidden card is 0, loses on
    // 12. Replacing the hidden card instead forces a double and wins either way.
    constexpr int E = kEmptySlot;
    std::array<Grid, 2> boards{{{11, 3, 0, 0, 0, kHidden, E, E, E, E, E, E},
                                {6, 5, 4, E, E, E, E, E, E, E, E, E}}};
    Counts pool{};
    pool[rank_index(0)] = pool[rank_index(12)] = 1;
    std::vector<int> discards{8};
    std::vector<Event> history;
    View v{boards, pool, pool, pool, discards, history, {95, 85}, 0, 2, 20, 1, 1,
           1, Phase::drawn};
    Action lock{Kind::exchange, 5};
    Position position(v, {Kind::exchange, 0}, 9);
    auto r = compare(position, 32, 512);
    assert(r.legal_actions == 7 && r.alternative == lock);
    assert(r.alternative_mean == 1 && std::abs(r.gain - 0.5) < 0.08);
    assert(std::abs(r.gain + r.incumbent_mean - 1) < 1e-12);
    assert(std::abs(r.se - std::sqrt(r.gain * (1 - r.gain) / 511)) < 1e-12);
    // Neither the recorded match seed nor the length of the screen can move
    // validation's random stream.
    position.seed = 10;
    auto repeat = compare(position, 64, 512);
    assert(r.gain == repeat.gain && r.se == repeat.se);
    position.incumbent = lock;
    auto worse = compare(position, 32, 512);
    assert(worse.alternative != lock && worse.screen_gain < 0 && worse.gain < 0);
}

}  // namespace

int main() {
    sampling();
    paired_validation();
    std::cout << "V5 discovery checks passed\n";
}
