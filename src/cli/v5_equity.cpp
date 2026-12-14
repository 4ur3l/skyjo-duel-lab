// Reproduce the V5 continuation model and evaluate it on fresh deal pairs.
// Each pair holds decks, seats and scores fixed and switches only the starter.
#include "../policies/v4_human.hpp"
#include "../policies/v5_equity.hpp"

#include <iomanip>
#include <iostream>

namespace {
using namespace skyjo;

struct Pair {
    int mine, theirs;
    double first, second;
};

Pair play(int mine, int theirs, uint64_t id) {
    static const Bot bot = v4::human_bot();
    auto result = [&](int starter) {
        auto r = resume_match(bot, bot, mix64(id), {mine, theirs}, starter);
        if (r.status != Status::finished) throw std::runtime_error("stalled calibration match");
        return r.scores[0] < r.scores[1] ? 1.0 : r.scores[0] == r.scores[1] ? 0.5 : 0.0;
    };
    return {mine, theirs, result(0), result(1)};
}

void fit(int high, uint64_t start) {
    // Equal representation for leads of 0..40, capped at the higher total.
    // Seat symmetry supplies the corresponding deficits.
    std::vector<Pair> pairs;
    for (int i = 0; i < 20000; ++i) {
        int lead = i % (std::min(high, 40) + 1);
        pairs.push_back(play(high - lead, high, start + i));
    }

    // Newton updates for win share with two features (lead, starter sign).
    double slope = 0, offset = 0;
    for (int step = 0; step < 10; ++step) {
        double x = 0, y = 0, xx = 0, xy = 0, yy = 0;
        for (const auto& pair : pairs) {
            double lead = pair.theirs - pair.mine;
            for (int sign : {1, -1}) {
                double p = 1 / (1 + std::exp(-(lead * slope + sign * offset)));
                double error = (sign == 1 ? pair.first : pair.second) - p;
                double weight = p * (1 - p);
                x += lead * error;
                y += sign * error;
                xx += lead * lead * weight;
                xy += lead * sign * weight;
                yy += weight;
            }
        }
        double det = xx * yy - xy * xy;
        slope += (x * yy - y * xy) / det;
        offset += (y * xx - x * xy) / det;
    }
    std::cout << "    {" << high << ", " << slope << ", " << offset << "}," << std::endl;
}

void validate(int mine, int theirs, uint64_t start) {
    constexpr int n = 20000;
    double first = 0, second = 0, sum_sq = 0;
    double baseline = 0, scores = 0, full = 0;
    for (int i = 0; i < n; ++i) {
        auto pair = play(mine, theirs, start + i);
        first += pair.first;
        second += pair.second;
        double delta = pair.first - pair.second;
        sum_sq += delta * delta;
        double old = 0.5 + v3_meta::match_equity_from_totals(mine, theirs, v3_meta::kDefaultParams) / 2000;
        double neutral = v5::equity_detail::estimate(mine, theirs, 0);
        for (bool starts : {true, false}) {
            const double outcome = starts ? pair.first : pair.second;
            auto loss = [&](double p) { return (p - outcome) * (p - outcome); };
            baseline += loss(old);
            scores += loss(neutral);
            full += loss(v5::match_share(mine, theirs, starts));
        }
    }
    double diff = (first - second) / n;
    double margin = 1.96 * std::sqrt((sum_sq / n - diff * diff) / (n - 1));
    std::cout << mine << ',' << theirs << ',' << start << ',' << n << ',' << first / n << ','
              << second / n << ',' << diff << ',' << margin << ','
              << v5::match_share(mine, theirs, true) << ',' << v5::match_share(mine, theirs, false)
              << ',' << baseline / (2 * n) << ',' << scores / (2 * n) << ',' << full / (2 * n) << '\n';
}

}  // namespace

int main(int argc, char** argv) {
    std::cout << std::fixed << std::setprecision(8);
    if (argc == 2 && std::string(argv[1]) == "fit") {
        for (auto k : skyjo::v5::equity_detail::curve) fit(k.higher, 5400000000ULL + k.higher * 100000);
    } else if (argc == 2 && std::string(argv[1]) == "validate") {
        std::cout << "mine,theirs,first_seed,pairs,share_starting,share_second,delta,margin95,"
                     "pred_starting,pred_second,mse_v4,mse_no_starter,mse_v5\n";
        validate(35, 45, 5410000000ULL);
        validate(75, 85, 5410100000ULL);
        validate(85, 85, 5410200000ULL);
        validate(89, 99, 5410300000ULL);
    } else {
        std::cerr << "usage: v5_equity fit|validate\n";
        return 2;
    }
}
