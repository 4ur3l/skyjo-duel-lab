#pragma once

#include "v2_gemini_fixed.hpp"
#include "v3_meta.hpp"

namespace skyjo::v4 {

struct SearchResult {
    Action action;
    double gain;  // Alternative minus baseline, in units of match win probability.
    double se;    // Paired standard error of the gain.
    double baseline_mean;
    double alternative_mean;
    double baseline_se;
    double alternative_se;
};

namespace rollout {

// Normalize by player so swapping seat labels gives the same sample stream. The
// seed excludes the candidate actions, private deck, and tournament deal seed.
inline uint64_t seed(const View& v) {
    uint64_t key = 0x6ce74312df80fac5ULL;
    auto add = [&](int x) { key = mix64(key ^ static_cast<uint64_t>(x)); };
    for (int x : v.me_board()) add(x);
    for (int x : v.opp_board()) add(x);
    add(v.me_score());
    add(v.opp_score());
    add(v.top());
    add(v.drawn);
    add(v.turn);
    return key;
}

inline int sample_rank(Counts& pool, SplitMix64& rng) {
    int n = count_sum(pool);
    if (n <= 0) throw std::invalid_argument("empty Skyjo rollout pool");
    int index = static_cast<int>(rng.uniform(static_cast<uint64_t>(n)));
    for (int i = 0; i < kNumRanks; ++i) {
        if (index < pool[i]) {
            --pool[i];
            return i + kMinRank;
        }
        index -= pool[i];
    }
    throw std::logic_error("invalid Skyjo rollout counts");
}

struct Sample {
    std::array<Grid, 2> faces{};
    Counts stock{};
    uint64_t stock_seed = 0;
};

// Allocate the hidden slots first, then draw lazily from the remaining ranks.
// Once recycled the stock is independent of the original hidden board cards.
inline Sample sample(const View& v, SplitMix64& rng) {
    Sample deal;
    deal.stock = v.hidden_counts;
    for (int side : {v.me, 1 - v.me}) {
        for (int k = 0; k < kBoardSize; ++k) {
            if (v.boards[side][k] == kHidden) deal.faces[side][k] = sample_rank(deal.stock, rng);
        }
    }
    if (v.recycled) deal.stock = v.stock_counts;
    deal.stock_seed = rng.next();
    return deal;
}

// Both seats play from a public view. Bound the cost of each continuation with
// Gemini's one-hidden close rule and the engine's expected-points last reply.
inline Action continuation(const View& v) {
    if (v.closer >= 0) return skyjo::detail::choose_classic(v, {}, false, false);
    if (count_hidden(v.me_board()) == 1) {
        return v2_gemini_fixed::decide_closing_h1(v, v.quiet);
    }
    return v3_meta::move_impl(v, v3_meta::kDefaultParams);
}

inline double score_share(int mine, int theirs, bool /*starts_next*/) {
    double equity = v3_meta::match_equity_from_totals(mine, theirs, v3_meta::kDefaultParams);
    return std::clamp(0.5 + equity / 2000.0, 0.0, 1.0);
}

// Share the deal mechanics with research policies. Only the action chooser
// receives the public view. It cannot inspect the sampled deck or faces.
template<class Play, class Value>
inline double simulate_with(const View& root, Action action, const Sample& deal,
                            std::vector<int>& discards, Play play, Value value) {
    auto boards = root.boards;
    Counts hidden = root.hidden_counts;
    Counts stock = root.stock_counts;
    Counts unseen = root.unseen;
    discards = root.discards;
    View v{boards, hidden, stock, unseen, discards, root.history, root.scores,
           root.me, root.round, root.turn, root.closer, root.stock_size,
           root.drawn, root.phase, root.recycled, root.quiet};

    // Only the simulator can see the sampled ranks. In particular, taking a
    // discard leaves the same next stock card for the other player to draw.
    Counts actual_stock = deal.stock;
    SplitMix64 rng(deal.stock_seed);
    for (;;) {
        if (action.kind == Kind::draw) {
            v.drawn = sample_rank(actual_stock, rng);
            --v.stock_size;
            int i = rank_index(v.drawn);
            --stock[i];
            --unseen[i];
            if (!v.recycled) --hidden[i];
            v.phase = Phase::drawn;
            action = play(v);
        }
        int incoming = v.drawn;
        if (action.kind == Kind::take) {
            incoming = discards.back();
            discards.pop_back();
        }
        Grid& g = boards[v.me];
        int k = action.slot;
        int old = g[k];
        bool blind = old == kHidden;
        if (blind) {
            old = deal.faces[v.me][k];
            int i = rank_index(old);
            --hidden[i];
            --unseen[i];
            if (!v.recycled) --stock[i];
        }
        if (action.kind == Kind::reject) std::swap(incoming, old);
        discards.push_back(old);
        g = v3_meta::apply_exchange(g, k, incoming);
        if (g[k] == kEmptySlot) discards.insert(discards.end(), 3, incoming);
        if (v.closer >= 0) break;

        v.quiet = blind ? 0 : v.quiet + 1;
        if (v.quiet >= Limits{}.max_quiet_turns) return 0.0;
        if (count_hidden(g) == 0) v.closer = v.me;
        v.me = 1 - v.me;
        if (v.turn < std::numeric_limits<int>::max()) ++v.turn;
        v.phase = Phase::pile;
        v.drawn = kEmptyCard;
        if (v.stock_size == 0 && discards.size() > 1) {
            int top = discards.back();
            discards.pop_back();
            stock.fill(0);
            for (int r : discards) ++stock[rank_index(r)];
            v.stock_size = static_cast<int>(discards.size());
            discards.assign(1, top);
            actual_stock = stock;
            v.recycled = true;
            for (int i = 0; i < kNumRanks; ++i) unseen[i] = hidden[i] + stock[i];
        }
        action = play(v);
    }

    std::array<int, 2> points{};
    for (int side = 0; side < 2; ++side) {
        Grid& g = boards[side];
        for (int k = 0; k < kBoardSize; ++k) {
            if (g[k] == kHidden) g = v3_meta::apply_exchange(g, k, deal.faces[side][k]);
        }
        points[side] = v3_meta::exposed_sum(g);
    }
    int& closing_score = points[v.closer];
    if (closing_score > 0 && closing_score >= points[1 - v.closer]) closing_score *= 2;
    return value(root.me_score() + points[root.me], root.opp_score() + points[1 - root.me],
                 root.me == v.closer);
}

inline double simulate(const View& root, Action action, const Sample& deal,
                       std::vector<int>& discards) {
    return simulate_with(root, action, deal, discards, continuation, score_share);
}

}  // namespace rollout

// Evaluate either a pair of distinct choices on common random deals or one
// choice against itself when the other branch has an analytic evaluation.
template<class Value>
inline SearchResult search_with(const View& v, Action baseline, Action alternative,
                                int samples, Value value) {
    if (samples < 2 || (v.phase != Phase::pile && v.phase != Phase::drawn) ||
        !v.legal(baseline) || !v.legal(alternative)) {
        throw std::invalid_argument("Skyjo search requires legal actions and at least two samples");
    }
    SplitMix64 rng(rollout::seed(v));
    std::vector<int> discards;
    discards.reserve(kDeckSize);
    double base_mean = 0.0, base_m2 = 0.0;
    double other_mean = 0.0, other_m2 = 0.0;
    double gain = 0.0, gain_m2 = 0.0;
    for (int i = 0; i < samples; ++i) {
        auto deal = rollout::sample(v, rng);
        double a = rollout::simulate_with(v, baseline, deal, discards, rollout::continuation, value);
        double b = baseline == alternative ? a :
            rollout::simulate_with(v, alternative, deal, discards, rollout::continuation, value);
        double base_delta = a - base_mean;
        base_mean += base_delta / (i + 1);
        base_m2 += base_delta * (a - base_mean);
        double other_delta = b - other_mean;
        other_mean += other_delta / (i + 1);
        other_m2 += other_delta * (b - other_mean);
        double delta = (b - a) - gain;
        gain += delta / (i + 1);
        gain_m2 += delta * ((b - a) - gain);
    }
    double denom = static_cast<double>(samples) * (samples - 1);
    return {gain > 0.0 ? alternative : baseline, gain, std::sqrt(gain_m2 / denom),
            base_mean, std::clamp(base_mean + gain, 0.0, 1.0), std::sqrt(base_m2 / denom),
            std::sqrt(other_m2 / denom)};
}

inline SearchResult search(const View& v, Action baseline, Action alternative, int samples) {
    return search_with(v, baseline, alternative, samples, rollout::score_share);
}

}  // namespace skyjo::v4
