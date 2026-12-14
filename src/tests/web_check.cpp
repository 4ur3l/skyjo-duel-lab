// Deterministic verification suite for the C-ABI / WASM web bridge.
// Default mode: runs full native C-ABI checks (opening/pile/drawn parity, quiet=24/56,
//               100-pt match-end final replies, and malformed-input rejection).
// --emit-jsonl: streams JSONL public-state fixtures for scripts/check_web.mjs.

#include "../cli/web.cpp"

#include <algorithm>
#include <array>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

int g_checks = 0;

void check(bool cond, const std::string& label) {
    ++g_checks;
    if (!cond) {
        throw std::runtime_error("web_check FAILED: " + label);
    }
}

int encode_action(skyjo::Action a) { return static_cast<int>(a.kind) * 16 + a.slot + 1; }

struct ActivePolicy {
    int id;
    const char* name;
};

std::vector<ActivePolicy> active_policies() {
    std::vector<ActivePolicy> list;
    list.push_back({0, "v1"});
#if SKYJO_WEB_HAS_REGISTRY
    list.push_back({1, "v2-gemini-fixed"});
    list.push_back({2, "v2-sol-fixed"});
    list.push_back({3, "v3-meta"});
    list.push_back({4, "v2-gemini-frozen"});
    list.push_back({5, "v2-sol-frozen"});
    list.push_back({8, "v4-human"});
    list.push_back({9, "v4-meta"});
    list.push_back({10, "v5-human"});
    list.push_back({11, "v5-meta"});
#endif
    list.push_back({6, "v1-voluntary"});
    list.push_back({7, "patient"});
    return list;
}

skyjo::Bot resolve_policy(const char* name) {
#if SKYJO_WEB_HAS_REGISTRY
    return skyjo::make_policy(name);
#else
    return skyjo::baseline(name);
#endif
}

template <class Range>
void write_json_ints(std::ostream& os, const Range& range) {
    os << "[";
    bool first = true;
    for (int x : range) {
        if (!first) os << ",";
        first = false;
        os << x;
    }
    os << "]";
}

void load_view_into_bridge(const skyjo::View& v, bool include_history) {
    int* bp = boards_ptr();
    std::copy_n(v.me_board().begin(), 12, bp);
    std::copy_n(v.opp_board().begin(), 12, bp + 12);

    int* cp = counts_ptr();
    std::copy_n(v.hidden_counts.begin(), skyjo::kNumRanks, cp);
    if (v.recycled) {
        set_recycled(1);
        std::copy_n(v.stock_counts.begin(), skyjo::kNumRanks, stock_counts_ptr());
    } else {
        set_recycled(0);
    }

    int* dp = discards_ptr();
    std::copy(v.discards.begin(), v.discards.end(), dp);

    if (include_history) {
        int* ep = events_ptr(static_cast<int>(v.history.size()));
        check(ep != nullptr, "events_ptr succeeded");
        for (size_t i = 0; i < v.history.size(); ++i) {
            const auto& e = v.history[i];
            int* row = ep + i * 9;
            row[0] = static_cast<int>(e.type);
            row[1] = e.round;
            row[2] = e.actor;
            row[3] = e.slot;
            row[4] = e.rank;
            row[5] = e.old;
            row[6] = static_cast<int>(e.kind);
            row[7] = e.points[0];
            row[8] = e.points[1];
        }
    } else {
        events_ptr(0);
    }
}

