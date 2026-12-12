// Multi-threaded, bit-exact deterministic tournament & ablation runner for Skyjo v3.
// Modes:
//   matchup <hero> <rival> <pairs> <first_seed> [--threads N] [--csv]
//   compare <heroA> <heroB> <rival> <pairs> <first_seed> [--threads N] [--csv]
//   phases  <hero> <base> <rival> <pairs> <first_seed> [--threads N] [--csv]
//
// Each pair k plays deal_seed = first_seed + k from both seats (0 and 1).
// Multi-threading partitions pairs deterministically and aggregates in exact pair order.

#include "../engine.hpp"
#include "../policies/registry.hpp"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace {

struct PairOutcome {
    double pair_score = 0.0;      // hero A pair score in {0.0, 0.25, 0.5, 0.75, 1.0}
    double opp_pair_score = 0.0;  // rival B pair score (0 credit for stalls on both sides)
    int wins = 0;
    int ties = 0;
    int losses = 0;
    int stalled_rounds = 0;
    int stalled_matches = 0;
};

struct TourneyStats {
    long long pairs = 0;
    long long matches = 0;
    long long wins = 0;
    long long ties = 0;
    long long losses = 0;
    long long stalled_rounds = 0;
    long long stalled_matches = 0;
    double win_share = 0.0;
    double completed_share = 0.0;
    double se = 0.0;
    double margin95 = 0.0;
    std::vector<double> pair_scores;
    std::vector<double> opp_pair_scores;

    long long stalls() const { return stalled_rounds + stalled_matches; }
};

TourneyStats run_parallel(const std::string& hero_name, const std::string& rival_name, int pairs,
                   uint64_t first_seed, int threads, skyjo::Limits limits = {}) {
    if (pairs < 2) throw std::invalid_argument("pairs must be >= 2");
    if (threads < 1) threads = 1;
    threads = std::min(threads, pairs);

    // Validate policy names eagerly on main thread.
    (void)skyjo::make_policy(hero_name);
    (void)skyjo::make_policy(rival_name);

    std::vector<PairOutcome> results(static_cast<size_t>(pairs));
    std::vector<std::thread> workers;
    workers.reserve(static_cast<size_t>(threads));

    for (int t = 0; t < threads; ++t) {
        int begin = static_cast<int>((static_cast<int64_t>(pairs) * t) / threads);
        int end = static_cast<int>((static_cast<int64_t>(pairs) * (t + 1)) / threads);
        workers.emplace_back([&, begin, end]() {
            skyjo::Bot hero = skyjo::make_policy(hero_name);
            skyjo::Bot rival = skyjo::make_policy(rival_name);
            for (int k = begin; k < end; ++k) {
                uint64_t deal_seed = first_seed + static_cast<uint64_t>(k);
                PairOutcome po;
                double block = 0.0;
                for (int seat = 0; seat < 2; ++seat) {
                    skyjo::Outcome r =
                        (seat == 0)
                            ? skyjo::match(hero, rival, skyjo::mix64(deal_seed), nullptr, limits)
                            : skyjo::match(rival, hero, skyjo::mix64(deal_seed), nullptr, limits);
                    int mine = r.scores[seat];
                    int theirs = r.scores[1 - seat];
                    if (r.status == skyjo::Status::stalled_round) {
                        ++po.stalled_rounds;
                    } else if (r.status == skyjo::Status::stalled_match) {
                        ++po.stalled_matches;
                    } else if (mine < theirs) {
                        ++po.wins;
                        block += 1.0;
                    } else if (mine == theirs) {
                        ++po.ties;
                        block += 0.5;
                    } else {
                        ++po.losses;
                    }
                }
                po.pair_score = block * 0.5;
                po.opp_pair_score =
                    (static_cast<double>(po.losses) + 0.5 * static_cast<double>(po.ties)) * 0.5;
                results[static_cast<size_t>(k)] = po;
            }
        });
    }
    for (auto& w : workers) w.join();

    TourneyStats st;
    st.pairs = pairs;
    st.matches = static_cast<long long>(pairs) * 2;
    st.pair_scores.resize(static_cast<size_t>(pairs));
    st.opp_pair_scores.resize(static_cast<size_t>(pairs));

    double mean = 0.0;
    double m2 = 0.0;
    for (int k = 0; k < pairs; ++k) {
        const auto& po = results[static_cast<size_t>(k)];
        st.wins += po.wins;
        st.ties += po.ties;
        st.losses += po.losses;
        st.stalled_rounds += po.stalled_rounds;
        st.stalled_matches += po.stalled_matches;
        st.pair_scores[static_cast<size_t>(k)] = po.pair_score;
        st.opp_pair_scores[static_cast<size_t>(k)] = po.opp_pair_score;
        double delta = po.pair_score - mean;
        mean += delta / static_cast<double>(k + 1);
        double delta2 = po.pair_score - mean;
        m2 += delta * delta2;
    }
    st.win_share = mean;
    long long completed = st.wins + st.ties + st.losses;
    st.completed_share =
        (completed > 0)
            ? (static_cast<double>(st.wins) + 0.5 * static_cast<double>(st.ties)) /
                  static_cast<double>(completed)
            : std::numeric_limits<double>::quiet_NaN();
    double var = m2 / static_cast<double>(pairs - 1);
    st.se = std::sqrt(var / static_cast<double>(pairs));
    st.margin95 = 1.96 * st.se;
    return st;
}

