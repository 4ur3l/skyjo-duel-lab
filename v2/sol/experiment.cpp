#include "policy.hpp"
#include "lab.hpp"
#include <iomanip>

int main(int argc, char** argv) {
    if (argc < 4) return 2;
    int n = stoi(argv[2]);
    uint64_t first = stoull(argv[3]);
    if (n < 2 || first < 1100000000 || first >= 1200000000 ||
        uint64_t(n) > 1200000000 - first) return 2;
    arena::Bot hero;
    string name = argv[1];
    if (name == "frozen") hero = sol_move;
    else if (name == "frozen-check") {
        auto selected = lab::bot("plain", argc - 4, argv + 4);
        hero = [selected](const arena::View& v) {
            auto next = sol_move(v);
            auto expected = selected(v);
            if (next.kind != expected.kind || next.slot != expected.slot)
                throw runtime_error("frozen action differs from selected variant at round "
                                    + to_string(v.round) + " turn " + to_string(v.turn));
            return next;
        };
    }
    else if (name == "v1" || name == "patient") hero = arena::baseline(name);
    else hero = lab::bot(name, argc - 4, argv + 4);
    auto r = arena::run(hero, arena::baseline("patient"), n, first);
    double share = r.pairs.mean(), margin = 1.96 * r.pairs.se();
    cout << r.wins << ',' << r.ties << ',' << r.losses << ',' << r.stalls << ','
         << setprecision(12) << share << ',' << margin << ',' << share - margin << '\n';
}