void verify_state(const skyjo::View& v, bool emit_jsonl, const std::vector<ActivePolicy>& pols) {
    std::vector<int> expected;
    std::vector<int> manual;
    const std::vector<skyjo::Event> empty;
    // A manual board has no observed play style or known last-round starter.
    // The bridge clamps a missing turn number to the supplied quiet count + 1.
    skyjo::View manual_view{v.boards, v.hidden_counts, v.stock_counts, v.unseen, v.discards, empty,
                            v.scores, v.me, v.round, v.phase == skyjo::Phase::opening ? 0 : v.quiet + 1,
                            v.closer, v.stock_size, v.drawn, v.phase, v.recycled, v.quiet};
    expected.reserve(pols.size());

    for (const auto& p : pols) {
        skyjo::Bot bot = resolve_policy(p.name);
        skyjo::Action ref = bot(v);
        check(v.legal(ref), std::string("native policy legal: ") + p.name);
        int exp_code = encode_action(ref);
        expected.push_back(exp_code);

        // 1. With full history (quiet_hint = -1)
        load_view_into_bridge(v, true);
        int got_hist = web_move(p.id, static_cast<int>(v.phase), v.scores[0], v.scores[1], v.round,
                                v.turn, v.closer, v.stock_size, v.drawn,
                                static_cast<int>(v.discards.size()), -1);
        check(got_hist == exp_code,
              std::string("bridge(history) matches native for ") + p.name +
                  " (got=" + std::to_string(got_hist) + ", exp=" + std::to_string(exp_code) + ")");

        // 2. Manual form mode (empty history + explicit quiet_hint, intentionally passing turn=0 to
        //    verify turn = max(turn, quiet + 1) clamping!)
        load_view_into_bridge(v, false);
        int got_manual = web_move(p.id, static_cast<int>(v.phase), v.scores[0], v.scores[1],
                                  v.round, 0, v.closer, v.stock_size, v.drawn,
                                  static_cast<int>(v.discards.size()), v.quiet);
        int manual_code = p.id >= 8 ? encode_action(bot(manual_view)) : exp_code;
        manual.push_back(manual_code);
        check(got_manual == manual_code,
              std::string("bridge(manual quiet_hint) matches native for ") + p.name +
                  " (got=" + std::to_string(got_manual) + ", exp=" + std::to_string(manual_code) +
                  ")");
    }

    if (emit_jsonl) {
        std::cout << "{\"phase\":" << static_cast<int>(v.phase) << ",\"round\":" << v.round
                  << ",\"turn\":" << v.turn << ",\"closer\":" << v.closer
                  << ",\"stock_size\":" << v.stock_size << ",\"drawn\":" << v.drawn
                  << ",\"quiet\":" << v.quiet << ",\"recycled\":" << (v.recycled ? 1 : 0)
                  << ",\"scores\":";
        write_json_ints(std::cout, v.scores);
        std::cout << ",\"own\":";
        write_json_ints(std::cout, v.me_board());
        std::cout << ",\"opp\":";
        write_json_ints(std::cout, v.opp_board());
        std::cout << ",\"hidden_counts\":";
        write_json_ints(std::cout, v.hidden_counts);
        std::cout << ",\"stock_counts\":";
        write_json_ints(std::cout, v.stock_counts);
        std::cout << ",\"pile\":";
        write_json_ints(std::cout, v.discards);
        std::cout << ",\"history\":[";
        bool first = true;
        for (const auto& e : v.history) {
            if (!first) std::cout << ",";
            first = false;
            write_json_ints(
                std::cout,
                std::array<int, 9>{static_cast<int>(e.type), e.round, e.actor, e.slot, e.rank,
                                   e.old, static_cast<int>(e.kind), e.points[0], e.points[1]});
        }
        std::cout << "],\"player_ids\":";
        std::vector<int> ids;
        for (const auto& p : pols) ids.push_back(p.id);
        write_json_ints(std::cout, ids);
        std::cout << ",\"expected\":";
        write_json_ints(std::cout, expected);
        std::cout << ",\"manual\":";
        write_json_ints(std::cout, manual);
        std::cout << "}\n";
    }
}

skyjo::Counts remaining_deck_counts(const std::array<skyjo::Grid, 2>& boards,
                                    const std::vector<int>& discards,
                                    int drawn = skyjo::kEmptyCard) {
    skyjo::Counts c = skyjo::full_counts();
    for (int s = 0; s < 2; ++s) {
        for (int cell : boards[s]) {
            if (skyjo::is_rank(cell)) --c[skyjo::rank_index(cell)];
        }
    }
    for (int d : discards) {
        if (skyjo::is_rank(d)) --c[skyjo::rank_index(d)];
    }
    if (skyjo::is_rank(drawn)) --c[skyjo::rank_index(drawn)];
    return c;
}

