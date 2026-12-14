// Deterministic regression tests for all 9 verified V2 policy bug counterexamples
// plus 5,000-state random fuzzing (0 illegal moves, 100% determinism) across all policies.

#include "../engine.hpp"
#include "../policies/registry.hpp"

#include <cassert>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace skyjo;

namespace {

int g_passed = 0;

void check(bool cond, const std::string& msg) {
    if (!cond) {
        std::cerr << "FAIL: " << msg << "\n";
        std::exit(1);
    }
    ++g_passed;
}

// Helper to construct a consistent counts array after subtracting visible board/discard/drawn cards.
Counts remaining_counts(const std::array<Grid, 2>& boards, const std::vector<int>& discards,
                        int drawn = kEmptyCard) {
    skyjo::Counts c = skyjo::full_counts();
    for (int s = 0; s < 2; ++s) {
        for (int x : boards[s]) {
            if (is_rank(x) && c[rank_index(x)] > 0) --c[rank_index(x)];
        }
    }
    for (int x : discards) {
        if (is_rank(x) && c[rank_index(x)] > 0) --c[rank_index(x)];
    }
    if (is_rank(drawn) && c[rank_index(drawn)] > 0) --c[rank_index(drawn)];
    return c;
}

// Bug 1A: Gemini Phase::pile final-reply units & scale mismatch
void test_bug_1a_gemini_final_reply_pile_scale() {
    std::array<Grid, 2> boards;
    boards[0] = {12, 0, 0, kEmptySlot, kEmptySlot, kEmptySlot,
                 kEmptySlot, kEmptySlot, kEmptySlot, 0, 0, kHidden};
    boards[1] = {5, 5, 5, kEmptySlot, kEmptySlot, kEmptySlot,
                 kEmptySlot, kEmptySlot, kEmptySlot, kEmptySlot, kEmptySlot, kEmptySlot};
    // Make opp board sum to 15 without an uncleared triple
    boards[1][0] = 6;
    boards[1][1] = 5;
    boards[1][2] = 4;
    std::vector<int> discards = {11};
    Counts c = remaining_counts(boards, discards);
    std::vector<Event> history;
    View v{boards, c, c, c, discards, history, {90, 90}, 0, 3, 20, 1, 50, kEmptyCard, Phase::pile,
           false, 0};

    Action frozen_g = v2_adapters::gemini_frozen_move(v);
    check(frozen_g.kind == Kind::take && frozen_g.slot == 0,
          "Bug 1A repro: frozen Gemini should take 11 onto 12");

    Action fixed_g = v2_gemini_fixed::move(v);
    check(fixed_g.kind == Kind::draw, "Bug 1A fix: v2_gemini_fixed must draw instead of taking 11");

    Action v3 = v3_meta::move(v);
    check(v3.kind == Kind::draw, "Bug 1A fix: v3_meta must draw instead of taking 11");
}

// Bug 1B: Gemini Phase::drawn final-reply tie-break / guaranteed match win
void test_bug_1b_gemini_final_reply_drawn_guaranteed_win() {
    std::array<Grid, 2> boards;
    boards[0] = {11, 3, 0, kEmptySlot, kEmptySlot, kEmptySlot,
                 kEmptySlot, kEmptySlot, kEmptySlot, 0, 0, kHidden};
    boards[1] = {6, 5, 4, kEmptySlot, kEmptySlot, kEmptySlot,
                 kEmptySlot, kEmptySlot, kEmptySlot, kEmptySlot, kEmptySlot, kEmptySlot};
    std::vector<int> discards = {8};
    Counts c = remaining_counts(boards, discards, 1);
    std::vector<Event> history;
    View v{boards, c, c, c, discards, history, {95, 85}, 0, 3, 20, 1, 50, 1, Phase::drawn, false,
           0};

    Action frozen_g = v2_adapters::gemini_frozen_move(v);
    check(frozen_g.kind == Kind::exchange && frozen_g.slot == 0,
          "Bug 1B repro: frozen Gemini should swap 1 onto 11 (risking 12)");

    Action fixed_g = v2_gemini_fixed::move(v);
    check(fixed_g.kind == Kind::exchange && fixed_g.slot == 11,
          "Bug 1B fix: v2_gemini_fixed must exchange 1 into hidden slot 11 for guaranteed win");

    Action fixed_s = v2_sol_fixed::move(v);
    check(fixed_s.kind == Kind::exchange && fixed_s.slot == 11,
          "Bug 1B fix: v2_sol_fixed must exchange 1 into hidden slot 11 for guaranteed win");

    Action v3 = v3_meta::move(v);
    check(v3.kind == Kind::exchange && v3.slot == 11,
          "Bug 1B fix: v3_meta must exchange 1 into hidden slot 11 for guaranteed win");
}

// Bug 2: Gemini Tactic 2 vault keeper bug (checks third <= 2 instead of old <= 2)
void test_bug_2_gemini_tactic2_vault_keeper() {
    std::array<Grid, 2> boards;
    boards[0] = {3, 2, kHidden, kHidden, kHidden, kHidden,
                 kHidden, kHidden, kHidden, kHidden, kHidden, kHidden};
    boards[1] = {6, 7, kHidden, kHidden, kHidden, kHidden,
                 kHidden, kHidden, kHidden, kHidden, kHidden, kHidden};
    std::vector<int> discards = {8};
    Counts c = remaining_counts(boards, discards, 3);
    std::vector<Event> history;
    View v{boards, c, c, c, discards, history, {0, 0}, 0, 0, 5, -1, 100, 3, Phase::drawn, false, 0};

    Action frozen_g = v2_adapters::gemini_frozen_move(v);
    check(frozen_g.kind == Kind::exchange && frozen_g.slot == 1,
          "Bug 2 repro: frozen Gemini should overwrite vault keeper 2 at slot 1");

    Action fixed_g = v2_gemini_fixed::move(v);
    check(fixed_g.kind == Kind::exchange && fixed_g.slot == 2,
          "Bug 2 fix: v2_gemini_fixed must preserve keeper 2 and place 3 on hidden slot 2");

    Action v3 = v3_meta::move(v);
    check(v3.kind == Kind::exchange && v3.slot == 2,
          "Bug 2 fix: v3_meta must preserve keeper 2 and place 3 on hidden slot 2");
}

// Bug 3: Gemini find_deny_bury_slot() self-clear bug
void test_bug_3_gemini_deny_bury_self_clear() {
    std::array<Grid, 2> boards;
    boards[0] = {10, 10, 3, 2, kHidden, kHidden,
                 kHidden, kHidden, kHidden, kHidden, kHidden, kHidden};
    boards[1] = {10, 10, 12, 5, kHidden, kHidden,
                 kHidden, kHidden, kHidden, kHidden, kHidden, kHidden};
    std::vector<int> discards = {4};
    Counts c = remaining_counts(boards, discards, 10);
    std::vector<Event> history;
    View v{boards, c, c, c, discards, history, {0, 0}, 0, 0, 8, -1, 90, 10, Phase::drawn, false, 0};

    Action frozen_g = v2_adapters::gemini_frozen_move(v);
    check(frozen_g.kind == Kind::exchange && frozen_g.slot == 2,
          "Bug 3 repro: frozen Gemini should self-clear its own 10s at slot 2");

    Action fixed_g = v2_gemini_fixed::move(v);
    check(fixed_g.kind == Kind::exchange && fixed_g.slot != 2,
          "Bug 3 fix: v2_gemini_fixed must bury 10 without self-clearing slot 2");

    Action v3 = v3_meta::move(v);
    check(v3.kind == Kind::exchange && v3.slot != 2,
          "Bug 3 fix: v3_meta must bury 10 without self-clearing slot 2");
}

// Bug 4: Gemini safe-H feed-protection bypass (allow_feed=true fallback when hidden slot exists)
void test_bug_4_gemini_safe_h_feed_bypass() {
    std::array<Grid, 2> boards;
    boards[0] = {10, kHidden, kHidden, kHidden, kHidden, kHidden,
                 kHidden, kHidden, kHidden, kHidden, kHidden, kHidden};
    boards[1] = {10, 10, kHidden, kHidden, kHidden, kHidden,
                 kHidden, kHidden, kHidden, kHidden, kHidden, kHidden};
    std::vector<int> discards = {0};
    Counts c = remaining_counts(boards, discards);
    std::vector<Event> history;
    View v{boards, c, c, c, discards, history, {0, 0}, 0, 0, 4, -1, 100, kEmptyCard, Phase::pile,
           false, 0};

    Action frozen_g = v2_adapters::gemini_frozen_move(v);
    check(frozen_g.kind == Kind::take && frozen_g.slot == 0,
          "Bug 4 repro: frozen Gemini should bypass feed protection and take 0 onto 10");

    Action fixed_g = v2_gemini_fixed::move(v);
    check(fixed_g.kind == Kind::take && fixed_g.slot != 0 && boards[0][fixed_g.slot] == kHidden,
          "Bug 4 fix: v2_gemini_fixed must place 0 onto a hidden slot instead of feeding 10");

    Action v3 = v3_meta::move(v);
    check(v3.kind == Kind::take && v3.slot != 0 && boards[0][v3.slot] == kHidden,
          "Bug 4 fix: v3_meta must place 0 onto a hidden slot instead of feeding 10");
}

// Bug 5: Sol LateRound::stock_merit() 2-point (0, 7) hallucination
void test_bug_5_sol_07_hallucination() {
    std::array<Grid, 2> boards;
    boards[0] = {7, 7, 12, 0, 0, 1, 0, 1, 2, 0, kHidden, kHidden};
    boards[1] = {3, 4, 5, 2, 2, 1, 0, 1, 2, 3, kHidden, kHidden};
    std::vector<int> discards = {-2};
    Counts c = remaining_counts(boards, discards);
    std::vector<Event> history;
    View v{boards, c, c, c, discards, history, {0, 0}, 0, 0, 18, -1, 60, kEmptyCard, Phase::pile,
           false, 0};

    Action frozen_s = v2_adapters::sol_frozen_move(v);
    check(frozen_s.kind == Kind::draw,
          "Bug 5 repro: frozen Sol should refuse visible -2 due to 2/3-weighted 7 clear");

    Action fixed_s = v2_sol_fixed::move(v);
    check(fixed_s.kind == Kind::take,
          "Bug 5 fix: v2_sol_fixed must take visible -2");

    Action fixed_g = v2_gemini_fixed::move(v);
    check(fixed_g.kind == Kind::take, "Bug 5 fix: v2_gemini_fixed must take visible -2");

    Action v3 = v3_meta::move(v);
    check(v3.kind == Kind::take, "Bug 5 fix: v3_meta must take visible -2");
}

// Bug 6: Sol early_move() unconditional +30 clear priority forces negative-triple clear
void test_bug_6_sol_negative_triple_clear() {
    std::array<Grid, 2> boards;
    boards[0] = {-2, -2, 10, 12, kHidden, kHidden,
                 kHidden, kHidden, kHidden, kHidden, kHidden, kHidden};
    boards[1] = {5, 6, kHidden, kHidden, kHidden, kHidden,
                 kHidden, kHidden, kHidden, kHidden, kHidden, kHidden};
    std::vector<int> discards = {7};
    Counts c = remaining_counts(boards, discards, -2);
    std::vector<Event> history;
    View v{boards, c, c, c, discards, history, {0, 0}, 0, 0, 6, -1, 100, -2, Phase::drawn, false,
           0};

    Action frozen_s = v2_adapters::sol_frozen_move(v);
    check(frozen_s.kind == Kind::exchange && frozen_s.slot == 2,
          "Bug 6 repro: frozen Sol should clear [-2,-2,10] instead of replacing 12");

    Action fixed_s = v2_sol_fixed::move(v);
    check(fixed_s.kind == Kind::exchange && fixed_s.slot == 3,
          "Bug 6 fix: v2_sol_fixed must replace 12 (+14) instead of clearing [-2,-2,10] (+6)");

    Action fixed_g = v2_gemini_fixed::move(v);
    check(fixed_g.kind == Kind::exchange && fixed_g.slot == 3,
          "Bug 6 fix: v2_gemini_fixed must replace 12 with -2");

    Action v3 = v3_meta::move(v);
    check(v3.kind == Kind::exchange && v3.slot == 3,
          "Bug 6 fix: v3_meta must replace 12 with -2");
}

// Bug 7: Sol safe-H feed bypass (checks board[high] >= 4 instead of high_merit >= 4)
void test_bug_7_sol_safe_h_feed_bypass() {
    std::array<Grid, 2> boards;
    boards[0] = {10, kHidden, kHidden, kHidden, kHidden, kHidden,
                 kHidden, kHidden, kHidden, kHidden, kHidden, kHidden};
    boards[1] = {10, 10, kHidden, kHidden, kHidden, kHidden,
                 kHidden, kHidden, kHidden, kHidden, kHidden, kHidden};
    std::vector<int> discards = {0};
    Counts c = remaining_counts(boards, discards);
    std::vector<Event> history;
    View v{boards, c, c, c, discards, history, {0, 0}, 0, 0, 4, -1, 100, kEmptyCard, Phase::pile,
           false, 0};

    Action frozen_s = v2_adapters::sol_frozen_move(v);
    check(frozen_s.kind == Kind::take && frozen_s.slot == 0,
          "Bug 7 repro: frozen Sol should replace 10 and feed opponent's [10,10,?]");

    Action fixed_s = v2_sol_fixed::move(v);
    check(fixed_s.kind == Kind::take && fixed_s.slot != 0 && boards[0][fixed_s.slot] == kHidden,
          "Bug 7 fix: v2_sol_fixed must place 0 on a hidden slot instead of feeding 10");
}

// Bug 8: Sol double-to-100 missed guaranteed match win
void test_bug_8_sol_double_to_100_missed_win() {
    std::array<Grid, 2> boards;
    boards[0] = {10, 0, 0, kEmptySlot, kEmptySlot, kEmptySlot,
                 kEmptySlot, kEmptySlot, kEmptySlot, 0, 0, kHidden};
    boards[1] = {6, 5, 4, kEmptySlot, kEmptySlot, kEmptySlot,
                 kEmptySlot, kEmptySlot, kEmptySlot, kEmptySlot, kEmptySlot, kEmptySlot};
    std::vector<int> discards = {5};
    Counts c = remaining_counts(boards, discards);
    std::vector<Event> history;
    View v{boards, c, c, c, discards, history, {80, 75}, 0, 3, 20, 1, 50, kEmptyCard, Phase::pile,
           false, 0};

    Action frozen_s = v2_adapters::sol_frozen_move(v);
    check(frozen_s.kind == Kind::draw,
          "Bug 8 repro: frozen Sol should miss double-to-100 win (75+15<100) and draw");

    Action fixed_s = v2_sol_fixed::move(v);
    check(fixed_s.kind == Kind::take && fixed_s.slot == 11,
          "Bug 8 fix: v2_sol_fixed must take 5 into slot 11 for guaranteed 95 vs 105 win");

    Action fixed_g = v2_gemini_fixed::move(v);
    check(fixed_g.kind == Kind::take && fixed_g.slot == 11,
          "Bug 8 fix: v2_gemini_fixed must take 5 into slot 11 for guaranteed 95 vs 105 win");

    Action v3 = v3_meta::move(v);
    check(v3.kind == Kind::take && v3.slot == 11,
          "Bug 8 fix: v3_meta must take 5 into slot 11 for guaranteed 95 vs 105 win");
}

// Verify v.stock_size == 0 safety across all policies
void test_empty_stock_safety() {
    std::array<Grid, 2> boards;
    boards[0] = {8, 7, kHidden, 4, kHidden, kHidden, 1, 2, kHidden, 0, kHidden, kHidden};
    boards[1] = {5, 6, kHidden, 3, kHidden, kHidden, 9, kHidden, kHidden, 2, kHidden, kHidden};
    std::vector<int> discards = {11};
    Counts hc = remaining_counts(boards, discards);
    Counts sc{};  // empty stock!
    std::vector<Event> history;
    View v{boards, hc, sc, hc, discards, history, {20, 25}, 0, 1, 40, -1, 0, kEmptyCard,
           Phase::pile, true, 0};

    for (const std::string& name :
         {"v2-gemini-frozen", "v2-sol-frozen", "v2-gemini-fixed", "v2-sol-fixed", "v3-meta",
          "v4-human", "v4-meta"}) {
        Bot b = make_policy(name);
        Action a = b(v);
        check(v.legal(a), "empty stock legality failed for " + name);
        check(a.kind == Kind::take, "empty stock must take discard for " + name);
    }
}

// Fuzz test 5,000 random valid states for legality and determinism.
void test_fuzz_5000_states() {
    const std::vector<std::string> names = {
        "v2-gemini-frozen", "v2-sol-frozen", "v2-gemini-fixed", "v2-sol-fixed", "v3-meta",
        "v4-human", "v4-meta"};
    std::vector<Bot> bots;
    for (const auto& n : names) bots.push_back(make_policy(n));

    SplitMix64 rng(0x5A17C0DE2026ULL);
    int states_tested = 0;

    for (int t = 0; t < 5000; ++t) {
        // Construct a valid random deck partition into boards, discards, stock, drawn
        skyjo::Counts full = skyjo::full_counts();
        std::vector<int> deck;
        deck.reserve(kDeckSize);
        for (int i = 0; i < kNumRanks; ++i) {
            for (int j = 0; j < full[i]; ++j) deck.push_back(i - 2);
        }
        rng.shuffle(deck);
        size_t pos = 0;
        auto draw_deck = [&]() { return deck[pos++]; };

        int phase_pick = static_cast<int>(rng.uniform(10));
        Phase phase = (phase_pick == 0) ? Phase::opening
                                        : ((phase_pick <= 5) ? Phase::pile : Phase::drawn);

        std::array<Grid, 2> boards{};
        boards[0].fill(kHidden);
        boards[1].fill(kHidden);
        skyjo::Counts h_counts = skyjo::full_counts();
        std::vector<int> discards;

        int me = static_cast<int>(rng.uniform(2));
        int closer = -1;
        int drawn = kEmptyCard;
        bool recycled = (phase != Phase::opening && rng.uniform(4) == 0);
        int quiet = (phase == Phase::opening) ? 0 : static_cast<int>(rng.uniform(70));

        if (phase == Phase::opening) {
            int rev_me = static_cast<int>(rng.uniform(2));
            int rev_opp = static_cast<int>(rng.uniform(2));
            for (int k = 0; k < rev_me; ++k) {
                int c = draw_deck();
                boards[me][k] = c;
                --h_counts[rank_index(c)];
            }
            for (int k = 0; k < rev_opp; ++k) {
                int c = draw_deck();
                boards[1 - me][k] = c;
                --h_counts[rank_index(c)];
            }
        } else {
            bool is_reply = (rng.uniform(5) == 0);
            if (is_reply) closer = 1 - me;

            for (int s = 0; s < 2; ++s) {
                // Optionally clear 0..2 columns
                int cleared_cols = static_cast<int>(rng.uniform(3));
                for (int col = 0; col < cleared_cols; ++col) {
                    int r = static_cast<int>(rng.uniform(kNumRanks)) - 2;
                    if (h_counts[rank_index(r)] >= 3) {
                        h_counts[rank_index(r)] -= 3;
                        for (int j = 0; j < 3; ++j) {
                            boards[s][col * 3 + j] = kEmptySlot;
                            discards.push_back(r);
                        }
                    }
                }
                int target_hidden = (s == closer) ? 0 : (1 + static_cast<int>(rng.uniform(10)));
                std::vector<int> live;
                for (int k = 0; k < kBoardSize; ++k) {
                    if (boards[s][k] != kEmptySlot) live.push_back(k);
                }
                rng.shuffle(live);
                int to_reveal = std::max(0, static_cast<int>(live.size()) - target_hidden);
                for (int idx = 0; idx < to_reveal; ++idx) {
                    // Find an available card in h_counts
                    int c = draw_deck();
                    while (h_counts[rank_index(c)] <= 0 && pos < deck.size()) c = draw_deck();
                    if (h_counts[rank_index(c)] > 0) {
                        boards[s][live[idx]] = c;
                        --h_counts[rank_index(c)];
                    }
                }
                // Fix any accidental exposed triple
                for (int col = 0; col < kBoardSize; col += 3) {
                    if (boards[s][col] < kHidden && boards[s][col] == boards[s][col + 1] &&
                        boards[s][col] == boards[s][col + 2]) {
                        int old = boards[s][col];
                        boards[s][col] = kHidden;
                        ++h_counts[rank_index(old)];
                    }
                }
                // Ensure closer has 0 hidden and non-closer has >= 1 hidden
                if (s == closer) {
                    for (int k = 0; k < kBoardSize; ++k) {
                        if (boards[s][k] == kHidden) {
                            int chosen = 0;
                            for (int i = 0; i < kNumRanks; ++i) {
                                if (h_counts[i] > 0) {
                                    chosen = i - 2;
                                    break;
                                }
                            }
                            boards[s][k] = chosen;
                            --h_counts[rank_index(chosen)];
                        }
                    }
                } else if (count_hidden(boards[s]) == 0) {
                    for (int k = 0; k < kBoardSize; ++k) {
                        if (boards[s][k] != kEmptySlot) {
                            ++h_counts[rank_index(boards[s][k])];
                            boards[s][k] = kHidden;
                            break;
                        }
                    }
                }
            }
            // Add top discard
            int top_c = 0;
            for (int i = 0; i < kNumRanks; ++i) {
                int idx = (i + t) % kNumRanks;
                if (h_counts[idx] > 0) {
                    top_c = idx - 2;
                    --h_counts[idx];
                    break;
                }
            }
            discards.push_back(top_c);

            if (phase == Phase::drawn) {
                for (int i = 0; i < kNumRanks; ++i) {
                    int idx = (i + t * 3 + 5) % kNumRanks;
                    if (h_counts[idx] > 0) {
                        drawn = idx - 2;
                        --h_counts[idx];
                        break;
                    }
                }
            }
        }

        int total_rem = count_sum(h_counts);
        int hidden_board_total = count_hidden(boards[0]) + count_hidden(boards[1]);
        int stock_size = std::max(0, total_rem - hidden_board_total);
        if (phase == Phase::pile && rng.uniform(25) == 0) stock_size = 0;

        Counts s_counts = h_counts;
        Counts unseen = h_counts;
        if (recycled && stock_size > 0) {
            // Split unseen cleanly into hidden_counts (exact hidden_board_total) + stock_counts
            Counts hc_only{};
            Counts sc_only{};
            int need_h = hidden_board_total;
            for (int i = 0; i < kNumRanks; ++i) {
                int c = h_counts[i];
                int take_h = std::min(c, need_h);
                hc_only[i] = take_h;
                sc_only[i] = c - take_h;
                need_h -= take_h;
            }
            h_counts = hc_only;
            s_counts = sc_only;
            stock_size = count_sum(s_counts);
            for (int i = 0; i < kNumRanks; ++i) unseen[i] = h_counts[i] + s_counts[i];
        }

        std::array<int, 2> scores = {static_cast<int>(rng.uniform(100)),
                                     static_cast<int>(rng.uniform(100))};
        std::vector<Event> history;
        View v{boards, h_counts, s_counts, unseen, discards, history, scores, me,
               static_cast<int>(rng.uniform(6)), static_cast<int>(rng.uniform(60)), closer,
               stock_size, drawn, phase, recycled, quiet};

        for (size_t bi = 0; bi < bots.size(); ++bi) {
            Action a1 = bots[bi](v);
            Action a2 = bots[bi](v);
            check(v.legal(a1), "fuzz illegal action for " + names[bi] + " at t=" + std::to_string(t));
            check(a1 == a2, "fuzz nondeterministic action for " + names[bi] + " at t=" + std::to_string(t));
        }
        ++states_tested;
    }
    check(states_tested == 5000, "fuzz must test 5000 states");
}

}  // namespace

