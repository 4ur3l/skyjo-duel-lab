#include "../policies/v5_equity.hpp"
#include "../policies/v4_human.hpp"

#include <cassert>
#include <iostream>

namespace {

using namespace skyjo;
using v5::match_share;

void check_continuation() {
    // Fix both opening reveals so a change of starter cannot change the
    // observed starting position. Later decisions follow V4 Human.
    std::array<Grid, 2> first_boards{};
    int discard = kEmptyCard;
    for (int starter : {0, 1}) {
        int checked = 0;
        const Bot bot = [&](const View& v) -> Action {
            if (v.round == 1) {
                assert(v.history.front().type == EventType::closing);
                assert(v.history.front().actor == starter);
                assert(v.scores[0] == 75 && v.scores[1] == 85);
                if (v.phase == Phase::opening) return {Kind::reveal, v.own()[0] == kHidden ? 0 : 3};
                if (v.phase == Phase::pile && v.turn == 1) {
                    ++checked;
                    assert(v.me == starter);
                    if (starter == 0) {
                        first_boards = v.boards;
                        discard = v.top();
                    } else {
                        assert(v.boards == first_boards);
                        assert(discard == v.top());
                    }
                }
            }
            return v4::human_move(v);
        };
        const auto result = resume_match(bot, bot, 42, {75, 85}, starter);
        assert(result.status == Status::finished && checked == 1);
        assert(std::max(result.scores[0], result.scores[1]) >= kMatchTarget);
    }
}

void check_calibration() {
    for (bool starts : {true, false}) {
        assert(match_share(99, 100, starts) == 1);
        assert(match_share(100, 99, starts) == 0);
        assert(match_share(105, 105, starts) == 0.5);
        assert(match_share(119, 108, starts) == 0);
        assert(match_share(89, 99, starts) > match_share(75, 85, starts));
        for (int mine = -25; mine < kMatchTarget; ++mine) {
            for (int theirs = -25; theirs < kMatchTarget; ++theirs) {
                const double p = match_share(mine, theirs, starts);
                assert(p >= 0 && p <= 1);
                assert(std::abs(p + match_share(theirs, mine, !starts) - 1) < 1e-12);
                assert(p > match_share(mine + 1, theirs, starts));
                assert(p < match_share(mine, theirs + 1, starts));
            }
        }
    }
    assert(match_share(85, 85, true) > match_share(85, 85, false));
    assert(v5::equity_detail::estimate(85, 85, 0) == 0.5);
}

}  // namespace

int main() {
    check_continuation();
    check_calibration();
    std::cout << "v5_equity_test passed\n";
}