void test_synthetic_quiet_and_match_end(bool emit_jsonl, const std::vector<ActivePolicy>& pols) {
    // 1. Quiet stretch states: quiet = 24 and quiet = 56 (both pile and drawn phases).
    for (int quiet_val : {24, 56}) {
        std::array<skyjo::Grid, 2> boards{};
        boards[0] = {1, 2, 3, 4, 5, 6, 0, 1, 2, 7, 8, skyjo::kHidden};
        boards[1] = {2, 3, 4, 5, 6, 7, 1, 2, 3, 8, 9, skyjo::kHidden};
        std::vector<int> discards = {3, 6};
        skyjo::Counts c_pile = remaining_deck_counts(boards, discards);
        int stock_pile = skyjo::count_sum(c_pile) - 2;
        std::vector<skyjo::Event> hist;
        hist.push_back({skyjo::EventType::opening, 1, 0, 0, 1});
        hist.push_back({skyjo::EventType::opening, 1, 1, 0, 2});
        for (int i = 0; i < quiet_val; ++i) {
            hist.push_back({skyjo::EventType::move, 1, i % 2, 0, 1, 1, skyjo::Kind::take});
        }

        // Pile state
        {
            skyjo::View v{boards, c_pile, c_pile, c_pile, discards, hist, {40, 45}, 0, 1,
                          quiet_val + 1, -1, stock_pile, skyjo::kEmptyCard, skyjo::Phase::pile,
                          false, quiet_val};
            verify_state(v, emit_jsonl, pols);
            // Verify v1-voluntary escapes at quiet >= 24 by drawing from stock!
            load_view_into_bridge(v, false);
            int code = web_move(6, 1, 40, 45, 1, 1 /*intentionally small to test clamping*/, -1,
                                stock_pile, skyjo::kEmptyCard, 2, quiet_val);
            check(code == encode_action({skyjo::Kind::draw, -1}),
                  "v1-voluntary draws from stock at quiet=" + std::to_string(quiet_val));
        }

        // Drawn state
        {
            skyjo::Counts c_drawn = remaining_deck_counts(boards, discards, 5);
            int stock_drawn = skyjo::count_sum(c_drawn) - 2;
            skyjo::View v{boards, c_drawn, c_drawn, c_drawn, discards, hist, {40, 45}, 0, 1,
                          quiet_val + 1, -1, stock_drawn, 5, skyjo::Phase::drawn, false, quiet_val};
            verify_state(v, emit_jsonl, pols);
        }
    }

    // 2. 100-pt match-end final-reply states (both Phase::pile and Phase::drawn).
    {
        std::array<skyjo::Grid, 2> boards{};
        boards[0] = {10, 10, skyjo::kHidden, 8, 1, 2, 0, 1, 2, 0, 1, 2};
        boards[1] = {4, 5, 6, 3, 2, 1, 1, 2, 3, 0, 1, 2};  // sum = 30 -> opp_score 75 + 30 >= 100!
        std::vector<int> discards = {2};
        skyjo::Counts c_pile{};
        c_pile[skyjo::rank_index(10)] = 6;  // 2 on boards + 6 = 8 <= 10
        c_pile[skyjo::rank_index(3)] = 8;   // 2 on boards + 8 = 10 <= 10
        c_pile[skyjo::rank_index(4)] = 9;   // 1 on boards + 9 = 10 <= 10
        c_pile[skyjo::rank_index(5)] = 9;   // 1 on boards + 9 = 10 <= 10
        c_pile[skyjo::rank_index(6)] = 9;   // 1 on boards + 9 = 10 <= 10
        std::vector<skyjo::Event> hist;

        // Phase::pile final reply at 100-pt boundary
        {
            skyjo::View v{boards, c_pile, c_pile, c_pile, discards, hist, {82, 75}, 0, 3, 18, 1, 40,
                          skyjo::kEmptyCard, skyjo::Phase::pile, false, 0};
            verify_state(v, emit_jsonl, pols);
        }
        // Phase::drawn final reply at 100-pt boundary
        {
            skyjo::Counts c_drawn = c_pile;
            --c_drawn[skyjo::rank_index(5)];  // 1 on board + 1 drawn + 8 unseen = 10 <= 10
            skyjo::View v{boards, c_drawn, c_drawn, c_drawn, discards, hist, {82, 75}, 0, 3, 18, 1,
                          39, 5, skyjo::Phase::drawn, false, 0};
            verify_state(v, emit_jsonl, pols);
        }
    }
}