// GPT-3 regression: v3_meta HiddenPairDist full [-48..+24] support vs direct enumeration
void test_gpt3_hidden_pair_dist_full_support() {
    Grid g = {12, 12, kHidden, 12, 12, kHidden, 10, 9, 0,
              kEmptySlot, kEmptySlot, kEmptySlot};  // exposed sum = 67
    Counts h_counts{};
    h_counts[rank_index(12)] = 2;  // both hidden cards known to be 12 -> both clear (-48 delta!)
    v3_meta::HiddenPairDist dist;
    dist.build(g, h_counts);
    check(dist.valid, "GPT-3: HiddenPairDist must be valid");
    double cached = dist.eval_with_exposed_sum(67, 21, 60, 70, v3_meta::kDefaultParams);
    double direct = v3_meta::final_reply_eval(g, 21, 60, 70, h_counts, v3_meta::kDefaultParams);
    check(std::abs(cached - direct) < 1e-9,
          "GPT-3: cached HiddenPairDist must match direct enumeration exactly (got " +
              std::to_string(cached) + " vs " + std::to_string(direct) + ")");
    check(cached > 1000.0, "GPT-3: guaranteed 79 vs 112 match win must score > 1000");
}

// GPT-4 regression: v2_gemini_fixed 2-hidden natural-clear certain match win
void test_gpt4_gemini_fixed_2hidden_natural_clear_win() {
    std::array<Grid, 2> boards;
    boards[0] = {kHidden, 3, 8, kHidden, 10, 2, 1, 12, 2, 1, 4, 7};
    boards[1] = {12, 11, 10, 9, 0, 0, kEmptySlot, kEmptySlot, kEmptySlot,
                 kEmptySlot, kEmptySlot, kEmptySlot};  // closer scored 42 (no exposed triples)
    std::vector<int> discards = {5};
    Counts hc{};
    hc[rank_index(2)] = 2;  // both hidden cards known to be 2s post-recycle
    Counts sc{};
    sc[rank_index(7)] = 10;
    Counts unseen{};
    for (int i = 0; i < kNumRanks; ++i) unseen[i] = hc[i] + sc[i];
    std::vector<Event> history;
    View v{boards, hc, sc, unseen, discards, history, {90, 60}, 0, 3, 40, 1, 10, 2, Phase::drawn,
           true, 0};

    Action g_act = v2_gemini_fixed::move(v);
    check(g_act.kind == Kind::exchange && g_act.slot == 4,
          "GPT-4: v2_gemini_fixed must replace 10 (slot 4) for guaranteed 130-144 win");

    Action v3_act = v3_meta::move(v);
    check(v3_act.kind == Kind::exchange && v3_act.slot == 4,
          "GPT-4: v3_meta must replace 10 (slot 4) for guaranteed 130-144 win");
}

