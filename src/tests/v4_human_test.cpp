#include "../policies/v4_human.hpp"

#include <iostream>
#include <stdexcept>

namespace {

using namespace skyjo;

constexpr int H = kHidden;
constexpr int E = kEmptySlot;

void check(bool condition, const char* reason) {
    if (!condition) throw std::runtime_error(reason);
}

struct Table {
    std::array<Grid, 2> boards;
    std::vector<int> discards;
    std::vector<Event> history;
    Counts cards = full_counts();
    View view{boards, cards, cards, cards, discards, history};

    Table(Grid us, Grid them, int incoming, Phase phase = Phase::pile)
        : boards{us, them}, discards{phase == Phase::drawn ? 5 : incoming} {
        view.stock_size = 100;
        view.phase = phase;
        if (phase == Phase::drawn) view.drawn = incoming;
    }

    void expect(Kind kind, int slot, const char* reason) {
        std::string why;
        auto action = v4::human_move(view, &why);
        check(action == Action{kind, slot}, reason);
        check(view.legal(action) && !why.empty(), "Missing explanation or illegal recommendation");
        // The same public table and draw must get the same advice even if
        // someone remembers the discards differently.
        cards.fill(0);
        cards[rank_index(12)] = 1;
        check(v4::human_bot()(view) == action, "Human move depended on exact rank counts");
    }
};

void opening_and_swaps() {
    const Grid early{6, H, H, 7, H, H, H, H, H, H, H, H};
    Table opening({H, H, H, 11, H, H, H, H, H, H, H, H},
                  {7, H, H, H, H, H, H, H, H, H, H, H}, 11, Phase::opening);
    opening.expect(Kind::reveal, 4, "Use a matching opening discard even after a manual first reveal");
    opening.discards.back() = 8;
    opening.expect(Kind::reveal, 0, "Split the opening in the ordinary case");

    Table clear({0, 0, 11, 4, H, H, H, H, H, H, H, H},
                {11, 11, H, H, H, H, H, H, H, H, H, H}, 0);
    clear.expect(Kind::take, 2, "The cleared zeros cover the eleven");

    Table shared({10, 10, 5, H, H, H, H, H, H, H, H, H},
                 {10, 10, 12, H, H, H, H, H, H, H, H, H}, 10, Phase::drawn);
    shared.expect(Kind::exchange, 3, "Avoid clearing the tens when that gives them a larger clear");

    Table opportunity({3, 6, -2, 12, H, H, H, H, H, H, H, H}, early, 3, Phase::drawn);
    opportunity.expect(Kind::exchange, 3, "Trade the twelve before making a low pair");

    Table early_pair({12, H, H, 9, H, H, H, H, H, H, H, H}, early, 12);
    early_pair.expect(Kind::take, 1, "Build a high pair with time to spare");
    early_pair.boards[1] = {6, 1, 4, 5, 8, 9, H, H, H, H, H, H};
    early_pair.expect(Kind::draw, -1, "Stop paying extra points when either board has six hidden");

    Table expiring({11, 11, H, 0, H, H, E, E, E, E, E, E},
                   {0, 1, H, E, E, E, E, E, E, E, E, E}, 0);
    expiring.expect(Kind::take, 0, "Break the expensive pair when they can close");

    Table avoid({9, H, H, 8, H, H, H, H, H, H, H, H},
                {9, H, H, 4, H, H, H, H, H, H, H, H}, 1);
    avoid.expect(Kind::take, 3, "Use a near substitute to avoid helping them pair a nine");
}

void finishing() {
    Table wait({11, 2, 0, 5, 0, H, E, E, E, E, E, E},
               {3, 2, H, E, E, E, E, E, E, E, E, E}, 1, Phase::drawn);
    wait.expect(Kind::exchange, 0, "Preserve a hidden card facing a likely double");
    wait.view.quiet = 56;
    check(wait.boards[0][v4::human_move(wait.view).slot] == H, "End an exposed exchange loop");

    Table close({-2, 0, H, E, E, E, E, E, E, E, E, E},
                {12, 6, H, E, E, E, E, E, E, E, E, E}, 0);
    close.expect(Kind::take, 2, "Lock in a nonpositive finish");

    Table cheap({3, 1, H, E, E, E, E, E, E, E, E, E},
                {0, 1, H, E, E, E, E, E, E, E, E, E}, 2);
    cheap.expect(Kind::take, 0, "A modest saving on a visible two buys a turn");

    Table ahead({4, 3, H, E, E, E, E, E, E, E, E, E},
                {10, 2, H, E, E, E, E, E, E, E, E, E}, 2, Phase::drawn);
    ahead.expect(Kind::exchange, 2, "Take the eight-point lead over a small swap");
    ahead.boards[1][0] = 9;
    ahead.expect(Kind::exchange, 0, "Seven points can disappear on the reply");
    ahead.boards[1][0] = 10;
    ahead.view.scores[0] = 82;
    ahead.expect(Kind::exchange, 0, "A double would reach 100, so preserve the last hidden card");

    Table reply({11, 3, 0, E, E, E, E, E, E, 0, 0, H},
                {6, 5, 4, E, E, E, E, E, E, E, E, E}, 1, Phase::drawn);
    reply.view.scores = {95, 85};
    reply.view.closer = 1;
    reply.expect(Kind::exchange, 11, "A known finish of 15 doubles their 15 and wins the match");

    // Same public position as the exact three-hidden-card regression.
    Table rescue({12, 12, H, 1, -1, 1, 1, 2, 0, 2, H, H},
                 {-1, 12, 0, 0, 12, 0, -2, -1, 0, 1, -1, -1}, 10, Phase::drawn);
    rescue.view.scores = {57, 51};
    rescue.view.closer = 1;
    rescue.expect(Kind::reject, 2, "Preserve the twelves for the chance of doubling their 19");
}

}  // namespace

int main() {
    opening_and_swaps();
    finishing();
    std::cout << "v4_human_test passed\n";
}