void test_malformed_input_rejection(const std::vector<ActivePolicy>& pols) {
    auto load_valid_pile = [] {
        set_recycled(0);
        int* bp = boards_ptr();
        for (int i = 0; i < 24; ++i) bp[i] = skyjo::kHidden;
        bp[0] = 5;
        bp[1] = 6;
        bp[12] = 4;
        bp[13] = 7;
        skyjo::Counts c = skyjo::full_counts();
        --c[skyjo::rank_index(5)];
        --c[skyjo::rank_index(6)];
        --c[skyjo::rank_index(4)];
        --c[skyjo::rank_index(7)];
        --c[skyjo::rank_index(3)];
        std::copy_n(c.begin(), skyjo::kNumRanks, counts_ptr());
        discards_ptr()[0] = 3;
        events_ptr(0);
    };

    // Baseline valid call must succeed (>= 1).
    load_valid_pile();
    check(web_move(0, 1, 10, 15, 0, 1, -1, 125, skyjo::kEmptyCard, 1, 0) > 0,
          "valid call returns non-negative encoded action");

    // -1: invalid player id
    load_valid_pile();
    check(web_move(-1, 1, 10, 15, 0, 1, -1, 125, skyjo::kEmptyCard, 1, 0) == -1,
          "rejects negative player id");
    check(web_move(99, 1, 10, 15, 0, 1, -1, 125, skyjo::kEmptyCard, 1, 0) == -1,
          "rejects unknown player id");

    // -2: invalid phase
    load_valid_pile();
    check(web_move(0, -1, 10, 15, 0, 1, -1, 125, skyjo::kEmptyCard, 1, 0) == -2,
          "rejects phase < 0");
    check(web_move(0, 3, 10, 15, 0, 1, -1, 125, skyjo::kEmptyCard, 1, 0) == -2,
          "rejects phase > 2");

    // -3: invalid discard_size or discard value
    load_valid_pile();
    check(web_move(0, 1, 10, 15, 0, 1, -1, 125, skyjo::kEmptyCard, 0, 0) == -3,
          "rejects empty discard on Phase::pile");
    check(web_move(0, 1, 10, 15, 0, 1, -1, 125, skyjo::kEmptyCard, 151, 0) == -3,
          "rejects discard_size > 150");
    discards_ptr()[0] = 13;
    check(web_move(0, 1, 10, 15, 0, 1, -1, 125, skyjo::kEmptyCard, 1, 0) == -3,
          "rejects discard card > 12");
    discards_ptr()[0] = -3;
    check(web_move(0, 1, 10, 15, 0, 1, -1, 125, skyjo::kEmptyCard, 1, 0) == -3,
          "rejects discard card < -2");

    // -4: invalid board cell or partial empty column
    load_valid_pile();
    boards_ptr()[2] = 13;
    check(web_move(0, 1, 10, 15, 0, 1, -1, 125, skyjo::kEmptyCard, 1, 0) == -4,
          "rejects board value 13");
    load_valid_pile();
    boards_ptr()[15] = -5;
    check(web_move(0, 1, 10, 15, 0, 1, -1, 125, skyjo::kEmptyCard, 1, 0) == -4,
          "rejects opp board value -5");
    load_valid_pile();
    boards_ptr()[0] = skyjo::kEmptySlot;  // partial empty column (only slot 0 empty)
    check(web_move(0, 1, 10, 15, 0, 1, -1, 125, skyjo::kEmptyCard, 1, 0) == -4,
          "rejects partially cleared column");

    // -5: invalid scores / round / turn / closer
    load_valid_pile();
    check(web_move(0, 1, 10000, 15, 0, 1, -1, 125, skyjo::kEmptyCard, 1, 0) == -5,
          "rejects own_score > 9999");
    check(web_move(0, 1, 10, -10000, 0, 1, -1, 125, skyjo::kEmptyCard, 1, 0) == -5,
          "rejects other_score < -9999");
    check(web_move(0, 1, 10, 15, -1, 1, -1, 125, skyjo::kEmptyCard, 1, 0) == -5,
          "rejects round < 0");
    check(web_move(0, 1, 10, 15, 0, -1, -1, 125, skyjo::kEmptyCard, 1, 0) == -5,
          "rejects turn < 0");
    check(web_move(0, 1, 10, 15, 0, 1, 2, 125, skyjo::kEmptyCard, 1, 0) == -5,
          "rejects closer == 2");

    // -6: invalid counts / stock_size / drawn / quiet_hint
    load_valid_pile();
    counts_ptr()[0] = -1;
    check(web_move(0, 1, 10, 15, 0, 1, -1, 125, skyjo::kEmptyCard, 1, 0) == -6,
          "rejects negative count");
    load_valid_pile();
    counts_ptr()[0] = 6;  // max -2 cards in deck is 5
    check(web_move(0, 1, 10, 15, 0, 1, -1, 125, skyjo::kEmptyCard, 1, 0) == -6,
          "rejects count exceeding deck maximum");
    load_valid_pile();
    check(web_move(0, 1, 10, 15, 0, 1, -1, -1, skyjo::kEmptyCard, 1, 0) == -6,
          "rejects stock_size < 0");
    check(web_move(0, 1, 10, 15, 0, 1, -1, 151, skyjo::kEmptyCard, 1, 0) == -6,
          "rejects stock_size > 150");
    check(web_move(0, 2, 10, 15, 0, 1, -1, 124, 15, 1, 0) == -6,
          "rejects invalid drawn card on Phase::drawn");
    check(web_move(0, 1, 10, 15, 0, 1, -1, 125, skyjo::kEmptyCard, 1, 96) == -6,
          "rejects quiet_hint >= 96");
    check(web_move(0, 1, 10, 15, 0, 1, -1, 125, skyjo::kEmptyCard, 1, -2) == -6,
          "rejects quiet_hint < -1");

    // -7: invalid history event fields
    load_valid_pile();
    check(events_ptr(-1) == nullptr, "events_ptr rejects negative rows");
    check(events_ptr(100001) == nullptr, "events_ptr rejects >100000 rows");
    int* ep = events_ptr(1);
    std::array<int, 9> bad_actor = {3, 0, 2, 0, 5, 4, 1, 0, 0};  // actor=2 invalid
    std::copy_n(bad_actor.begin(), 9, ep);
    check(web_move(0, 1, 10, 15, 0, 1, -1, 125, skyjo::kEmptyCard, 1, -1) == -7,
          "rejects history event with actor=2");
    std::array<int, 9> bad_slot = {3, 0, 0, 12, 5, 4, 1, 0, 0};  // slot=12 invalid
    std::copy_n(bad_slot.begin(), 9, ep);
    check(web_move(0, 1, 10, 15, 0, 1, -1, 125, skyjo::kEmptyCard, 1, -1) == -7,
          "rejects history event with slot=12");
    std::array<int, 9> bad_type = {9, 0, 0, 0, 5, 4, 1, 0, 0};  // type=9 invalid
    std::copy_n(bad_type.begin(), 9, ep);
    check(web_move(0, 1, 10, 15, 0, 1, -1, 125, skyjo::kEmptyCard, 1, -1) == -7,
          "rejects history event with type=9");

    // GPT-1 regressions: invalid opening board (0 hidden slots), invalid count totals, closer=0.
    load_valid_pile();
    for (int i = 0; i < 12; ++i) boards_ptr()[i] = 5;  // 0 hidden slots!
    for (int pid : {0, 1, 2, 3, 4, 5, 6, 7}) {
        int rc = web_move(pid, 0, 0, 0, 0, 0, -1, 125, skyjo::kEmptyCard, 1, 0);
        check(rc == -4, "rejects 0-hidden opening board for player " + std::to_string(pid));
    }
    load_valid_pile();
    check(web_move(0, 0, 0, 0, 0, 0, -1, 125, skyjo::kEmptyCard, 0, 0) == -3,
          "rejects empty discard during Phase::opening (official setup)");
    load_valid_pile();
    check(web_move(0, 1, 10, 15, 0, 1, 0, 125, skyjo::kEmptyCard, 1, 0) == -5,
          "rejects closer == 0 (closer cannot act after closing)");
    load_valid_pile();
    // Insufficient unseen counts relative to hidden board slots + stock_size
    for (int i = 0; i < skyjo::kNumRanks; ++i) counts_ptr()[i] = 0;
    counts_ptr()[0] = 5;
    check(web_move(0, 1, 10, 15, 0, 1, -1, 125, skyjo::kEmptyCard, 1, 0) == -6,
          "rejects count sum < total_board_hidden + stock_size");

    // GPT-R2-2 regressions: reject all 4 impossible public states across all active policy IDs.
    // (1) Asymmetric opening reveals (me=12 hidden, opp=11 hidden) -> -4
    {
        set_recycled(0);
        int* bp = boards_ptr();
        for (int i = 0; i < 24; ++i) bp[i] = skyjo::kHidden;
        bp[12] = 4;  // opponent revealed 1 card while me revealed 0
        skyjo::Counts c = skyjo::full_counts();
        --c[skyjo::rank_index(4)];
        --c[skyjo::rank_index(3)];
        std::copy_n(c.begin(), skyjo::kNumRanks, counts_ptr());
        discards_ptr()[0] = 3;
        events_ptr(0);
        for (const auto& p : pols) {
            int rc = web_move(p.id, 0, 0, 0, 0, 0, -1, 125, skyjo::kEmptyCard, 1, 0);
            check(rc == -4,
                  std::string("GPT-R2-2: rejects asymmetric opening reveals for ") + p.name);
        }
    }

    // (2) 2-card opening discard pile (discard_size == 2 during Phase::opening) -> -3
    {
        set_recycled(0);
        int* bp = boards_ptr();
        for (int i = 0; i < 24; ++i) bp[i] = skyjo::kHidden;
        skyjo::Counts c = skyjo::full_counts();
        --c[skyjo::rank_index(3)];
        --c[skyjo::rank_index(4)];
        std::copy_n(c.begin(), skyjo::kNumRanks, counts_ptr());
        discards_ptr()[0] = 3;
        discards_ptr()[1] = 4;
        events_ptr(0);
        for (const auto& p : pols) {
            int rc = web_move(p.id, 0, 0, 0, 0, 0, -1, 124, skyjo::kEmptyCard, 2, 0);
            check(rc == -3,
                  std::string("GPT-R2-2: rejects 2-card opening discard pile for ") + p.name);
        }
    }

    // (3) Uncleared exposed triple on own or opponent board -> -4
    for (int side = 0; side < 2; ++side) {
        load_valid_pile();
        int base = side * 12;
        boards_ptr()[base + 0] = 5;
        boards_ptr()[base + 1] = 5;
        boards_ptr()[base + 2] = 5;
        for (const auto& p : pols) {
            int rc = web_move(p.id, 1, 10, 15, 0, 1, -1, 124, skyjo::kEmptyCard, 1, 0);
            check(rc == -4,
                  std::string("GPT-R2-2: rejects uncleared exposed triple (side=") +
                      std::to_string(side) + ") for " + p.name);
        }
    }

    // (4) Per-rank inventory overflow: eleven 3s across exposed board + unseen (1 + 10 > 10) -> -6
    {
        load_valid_pile();
        boards_ptr()[0] = 3;
        discards_ptr()[0] = 4;
        skyjo::Counts c = skyjo::full_counts();
        // Visible cards: me={3,6}, opp={4,7}, discard={4} (5 visible cards, 145 unseen)
        // Put 10 threes in unseen (so 1 board + 10 unseen = 11 > 10) while keeping sum = 145!
        c[skyjo::rank_index(3)] = 10;
        --c[skyjo::rank_index(6)];
        c[skyjo::rank_index(4)] -= 2;
        --c[skyjo::rank_index(7)];
        --c[skyjo::rank_index(12)];  // compensate so total sum stays 145 == 20 hidden + 125 stock
        std::copy_n(c.begin(), skyjo::kNumRanks, counts_ptr());
        for (const auto& p : pols) {
            int rc = web_move(p.id, 1, 10, 15, 0, 1, -1, 125, skyjo::kEmptyCard, 1, 0);
            check(rc == -6,
                  std::string("GPT-R2-2: rejects eleven 3s across board+unseen for ") + p.name);
        }
    }
}

}  // namespace