TourneyStats run_phase_parallel(const std::string& hero_name, const std::string& base_name,
                         const std::string& rival_name, const std::string& phase_mode, int pairs,
                         uint64_t first_seed, int threads, skyjo::Limits limits = {}) {
    if (pairs < 2) throw std::invalid_argument("pairs must be >= 2");
    if (threads < 1) threads = 1;
    threads = std::min(threads, pairs);

    std::vector<PairOutcome> results(static_cast<size_t>(pairs));
    std::vector<std::thread> workers;
    workers.reserve(static_cast<size_t>(threads));

    for (int t = 0; t < threads; ++t) {
        int begin = static_cast<int>((static_cast<int64_t>(pairs) * t) / threads);
        int end = static_cast<int>((static_cast<int64_t>(pairs) * (t + 1)) / threads);
        workers.emplace_back([&, begin, end]() {
            skyjo::Bot hero_bot = skyjo::make_policy(hero_name);
            skyjo::Bot base_bot = skyjo::make_policy(base_name);
            skyjo::Bot rival = skyjo::make_policy(rival_name);

            skyjo::Bot hybrid = [&](const skyjo::View& v) -> skyjo::Action {
                if (phase_mode == "none") return base_bot(v);
                if (phase_mode == "all") return hero_bot(v);
                bool is_open = (v.phase == skyjo::Phase::opening);
                if (phase_mode == "opening") return is_open ? hero_bot(v) : base_bot(v);
                bool is_late = !is_open && (v.closer >= 0 ||
                                            skyjo::count_hidden(v.me_board()) <= 2 ||
                                            skyjo::count_hidden(v.opp_board()) <= 2);
                if (phase_mode == "middle") {
                    return (!is_open && !is_late) ? hero_bot(v) : base_bot(v);
                }
                if (phase_mode == "late") {
                    return is_late ? hero_bot(v) : base_bot(v);
                }
                if (phase_mode == "middle+late") {
                    return !is_open ? hero_bot(v) : base_bot(v);
                }
                throw std::invalid_argument("unknown phase mode: " + phase_mode);
            };

            for (int k = begin; k < end; ++k) {
                uint64_t deal_seed = first_seed + static_cast<uint64_t>(k);
                PairOutcome po;
                double block = 0.0;
                for (int seat = 0; seat < 2; ++seat) {
                    skyjo::Outcome r =
                        (seat == 0)
                            ? skyjo::match(hybrid, rival, skyjo::mix64(deal_seed), nullptr, limits)
                            : skyjo::match(rival, hybrid, skyjo::mix64(deal_seed), nullptr, limits);
                    int mine = r.scores[seat];
                    int theirs = r.scores[1 - seat];
                    if (r.status == skyjo::Status::stalled_round) {
                        ++po.stalled_rounds;
                    } else if (r.status == skyjo::Status::stalled_match) {
                        ++po.stalled_matches;
                    } else if (mine < theirs) {
                        ++po.wins;
                        block += 1.0;
                    } else if (mine == theirs) {
                        ++po.ties;
                        block += 0.5;
                    } else {
                        ++po.losses;
                    }
                }
                po.pair_score = block * 0.5;
                po.opp_pair_score =
                    (static_cast<double>(po.losses) + 0.5 * static_cast<double>(po.ties)) * 0.5;
                results[static_cast<size_t>(k)] = po;
            }
        });
    }
    for (auto& w : workers) w.join();

    TourneyStats st;
    st.pairs = pairs;
    st.matches = static_cast<long long>(pairs) * 2;
    st.pair_scores.resize(static_cast<size_t>(pairs));
    double mean = 0.0;
    double m2 = 0.0;
    for (int k = 0; k < pairs; ++k) {
        const auto& po = results[static_cast<size_t>(k)];
        st.wins += po.wins;
        st.ties += po.ties;
        st.losses += po.losses;
        st.stalled_rounds += po.stalled_rounds;
        st.stalled_matches += po.stalled_matches;
        st.pair_scores[static_cast<size_t>(k)] = po.pair_score;
        double delta = po.pair_score - mean;
        mean += delta / static_cast<double>(k + 1);
        double delta2 = po.pair_score - mean;
        m2 += delta * delta2;
    }
    st.win_share = mean;
    long long completed = st.wins + st.ties + st.losses;
    st.completed_share =
        (completed > 0)
            ? (static_cast<double>(st.wins) + 0.5 * static_cast<double>(st.ties)) /
                  static_cast<double>(completed)
            : std::numeric_limits<double>::quiet_NaN();
    double var = m2 / static_cast<double>(pairs - 1);
    st.se = std::sqrt(var / static_cast<double>(pairs));
    st.margin95 = 1.96 * st.se;
    return st;
}

