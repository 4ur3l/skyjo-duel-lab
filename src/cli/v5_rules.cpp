// Add one V5 table rule at a time against the same V4 Human opponent.
#include "../policies/v5_human.hpp"

#include <cmath>
#include <iomanip>
#include <iostream>
#include <stdexcept>

namespace {
using namespace skyjo;

constexpr uint64_t first_seed = 5590000000ULL;
constexpr int pairs = 20000;
constexpr const char* rules[] = {"none", "untouched_flip", "early_low_placement", "pass_visible_2"};

// Identify a rule from its effect, leaving all thresholds in the real policy.
int added_at(Action base, Action next) {
    if (base == next) return 0;
    if (base.kind == Kind::reject && next.kind == Kind::reject) return 1;
    if (base.kind == next.kind && (base.kind == Kind::take || base.kind == Kind::exchange)) return 2;
    if (base.kind == Kind::take && next.kind == Kind::draw) return 3;
    throw std::logic_error("Unrecognized V5 rule");
}

double credit(const MatchRecord& match) {
    if (match.status != Status::finished) return 0;
    if (match.own_total == match.other_total) return 0.5;
    return match.own_total < match.other_total ? 1 : 0;
}
}  // namespace

int main() {
    std::cout << "stage,added_rule,rival,first_seed,pairs,matches,wins,ties,losses,stalled_rounds,"
                 "stalled_matches,win_share_pct,delta_pp,delta_ci95_low_pp,delta_ci95_high_pp\n"
              << std::fixed << std::setprecision(5);
    std::vector<double> previous(pairs);
    for (int stage = 0; stage <= 3; ++stage) {
        auto play = [stage](const View& v) {
            const Action base = v4::human_move(v);
            if (!stage) return base;
            const Action next = v5::table_rule(v, base);
            const Action move = added_at(base, next) <= stage ? next : base;
            if (stage == 3 && move != v5::human_move(v)) {
                throw std::logic_error("Full stage differs from V5 Human");
            }
            return move;
        };
        const auto result = run(play, v4::human_bot(), pairs, first_seed);
        // Each sample is the change in credit averaged over both seats on one deal.
        double sum = 0, squares = 0;
        for (int i = 0; i < pairs; ++i) {
            double score = (credit(result.records[2 * i]) + credit(result.records[2 * i + 1])) / 2;
            double diff = stage ? score - previous[i] : 0;
            sum += diff;
            squares += diff * diff;
            previous[i] = score;
        }
        std::cout << stage << ',' << rules[stage] << ",v4-human," << first_seed << ',' << pairs
                  << ',' << result.matches << ',' << result.wins << ',' << result.ties << ','
                  << result.losses << ',' << result.stalled_rounds << ',' << result.stalled_matches
                  << ',' << 100 * result.win_share;
        if (stage) {
            double delta = 100 * sum / pairs;
            double variance = (squares - sum * sum / pairs) / (pairs - 1);
            double margin = 100 * 1.96 * std::sqrt(variance / pairs);
            std::cout << ',' << delta << ',' << delta - margin << ',' << delta + margin;
        } else {
            std::cout << ",,,";
        }
        std::cout << '\n';
    }
}
