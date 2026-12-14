#include "../policies/v5_human.hpp"

#include <iostream>
#include <stdexcept>

namespace {
using namespace skyjo;
constexpr int H = kHidden;

void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

void table_rules() {
    std::array<Grid, 2> boards{};
    boards[0] = {12,H,H, 5,H,H, H,H,H, H,H,H};
    boards[1] = {6,H,H, 4,H,H, H,H,H, H,H,H};
    Counts cards = full_counts();
    std::vector<int> discards{2};
    std::vector<Event> history;
    View v{boards, cards, cards, cards, discards, history};
    v.stock_size = 100;
    v.phase = Phase::pile;
    std::string reason;
    check(v4::human_move(v) == Action{Kind::take, 0}, "V4 takes the visible two");
    check(v5::human_move(v, &reason) == Action{Kind::draw, -1} &&
          reason.find("visible 2") != std::string::npos, "pass the two");
    v.stock_size = 0;
    check(v5::human_move(v) == Action{Kind::take, 0}, "empty stock forces take");
    v.stock_size = 100;
    v.phase = Phase::drawn;
    v.drawn = 2;
    check(v5::human_move(v) == Action{Kind::exchange, 0}, "drawn two is different");
    v.drawn = 9;
    check(v5::human_move(v, &reason) == Action{Kind::reject, 6} &&
          reason.find("untouched") != std::string::npos, "start a fresh column");
    v.drawn = 0;
    auto move = v5::human_move(v, &reason);
    check(move.kind == Kind::exchange && boards[0][move.slot] == H &&
          reason.find("eight") != std::string::npos, "preserve early high cards");
    boards[1][1] = boards[1][4] = boards[1][6] = 1;
    check(v5::human_move(v) == Action{Kind::exchange, 0}, "stop investing at seven");
    boards[0][1] = boards[0][2] = 0;
    reason = "preserved";
    check(v5::table_rule(v, {Kind::exchange, 0}, &reason) == Action{Kind::exchange, 0}
          && reason == "preserved", "protect a clear and its explanation");
    v.closer = 1;
    check(v5::human_move(v) == v4::human_move(v), "preserve final replies");
}

void play() {
    Bot challenger = [](const View& v) {
        std::string why;
        const Action move = v5::human_move(v, &why);
        check(v.legal(move) && !why.empty(), "missing advice or illegal move");
        check(move == v5::human_move(v), "reason changed move");
        return move;
    };
    for (int i = 0; i < 8; ++i) {
        check(match(challenger, challenger, mix64(5510000000ULL + i)).status == Status::finished,
              "V5 Human stalled");
    }
}
}  // namespace

int main() {
    table_rules();
    play();
    std::cout << "V5 Human checks passed\n";
}
