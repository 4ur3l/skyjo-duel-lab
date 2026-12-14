#include "../policies/v4_meta.hpp"

#include <iostream>
#include <stdexcept>

using namespace skyjo;

namespace {

constexpr int H = kHidden;
constexpr int E = kEmptySlot;

void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

struct Position {
    std::array<Grid, 2> boards;
    std::vector<int> discards;
    std::vector<Event> history;
    Counts pool = full_counts();
    View v{boards, pool, pool, pool, discards, history};

    Position(Grid own, Grid opponent, int offer, Phase phase = Phase::pile)
        : boards{own, opponent}, discards{phase == Phase::drawn ? 7 : offer} {
        for (const auto& board : boards) {
            for (int rank : board) {
                if (is_rank(rank)) --pool[rank_index(rank)];
            }
        }
        --pool[rank_index(discards.back())];
        if (phase == Phase::drawn) {
            v.drawn = offer;
            --pool[rank_index(offer)];
        }
        v.phase = phase;
        v.stock_size = count_sum(pool) - count_hidden(own) - count_hidden(opponent);
    }
};

void opening_and_opponent_pace() {
    Position p({10,H,H, H,H,H, H,H,H, H,H,H}, {5,H,H, H,H,H, H,H,H, H,H,H}, 10, Phase::opening);
    check(v4::move(p.v) == Action{Kind::reveal, 1}, "try for the matching opening 10");
    p.v.round = 1;
    p.history.push_back({EventType::closing, 0, 1});
    check(v4::move(p.v) == Action{Kind::reveal, 3}, "previous closer gets first use of discard");

    Position race({11,11,H, 0,H,H, 0,H,H, E,E,E}, {1,0,H, 2,H,H, E,E,E, E,E,E}, 0);
    const Action patient = v4::middle(race.v);
    check(patient.kind == Kind::take && race.v.legal(patient) && race.boards[0][patient.slot] == H,
          "keep live pair with time left");
    race.v.round = 1;
    race.history.push_back({EventType::deal, 0});
    for (int k = 0; k < 12; ++k) {
        race.history.push_back({k < 2 ? EventType::opening : EventType::move, 0, 1, k, 5});
    }
    race.history.push_back({EventType::closing, 0, 1});
    race.history.push_back({EventType::deal, 1});
    check(v4::observe(race.v).fast(), "observe rapid reveals across rounds");
    check(v4::middle(race.v) == Action{Kind::take, 0}, "break the pair sooner against a fast player");
    for (auto& e : race.history) {
        if (e.type == EventType::move) e.slot = 0;
    }
    check(v4::observe(race.v).patient(), "repeated exposed swaps are not reveals");
    check(v4::middle(race.v) == patient, "no opponent state carried across calls");
}

void choices_before_closing() {
    Position zero({0,0,11, 4,H,H, H,H,H, H,H,H}, {11,11,6, H,H,H, H,H,H, H,H,H}, 0);
    check(v4::move(zero.v) == Action{Kind::take, 2}, "clear on zero and bury the 11");
    Position low({3,6,-2, 12,H,H, H,H,H, H,H,H}, {9,H,H, 5,H,H, H,H,H, H,H,H}, 3,
                 Phase::drawn);
    check(v4::move(low.v) == Action{Kind::exchange, 3}, "nine certain points beat a speculative pair");
    Position expiring({11,11,9, 11,11,-2, H,H,H, E,E,E}, {0,1,H, E,E,E, E,E,E, E,E,E}, 0);
    check(v4::middle(expiring.v).slot == 3, "sacrifice the less valuable of two matching pairs");

    Position end({7,1,0, 0,1,H, 0,1,H, E,E,E}, {2,0,H, E,E,E, E,E,E, E,E,E}, 3);
    check(v4::middle(end.v).kind == Kind::draw, "ordinary two-hidden discard");
    end.v.scores[0] = 92;
    check(v4::middle(end.v) == Action{Kind::take, 0}, "bank four points near 100");

    Position risk({4,0,H, H,H,H, H,H,H, H,H,H}, {12,12,8, 10,10,6, 9,9,4, H,H,H}, 0);
    check(v4::move(risk.v) == Action{Kind::take, 0}, "use a safe 4 when blind discards are dangerous");
    Position safe({4,0,H, H,H,H, H,H,H, H,H,H}, {12,3,8, 10,1,6, 9,2,4, H,H,H}, 0);
    const Action blind = v4::move(safe.v);
    check(blind.kind == Kind::take && safe.v.legal(blind) && safe.boards[0][blind.slot] == H,
          "use a hidden spot with few threats");

    Position stock({9,1,H, H,H,H, H,H,H, H,H,H}, {8,3,H, H,H,H, H,H,H, H,H,H}, 2);
    Counts hidden{}, pile{}, unseen{};
    hidden[rank_index(6)] = hidden[rank_index(7)] = 10;
    pile[rank_index(0)] = pile[rank_index(12)] = 10;
    unseen = hidden;
    for (int i = 0; i < kNumRanks; ++i) unseen[i] += pile[i];
    View recycled{stock.boards, hidden, pile, unseen, stock.discards, stock.history,
                  {0,0}, 0, 0, 100, -1, 20, kEmptyCard, Phase::pile, true};
    check(v4::move(recycled).kind == Kind::draw, "draw when stock has plenty of zeros");
    std::swap(pile[rank_index(0)], pile[rank_index(5)]);
    std::swap(unseen[rank_index(0)], unseen[rank_index(5)]);
    check(v4::move(recycled) == Action{Kind::take, 0}, "take the 2 from an unhelpful stock");
}

void close_or_wait() {
    Position locked({0,1,H, E,E,E, E,E,E, E,E,E}, {8,9,10, 6,7,H, E,E,E, E,E,E}, 8);
    locked.v.scores = {90, 74};
    // Closing on 9 makes 99. Their lowest possible reply is 26, making 100.
    check(v4::close_value(locked.v, {Kind::take, 2}) == 1.0, "enumerate a guaranteed match win");
    check(v4::move(locked.v) == Action{Kind::take, 2}, "take the winning 8");
    locked.v.scores[1] = 73;
    check(v4::close_value(locked.v, {Kind::take, 2}) < 1.0, "allow a reply keeping both below 100");

    // A real two-seat deal must encounter a decision changed by the search.
    int changes = 0;
    Bot hero = [&](const View& v) {
        Action action = v4::move(v);
        if (action != v4::move(v, 0)) ++changes;
        return action;
    };
    for (int i = 0; i < 4; ++i) {
        auto result = match(hero, v3_meta::bot(), mix64(4000000000ULL + i));
        check(result.status == Status::finished, "search match stalled");
    }
    check(changes > 0, "Monte Carlo lookahead did not affect actual play");
}

}  // namespace

int main() {
    opening_and_opponent_pace();
    choices_before_closing();
    close_or_wait();
    std::cout << "V4 strategy checks passed\n";
}