// GPT-5 regression: v2_sol_fixed ordinary take must avoid forcing a negative clear
void test_gpt5_sol_fixed_ordinary_take_no_neg_clear() {
    std::array<Grid, 2> boards;
    boards[0] = {-2, -2, kHidden, -1, -1, kHidden, -1, -1, kHidden,
                 kEmptySlot, kEmptySlot, kEmptySlot};
    boards[1] = {5, 6, 7, kHidden, kHidden, kHidden, kHidden, kHidden, kHidden,
                 kHidden, kHidden, kHidden};
    std::vector<int> discards = {-2};
    Counts c = remaining_counts(boards, discards);
    std::vector<Event> history;
    View v{boards, c, c, c, discards, history, {0, 0}, 0, 0, 10, -1, 80, kEmptyCard, Phase::pile,
           false, 0};

    Action s_act = v2_sol_fixed::move(v);
    check(s_act.kind == Kind::take && s_act.slot != 2 && boards[0][s_act.slot] == kHidden,
          "GPT-5: v2_sol_fixed must place -2 into non-clearing hidden slot (not slot 2)");
}

// GPT-6 regression: v3_meta closing reply helper must not predict impossible -12 on [12,12,?]
void test_gpt6_meta_closing_opp_reply_gain() {
    Grid opp = {12, 12, kHidden, kEmptySlot, kEmptySlot, kEmptySlot,
                kEmptySlot, kEmptySlot, kEmptySlot, kEmptySlot, kEmptySlot, kEmptySlot};
    Counts hc{};
    hc[rank_index(12)] = 1;  // opponent's hidden card is known to be 12 -> baseline EV = 0
    double g0 = v3_meta::opp_reply_card_gain(opp, 0, hc, 1, 12.0);
    check(std::abs(g0) < 1e-9,
          "GPT-6: taking 0 into [12,12,?] with known hidden 12 cannot improve on 0 (got " +
              std::to_string(g0) + ")");

    // GPT-10 regression: v3_meta h==1 hard anti-stall guard forces closure at quiet >= 56
    // even when exposed board score is huge (avoiding stall at quiet=95).
    std::array<Grid, 2> boards;
    boards[0] = {12, 11, 10, 12, 11, 10, 12, 11, 10, 12, 11, kHidden};
    boards[1] = {0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, kHidden};
    std::vector<int> discards = {1};
    Counts c = remaining_counts(boards, discards, 1);
    std::vector<Event> history;
    View v_quiet95{boards, c, c, c, discards, history, {0, 0}, 0, 0, 96, -1, 50, 1, Phase::drawn,
                   false, 95};
    Action a95 = v3_meta::move(v_quiet95);
    check(a95.slot == 11 && (a95.kind == Kind::exchange || a95.kind == Kind::reject),
          "GPT-10: v3_meta must close h==1 at quiet=95 instead of exposed swap");
}

