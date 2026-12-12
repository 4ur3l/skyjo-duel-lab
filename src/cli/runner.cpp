// Clean paired-deal CLI runner for skyjo v3 policies.
#include "../engine.hpp"

#if __has_include("../policies/registry.hpp")
#include "../policies/registry.hpp"
#define SKYJO_HAS_POLICY_REGISTRY 1
#else
#define SKYJO_HAS_POLICY_REGISTRY 0
#endif

#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

namespace {

skyjo::Bot resolve_policy(const std::string& name) {
#if SKYJO_HAS_POLICY_REGISTRY
    return skyjo::make_policy(name);
#else
    return skyjo::baseline(name);
#endif
}

std::vector<std::string> available_policies() {
#if SKYJO_HAS_POLICY_REGISTRY
    return skyjo::policy_names();
#else
    return skyjo::baseline_names();
#endif
}

bool parse_strict_int(const char* s, int& out) {
    if (!s || *s == '\0') return false;
    if (!(std::isdigit(static_cast<unsigned char>(s[0])) ||
          ((s[0] == '-' || s[0] == '+') && s[1] != '\0' &&
           std::isdigit(static_cast<unsigned char>(s[1]))))) {
        return false;
    }
    errno = 0;
    char* end = nullptr;
    long val = std::strtol(s, &end, 10);
    if (errno != 0 || end == s || *end != '\0') return false;
    if (val < std::numeric_limits<int>::min() || val > std::numeric_limits<int>::max()) {
        return false;
    }
    out = static_cast<int>(val);
    return true;
}

bool parse_strict_u64(const char* s, uint64_t& out) {
    if (!s || !std::isdigit(static_cast<unsigned char>(s[0]))) return false;
    errno = 0;
    char* end = nullptr;
    unsigned long long val = std::strtoull(s, &end, 10);
    if (errno != 0 || end == s || *end != '\0') return false;
    out = static_cast<uint64_t>(val);
    return true;
}

void print_usage(std::ostream& os) {
    os << "usage:\n"
       << "  runner --list\n"
       << "  runner HERO RIVAL PAIRS FIRST_SEED [--records PATH] [--max-quiet N] [--max-rounds N]\n";
}

}  // namespace

int main(int argc, char** argv) {
    if (argc == 2 && std::string(argv[1]) == "--list") {
        for (const std::string& name : available_policies()) {
            std::cout << name << "\n";
        }
        return 0;
    }

    if (argc < 5) {
        print_usage(std::cerr);
        return 2;
    }

    const std::string hero_name = argv[1];
    const std::string rival_name = argv[2];
    int pairs = 0;
    uint64_t first_seed = 0;

    if (!parse_strict_int(argv[3], pairs)) {
        std::cerr << "error: PAIRS must be a valid integer, got '" << argv[3] << "'\n";
        return 2;
    }
    if (pairs < 2) {
        std::cerr << "error: PAIRS must be >= 2 for paired confidence intervals, got " << pairs
                  << "\n";
        return 2;
    }
    if (!parse_strict_u64(argv[4], first_seed)) {
        std::cerr << "error: FIRST_SEED must be an unsigned 64-bit integer, got '" << argv[4]
                  << "'\n";
        return 2;
    }
    if (first_seed > std::numeric_limits<uint64_t>::max() - static_cast<uint64_t>(pairs - 1)) {
        std::cerr << "error: FIRST_SEED + PAIRS - 1 overflows uint64_t\n";
        return 2;
    }

    std::string records_path;
    skyjo::Limits limits{};

    for (int i = 5; i < argc; ++i) {
        std::string flag = argv[i];
        if (flag == "--records" && i + 1 < argc) {
            records_path = argv[++i];
        } else if (flag == "--max-quiet" && i + 1 < argc) {
            if (!parse_strict_int(argv[++i], limits.max_quiet_turns) ||
                limits.max_quiet_turns < 1) {
                std::cerr << "error: --max-quiet must be an integer >= 1\n";
                return 2;
            }
        } else if (flag == "--max-rounds" && i + 1 < argc) {
            if (!parse_strict_int(argv[++i], limits.max_rounds) || limits.max_rounds < 1) {
                std::cerr << "error: --max-rounds must be an integer >= 1\n";
                return 2;
            }
        } else {
            std::cerr << "error: unrecognized or incomplete option '" << flag << "'\n";
            print_usage(std::cerr);
            return 2;
        }
    }

    skyjo::Bot hero;
    skyjo::Bot rival;
    try {
        hero = resolve_policy(hero_name);
        rival = resolve_policy(rival_name);
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 2;
    }

    skyjo::RunResult r = skyjo::run(hero, rival, pairs, first_seed, limits);

    if (!records_path.empty()) {
        std::ofstream out(records_path);
        if (!out) {
            std::cerr << "error: failed to open records output '" << records_path << "'\n";
            return 1;
        }
        out << "hero,rival,seed,seat,outcome,own_total,other_total,rounds\n";
        for (const auto& rec : r.records) {
            out << hero_name << "," << rival_name << "," << rec.seed << "," << rec.seat << ","
                << rec.outcome_str() << "," << rec.own_total << "," << rec.other_total << ","
                << rec.rounds << "\n";
        }
    }

    std::cout << "hero,rival,pairs,first_seed,wins,ties,losses,stalled_rounds,stalled_matches,"
                 "win_share,completed_share,se,margin95\n";
    std::cout << hero_name << "," << rival_name << "," << r.pairs << "," << first_seed << ","
              << r.wins << "," << r.ties << "," << r.losses << "," << r.stalled_rounds << ","
              << r.stalled_matches << "," << std::fixed << std::setprecision(6) << r.win_share
              << ",";
    if (std::isnan(r.completed_share)) {
        std::cout << "";
    } else {
        std::cout << r.completed_share;
    }
    std::cout << "," << r.se << "," << r.margin95 << "\n";
    return 0;
}