struct PairedDiff {
    double diff = 0.0;
    double se = 0.0;
    double margin95 = 0.0;
};

PairedDiff paired_diff(const TourneyStats& a, const TourneyStats& b) {
    int n = static_cast<int>(a.pair_scores.size());
    double mean = 0.0;
    double m2 = 0.0;
    for (int k = 0; k < n; ++k) {
        double d = a.pair_scores[static_cast<size_t>(k)] - b.pair_scores[static_cast<size_t>(k)];
        double delta = d - mean;
        mean += delta / static_cast<double>(k + 1);
        double delta2 = d - mean;
        m2 += delta * delta2;
    }
    double var = m2 / static_cast<double>(n - 1);
    double se = std::sqrt(var / static_cast<double>(n));
    return {mean, se, 1.96 * se};
}

void print_usage() {
    std::cerr << "Usage:\n"
              << "  tournament matchup <hero> <rival> <pairs> <first_seed> [--threads N] [--csv]\n"
              << "  tournament h2h     <heroA> <heroB> <pairs> <first_seed> [--threads N] [--csv]\n"
              << "  tournament compare <heroA> <heroB> <rival> <pairs> <first_seed> [--threads N] [--csv]\n"
              << "  tournament phases  <hero> <base> <rival> <pairs> <first_seed> [--threads N] [--csv]\n";
}

int parse_strict_int(const std::string& s, const char* name) {
    if (s.empty() || !(std::isdigit(static_cast<unsigned char>(s[0])) ||
                       ((s[0] == '-' || s[0] == '+') && s.size() > 1 &&
                        std::isdigit(static_cast<unsigned char>(s[1]))))) {
        throw std::invalid_argument(std::string("invalid integer for ") + name + ": " + s);
    }
    errno = 0;
    char* end = nullptr;
    long val = std::strtol(s.c_str(), &end, 10);
    if (errno != 0 || end == s.c_str() || *end != '\0' ||
        val < std::numeric_limits<int>::min() || val > std::numeric_limits<int>::max()) {
        throw std::invalid_argument(std::string("invalid integer for ") + name + ": " + s);
    }
    return static_cast<int>(val);
}

uint64_t parse_strict_u64(const std::string& s, const char* name) {
    if (s.empty() || !std::isdigit(static_cast<unsigned char>(s[0]))) {
        throw std::invalid_argument(std::string("invalid unsigned integer for ") + name + ": " + s);
    }
    errno = 0;
    char* end = nullptr;
    unsigned long long val = std::strtoull(s.c_str(), &end, 10);
    if (errno != 0 || end == s.c_str() || *end != '\0') {
        throw std::invalid_argument(std::string("invalid unsigned integer for ") + name + ": " + s);
    }
    return static_cast<uint64_t>(val);
}