// GPT-R2-1 regression: Option B/C closing must condition opp draw reply gain on outgoing rank
void test_gpt_r2_1_closing_conditioned_opp_draw_gain() {
    Grid opp = {12, 12, kHidden, kEmptySlot, kEmptySlot, kEmptySlot,
                kEmptySlot, kEmptySlot, kEmptySlot, kEmptySlot, kEmptySlot, kEmptySlot};
    // Pre-recycle unseen pool {0, 12, 12}:
    // - Draw 0 (1/3): remaining hidden = {12, 12} -> before_ev = 0 -> gain = 0
    // - Draw 12 (2/3): remaining hidden = {0, 12} -> before_ev = 12, clear to 0 -> gain = 12
    // Pre-exchange expected opp draw gain = (2/3) * 12 = 8.0
    Counts pre_h{};
    pre_h[rank_index(0)] = 1;
    pre_h[rank_index(12)] = 2;
    double dg_pre = v3_meta::compute_opp_draw_reply_gain(opp, pre_h, 3, pre_h, false);
    check(std::abs(dg_pre - 8.0) < 1e-9,
          "GPT-R2-1: pre-exchange opp draw reply gain on [12,12,?] with {0,12,12} must be 8.0 (got " +
              std::to_string(dg_pre) + ")");

    // After observing outgoing 0 from our hidden slot, remaining pre-recycle pool is {12, 12}:
    // Opponent draws 12 (prob 1), leaving hidden {12} -> before_ev = 0 -> gain = 0.0!
    Counts rem_h = pre_h;
    --rem_h[rank_index(0)];
    double dg_after = v3_meta::compute_opp_draw_reply_gain(opp, rem_h, 2, rem_h, false);
    check(std::abs(dg_after) < 1e-9,
          "GPT-R2-1: conditioned opp draw reply gain after observing outgoing 0 must drop to 0.0 (got " +
              std::to_string(dg_after) + ")");

    // Post-recycle check: if opponent's hidden card is known {12} and stock is {0, 12}, gain is 0.0.
    Counts post_h{};
    post_h[rank_index(12)] = 1;
    Counts post_s{};
    post_s[rank_index(0)] = 1;
    post_s[rank_index(12)] = 1;
    double dg_post = v3_meta::compute_opp_draw_reply_gain(opp, post_s, 2, post_h, true);
    check(std::abs(dg_post) < 1e-9,
          "GPT-R2-1: post-recycle opp draw reply gain with known hidden 12 must be 0.0 (got " +
              std::to_string(dg_post) + ")");

    // GPT-R3-1 end-to-end decision regressions: independently fail if EITHER Option B or Option C
    // in decide_closing_h1() reverts to stale unconditioned opp_dg.
    Grid opp_e2e = {12, 12, kHidden, 5, 5, 4, kEmptySlot, kEmptySlot, kEmptySlot,
                    kEmptySlot, kEmptySlot, kEmptySlot};
    Counts hc_e2e{};
    hc_e2e[rank_index(11)] = 1;
    hc_e2e[rank_index(12)] = 2;
    std::vector<int> discards = {7};
    std::vector<Event> hist;

    // Option B (closing hidden exchange): conditioned rem_opp_dg drops from 11.67 to 0 on outgoing
    // 11, making closing into slot 11 beat swapping 3 onto exposed 7 (slot 0).
    {
        std::array<Grid, 2> boards;
        boards[0] = {7, 0, 0, kEmptySlot, kEmptySlot, kEmptySlot, kEmptySlot, kEmptySlot,
                     kEmptySlot, 0, 0, kHidden};
        boards[1] = opp_e2e;
        View vb{boards, hc_e2e, hc_e2e, hc_e2e, discards, hist, {0, 0}, 0, 0, 20, -1, 3, 3,
                Phase::drawn, false, 0};
        Action ab = v3_meta::move(vb);
        check(ab.kind == Kind::exchange && ab.slot == 11,
              "GPT-R3-1 Option B: conditioned closing exchange must close on slot 11 (not delay)");
    }

    // Option C (reject + blind flip): conditioned rem_opp_dg drops from 11.67 to 0 when slot 11
    // flips 11, making reject+flip (slot 11) beat exchanging drawn 12 onto exposed 2 (slot 1).
    {
        std::array<Grid, 2> boards;
        boards[0] = {0, 2, 0, kEmptySlot, kEmptySlot, kEmptySlot, kEmptySlot, kEmptySlot,
                     kEmptySlot, 0, 0, kHidden};
        boards[1] = opp_e2e;
        View vc{boards, hc_e2e, hc_e2e, hc_e2e, discards, hist, {0, 0}, 0, 0, 20, -1, 3, 12,
                Phase::drawn, false, 0};
        Action ac = v3_meta::move(vc);
        check(ac.kind == Kind::reject && ac.slot == 11,
              "GPT-R3-1 Option C: conditioned blind flip must reject+flip slot 11 (not swap 12)");
    }
}