int main(int argc, char** argv) {
    bool emit_jsonl = (argc == 2 && std::string(argv[1]) == "--emit-jsonl");
    if (argc > 2 || (argc == 2 && !emit_jsonl)) {
        std::cerr << "usage: web_check [--emit-jsonl]\n";
        return 2;
    }

    auto pols = active_policies();
    std::array<int, 3> phase_counts{};

    // Sample real match states across opening, pile, and drawn phases.
    for (int seed = 0; seed < 15; ++seed) {
        size_t seen = 0;
        skyjo::Bot sampler = [&](const skyjo::View& v) -> skyjo::Action {
            if (v.me == 0 && (++seen % 11 == 0 || v.phase == skyjo::Phase::opening)) {
                ++phase_counts[static_cast<int>(v.phase)];
                verify_state(v, emit_jsonl, pols);
            }
            return skyjo::classic(v, v.me == 0 ? "v1-voluntary" : "patient");
        };
        skyjo::match(sampler, sampler, skyjo::mix64(2795400000ULL + static_cast<uint64_t>(seed)));
    }

    check(phase_counts[0] > 0 && phase_counts[1] > 0 && phase_counts[2] > 0,
          "sampled opening, pile, and drawn states");

    test_synthetic_quiet_and_match_end(emit_jsonl, pols);
    test_malformed_input_rejection(pols);

    if (!emit_jsonl) {
        std::cout << "web_check: all " << g_checks << " checks passed across " << pols.size()
                  << " policies (opening=" << phase_counts[0] << ", pile=" << phase_counts[1]
                  << ", drawn=" << phase_counts[2] << ").\n";
    }
    return 0;
}
