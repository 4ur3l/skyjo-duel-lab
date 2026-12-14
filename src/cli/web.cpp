// WASM / C-ABI bridge for the registered Skyjo policies.
// All inputs are strictly validated before constructing a skyjo::View.
//
// Negative return codes on error:
//   -1 : invalid or unavailable player id
//   -2 : invalid phase (must be 0=opening, 1=pile, 2=drawn)
//   -3 : invalid discard_size or discard card value
//   -4 : invalid board cell value or partially cleared column
//   -5 : invalid scores (must be in [-9999, 9999]), round (<0), turn (<0), or closer (!= -1,0,1)
//   -6 : invalid counts, stock_size, drawn card, or quiet_hint
//   -7 : invalid history event field
//   -8 : policy error or illegal action
//
// Non-negative return code on success:
//   int(action.kind) * 16 + action.slot + 1
//
// Player IDs:
//   0 : v1
//   1 : v2-gemini-fixed  (requires policies/registry.hpp)
//   2 : v2-sol-fixed     (requires policies/registry.hpp)
//   3 : v3-meta          (requires policies/registry.hpp)
//   4 : v2-gemini-frozen (requires policies/registry.hpp)
//   5 : v2-sol-frozen    (requires policies/registry.hpp)
//   6 : v1-voluntary
//   7 : patient
//   8 : v4-human
//   9 : v4-meta
//  10 : v5-human
//  11 : v5-meta

#include "../engine.hpp"

#if !defined(WEB_BASELINE_ONLY) && __has_include("../policies/registry.hpp")
#include "../policies/registry.hpp"
#define SKYJO_WEB_HAS_REGISTRY 1
#else
#define SKYJO_WEB_HAS_REGISTRY 0
#endif

#include <algorithm>
#include <array>
#include <exception>
#include <string>
#include <vector>

#ifdef __wasm__
#define SKYJO_WASM_EXPORT(name) __attribute__((export_name(name)))
#else
#define SKYJO_WASM_EXPORT(name)
#endif

namespace {

std::array<int, 24> g_boards_in{};
skyjo::Counts g_counts_in{};
skyjo::Counts g_stock_counts_in{};
std::array<int, skyjo::kDeckSize> g_discards_in{};
std::vector<int> g_events_in;
int g_recycled_flag = 0;

constexpr int kMinScore = -9999;
constexpr int kMaxScore = 9999;
constexpr int kMaxHistoryRows = 100000;
constexpr int kMaxQuietHint = 95;

const char* player_name_for_id(int player) {
    switch (player) {
        case 0:
            return "v1";
#if SKYJO_WEB_HAS_REGISTRY
        case 1:
            return "v2-gemini-fixed";
        case 2:
            return "v2-sol-fixed";
        case 3:
            return "v3-meta";
        case 4:
            return "v2-gemini-frozen";
        case 5:
            return "v2-sol-frozen";
        case 8:
            return "v4-human";
        case 9:
            return "v4-meta";
        case 10:
            return "v5-human";
        case 11:
            return "v5-meta";
#endif
        case 6:
            return "v1-voluntary";
        case 7:
            return "patient";
        default:
            return nullptr;
    }
}

int compute_quiet_from_history(const std::vector<skyjo::Event>& history, int round) {
    std::array<std::array<bool, skyjo::kBoardSize>, 2> revealed{};
    int quiet = 0;
    for (const auto& e : history) {
        if (e.round != round) continue;
        if (e.type == skyjo::EventType::opening) {
            if (e.actor >= 0 && e.actor < 2 && e.slot >= 0 && e.slot < skyjo::kBoardSize) {
                revealed[e.actor][e.slot] = true;
            }
        } else if (e.type == skyjo::EventType::move) {
            if (e.actor >= 0 && e.actor < 2 && e.slot >= 0 && e.slot < skyjo::kBoardSize) {
                if (!revealed[e.actor][e.slot]) {
                    revealed[e.actor][e.slot] = true;
                    quiet = 0;
                } else {
                    ++quiet;
                }
            }
        }
    }
    return quiet;
}

bool valid_grid(const skyjo::Grid& g) {
    for (int cell : g) {
        if (!skyjo::is_board_cell(cell)) return false;
    }
    for (int col = 0; col < skyjo::kBoardSize; col += 3) {
        int empties = (g[col] == skyjo::kEmptySlot) + (g[col + 1] == skyjo::kEmptySlot) +
                      (g[col + 2] == skyjo::kEmptySlot);
        if (empties != 0 && empties != 3) return false;
        if (g[col] < skyjo::kHidden && g[col] == g[col + 1] && g[col] == g[col + 2]) {
            return false;
        }
    }
    return true;
}

}  // namespace

