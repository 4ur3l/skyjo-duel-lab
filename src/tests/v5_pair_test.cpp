#include "../policies/v5_pair.hpp"
#include "../policies/v4_meta.hpp"

#include <iostream>
#include <stdexcept>

namespace {

using namespace skyjo;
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

    Position(Grid own, Grid other, int card, Phase phase = Phase::pile)
        : boards{own, other}, discards{phase == Phase::drawn ? 5 : card} {
        for (const auto& board : boards) {
            for (int rank : board) if (is_rank(rank)) --pool[rank_index(rank)];
        }
        --pool[rank_index(discards.back())];
        if (phase == Phase::drawn) {
            v.drawn = card;
            --pool[rank_index(card)];
        }
        v.phase = phase;
        v.stock_size = count_sum(pool) - count_hidden(own) - count_hidden(other);
    }

    void expect(Action base, Action wanted, const char* why) const {
        check(v.legal(base), "invalid test move");
        auto move = v5::pair_move(v, base);
        check(v.legal(move) && move == wanted, why);
    }
};

const Grid offer{8,H,H, 7,H,H, H,H,H, H,H,H};
const Grid opponent{8,H,H, 4,H,H, H,H,H, H,H,H};
const Action take8{Kind::take, 0};

void denial() {
    Position p(offer, opponent, 0);
    check(v4::move(p.v) == take8, "V4 normally releases the matching eight");
    p.expect(take8, {Kind::take, 3}, "give up one point to withhold a second eight");
    std::swap(p.boards[0], p.boards[1]);
    p.v.me = 1;
    p.expect(take8, {Kind::take, 3}, "decision must be seat independent");

    Position stock({11,H,H, 8,H,H, H,H,H, H,H,H}, {6,H,H, 2,H,H, H,H,H, H,H,H},
                   6, Phase::drawn);
    const Action pass = v4::move(stock.v);
    check(pass.kind == Kind::reject, "ordinary V4 rejects this six");
    stock.expect(pass, {Kind::exchange, 0}, "deny a cheap pair and replace eleven");

    Position cost({8,H,H, 3,H,H, H,H,H, H,H,H}, opponent, 0);
    cost.expect(take8, take8, "do not spend five to block a speculative pair");
    Position vault(offer, {8,0,1, 4,H,H, H,H,H, H,H,H}, 0);
    vault.expect(take8, take8, "their only targets are protected keepers");
    Position scarce(offer, opponent, 0);
    scarce.pool[rank_index(8)] = 1;
    scarce.v.stock_size -= 6;
    scarce.expect(take8, take8, "one remaining eight makes the pair less attractive");
    Position short_round(offer, {8,H,H, 4,2,H, E,E,E, E,E,E}, 0);
    short_round.expect(take8, take8, "little time remains to find an eight");
}

void guards() {
    Position p(offer, opponent, 0);
    p.expect({Kind::draw, -1}, {Kind::draw, -1}, "respect stock decisions");
    p.v.quiet = v3_meta::kDefaultParams.quiet_ramp_start;
    p.expect(take8, take8, "leave long exchange sequences alone");
    p.v.quiet = 0;
    p.v.closer = 1;
    p.expect(take8, take8, "do not alter a final reply");
    p.v.closer = -1;
    p.v.phase = Phase::opening;
    p.expect({Kind::reveal, 1}, {Kind::reveal, 1}, "do not touch opening");

    Position their_pair(offer, {8,H,H, 7,7,H, H,H,H, H,H,H}, 0);
    their_pair.expect(take8, take8, "do not give them an immediate clear");
    Position our_pair({8,H,H, 7,7,H, H,H,H, H,H,H}, opponent, 0);
    our_pair.expect(take8, take8, "keep our existing pair");
    Position build({8,3,H, 7,H,H, H,H,H, H,H,H}, opponent, 3);
    build.expect(take8, take8, "honor our pair investment");
    Position clear({8,3,3, 7,H,H, H,H,H, H,H,H}, opponent, 3);
    clear.expect(take8, take8, "a clear buries the eight");
    Position hidden(offer, opponent, 0);
    hidden.expect({Kind::take, 1}, {Kind::take, 1}, "cannot know a blind discard");
    Position late({8,H,H, 7,1,H, E,E,E, E,E,E}, {8,12,H, 4,H,H, E,E,E, E,E,E}, 0);
    late.expect(take8, take8, "leave the late search intact");
}

void stock_after_recycle() {
    Position p({1,1,H, E,E,E, E,E,E, E,E,E}, {7,7,H, E,E,E, E,E,E, E,E,E}, 0);
    Counts pool{};
    pool[rank_index(8)] = pool[rank_index(9)] = 2;
    View shared{p.boards, pool, pool, pool, p.discards, p.history};
    shared.stock_size = 2;
    // Two stock draws among four unseen cards, including both covered slots.
    check(std::abs(v5::pair_detail::hit_chance(shared, 8, 2) - 5.0 / 6) < 1e-12,
          "two draws without replacement");

    Counts hidden{}, stock{};
    hidden[rank_index(8)] = stock[rank_index(9)] = 2;
    View recycled{p.boards, hidden, stock, pool, p.discards, p.history};
    recycled.recycled = true;
    recycled.stock_size = 2;
    check(v5::pair_detail::hit_chance(recycled, 8, 2) == 0, "no stock eights after recycle");
    check(v5::pair_detail::hit_chance(recycled, 9, 2) == 1, "only nines in recycled stock");
}

void live_decisions() {
    int changes = 0;
    Bot challenger = [&](const View& v) {
        const Action base = v4::move(v, 0);
        const Action move = v5::pair_move(v, base);
        check(v.legal(move), "invalid move in live play");
        check(v5::pair_move(v, base) == move, "decision depends on call order");
        if (move != base) ++changes;
        return move;
    };
    for (int i = 0; i < 6; ++i) {
        check(match(challenger, challenger, mix64(501010 + i)).status == Status::finished,
              "pair fixture stalled");
    }
    check(changes > 0, "no real midgame decisions changed");
}

}  // namespace

int main() {
    denial();
    guards();
    stock_after_recycle();
    live_decisions();
    std::cout << "V5 pair checks passed\n";
}
