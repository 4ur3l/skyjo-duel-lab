// Offline discovery only. Never feeds a simulated outcome back to the players.
#include "../v5_discovery.hpp"

#include <charconv>
#include <iomanip>
#include <iostream>
#include <string_view>

namespace {

using namespace skyjo;
using namespace skyjo::v5_discovery;

void usage(std::ostream& out) {
    out << "usage: v5_discover MATCHES FIRST_SEED [PER_BUCKET [SCREEN [VALIDATE]]]\n"
        << "V4 META self-play. Defaults: 5 positions per stage and decision phase,\n"
        << "32 shared deals per legal action, then 256 fresh paired validation deals.\n"
        << "Stages: reply after close, closing with one hidden, otherwise early\n"
        << "(both >=7 hidden), middle (smaller count 4-6), late (smaller count <=3).\n"
        << "Boards are column-major, ? hidden, x cleared. Slots are zero-based,\n"
        << "-1 for draw. Rounds and turns start at 1. Positive gains favor the\n"
        << "alternative. These are V4 rollout estimates, not head-to-head results.\n";
}

template<class T>
T number(std::string_view input, T minimum) {
    T value{};
    auto end = input.data() + input.size();
    auto parsed = std::from_chars(input.data(), end, value);
    if (parsed.ec != std::errc{} || parsed.ptr != end || value < minimum) {
        throw std::invalid_argument("Invalid integer: " + std::string(input));
    }
    return value;
}

void write_board(const Grid& grid) {
    for (int k = 0; k < kBoardSize; ++k) {
        if (k) std::cout << (k % 3 ? ' ' : '|');
        if (grid[k] == kHidden) std::cout << '?';
        else if (grid[k] == kEmptySlot) std::cout << 'x';
        else std::cout << grid[k];
    }
}

void write_row(const Bucket& bucket, const Position& p, int screen, int validate) {
    constexpr const char* stages[] = {"early", "middle", "late", "closing", "reply"};
    constexpr const char* kinds[] = {"reveal", "take", "draw", "exchange", "reject"};
    const View v = p.view();
    auto result = compare(p, screen, validate);
    std::cout << p.seed << ',' << v.round + 1 << ',' << v.turn << ',' << v.me << ','
              << stages[static_cast<int>(stage(v))] << ','
              << (v.phase == Phase::pile ? "pile" : "drawn") << ','
              << bucket.visits << ',' << bucket.positions.size() << ','
              << v.me_score() << ',' << v.opp_score() << ','
              << count_hidden(v.own()) << ',' << count_hidden(v.opp()) << ',';
    write_board(v.own());
    std::cout << ',';
    write_board(v.opp());
    std::cout << ',' << v.top() << ',';
    if (v.phase == Phase::drawn) std::cout << v.drawn;
    std::cout << ',' << v.stock_size << ',' << v.recycled << ',' << v.quiet << ','
              << result.legal_actions << ','
              << kinds[static_cast<int>(p.incumbent.kind)] << ',' << p.incumbent.slot << ','
              << kinds[static_cast<int>(result.alternative.kind)] << ',' << result.alternative.slot
              << ',' << screen << ',' << result.screen_gain * 100 << ',' << validate << ','
              << result.incumbent_mean * 100 << ',' << result.alternative_mean * 100 << ','
              << result.gain * 100 << ',' << result.se * 100 << '\n';
}

}  // namespace

int main(int argc, char** argv) {
    if (argc == 2 && std::string_view(argv[1]) == "--help") {
        usage(std::cout);
        return 0;
    }
    if (argc < 3 || argc > 6) {
        usage(std::cerr);
        return 2;
    }
    try {
        int matches = number(argv[1], 1);
        uint64_t first = number<uint64_t>(argv[2], 0);
        int per_bucket = argc > 3 ? number(argv[3], 1) : 5;
        int screen = argc > 4 ? number(argv[4], 1) : 32;
        int validate = argc > 5 ? number(argv[5], 2) : 256;
        if (first > std::numeric_limits<uint64_t>::max() - (matches - 1)) {
            throw std::invalid_argument("Seed range overflows uint64_t");
        }
        Reservoir sample(first, per_bucket);
        for (int i = 0; i < matches; ++i) {
            uint64_t seed = first + i;
            Bot player = [&](const View& v) {
                auto action = v4::move(v);
                sample.consider(v, action, seed);
                return action;
            };
            // Same seed convention as the tournament runner.
            if (match(player, player, mix64(seed)).status != Status::finished) {
                std::cerr << "Stall on seed " << seed << ". Retained decisions before stall.\n";
            }
        }
        std::cout << "seed,round,turn,seat,stage,phase,bucket_visits,bucket_rows,"
                     "my_score,opp_score,my_hidden,opp_hidden,my_board,opp_board,"
                     "top,drawn,stock_size,recycled,quiet,legal_actions,v4_kind,v4_slot,"
                     "alt_kind,alt_slot,screen_n,screen_gain_pp,validation_n,"
                     "v4_equity_pct,alt_equity_pct,validation_gain_pp,validation_se_pp\n"
                  << std::fixed << std::setprecision(6);
        for (const auto& bucket : sample.buckets) {
            for (const auto& p : bucket.positions) write_row(bucket, p, screen, validate);
        }
        if (!std::cout) throw std::runtime_error("CSV output failed");
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