extern "C" {

SKYJO_WASM_EXPORT("boards_ptr") int* boards_ptr() { return g_boards_in.data(); }
SKYJO_WASM_EXPORT("counts_ptr") int* counts_ptr() { return g_counts_in.data(); }
SKYJO_WASM_EXPORT("stock_counts_ptr") int* stock_counts_ptr() { return g_stock_counts_in.data(); }
SKYJO_WASM_EXPORT("discards_ptr") int* discards_ptr() { return g_discards_in.data(); }

SKYJO_WASM_EXPORT("set_recycled") void set_recycled(int flag) { g_recycled_flag = (flag != 0) ? 1 : 0; }

SKYJO_WASM_EXPORT("events_ptr") int* events_ptr(int rows) {
    if (rows < 0 || rows > kMaxHistoryRows) return nullptr;
    g_events_in.resize(static_cast<size_t>(rows) * 9);
    return g_events_in.data();
}

SKYJO_WASM_EXPORT("move")
int web_move(int player, int phase, int own_score, int other_score, int round, int turn,
             int closer, int stock_size, int drawn, int discard_size, int quiet_hint) {
    const char* policy_name = player_name_for_id(player);
    if (!policy_name) return -1;

    if (phase < 0 || phase > 2) return -2;

    if (discard_size < 1 || discard_size > skyjo::kDeckSize) return -3;
    if (phase == 0 && discard_size != 1) return -3;
    for (int i = 0; i < discard_size; ++i) {
        if (!skyjo::is_rank(g_discards_in[static_cast<size_t>(i)])) return -3;
    }

    std::array<skyjo::Grid, 2> grids{};
    for (int s = 0; s < 2; ++s) {
        std::copy_n(g_boards_in.begin() + 12 * s, 12, grids[s].begin());
        if (!valid_grid(grids[s])) return -4;
    }

    // Phase-specific board & state validation (prevents empty legal-action lists / OOB in policies).
    int me_hidden = skyjo::count_hidden(grids[0]);
    int opp_hidden = skyjo::count_hidden(grids[1]);
    int me_live = skyjo::count_live(grids[0]);
    int opp_live = skyjo::count_live(grids[1]);
    if (phase == 0) {
        if (me_hidden < 11 || opp_hidden < 11 || me_hidden != opp_hidden ||
            me_live != skyjo::kBoardSize || opp_live != skyjo::kBoardSize) {
            return -4;
        }
        if (closer != -1) return -5;
    } else {
        if (me_live < 1 || me_hidden < 1) return -4;
        if (closer == 0) return -5;
        if (closer == 1 && opp_hidden != 0) return -4;
        if (closer == -1 && opp_hidden == 0) return -4;
    }

    if (own_score < kMinScore || own_score > kMaxScore || other_score < kMinScore ||
        other_score > kMaxScore) {
        return -5;
    }
    if (round < 0 || turn < 0 || closer < -1 || closer > 1) return -5;

    const skyjo::Counts full = skyjo::full_counts();
    if (stock_size < 0 || stock_size > skyjo::kDeckSize) return -6;
    if (phase == 2 && !skyjo::is_rank(drawn)) return -6;

    skyjo::Counts visible_by_rank{};
    int visible_total = 0;
    for (int i = 0; i < discard_size; ++i) {
        ++visible_by_rank[skyjo::rank_index(g_discards_in[static_cast<size_t>(i)])];
        ++visible_total;
    }
    if (phase == 2) {
        ++visible_by_rank[skyjo::rank_index(drawn)];
        ++visible_total;
    }
    for (int s = 0; s < 2; ++s) {
        for (int cell : grids[s]) {
            if (skyjo::is_rank(cell)) {
                ++visible_by_rank[skyjo::rank_index(cell)];
                ++visible_total;
            }
        }
    }
    for (int i = 0; i < skyjo::kNumRanks; ++i) {
        if (g_counts_in[i] < 0 || g_counts_in[i] > full[i]) return -6;
        int unseen_i = g_counts_in[i];
        if (g_recycled_flag) {
            if (g_stock_counts_in[i] < 0 || g_stock_counts_in[i] > full[i]) return -6;
            if (g_counts_in[i] + g_stock_counts_in[i] > full[i]) return -6;
            unseen_i += g_stock_counts_in[i];
        }
        if (visible_by_rank[i] + unseen_i > full[i]) return -6;
    }
    int hidden_total_in = skyjo::count_sum(g_counts_in);
    int total_board_hidden = me_hidden + opp_hidden;
    if (hidden_total_in > skyjo::kDeckSize || hidden_total_in < total_board_hidden) return -6;
    if (g_recycled_flag) {
        int stock_total_in = skyjo::count_sum(g_stock_counts_in);
        if (stock_total_in != stock_size ||
            visible_total + hidden_total_in + stock_total_in > skyjo::kDeckSize) {
            return -6;
        }
    } else {
        if (hidden_total_in < total_board_hidden + stock_size ||
            visible_total + hidden_total_in > skyjo::kDeckSize) {
            return -6;
        }
    }
    if (quiet_hint < -1 || quiet_hint > kMaxQuietHint) return -6;

    std::vector<skyjo::Event> history;
    history.reserve(g_events_in.size() / 9);
    for (size_t i = 0; i < g_events_in.size(); i += 9) {
        const int* e = g_events_in.data() + i;
        if (e[0] < 0 || e[0] > 8) return -7;
        if (e[1] < 0) return -7;
        if (e[2] < -1 || e[2] > 1) return -7;
        if (e[3] < -1 || e[3] >= skyjo::kBoardSize) return -7;
        if (e[6] < 0 || e[6] > 4) return -7;
        if (e[0] == static_cast<int>(skyjo::EventType::opening) ||
            e[0] == static_cast<int>(skyjo::EventType::move)) {
            if (e[2] < 0 || e[2] > 1 || e[3] < 0 || e[3] >= skyjo::kBoardSize) return -7;
        }
        history.push_back({static_cast<skyjo::EventType>(e[0]), e[1], e[2], e[3], e[4], e[5],
                           static_cast<skyjo::Kind>(e[6]), {e[7], e[8]}});
    }

    int effective_quiet = 0;
    if (quiet_hint >= 0) {
        effective_quiet = quiet_hint;
        if (quiet_hint > 0 && history.empty()) {
            for (int seat = 0; seat < 2; ++seat) {
                history.push_back({skyjo::EventType::opening, round, seat, 0});
            }
            for (int i = 0; i < quiet_hint; ++i) {
                history.push_back({skyjo::EventType::move, round, i % 2, 0});
            }
        }
    } else {
        effective_quiet = compute_quiet_from_history(history, round);
    }

    int clamped_turn = (phase == 0) ? turn : std::max(turn, effective_quiet + 1);

    std::vector<int> discards(g_discards_in.begin(), g_discards_in.begin() + discard_size);
    skyjo::Counts hidden_counts = g_counts_in;
    skyjo::Counts stock_counts = g_recycled_flag ? g_stock_counts_in : g_counts_in;
    skyjo::Counts unseen{};
    if (g_recycled_flag) {
        for (int i = 0; i < skyjo::kNumRanks; ++i) {
            unseen[i] = hidden_counts[i] + stock_counts[i];
        }
    } else {
        unseen = hidden_counts;
    }

    skyjo::View view{grids,
                     hidden_counts,
                     stock_counts,
                     unseen,
                     discards,
                     history,
                     {own_score, other_score},
                     0,
                     round,
                     clamped_turn,
                     closer,
                     stock_size,
                     (phase == 2 ? drawn : skyjo::kEmptyCard),
                     static_cast<skyjo::Phase>(phase),
                     g_recycled_flag != 0,
                     effective_quiet};

    if (view.actions().empty()) return -8;

    try {
#if SKYJO_WEB_HAS_REGISTRY
        skyjo::Bot bot = skyjo::make_policy(policy_name);
#else
        skyjo::Bot bot = skyjo::baseline(policy_name);
#endif
        skyjo::Action action = bot(view);
        if (!view.legal(action)) return -8;
        return static_cast<int>(action.kind) * 16 + action.slot + 1;
    } catch (const std::exception&) {
        return -8;
    }
}

}  // extern "C"
