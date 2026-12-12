#include "policy.hpp"
#include <chrono>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

static std::string utc_now() {
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm g{};
    gmtime_r(&t, &g);
    std::ostringstream oss;
    oss << std::put_time(&g, "%Y-%m-%dT%H:%M:%SZ");
    return oss.str();
}

int main(int argc, char** argv) {
    if (argc < 8) {
        std::cerr << "usage: harness RUN_ID PHASE POLICY_ID HERO RIVAL PAIRS FIRST_SEED SEED_REUSE [NOTES]\n";
        std::cerr << "  HERO: gemini | v1 | patient | ...\n";
        return 2;
    }
    std::string run_id = argv[1];
    std::string phase = argv[2];
    std::string policy_id = argv[3];
    std::string hero_name = argv[4];
    std::string rival_name = argv[5];
    int pairs = std::stoi(argv[6]);
    uint64_t first_seed = std::stoull(argv[7]);
    std::string seed_reuse = (argc >= 9) ? argv[8] : "none";
    std::string notes = (argc >= 10) ? argv[9] : "";

    if (first_seed < 1000000000ULL || first_seed + (uint64_t)pairs - 1 > 1099999999ULL) {
        std::cerr << "ERROR: seed range out of [1000000000, 1099999999]\n";
        return 3;
    }

    arena::Bot hero = (hero_name == "gemini") ? arena::Bot(gemini_move) : arena::baseline(hero_name);
    arena::Bot rival = (rival_name == "gemini") ? arena::Bot(gemini_move) : arena::baseline(rival_name);

    auto t0 = std::chrono::steady_clock::now();
    arena::Results r = arena::run(hero, rival, pairs, first_seed);
    auto t1 = std::chrono::steady_clock::now();
    double elapsed_s = std::chrono::duration<double>(t1 - t0).count();

    double share = r.pairs.mean();
    double margin95 = 1.96 * r.pairs.se();
    double ci_lo = share - margin95;
    double ci_hi = share + margin95;
    long long matches = r.wins + r.ties + r.losses + r.stalls;
    uint64_t last_seed = first_seed + (uint64_t)pairs - 1;

    std::string ledger_path = "audit-reproduction.csv";
    bool need_header = false;
    {
        std::ifstream fin(ledger_path);
        need_header = !fin.good() || fin.peek() == std::ifstream::traits_type::eof();
    }
    {
        std::ofstream fout(ledger_path, std::ios::app);
        if (need_header) {
            fout << "run_id,timestamp_utc,phase,policy_id,rival,paired_seeds,first_seed,last_seed,matches,wins,ties,losses,stalls,win_share,margin95,ci95_low,ci95_high,elapsed_s,seed_reuse,status,notes\n";
        }
        fout << std::fixed << std::setprecision(6)
             << run_id << "," << utc_now() << "," << phase << "," << policy_id << "," << rival_name << ","
             << pairs << "," << first_seed << "," << last_seed << "," << matches << ","
             << r.wins << "," << r.ties << "," << r.losses << "," << r.stalls << ","
             << share << "," << margin95 << "," << ci_lo << "," << ci_hi << ","
             << std::setprecision(3) << elapsed_s << "," << seed_reuse << ",completed,\"" << notes << "\"\n";
    }

    std::cout << std::fixed << std::setprecision(4)
              << run_id << " [" << policy_id << " vs " << rival_name << "] "
              << "pairs=" << pairs << " seed=" << first_seed
              << " W/T/L/S=" << r.wins << "/" << r.ties << "/" << r.losses << "/" << r.stalls
              << " share=" << (100.0 * share) << "% ±" << (100.0 * margin95) << "%"
              << " (95% CI: [" << (100.0 * ci_lo) << "%, " << (100.0 * ci_hi) << "%])"
              << " time=" << std::setprecision(2) << elapsed_s << "s\n";
    return 0;
}
