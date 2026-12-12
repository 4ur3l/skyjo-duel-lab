// Comprehensive deterministic unit tests for skyjo::engine (src/engine.hpp).
#include "../engine.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <numeric>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace skyjo;

namespace {

int g_checks = 0;

void check(bool cond, const std::string& label) {
    ++g_checks;
    if (!cond) {
        throw std::runtime_error("FAILED: " + label);
    }
}

void test_deck_composition() {
    Counts c = full_counts();
    check(count_sum(c) == 150, "deck has 150 cards");
    check(c[rank_index(-2)] == 5, "-2 count is 5");
    check(c[rank_index(-1)] == 10, "-1 count is 10");
    check(c[rank_index(0)] == 15, "0 count is 15");
    for (int r = 1; r <= 12; ++r) {
        check(c[rank_index(r)] == 10, "positive rank count is 10");
    }
    check(weighted_sum(c) == 760, "deck total sum is 760");
    check(std::abs(mean_counts(c) - 760.0 / 150.0) < 1e-12, "deck mean is 760/150");
}

void test_rng_determinism() {
    // Fixed SplitMix64 reference outputs (architecture/stdlib independent).
    SplitMix64 a(123456789ULL);
    SplitMix64 b(123456789ULL);
    uint64_t r0 = a.next();
    uint64_t r1 = a.next();
    check(r0 == b.next() && r1 == b.next(), "SplitMix64 repeatable");
    check(r0 != r1, "SplitMix64 advances state");

    std::vector<int> v1(150), v2(150);
    std::iota(v1.begin(), v1.end(), 0);
    std::iota(v2.begin(), v2.end(), 0);
    SplitMix64 s1(42ULL), s2(42ULL);
    s1.shuffle(v1);
    s2.shuffle(v2);
    check(v1 == v2, "Fisher-Yates shuffle deterministic");
    bool changed = false;
    for (int i = 0; i < 150; ++i) {
        if (v1[i] != i) changed = true;
    }
    check(changed, "shuffle permutes deck");

    // Identical matches produce identical outcomes.
    auto p1 = baseline("patient");
    auto p2 = baseline("v1-voluntary");
    auto o1 = match(p1, p2, mix64(987654321ULL));
    auto o2 = match(p1, p2, mix64(987654321ULL));
    check(o1.status == o2.status && o1.scores == o2.scores && o1.rounds == o2.rounds,
          "match replay deterministic");
}

void test_opening_discard_and_starters() {
    int opening_views = 0;
    int first_turn_views = 0;
    int r1_higher_0 = 0, r1_higher_1 = 0, r1_tie_0 = 0, r1_tie_1 = 0;
    int r2_plus_checks = 0;

    for (uint64_t seed = 0; seed < 80; ++seed) {
        int prev_closer = -1;
        int cur_round = -1;
        std::array<int, 2> open_sums{};

        Bot checker = [&](const View& v) -> Action {
            if (v.phase == Phase::opening) {
                ++opening_views;
                check(v.discards.size() == 1 && is_rank(v.top()),
                      "initial discard is face up before opening reveals (official Magilano setup)");
                int mh = count_hidden(v.me_board());
                int oh = count_hidden(v.opp_board());
                check(mh == oh && (mh == 12 || mh == 11),
                      "simultaneous opening reveals equal hidden counts");
            } else if (v.phase == Phase::pile && v.turn == 1) {
                ++first_turn_views;
                check(v.discards.size() == 1 && is_rank(v.top()),
                      "initial discard remains on pile at turn 1");
            }
            return classic(v, "v1-voluntary");
        };

        Observers obs;
        obs[0] = [&](const View& v) {
            if (v.history.empty()) return;
            const Event& e = v.history.back();
            if (e.round != cur_round) {
                cur_round = e.round;
                open_sums = {0, 0};
            }
            if (e.type == EventType::first_player) {
                open_sums = {0, 0};
                for (const Event& ev : v.history) {
                    if (ev.round == e.round && ev.type == EventType::opening) {
                        open_sums[ev.actor] += ev.rank;
                    }
                }
                if (e.round == 0) {
                    if (open_sums[0] > open_sums[1]) {
                        check(e.actor == 0, "R1 higher sum seat 0 starts");
                        ++r1_higher_0;
                    } else if (open_sums[1] > open_sums[0]) {
                        check(e.actor == 1, "R1 higher sum seat 1 starts");
                        ++r1_higher_1;
                    } else {
                        if (e.actor == 0) ++r1_tie_0;
                        else ++r1_tie_1;
                    }
                } else {
                    check(e.actor == prev_closer, "R2+ previous closer starts");
                    ++r2_plus_checks;
                }
            } else if (e.type == EventType::score) {
                prev_closer = e.actor;
            }
        };

        auto out = match(checker, checker, mix64(500000ULL + seed), &obs);
        check(out.status == Status::finished, "opening/starter check match finished");
    }

    check(opening_views > 0 && first_turn_views > 0, "observed opening and first-turn views");
    check(r1_higher_0 > 0 && r1_higher_1 > 0, "exercised both R1 higher-sum starters");
    check(r1_tie_0 > 0 && r1_tie_1 > 0, "exercised both RNG tiebreak outcomes on R1 ties");
    check(r2_plus_checks > 100, "exercised R2+ closer-starts rule");
}

void test_clears_burial_and_four_columns() {
    bool saw_pos_clear = false;
    bool saw_neg_clear = false;
    bool saw_final_clear = false;
    bool saw_final_neg_clear = false;
    bool saw_four_cols_cleared = false;

    // 1. Seek clears (including negative) and verify exact 4-card burial order.
    for (int mode = 0; mode < 2; ++mode) {
        bool seek_neg = (mode == 1);
        for (uint64_t seed = 0; seed < 120; ++seed) {
            if ((!seek_neg && saw_pos_clear) || (seek_neg && saw_neg_clear)) break;
            Bot seeker = [seek_neg](const View& v) -> Action {
                if (v.phase == Phase::opening) return classic(v, "patient");
                int x = (v.phase == Phase::drawn) ? v.drawn : v.top();
                bool want = seek_neg ? (x < 0) : (x > 0);
                if (want) {
                    int best = -1, best_match = -1;
                    for (int k = 0; k < kBoardSize; ++k) {
                        if (v.me_board()[k] == kEmptySlot || v.me_board()[k] == x) continue;
                        int col = k - k % 3;
                        int m = (v.me_board()[col] == x) + (v.me_board()[col + 1] == x) +
                                (v.me_board()[col + 2] == x);
                        if (m > best_match) {
                            best_match = m;
                            best = k;
                        }
                    }
                    if (best >= 0 && (best_match >= 1 || v.phase == Phase::drawn)) {
                        return {v.phase == Phase::pile ? Kind::take : Kind::exchange, best};
                    }
                }
                if (v.phase == Phase::pile) return {Kind::draw, -1};
                for (int k = 0; k < kBoardSize; ++k) {
                    if (v.me_board()[k] == kHidden) return {Kind::reject, k};
                }
                return v.actions().front();
            };

            Observers obs;
            obs[0] = [&](const View& v) {
                if (v.history.size() < 2) return;
                // Scan newly added clear event right after a move event.
                for (size_t i = 1; i < v.history.size(); ++i) {
                    if (v.history[i].type == EventType::clear &&
                        v.history[i - 1].type == EventType::move &&
                        i + 1 == v.history.size()) {
                        const Event& mv = v.history[i - 1];
                        const Event& cl = v.history[i];
                        size_t n = v.discards.size();
                        check(n >= 4, "burial requires at least 4 cards on discard pile");
                        int expected_buried = (mv.kind == Kind::reject) ? mv.rank : mv.old;
                        check(v.discards[n - 4] == expected_buried,
                              "4-card burial order: discards[n-4] == displaced/rejected card");
                        check(v.discards[n - 3] == cl.rank && v.discards[n - 2] == cl.rank &&
                                  v.discards[n - 1] == cl.rank,
                              "4-card burial order: discards[n-3..n-1] == cleared rank");
                        if (cl.rank > 0) saw_pos_clear = true;
                        if (cl.rank < 0) saw_neg_clear = true;
                    }
                }
            };
            match(seeker, seeker, mix64(600000ULL + seed + 1000ULL * mode), &obs);
        }
    }
    check(saw_pos_clear, "positive column clear and 4-card burial verified");
    check(saw_neg_clear, "negative column clear and 4-card burial verified");

    // 2. Verify final-reveal clears (both positive and negative) via fast closer vs pair-hoarder.
    for (uint64_t seed = 0; seed < 400 && (!saw_final_clear || !saw_final_neg_clear); ++seed) {
        Bot fast_close = [](const View& v) -> Action {
            if (v.phase == Phase::opening) return classic(v, "patient");
            if (v.phase == Phase::pile) return {Kind::draw, -1};
            for (int k = 0; k < kBoardSize; ++k) {
                if (v.me_board()[k] == kHidden) return {Kind::reject, k};
            }
            return v.actions().front();
        };
        Bot pair_builder = [](const View& v) -> Action {
            if (v.phase == Phase::opening) return classic(v, "patient");
            int x = (v.phase == Phase::drawn) ? v.drawn : v.top();
            // Prefer building (x, x, ?) pairs without revealing the third slot!
            for (int c = 0; c < kBoardSize; c += 3) {
                if (v.me_board()[c] == kEmptySlot) continue;
                int has_x = (v.me_board()[c] == x) + (v.me_board()[c + 1] == x) +
                            (v.me_board()[c + 2] == x);
                int hid = (v.me_board()[c] == kHidden) + (v.me_board()[c + 1] == kHidden) +
                          (v.me_board()[c + 2] == kHidden);
                if (has_x == 1 && hid >= 1) {
                    for (int j = 0; j < 3; ++j) {
                        int slot = c + j;
                        if (v.me_board()[slot] != x && v.me_board()[slot] != kHidden) {
                            return {v.phase == Phase::pile ? Kind::take : Kind::exchange, slot};
                        }
                    }
                    if (hid == 2) {
                        for (int j = 0; j < 3; ++j) {
                            if (v.me_board()[c + j] == kHidden) {
                                return {v.phase == Phase::pile ? Kind::take : Kind::exchange,
                                        c + j};
                            }
                        }
                    }
                }
            }
            if (v.phase == Phase::pile) return {Kind::draw, -1};
            // Swap an exposed card if possible to keep hidden cards for final_flip.
            for (int k = 0; k < kBoardSize; ++k) {
                if (v.me_board()[k] < kHidden) return {Kind::exchange, k};
            }
            return v.actions().front();
        };

        Observers obs;
        obs[0] = [&](const View& v) {
            if (v.history.empty() || v.history.back().type != EventType::score) return;
            // Inspect events of this round after the last move.
            int r = v.history.back().round;
            bool in_final = false;
            for (const Event& e : v.history) {
                if (e.round != r) continue;
                if (e.type == EventType::final_flip) in_final = true;
                if (in_final && e.type == EventType::clear) {
                    saw_final_clear = true;
                    if (e.rank < 0) saw_final_neg_clear = true;
                }
            }
        };
        match(fast_close, pair_builder, mix64(700000ULL + seed), &obs);
    }
    check(saw_final_clear, "final-reveal mandatory clear verified");
    check(saw_final_neg_clear, "final-reveal mandatory negative clear verified");

    // 3. Clear all 4 columns in a single round.
    for (uint64_t seed = 0; seed < 500 && !saw_four_cols_cleared; ++seed) {
        Bot clear_all = [](const View& v) -> Action {
            if (v.phase == Phase::opening) return classic(v, "patient");
            const Grid& g = v.me_board();
            int x = (v.phase == Phase::drawn) ? v.drawn : v.top();
            // Priority 1: complete a triple!
            for (int c = 0; c < kBoardSize; c += 3) {
                if (g[c] == kEmptySlot) continue;
                int m = (g[c] == x) + (g[c + 1] == x) + (g[c + 2] == x);
                if (m == 2) {
                    for (int j = 0; j < 3; ++j) {
                        if (g[c + j] != x) {
                            return {v.phase == Phase::pile ? Kind::take : Kind::exchange, c + j};
                        }
                    }
                }
            }
            // Priority 2: form a pair in a column that doesn't already have a pair.
            for (int c = 0; c < kBoardSize; c += 3) {
                if (g[c] == kEmptySlot) continue;
                int m = (g[c] == x) + (g[c + 1] == x) + (g[c + 2] == x);
                bool has_any_pair =
                    (g[c] < kHidden && (g[c] == g[c + 1] || g[c] == g[c + 2])) ||
                    (g[c + 1] < kHidden && g[c + 1] == g[c + 2]);
                if (m == 1 && !has_any_pair) {
                    for (int j = 0; j < 3; ++j) {
                        if (g[c + j] != x && g[c + j] < kHidden) {
                            return {v.phase == Phase::pile ? Kind::take : Kind::exchange, c + j};
                        }
                    }
                    if (count_hidden(g) > 1) {
                        for (int j = 0; j < 3; ++j) {
                            if (g[c + j] == kHidden) {
                                return {v.phase == Phase::pile ? Kind::take : Kind::exchange,
                                        c + j};
                            }
                        }
                    }
                }
            }
            if (v.phase == Phase::pile) return {Kind::draw, -1};
            // Keep at least 1 hidden card alive so we don't close early while clearing all 4 cols.
            for (int k = 0; k < kBoardSize; ++k) {
                if (g[k] == kEmptySlot || g[k] == kHidden) continue;
                int c = k - k % 3;
                int a = g[c + (k % 3 + 1) % 3];
                int b = g[c + (k % 3 + 2) % 3];
                if (g[k] != a && g[k] != b) return {Kind::exchange, k};
            }
            // If all exposed are paired, exchange a non-hidden card if any, else first legal.
            for (int k = 0; k < kBoardSize; ++k) {
                if (g[k] < kHidden) return {Kind::exchange, k};
            }
            return v.actions().front();
        };
        Bot staller = [](const View& v) -> Action {
            if (v.phase == Phase::opening) return classic(v, "patient");
            if (v.phase == Phase::pile) return {Kind::draw, -1};
            // Keep hidden cards alive so seat 0 gets time to clear all 4 columns.
            for (int k = 0; k < kBoardSize; ++k) {
                if (v.me_board()[k] < kHidden) return {Kind::exchange, k};
            }
            return v.actions().front();
        };
        Observers obs;
        obs[0] = [&](const View& v) {
            if (count_live(v.boards[0]) == 0) {
                saw_four_cols_cleared = true;
                if (!v.history.empty() && v.history.back().type == EventType::score) {
                    // Score for a completely cleared board must be 0 (never doubled!).
                    check(v.history.back().points[0] == 0, "all-4-columns-cleared score is 0");
                }
            }
        };
        match(clear_all, staller, mix64(800000ULL + seed), &obs, Limits{256, 20});
    }
    check(saw_four_cols_cleared, "clearing all 4 columns verified");
}

void test_scoring_doubling_and_100pt_end() {
    bool saw_tie_doubled = false;
    bool saw_higher_doubled = false;
    bool saw_nonpos_not_doubled = false;
    int finished_matches = 0;

    for (uint64_t seed = 0; seed < 400; ++seed) {
        std::array<int, 2> running{};
        bool ended = false;
        Observers obs;
        obs[0] = [&](const View& v) {
            if (v.history.empty() || v.history.back().type != EventType::score) return;
            check(!ended, "match stops immediately at >= 100 points");
            const Event& sc = v.history.back();
            int closer = sc.actor;
            std::array<int, 2> raw{};
            for (int s = 0; s < 2; ++s) {
                for (int cell : v.boards[s]) {
                    if (cell != kEmptySlot) raw[s] += cell;
                }
            }
            std::array<int, 2> expected = raw;
            if (raw[closer] > 0 && raw[closer] >= raw[1 - closer]) {
                expected[closer] *= 2;
                if (raw[closer] == raw[1 - closer]) saw_tie_doubled = true;
                else saw_higher_doubled = true;
            } else if (raw[closer] <= 0 && raw[closer] >= raw[1 - closer]) {
                saw_nonpos_not_doubled = true;
            }
            check(sc.points == expected, "closer doubling rule exact");
            running[0] += expected[0];
            running[1] += expected[1];
            check(v.scores == running, "cumulative match scores exact");
            if (std::max(running[0], running[1]) >= 100) ended = true;
        };

        // Mix brisk & patient & negative-seeker to hit ties and <=0 closes quickly.
        Bot a = (seed % 3 == 0) ? baseline("brisk") : baseline("v1-voluntary");
        Bot b = (seed % 3 == 1) ? baseline("patient") : baseline("mirror-counter");
        if (seed >= 250) {
            // Seek low/negative cards to trigger <=0 closer rounds deterministically.
            a = [](const View& v) -> Action {
                if (v.phase == Phase::opening) return classic(v, "patient");
                int x = (v.phase == Phase::drawn) ? v.drawn : v.top();
                if (x <= 0) {
                    for (int k = 0; k < kBoardSize; ++k) {
                        if (v.me_board()[k] != kEmptySlot && v.me_board()[k] != x &&
                            v.me_board()[k] > 0) {
                            return {v.phase == Phase::pile ? Kind::take : Kind::exchange, k};
                        }
                    }
                }
                return classic(v, "v1-voluntary");
            };
        }
        auto out = match(a, b, mix64(900000ULL + seed), &obs);
        if (out.status == Status::finished) {
            ++finished_matches;
            check(std::max(out.scores[0], out.scores[1]) >= 100, "finished match reached >= 100");
            check(out.scores == running, "outcome scores match cumulative scores");
        }
    }

    check(finished_matches > 300, "scoring test finished matches");
    check(saw_tie_doubled, "closer tie-doubling verified");
    check(saw_higher_doubled, "closer higher-score doubling verified");
    check(saw_nonpos_not_doubled, "closer <=0 non-doubling verified");
}

void test_post_recycle_belief_separation() {
    bool saw_pre_recycle = false;
    bool saw_post_recycle = false;
    bool saw_separated_rank = false;

    for (uint64_t seed = 0; seed < 40 && !saw_separated_rank; ++seed) {
        Counts pre_recycle_discards{};
        bool recycled_seen = false;
        int current_round = -1;

        Bot slow_drawer = [&](const View& v) -> Action {
            if (v.round != current_round) {
                current_round = v.round;
                pre_recycle_discards.fill(0);
                recycled_seen = false;
            }
            // Check exact mass conservation on every single decision!
            Counts accounted = full_counts();
            int hidden_on_boards = 0;
            for (int s = 0; s < 2; ++s) {
                for (int cell : v.boards[s]) {
                    if (cell == kHidden) ++hidden_on_boards;
                    else if (cell != kEmptySlot) --accounted[rank_index(cell)];
                }
            }
            for (int d : v.discards) --accounted[rank_index(d)];
            if (v.phase == Phase::drawn) --accounted[rank_index(v.drawn)];

            check(accounted == v.unseen, "unseen equals full_counts minus all public cards");
            check(count_sum(v.unseen) == v.stock_size + hidden_on_boards, "unseen mass conserved");

            if (!v.recycled) {
                saw_pre_recycle = true;
                check(v.hidden_counts == v.stock_counts,
                      "pre-recycle hidden_counts == stock_counts");
                check(v.hidden_counts == v.unseen, "pre-recycle hidden_counts == unseen");
            } else {
                saw_post_recycle = true;
                check(count_sum(v.hidden_counts) == hidden_on_boards,
                      "post-recycle sum(hidden_counts) == hidden_on_boards");
                check(count_sum(v.stock_counts) == v.stock_size,
                      "post-recycle sum(stock_counts) == stock_size");
                for (int i = 0; i < kNumRanks; ++i) {
                    check(v.hidden_counts[i] + v.stock_counts[i] == v.unseen[i],
                          "post-recycle hidden_counts + stock_counts == unseen");
                }
                if (!recycled_seen && v.phase == Phase::pile) {
                    recycled_seen = true;
                    // On the very first decision after recycle, stock_counts MUST equal the exact
                    // multiset of pre-recycle discards (excluding the kept top discard)!
                    check(v.stock_counts == pre_recycle_discards,
                          "post-recycle stock_counts equals exact reshuffled discard pile");
                    // Find a rank that was discarded pre-recycle and has 0 hidden copies on boards:
                    // it MUST appear in stock_counts and NOT in hidden_counts!
                    for (int i = 0; i < kNumRanks; ++i) {
                        if (v.stock_counts[i] > 0 && v.hidden_counts[i] == 0) {
                            saw_separated_rank = true;
                        }
                    }
                }
            }

            if (v.phase == Phase::opening) return classic(v, "patient");
            if (v.phase == Phase::pile) return {Kind::draw, -1};
            // Periodically reveal to stay below max_quiet_turns while exhausting the 125-card stock.
            bool reveal_now = (v.quiet >= 20);
            for (int k = 0; k < kBoardSize; ++k) {
                int cell = v.me_board()[k];
                if (cell != kEmptySlot && (cell == kHidden) == reveal_now) {
                    return reveal_now ? Action{Kind::reject, k} : Action{Kind::exchange, k};
                }
            }
            return v.actions().front();
        };

        Observers obs;
        obs[0] = [&](const View& v) {
            if (!v.recycled && v.discards.size() > 1) {
                pre_recycle_discards.fill(0);
                for (size_t i = 0; i + 1 < v.discards.size(); ++i) {
                    ++pre_recycle_discards[rank_index(v.discards[i])];
                }
            }
        };

        match(slow_drawer, slow_drawer, mix64(1100000ULL + seed), &obs, Limits{96, 20});
    }

    check(saw_pre_recycle, "verified pre-recycle belief invariants");
    check(saw_post_recycle, "verified post-recycle belief invariants");
    check(saw_separated_rank,
          "verified pre-recycle discard appears in stock_counts and NOT in hidden_counts");
}

void test_stalls_and_runner() {
    // 1. stalled_round
    Bot looper = [](const View& v) -> Action {
        if (v.phase == Phase::opening) return classic(v, "patient");
        return {Kind::take, 0};
    };
    auto r1 = match(looper, looper, mix64(123ULL), nullptr, Limits{24, 100});
    check(r1.status == Status::stalled_round, "stalled_round detected");
    check(std::max(r1.scores[0], r1.scores[1]) < 100, "stalled_round has scores < 100");
    check(r1.rounds == 1, "stalled_round happened in round 1");

    // 2. stalled_match
    auto r2 = match(baseline("v1-voluntary"), baseline("patient"), mix64(456ULL), nullptr,
                    Limits{96, 1});
    check(r2.status == Status::stalled_match, "stalled_match detected when max_rounds exceeded");
    check(r2.rounds == 1, "stalled_match reports max_rounds");
    check(std::max(r2.scores[0], r2.scores[1]) < 100, "stalled_match has scores < 100");

    // 3. Paired runner gives 0 credit for stalls.
    auto rr = run(looper, looper, 4, 777ULL, Limits{16, 100});
    check(rr.pairs == 4 && rr.matches == 8, "runner counts pairs and matches");
    check(rr.stalled_rounds == 8 && rr.stalls() == 8, "runner counts stalled_rounds");
    check(rr.wins == 0 && rr.ties == 0 && rr.losses == 0, "stalls get no win/tie/loss");
    check(rr.win_share == 0.0, "stalls get 0 credit in win_share");
    check(std::isnan(rr.completed_share), "completed_share is NaN when all matches stall");
}

void test_legal_matrix() {
    std::array<Grid, 2> boards{};
    boards[0] = {kEmptySlot, kEmptySlot, kEmptySlot, 5, kHidden, 8, kHidden, 2, 10, kHidden, 0, -2};
    boards[1].fill(kHidden);
    Counts hc = full_counts();
    Counts sc = full_counts();
    Counts un = full_counts();
    std::vector<int> discards = {4};
    std::vector<int> empty_discards;
    std::vector<Event> hist;

    auto check_exhaustive = [&](const View& v, int expected_count) {
        auto acts = v.actions();
        std::set<std::pair<int, int>> seen;
        for (Action a : acts) {
            check(v.legal(a), "enumerated action is legal");
            check(seen.emplace(static_cast<int>(a.kind), a.slot).second, "no duplicate actions");
        }
        check(static_cast<int>(acts.size()) == expected_count, "exact legal action count");
        // Test out-of-range slots and empty slots across all kinds.
        for (Kind k : {Kind::reveal, Kind::take, Kind::draw, Kind::exchange, Kind::reject}) {
            check(!v.legal({k, -2}), "slot -2 illegal");
            check(!v.legal({k, 12}), "slot 12 illegal");
            check(!v.legal({k, 0}), "empty slot 0 illegal");
            check(!v.legal({k, 1}), "empty slot 1 illegal");
            check(!v.legal({k, 2}), "empty slot 2 illegal");
        }
    };

    // Phase::opening (3 hidden slots: 4, 6, 9)
    {
        View v{boards, hc, sc, un, empty_discards, hist, {0, 0}, 0, 0, 0, -1, 126, kEmptyCard,
               Phase::opening, false, 0};
        check_exhaustive(v, 3);
        check(v.legal({Kind::reveal, 4}) && v.legal({Kind::reveal, 6}) && v.legal({Kind::reveal, 9}),
              "opening reveal hidden slots legal");
        check(!v.legal({Kind::reveal, 3}), "opening reveal exposed slot illegal");
        check(!v.legal({Kind::draw, -1}), "opening draw illegal");
        check(!v.legal({Kind::take, 3}), "opening take illegal");
        check(!v.legal({Kind::exchange, 3}), "opening exchange illegal");
        check(!v.legal({Kind::reject, 4}), "opening reject illegal");
    }

    // Phase::pile with stock > 0 and non-empty discards (9 live slots + 1 draw = 10)
    {
        View v{boards, hc, sc, un, discards, hist, {0, 0}, 0, 0, 1, -1, 50, kEmptyCard,
               Phase::pile, false, 0};
        check_exhaustive(v, 10);
        check(v.legal({Kind::draw, -1}), "pile draw with stock>0 legal");
        check(!v.legal({Kind::draw, 3}), "pile draw with non--1 slot illegal");
        check(v.legal({Kind::take, 3}) && v.legal({Kind::take, 4}), "pile take live slots legal");
        check(!v.legal({Kind::reveal, 4}), "pile reveal illegal");
        check(!v.legal({Kind::exchange, 3}), "pile exchange illegal");
        check(!v.legal({Kind::reject, 4}), "pile reject illegal");
    }

    // Phase::pile with stock == 0 (draw illegal -> 9 live takes only)
    {
        View v{boards, hc, sc, un, discards, hist, {0, 0}, 0, 0, 1, -1, 0, kEmptyCard,
               Phase::pile, false, 0};
        check_exhaustive(v, 9);
        check(!v.legal({Kind::draw, -1}), "pile draw with stock==0 illegal");
    }

    // Phase::pile with empty discards (take illegal -> 1 draw only)
    {
        View v{boards, hc, sc, un, empty_discards, hist, {0, 0}, 0, 0, 1, -1, 10, kEmptyCard,
               Phase::pile, false, 0};
        check_exhaustive(v, 1);
        check(!v.legal({Kind::take, 3}), "pile take with empty discards illegal");
    }

    // Phase::drawn (9 live exchanges + 3 hidden rejects = 12)
    {
        View v{boards, hc, sc, un, discards, hist, {0, 0}, 0, 0, 1, -1, 49, 6, Phase::drawn, false,
               0};
        check_exhaustive(v, 12);
        check(v.legal({Kind::exchange, 3}) && v.legal({Kind::exchange, 4}),
              "drawn exchange live slots legal");
        check(v.legal({Kind::reject, 4}) && v.legal({Kind::reject, 6}) && v.legal({Kind::reject, 9}),
              "drawn reject hidden slots legal");
        check(!v.legal({Kind::reject, 3}), "drawn reject exposed slot illegal");
        check(!v.legal({Kind::draw, -1}), "drawn draw illegal");
        check(!v.legal({Kind::take, 3}), "drawn take illegal");
        check(!v.legal({Kind::reveal, 4}), "drawn reveal illegal");
    }

    // Phase::observation (0 legal actions)
    {
        View v{boards, hc, sc, un, discards, hist, {0, 0}, 0, 0, 1, -1, 49, kEmptyCard,
               Phase::observation, false, 0};
        check_exhaustive(v, 0);
    }

    // Illegal action thrown by match()
    bool threw = false;
    try {
        match([](const View&) { return Action{Kind::take, 12}; }, baseline("patient"), 1ULL);
    } catch (const std::runtime_error&) {
        threw = true;
    }
    check(threw, "match() throws on illegal action");
}

void test_v1_baseline_bugfixes() {
    // 1. baseline("split") reveals slots 0 and 3 (different columns), unlike patient (0 and 1).
    {
        std::array<Grid, 2> boards{};
        boards[0].fill(kHidden);
        boards[1].fill(kHidden);
        Counts c = full_counts();
        std::vector<int> empty_d;
        std::vector<Event> hist;
        View v0{boards, c, c, c, empty_d, hist, {0, 0}, 0, 0, 0, -1, 126, kEmptyCard,
                Phase::opening, false, 0};
        Action s1 = classic(v0, "split");
        Action p1 = classic(v0, "patient");
        check(s1 == Action{Kind::reveal, 0}, "split first opening slot is 0");
        check(p1 == Action{Kind::reveal, 0}, "patient first opening slot is 0");

        boards[0][0] = 5;
        boards[1][0] = 6;
        View v1{boards, c, c, c, empty_d, hist, {0, 0}, 0, 0, 0, -1, 126, kEmptyCard,
                Phase::opening, false, 0};
        Action s2 = classic(v1, "split");
        Action p2 = classic(v1, "patient");
        check(s2 == Action{Kind::reveal, 3}, "split second opening slot is 3");
        check(p2 == Action{Kind::reveal, 1}, "patient second opening slot is 1");
    }

    // 2. Regression for final-reply (a, a, ?) clear math:
    // Own board has (10, 10, ?) in col 0 (slot 2 is ?) and exposed 7 in slot 3 (col 1: 7, 1, 2).
    // Opponent closed (closer = 1). We drew x = 5 from stock.
    // Replacing 7 with 5 saves +2.0 points AND leaves (10, 10, ?) to flip at final_flip!
    // Buggy v1 gave rejecting 5 onto slot 2 a fake +p_10 * 30 clear bonus (~+4.5), beating +2.0.
    // Fixed v3 knows rejecting onto slot 2 has 0.0 net gain, so it MUST exchange slot 3!
    {
        std::array<Grid, 2> boards{};
        boards[0] = {10, 10, kHidden, 7, 1, 2, 0, 1, 2, 0, 1, 2};
        boards[1] = {1, 2, 3, 1, 2, 3, 1, 2, 3, 1, 2, 3};
        Counts c{};
        c[rank_index(10)] = 6;
        c[rank_index(4)] = 34;  // h_n = 40, p_10 = 0.15, h_mean = 4.9
        std::vector<int> discards = {8};
        std::vector<Event> hist;
        View v{boards, c, c, c, discards, hist, {0, 0}, 0, 0, 15, 1, 39, 5, Phase::drawn, false, 0};
        Action a = classic(v, "patient");
        check(a == Action{Kind::exchange, 3},
              "final-reply (a,a,?) regression: exchanges 7->5 instead of bogus reject on (10,10,?)");
    }

    // 3. Regression for final-reply destroying (a, a, ?):
    // Own board has (10, 10, ?) in col 0 (slot 2 is ?) and (2, 4, ?) in col 1 (slot 5 is ?).
    // Drawn x = 3 on final_reply. Replacing slot 5 saves (h_mean - 3) and preserves (10,10,?).
    // Replacing slot 2 destroys (10,10,?) final-reveal clear chance!
    // Fixed v3 MUST choose slot 5 over slot 2!
    {
        std::array<Grid, 2> boards{};
        boards[0] = {10, 10, kHidden, 2, 4, kHidden, 0, 1, 2, 0, 1, 2};
        boards[1] = {1, 2, 3, 1, 2, 3, 1, 2, 3, 1, 2, 3};
        Counts c{};
        c[rank_index(10)] = 6;
        c[rank_index(5)] = 34;
        std::vector<int> discards = {8};
        std::vector<Event> hist;
        View v{boards, c, c, c, discards, hist, {0, 0}, 0, 0, 15, 1, 38, 3, Phase::drawn, false, 0};
        Action a = classic(v, "patient");
        check(a == Action{Kind::exchange, 5},
              "final-reply (a,a,?) regression: preserves (10,10,?) by placing 3 in slot 5");
    }

    // 4. Regression for final-reply creating (x, x, ?):
    // Own board has (10, ?, ?) in col 0 (slots 0=10, 1=?, 2=?) and low cards elsewhere.
    // With p_10 = 10/40 = 0.25 and h_mean = 5.0, placing drawn x=10 into slot 1 creates (10,10,?),
    // whose expected final_flip clear is 0.25*30 = 7.5, outweighing (10 - 5) = 5.0 -> net gain > +0.7!
    // Buggy v1 saw only (5 - 10) = -5.0 and rejected 10! Fixed v3 MUST exchange into col 0 (slot 1 or 2).
    {
        std::array<Grid, 2> boards{};
        boards[0] = {10, kHidden, kHidden, 0, 1, 2, 0, 1, 2, 0, 1, 2};
        boards[1] = {1, 2, 3, 1, 2, 3, 1, 2, 3, 1, 2, 3};
        Counts c{};
        c[rank_index(10)] = 10;
        c[rank_index(3)] = 20;
        c[rank_index(4)] = 10;  // h_n = 40, sum = 100+60+40 = 200, h_mean = 5.0, p_10 = 0.25
        std::vector<int> discards = {8};
        std::vector<Event> hist;
        View v{boards, c, c, c, discards, hist, {0, 0}, 0, 0, 15, 1, 38, 10, Phase::drawn, false, 0};
        Action a = classic(v, "patient");
        check(a.kind == Kind::exchange && (a.slot == 1 || a.slot == 2),
              "final-reply (x,x,?) regression: creates (10,10,?) for positive final-reveal clear EV");
    }

    // 5. Regression for pair_value() off-by-one counts:
    // Policy "mirror" with opponent holding (11, 11, 2). Drawn x = 11 was the LAST 11 in stock
    // (v.stock_counts[11+2] == 0). Col 0 has (11, 10, 1), col 1 has (2, 12, 1), col 2 has hidden.
    // Replacing 12 with 11 (slot 4) saves +1.0; replacing 10 with 11 (slot 1) loses -1.0 and
    // builds an IMPOSSIBLE pair (0 remaining 11s -> pair_value == 0.0).
    // Buggy v1 incremented counts[11+2] back to 1, giving +2.08 mirror pair bonus and picking slot 1!
    {
        std::array<Grid, 2> boards{};
        boards[0] = {11, 10, 1, 2, 12, 1, kHidden, kHidden, kHidden, 0, 1, 2};
        boards[1] = {11, 11, 2, 1, 2, 3, kHidden, kHidden, kHidden, 0, 1, 2};
        Counts c{};
        c[rank_index(5)] = 40;  // 0 copies of 11 remain!
        std::vector<int> discards = {3};
        std::vector<Event> hist;
        View v{boards, c, c, c, discards, hist, {0, 0}, 0, 0, 10, -1, 34, 11, Phase::drawn, false, 0};
        Action a = classic(v, "mirror");
        check(a == Action{Kind::exchange, 4},
              "pair_value() count regression: does not build impossible 0-remaining pair");
    }

    // 6. Regression for safe_slots() when H < 7 and highest exposed card is paired.
    {
        Grid g = {5, 5, 1, 2, kHidden, kHidden, kHidden, 0, 1, 2, 3, 4};
        Grid opp = {1, 2, 3, kHidden, kHidden, kHidden, 4, 5, 6, 7, 8, 9};
        auto s = detail::safe_slots(g, opp);
        check(s.high == 5 && s.high_slot == -1, "high=5 is paired so high_slot=-1");
        check(s.blind >= 0 && s.safe, "safe_slots() is safe when high < 7 even if high is paired");
    }

    // 6. v1-voluntary escapes loops cleanly with 0 stalls!
    {
        auto rr = run(baseline("v1-voluntary"), baseline("patient"), 80, 2026000ULL);
        check(rr.stalls() == 0, "v1-voluntary vs patient has 0 stalls across 160 matches");
        check(rr.wins + rr.ties + rr.losses == 160, "all 160 v1-voluntary matches completed");
    }

    // 7. All 7 baseline names run cleanly without throwing.
    for (const std::string& name : baseline_names()) {
        auto out = match(baseline(name), baseline("patient"), mix64(424242ULL));
        check(out.status == Status::finished || out.status == Status::stalled_round,
              "baseline executes cleanly: " + name);
    }
}

}  // namespace

int main() {
    test_deck_composition();
    test_rng_determinism();
    test_opening_discard_and_starters();
    test_clears_burial_and_four_columns();
    test_scoring_doubling_and_100pt_end();
    test_post_recycle_belief_separation();
    test_stalls_and_runner();
    test_legal_matrix();
    test_v1_baseline_bugfixes();
    std::cout << "engine_test: all " << g_checks << " checks passed.\n";
    return 0;
}