// GPT-1 regression: policies throw cleanly instead of OOB/UB on malformed 0-hidden opening view
void test_gpt1_invalid_opening_no_crash() {
    std::array<Grid, 2> boards;
    boards[0].fill(5);
    boards[1].fill(5);
    std::vector<int> discards = {3};
    Counts c = skyjo::full_counts();
    std::vector<Event> history;
    View v{boards, c, c, c, discards, history, {0, 0}, 0, 0, 0, -1, 100, kEmptyCard, Phase::opening,
           false, 0};
    for (const std::string& name :
         {"v2-gemini-frozen", "v2-sol-frozen", "v2-gemini-fixed", "v2-sol-fixed", "v3-meta",
          "v4-human", "v4-meta"}) {
        bool threw = false;
        try {
            (void)make_policy(name)(v);
        } catch (const std::exception&) {
            threw = true;
        }
        check(threw, "GPT-1: " + name + " must throw cleanly when view has no legal actions");
    }
}

int main() {
    test_bug_1a_gemini_final_reply_pile_scale();
    test_bug_1b_gemini_final_reply_drawn_guaranteed_win();
    test_bug_2_gemini_tactic2_vault_keeper();
    test_bug_3_gemini_deny_bury_self_clear();
    test_bug_4_gemini_safe_h_feed_bypass();
    test_bug_5_sol_07_hallucination();
    test_bug_6_sol_negative_triple_clear();
    test_bug_7_sol_safe_h_feed_bypass();
    test_bug_8_sol_double_to_100_missed_win();
    test_gpt1_invalid_opening_no_crash();
    test_gpt3_hidden_pair_dist_full_support();
    test_gpt4_gemini_fixed_2hidden_natural_clear_win();
    test_gpt5_sol_fixed_ordinary_take_no_neg_clear();
    test_gpt6_meta_closing_opp_reply_gain();
    test_gpt_r2_1_closing_conditioned_opp_draw_gain();
    test_empty_stock_safety();
    test_fuzz_5000_states();

    std::cout << "policy_test PASSED (" << g_passed << " checks, 9/9 audit + 6/6 GPT regressions, "
              << "5000 fuzz states x 7 policies = 35000 legal/deterministic decisions)\n";
    return 0;
}