void validate_seed_range(uint64_t first_seed, int pairs) {
    if (pairs < 2) throw std::invalid_argument("pairs must be >= 2");
    if (first_seed > std::numeric_limits<uint64_t>::max() - static_cast<uint64_t>(pairs - 1)) {
        throw std::invalid_argument("first_seed + pairs - 1 overflows uint64_t");
    }
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        print_usage();
        return 1;
    }
    std::string mode = argv[1];
    int threads = static_cast<int>(std::thread::hardware_concurrency());
    if (threads < 1) threads = 4;
    bool csv = false;

    std::vector<std::string> pos;
    try {
        for (int i = 2; i < argc; ++i) {
            std::string arg = argv[i];
            if (arg == "--csv") {
                csv = true;
            } else if (arg == "--threads") {
                if (i + 1 >= argc) throw std::invalid_argument("--threads requires a value");
                threads = parse_strict_int(argv[++i], "threads");
                if (threads < 1) throw std::invalid_argument("threads must be >= 1");
            } else if (!arg.empty() && arg[0] == '-') {
                throw std::invalid_argument("unrecognized option: " + arg);
            } else {
                pos.push_back(arg);
            }
        }

        std::cout << std::fixed << std::setprecision(4);
        if (mode == "matchup") {
            if (pos.size() != 4) {
                print_usage();
                return 1;
            }
            std::string hero = pos[0];
            std::string rival = pos[1];
            int pairs = parse_strict_int(pos[2], "pairs");
            uint64_t first_seed = parse_strict_u64(pos[3], "first_seed");
            validate_seed_range(first_seed, pairs);
            TourneyStats s = run_parallel(hero, rival, pairs, first_seed, threads);
            if (csv) {
                std::cout << hero << "," << rival << "," << first_seed << "," << s.pairs << ","
                          << s.matches << "," << s.wins << "," << s.ties << "," << s.losses << ","
                          << s.stalled_rounds << "," << s.stalled_matches << ","
                          << (s.win_share * 100.0) << ","
                          << ((s.win_share - s.margin95) * 100.0) << ","
                          << ((s.win_share + s.margin95) * 100.0) << ","
                          << (s.margin95 * 100.0) << ","
                          << (s.completed_share * 100.0) << "\n";
            } else {
                std::cout << hero << " vs " << rival << " (pairs=" << s.pairs
                          << ", seed=" << first_seed << "): "
                          << (s.win_share * 100.0) << "% +/- " << (s.margin95 * 100.0)
                          << "% [W=" << s.wins << " T=" << s.ties << " L=" << s.losses
                          << " S=" << s.stalls() << ", comp=" << (s.completed_share * 100.0)
                          << "%]\n";
            }
        } else if (mode == "h2h") {
            if (pos.size() != 4) {
                print_usage();
                return 1;
            }
            std::string heroA = pos[0];
            std::string heroB = pos[1];
            int pairs = parse_strict_int(pos[2], "pairs");
            uint64_t first_seed = parse_strict_u64(pos[3], "first_seed");
            validate_seed_range(first_seed, pairs);
            TourneyStats s = run_parallel(heroA, heroB, pairs, first_seed, threads);
            double a_share = s.win_share;
            double b_share = (static_cast<double>(s.losses) + 0.5 * static_cast<double>(s.ties)) /
                             static_cast<double>(s.matches);
            // Direct single-pass paired contrast: A_pair - B_pair (0 credit for stalls on both sides).
            double mean_d = 0.0;
            double m2_d = 0.0;
            for (int k = 0; k < pairs; ++k) {
                double dk = s.pair_scores[static_cast<size_t>(k)] -
                            s.opp_pair_scores[static_cast<size_t>(k)];
                double delta = dk - mean_d;
                mean_d += delta / static_cast<double>(k + 1);
                double delta2 = dk - mean_d;
                m2_d += delta * delta2;
            }
            double se_d = std::sqrt((m2_d / static_cast<double>(pairs - 1)) /
                                    static_cast<double>(pairs));
            PairedDiff d{mean_d, se_d, 1.96 * se_d};
            if (csv) {
                std::cout << "h2h," << heroA << "," << heroB << "," << heroB << "," << first_seed
                          << "," << s.pairs << "," << s.matches << "," << (a_share * 100.0) << ","
                          << (b_share * 100.0) << "," << (d.diff * 100.0) << ","
                          << (d.margin95 * 100.0) << "," << s.stalls() << "," << s.stalls() << "\n";
            } else {
                std::cout << heroA << " (" << (a_share * 100.0) << "%) vs " << heroB << " ("
                          << (b_share * 100.0) << "%) H2H: diff = " << (d.diff >= 0 ? "+" : "")
                          << (d.diff * 100.0) << " pp +/- " << (d.margin95 * 100.0)
                          << " pp [S=" << s.stalls() << "]\n";
            }
        } else if (mode == "compare") {
            if (pos.size() != 5) {
                print_usage();
                return 1;
            }
            std::string heroA = pos[0];
            std::string heroB = pos[1];
            std::string rival = pos[2];
            int pairs = parse_strict_int(pos[3], "pairs");
            uint64_t first_seed = parse_strict_u64(pos[4], "first_seed");
            validate_seed_range(first_seed, pairs);
            TourneyStats a = run_parallel(heroA, rival, pairs, first_seed, threads);
            TourneyStats b = run_parallel(heroB, rival, pairs, first_seed, threads);
            PairedDiff d = paired_diff(a, b);
            if (csv) {
                std::cout << heroA << "," << heroB << "," << rival << "," << first_seed << ","
                          << pairs << "," << (a.win_share * 100.0) << ","
                          << (b.win_share * 100.0) << "," << (d.diff * 100.0) << ","
                          << (d.margin95 * 100.0) << "," << a.stalls() << "," << b.stalls() << "\n";
            } else {
                std::cout << heroA << " (" << (a.win_share * 100.0) << "%, S=" << a.stalls()
                          << ") vs " << heroB << " (" << (b.win_share * 100.0)
                          << "%, S=" << b.stalls() << ") against " << rival << ": diff = "
                          << (d.diff >= 0 ? "+" : "") << (d.diff * 100.0) << " pp +/- "
                          << (d.margin95 * 100.0) << " pp\n";
            }
        } else if (mode == "phases") {
            if (pos.size() != 5) {
                print_usage();
                return 1;
            }
            std::string hero = pos[0];
            std::string base = pos[1];
            std::string rival = pos[2];
            int pairs = parse_strict_int(pos[3], "pairs");
            uint64_t first_seed = parse_strict_u64(pos[4], "first_seed");
            validate_seed_range(first_seed, pairs);
            const std::vector<std::string> phase_list = {"none", "opening", "middle", "late",
                                                         "middle+late", "all"};
            TourneyStats none_st = run_phase_parallel(hero, base, rival, "none", pairs, first_seed, threads);
            for (const auto& pm : phase_list) {
                TourneyStats st = (pm == "none")
                               ? none_st
                               : run_phase_parallel(hero, base, rival, pm, pairs, first_seed, threads);
                PairedDiff d = paired_diff(st, none_st);
                if (csv) {
                    std::cout << hero << "," << base << "," << rival << "," << pm << ","
                              << first_seed << "," << st.pairs << "," << st.matches << ","
                              << st.wins << "," << st.ties << "," << st.losses << ","
                              << st.stalls() << "," << (st.win_share * 100.0) << ","
                              << (st.margin95 * 100.0) << "," << (st.completed_share * 100.0) << ","
                              << (d.diff * 100.0) << "," << (d.margin95 * 100.0) << "\n";
                } else {
                    std::cout << "[" << base << " -> " << hero << " | " << pm << "] "
                              << (st.win_share * 100.0) << "% (comp=" << (st.completed_share * 100.0)
                              << "%, stalls=" << st.stalls() << ", delta="
                              << (d.diff >= 0 ? "+" : "") << (d.diff * 100.0) << " +/- "
                              << (d.margin95 * 100.0) << " pp)\n";
                }
            }
        } else {
            print_usage();
            return 1;
        }
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
