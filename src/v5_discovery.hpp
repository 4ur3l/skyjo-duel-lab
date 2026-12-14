#pragma once

// Offline screening of decisions made in V4 self-play. A View contains references
// to the live engine, so the reservoir must own the information available at
// decision time. Neither the hidden faces nor the stock order are in a View.
#include "policies/v4_meta.hpp"

namespace skyjo::v5_discovery {

struct Position {
    uint64_t seed;
    Action incumbent;
    std::array<Grid, 2> boards;
    Counts hidden, stock, unseen;
    std::vector<int> discards;
    std::vector<Event> history;
    std::array<int, 2> scores;
    int seat, round, turn, closer, stock_size, drawn;
    Phase phase;
    bool recycled;
    int quiet;

    Position(const View& v, Action action, uint64_t seed)
        : seed(seed), incumbent(action), boards(v.boards), hidden(v.hidden_counts),
          stock(v.stock_counts), unseen(v.unseen), discards(v.discards), history(v.history),
          scores(v.scores), seat(v.me), round(v.round), turn(v.turn), closer(v.closer),
          stock_size(v.stock_size), drawn(v.drawn), phase(v.phase), recycled(v.recycled),
          quiet(v.quiet) {}

    View view() const {
        return {boards, hidden, stock, unseen, discards, history, scores, seat, round, turn,
                closer, stock_size, drawn, phase, recycled, quiet};
    }
};

enum class Stage { early, middle, late, closing, reply };

inline Stage stage(const View& v) {
    if (v.closer >= 0) return Stage::reply;
    int mine = count_hidden(v.own());
    if (mine == 1) return Stage::closing;
    int fewer = std::min(mine, count_hidden(v.opp()));
    if (fewer <= 3) return Stage::late;
    return fewer >= 7 ? Stage::early : Stage::middle;
}

struct Bucket {
    uint64_t visits = 0;
    std::vector<Position> positions;
};

// Uniform sample without replacement in each stage × decision phase. The
// resulting rows are stratified, so use visits / rows to weight a bucket when
// estimating frequencies across all decisions. Several can share a match.
struct Reservoir {
    std::array<Bucket, 10> buckets;
    SplitMix64 rng;
    size_t capacity;

    Reservoir(uint64_t seed, size_t capacity)
        : rng(mix64(seed ^ 0xc46d8ad6096f74a1ULL)), capacity(capacity) {}

    void consider(const View& v, Action action, uint64_t seed) {
        // The rollout engine starts after both simultaneous opening reveals.
        if (v.phase != Phase::pile && v.phase != Phase::drawn) return;
        auto& b = buckets[2 * static_cast<int>(stage(v)) + (v.phase == Phase::drawn)];
        ++b.visits;
        if (b.positions.size() < capacity) {
            b.positions.emplace_back(v, action, seed);
        } else {
            uint64_t index = rng.uniform(b.visits);
            if (index < capacity) b.positions[index] = Position(v, action, seed);
        }
    }
};

struct Comparison {
    Action alternative;
    size_t legal_actions;
    double screen_gain;
    double incumbent_mean;
    double alternative_mean;
    double gain;
    double se;
};

// Simulate through this round with V4's fast continuation policies and V3's
// match equity estimate. A positive gain is a lead to test in full matches.
// The paired SE measures sampling noise here only. It does not cover model
// error, or correct for cherry-picking among many validation rows.
inline Comparison compare(const Position& position, int screen, int validate) {
    const View v = position.view();
    const Action base = position.incumbent;
    if (screen < 1 || validate < 2 || (v.phase != Phase::pile && v.phase != Phase::drawn)
        || !v.legal(base)) {
        throw std::invalid_argument("Invalid discovery position or sample counts");
    }
    auto actions = v.actions();
    if (actions.size() < 2) throw std::invalid_argument("No legal alternative");
    std::vector<double> sums(actions.size());
    std::vector<int> scratch;
    scratch.reserve(kDeckSize);
    // Only the visible position determines the two streams. The original deal
    // seed is output metadata, never an input to the simulated hidden deals.
    uint64_t key = v4::rollout::seed(v) ^ mix64(v.round);
    SplitMix64 screening(mix64(key ^ 0x36426306d029e827ULL));
    SplitMix64 validation(mix64(key ^ 0x2a9ce17ac988b9bfULL));
    for (int i = 0; i < screen; ++i) {
        auto deal = v4::rollout::sample(v, screening);
        for (size_t j = 0; j < actions.size(); ++j) {
            sums[j] += v4::rollout::simulate(v, actions[j], deal, scratch);
        }
    }

    // Always report the best distinct challenger, even when V4 wins the screen.
    size_t incumbent = 0, winner = actions[0] == base ? 1 : 0;
    for (size_t j = 0; j < actions.size(); ++j) {
        if (actions[j] == base) incumbent = j;
        else if (sums[j] > sums[winner]) winner = j;
    }
    double mean = 0, m2 = 0, base_sum = 0, other_sum = 0;
    for (int i = 0; i < validate; ++i) {
        auto deal = v4::rollout::sample(v, validation);
        double a = v4::rollout::simulate(v, base, deal, scratch);
        double b = v4::rollout::simulate(v, actions[winner], deal, scratch);
        base_sum += a;
        other_sum += b;
        double delta = (b - a) - mean;
        mean += delta / (i + 1);
        m2 += delta * ((b - a) - mean);
    }
    return {actions[winner], actions.size(), (sums[winner] - sums[incumbent]) / screen,
            base_sum / validate, other_sum / validate, mean,
            std::sqrt(m2 / validate / (validate - 1))};
}

}  // namespace skyjo::v5_discovery
