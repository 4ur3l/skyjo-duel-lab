#pragma once
// Canonical, self-contained 2-player official Skyjo C++17 engine (v3).
// Portable deterministic SplitMix64 + Fisher-Yates shuffle, exact post-recycle
// hidden-vs-stock belief separation, fixed v1 baseline policies, and paired-deal runner.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace skyjo {

constexpr int kMinRank = -2;
constexpr int kMaxRank = 12;
constexpr int kNumRanks = 15;
constexpr int kBoardSize = 12;
constexpr int kHidden = 20;
constexpr int kEmptySlot = 21;
constexpr int kEmptyCard = -99;
constexpr int kDeckSize = 150;
constexpr int kMatchTarget = 100;
constexpr double kDeckMean = 760.0 / 150.0;

using Grid = std::array<int, kBoardSize>;
using Counts = std::array<int, kNumRanks>;

inline constexpr int rank_index(int rank) { return rank + 2; }
inline constexpr bool is_rank(int v) { return v >= kMinRank && v <= kMaxRank; }
inline constexpr bool is_board_cell(int v) {
    return is_rank(v) || v == kHidden || v == kEmptySlot;
}

inline Counts full_counts() {
    Counts c{};
    c.fill(10);
    c[rank_index(-2)] = 5;
    c[rank_index(0)] = 15;
    return c;
}

inline int count_sum(const Counts& c) {
    int n = 0;
    for (int x : c) n += x;
    return n;
}

inline int weighted_sum(const Counts& c) {
    int s = 0;
    for (int i = 0; i < kNumRanks; ++i) s += (i - 2) * c[i];
    return s;
}

inline double mean_counts(const Counts& c) {
    int n = 0;
    int s = 0;
    for (int i = 0; i < kNumRanks; ++i) {
        n += c[i];
        s += (i - 2) * c[i];
    }
    return n > 0 ? static_cast<double>(s) / static_cast<double>(n) : kDeckMean;
}

inline int count_hidden(const Grid& g) {
    int h = 0;
    for (int x : g) {
        if (x == kHidden) ++h;
    }
    return h;
}

inline int count_live(const Grid& g) {
    int live = 0;
    for (int x : g) {
        if (x != kEmptySlot) ++live;
    }
    return live;
}

inline double expected_board_sum(const Grid& g, double hidden_mean) {
    double s = 0.0;
    for (int x : g) {
        if (x == kEmptySlot) continue;
        s += (x == kHidden) ? hidden_mean : static_cast<double>(x);
    }
    return s;
}

inline bool has_positive_pair(const Grid& g, int rank) {
    if (rank <= 0 || rank > kMaxRank) return false;
    for (int col = 0; col < kBoardSize; col += 3) {
        if (g[col] == kEmptySlot) continue;
        int matches = (g[col] == rank) + (g[col + 1] == rank) + (g[col + 2] == rank);
        if (matches == 2) return true;
    }
    return false;
}

inline bool matches_exposed(const Grid& g, int rank) {
    if (!is_rank(rank)) return false;
    for (int x : g) {
        if (x == rank) return true;
    }
    return false;
}

// Portable deterministic SplitMix64 PRNG and Fisher-Yates shuffle.
inline uint64_t splitmix64_next(uint64_t& state) {
    uint64_t z = (state += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

inline uint64_t mix64(uint64_t x) { return splitmix64_next(x); }

struct SplitMix64 {
    uint64_t state;
    explicit SplitMix64(uint64_t seed) : state(seed) {}

    uint64_t next() { return splitmix64_next(state); }

    // Unbiased uniform integer in [0, bound) via rejection sampling.
    uint64_t uniform(uint64_t bound) {
        uint64_t threshold = (0ULL - bound) % bound;
        for (;;) {
            uint64_t r = next();
            if (r >= threshold) return r % bound;
        }
    }

    template <class Container>
    void shuffle(Container& c) {
        for (size_t i = c.size(); i > 1; --i) {
            size_t j = static_cast<size_t>(uniform(static_cast<uint64_t>(i)));
            std::swap(c[i - 1], c[j]);
        }
    }
};

enum class Phase { opening = 0, pile = 1, drawn = 2, observation = 3 };
enum class Kind { reveal = 0, take = 1, draw = 2, exchange = 3, reject = 4 };

struct Action {
    Kind kind = Kind::reveal;
    int slot = -1;

    bool operator==(const Action& o) const { return kind == o.kind && slot == o.slot; }
    bool operator!=(const Action& o) const { return !(*this == o); }
};

enum class EventType {
    deal = 0,
    opening = 1,
    first_player = 2,
    move = 3,
    clear = 4,
    closing = 5,
    final_flip = 6,
    score = 7,
    recycle = 8
};

struct Event {
    EventType type = EventType::deal;
    int round = 0;
    int actor = -1;
    int slot = -1;
    int rank = kEmptyCard;
    int old = kEmptyCard;
    Kind kind = Kind::reveal;
    std::array<int, 2> points{};
};

struct View {
    const std::array<Grid, 2>& boards;  // absolute seat order: kHidden=20, kEmptySlot=21
    const Counts& hidden_counts;        // pre-recycle: hidden+stock; post-recycle: hidden board cards only
    const Counts& stock_counts;         // pre-recycle: hidden+stock; post-recycle: exact draw pile
    const Counts& unseen;               // total unaccounted cards (pre-recycle: hidden_counts; post-recycle: hidden+stock)
    const std::vector<int>& discards;   // bottom to top; 1 face-up initial discard during Phase::opening
    const std::vector<Event>& history;  // complete match history up to this point
    std::array<int, 2> scores{};        // cumulative match scores
    int me = 0;
    int round = 0;
    int turn = 0;
    int closer = -1;
    int stock_size = 0;
    int drawn = kEmptyCard;
    Phase phase = Phase::opening;
    bool recycled = false;
    int quiet = 0;

    const Grid& me_board() const { return boards[me]; }
    const Grid& opp_board() const { return boards[1 - me]; }
    const Grid& own() const { return boards[me]; }
    const Grid& opp() const { return boards[1 - me]; }

    int me_score() const { return scores[me]; }
    int opp_score() const { return scores[1 - me]; }

    int top() const { return discards.empty() ? kEmptyCard : discards.back(); }
    double mean_hidden() const { return mean_counts(hidden_counts); }
    double mean_stock() const { return mean_counts(stock_counts); }

    bool legal(Action a) const {
        if (me != 0 && me != 1) return false;
        if (phase == Phase::observation) return false;
        if (phase == Phase::pile && a.kind == Kind::draw) {
            return a.slot == -1 && stock_size > 0;
        }
        if (a.slot < 0 || a.slot >= kBoardSize) return false;
        const Grid& g = boards[me];
        if (g[a.slot] == kEmptySlot) return false;
        if (phase == Phase::opening) {
            return a.kind == Kind::reveal && g[a.slot] == kHidden;
        }
        if (phase == Phase::pile) {
            return a.kind == Kind::take && !discards.empty();
        }
        // Phase::drawn
        return a.kind == Kind::exchange || (a.kind == Kind::reject && g[a.slot] == kHidden);
    }

    std::vector<Action> actions() const {
        std::vector<Action> all;
        if (legal({Kind::draw, -1})) all.push_back({Kind::draw, -1});
        for (int k = 0; k < kBoardSize; ++k) {
            for (Kind t : {Kind::reveal, Kind::take, Kind::exchange, Kind::reject}) {
                if (legal({t, k})) all.push_back({t, k});
            }
        }
        return all;
    }
};

using Bot = std::function<Action(const View&)>;
using Observers = std::array<std::function<void(const View&)>, 2>;

enum class Status { finished, stalled_round, stalled_match };

struct Limits {
    int max_quiet_turns = 96;
    int max_rounds = 1000;
};

struct Outcome {
    Status status = Status::finished;
    std::array<int, 2> scores{};
    int rounds = 0;
};

// ============================================================================
// Core match simulation (official 2-player Skyjo rules)
// ============================================================================

// Starter experiments begin at a round boundary. Only the previous closer is
// known about the preceding rounds. Count only new rounds in the outcome.
inline Outcome resume_match(const Bot& a, const Bot& b, uint64_t seed,
                            std::array<int, 2> scores, int starter,
                            const Observers* observers = nullptr, Limits limits = {}) {
    if (starter < -1 || starter > 1 || std::max(scores[0], scores[1]) >= kMatchTarget)
        throw std::invalid_argument("Invalid match continuation");
    const Bot* bots[2] = {&a, &b};
    std::vector<Event> history;
    history.reserve(512);
    const int offset = starter >= 0 ? 1 : 0;
    if (offset) history.push_back({EventType::closing, 0, starter});

    for (int nround = 0; nround < limits.max_rounds; ++nround) {
        const int round = nround + offset;
        SplitMix64 rng(mix64(seed + static_cast<uint64_t>(nround)));
        Counts hidden_counts = full_counts();
        Counts stock_counts = hidden_counts;
        Counts unseen = hidden_counts;
        bool recycled = false;

        std::vector<int> stock;
        stock.reserve(kDeckSize);
        for (int i = 0; i < kNumRanks; ++i) {
            for (int j = 0; j < hidden_counts[i]; ++j) stock.push_back(i - 2);
        }
        rng.shuffle(stock);

        auto pop_card = [](std::vector<int>& pile) -> int {
            int x = pile.back();
            pile.pop_back();
            return x;
        };

        std::array<Grid, 2> boards{};
        std::array<Grid, 2> faces{};
        for (int s = 0; s < 2; ++s) {
            boards[s].fill(kHidden);
            for (int& cell : faces[s]) cell = pop_card(stock);
        }

        // Official Magilano rule: 1 initial discard is flipped face up BEFORE both players reveal 2 opening cards.
        std::vector<int> discards;
        discards.reserve(kDeckSize);
        history.push_back({EventType::deal, round, -1, -1, kEmptyCard});

        int closer = -1;
        int turn_id = 0;
        int quiet = 0;

        auto broadcast = [&] {
            if (!observers) return;
            for (int me = 0; me < 2; ++me) {
                if ((*observers)[me]) {
                    View view{boards,     hidden_counts, stock_counts, unseen,
                              discards,   history,       scores,       me,
                              round,      turn_id,       closer,       static_cast<int>(stock.size()),
                              kEmptyCard, Phase::observation, recycled, quiet};
                    (*observers)[me](view);
                }
            }
        };

        auto ask = [&](int me, Phase phase, int draw_card = kEmptyCard) -> Action {
            View v{boards,    hidden_counts, stock_counts, unseen,
                   discards,  history,       scores,       me,
                   round,     turn_id,       closer,       static_cast<int>(stock.size()),
                   draw_card, phase,         recycled,     quiet};
            Action action = (*bots[me])(v);
            if (!v.legal(action)) {
                throw std::runtime_error("illegal action at round " + std::to_string(round) +
                                         " turn " + std::to_string(turn_id));
            }
            return action;
        };

        auto reveal = [&](int s, int k) -> int {
            if (boards[s][k] == kHidden) {
                int val = faces[s][k];
                boards[s][k] = val;
                int idx = rank_index(val);
                if (--hidden_counts[idx] < 0) {
                    throw std::logic_error("invalid hidden_counts");
                }
                if (!recycled) {
                    if (--stock_counts[idx] < 0) {
                        throw std::logic_error("invalid stock_counts");
                    }
                }
                if (--unseen[idx] < 0) {
                    throw std::logic_error("invalid unseen");
                }
            }
            return boards[s][k];
        };

        auto clear_column = [&](int s, int col) {
            int val = boards[s][col];
            if (val >= kHidden || val != boards[s][col + 1] || val != boards[s][col + 2]) return;
            for (int i = col; i < col + 3; ++i) {
                discards.push_back(val);
                boards[s][i] = kEmptySlot;
            }
            history.push_back({EventType::clear, round, s, col, val});
        };

        // Official Magilano setup: flip the initial discard card face up BEFORE opening reveals.
        int open_discard = pop_card(stock);
        discards.push_back(open_discard);
        {
            int idx = rank_index(open_discard);
            --hidden_counts[idx];
            --stock_counts[idx];
            --unseen[idx];
        }

        // Two simultaneous opening reveals with the initial discard visible.
        std::array<int, 2> openings{};
        for (int n = 0; n < 2; ++n) {
            int slots[2] = {ask(0, Phase::opening).slot, ask(1, Phase::opening).slot};
            for (int s = 0; s < 2; ++s) {
                int val = reveal(s, slots[s]);
                openings[s] += val;
                history.push_back({EventType::opening, round, s, slots[s], val});
            }
            broadcast();
        }

        int side = (starter >= 0)
                       ? starter
                       : (openings[0] == openings[1] ? static_cast<int>(rng.uniform(2))
                                                     : static_cast<int>(openings[1] > openings[0]));
        history.push_back({EventType::first_player, round, side, -1, open_discard});
        broadcast();

        for (;; side = 1 - side) {
            ++turn_id;
            if (stock.empty()) {
                if (discards.size() <= 1) {
                    throw std::logic_error("cannot recycle with <=1 discard");
                }
                int top_card = pop_card(discards);
                stock.swap(discards);
                discards.push_back(top_card);
                stock_counts.fill(0);
                for (int r : stock) ++stock_counts[rank_index(r)];
                recycled = true;
                for (int i = 0; i < kNumRanks; ++i) {
                    unseen[i] = hidden_counts[i] + stock_counts[i];
                }
                rng.shuffle(stock);
                history.push_back({EventType::recycle, round});
            }

            Action move = ask(side, Phase::pile);
            bool drew = (move.kind == Kind::draw);
            int x = drew ? pop_card(stock) : pop_card(discards);
            if (drew) {
                int idx = rank_index(x);
                if (--stock_counts[idx] < 0) throw std::logic_error("invalid stock_counts on draw");
                if (!recycled) {
                    if (--hidden_counts[idx] < 0) {
                        throw std::logic_error("invalid hidden_counts on draw");
                    }
                }
                if (--unseen[idx] < 0) throw std::logic_error("invalid unseen on draw");
                move = ask(side, Phase::drawn, x);
            }

            int k = move.slot;
            bool blind = (boards[side][k] == kHidden);
            int old = reveal(side, k);
            if (move.kind == Kind::reject) {
                discards.push_back(x);
            } else {
                discards.push_back(old);
                boards[side][k] = x;
            }
            history.push_back({EventType::move, round, side, k, x, old, move.kind});
            clear_column(side, k - k % 3);

            quiet = blind ? 0 : quiet + 1;

            if (closer >= 0) {
                broadcast();
                break;
            }
            if (count_hidden(boards[side]) == 0) {
                closer = side;
                history.push_back({EventType::closing, round, side});
            }
            broadcast();
            if (quiet >= limits.max_quiet_turns) {
                return {Status::stalled_round, scores, nround + 1};
            }
        }

        // End of round: reveal all remaining hidden cards, apply mandatory vertical clears, score.
        std::array<int, 2> pts{};
        for (int s = 0; s < 2; ++s) {
            for (int k = 0; k < kBoardSize; ++k) {
                if (boards[s][k] == kHidden) {
                    int val = reveal(s, k);
                    history.push_back({EventType::final_flip, round, s, k, val});
                }
            }
            for (int col = 0; col < kBoardSize; col += 3) clear_column(s, col);
            for (int cell : boards[s]) {
                if (cell != kEmptySlot) pts[s] += cell;
            }
        }
        // Official rule: positive-only closer doubling, including ties.
        if (pts[closer] > 0 && pts[closer] >= pts[1 - closer]) {
            pts[closer] *= 2;
        }
        history.push_back(
            {EventType::score, round, closer, -1, kEmptyCard, kEmptyCard, Kind::reveal, pts});
        scores[0] += pts[0];
        scores[1] += pts[1];
        broadcast();

        if (std::max(scores[0], scores[1]) >= kMatchTarget) {
            return {Status::finished, scores, nround + 1};
        }
        starter = closer;
    }

    return {Status::stalled_match, scores, limits.max_rounds};
}

inline Outcome match(const Bot& a, const Bot& b, uint64_t seed,
                     const Observers* observers = nullptr, Limits limits = {}) {
    return resume_match(a, b, seed, {}, -1, observers, limits);
}

// ============================================================================
// Exact final-reveal column expectation helper (usable by baselines & policies)
// ============================================================================

inline double final_column_ev(int c0, int c1, int c2, const Counts& h_counts, int h_n,
                              double h_mean) {
    if (c0 == kEmptySlot) return 0.0;
    int vals[3] = {c0, c1, c2};
    int nh = 0;
    int exp_vals[3]{};
    int ne = 0;
    for (int v : vals) {
        if (v == kHidden) {
            ++nh;
        } else {
            exp_vals[ne++] = v;
        }
    }
    if (nh == 0) {
        if (exp_vals[0] == exp_vals[1] && exp_vals[1] == exp_vals[2]) return 0.0;
        return static_cast<double>(exp_vals[0] + exp_vals[1] + exp_vals[2]);
    }
    if (nh == 1) {
        int u = exp_vals[0];
        int v = exp_vals[1];
        double base = static_cast<double>(u + v) + h_mean;
        if (u == v && h_n > 0) {
            double p_clear = static_cast<double>(h_counts[rank_index(u)]) / h_n;
            base -= p_clear * 3.0 * static_cast<double>(u);
        }
        return base;
    }
    if (nh == 2) {
        int u = exp_vals[0];
        double base = static_cast<double>(u) + 2.0 * h_mean;
        if (h_n >= 2) {
            int cu = h_counts[rank_index(u)];
            if (cu >= 2) {
                double p2 = (static_cast<double>(cu) * (cu - 1)) /
                            (static_cast<double>(h_n) * (h_n - 1));
                base -= p2 * 3.0 * static_cast<double>(u);
            }
        }
        return base;
    }
    // nh == 3
    double base = 3.0 * h_mean;
    if (h_n >= 3) {
        double denom = static_cast<double>(h_n) * (h_n - 1) * (h_n - 2);
        for (int i = 0; i < kNumRanks; ++i) {
            int c = h_counts[i];
            if (c >= 3) {
                double p3 = (static_cast<double>(c) * (c - 1) * (c - 2)) / denom;
                base -= p3 * 3.0 * static_cast<double>(i - 2);
            }
        }
    }
    return base;
}

// ============================================================================
// Built-in bug-fixed v1 baseline policies
// ============================================================================

namespace detail {

struct ClassicParams {
    double tempo = 0.0;
    double pair_weight = 0.27;
    bool guard = true;
    bool denial = true;
    bool split = false;
    bool mirror = false;
    bool counter = false;
    bool guide = false;
    bool voluntary_escape = false;
};

inline ClassicParams classic_params(const std::string& name) {
    ClassicParams p;
    if (name == "patient") {
        p.tempo = 0.0;
    } else if (name == "v1") {
        p.tempo = 0.0;
        p.guide = true;
    } else if (name == "v1-voluntary") {
        p.tempo = 0.0;
        p.guide = true;
        p.voluntary_escape = true;
    } else if (name == "split") {
        p.tempo = 2.0;
        p.split = true;
    } else if (name == "mirror") {
        p.tempo = 0.0;
        p.mirror = true;
    } else if (name == "mirror-counter") {
        p.tempo = 0.0;
        p.mirror = true;
        p.counter = true;
    } else if (name == "brisk") {
        p.tempo = 5.0;
    } else if (name == "tactical") {
        p.tempo = 2.0;
    } else if (name == "counter") {
        p.tempo = 0.0;
        p.counter = true;
    } else if (name == "greedy") {
        p.tempo = 0.0;
        p.guard = false;
        p.pair_weight = 0.0;
        p.denial = false;
    } else {
        throw std::runtime_error("unknown baseline policy: " + name);
    }
    return p;
}

struct SafeSlots {
    int high = -3;
    int high_slot = -1;
    int blind = -1;
    int flip = -1;
    bool safe = false;
};

// Fixed safe_slots(): when high < 7, ordinary turns target blind (never high_slot),
// so a paired/opponent-paired high card < 7 no longer falsely disables safe_slots.
inline SafeSlots safe_slots(const Grid& g, const Grid& other) {
    SafeSlots s;
    for (int x : g) {
        if (x < kHidden) s.high = std::max(s.high, x);
    }
    int best_neighbors = -1;
    for (int k = 0; k < kBoardSize; ++k) {
        int c = k - k % 3;
        int v = g[k];
        int a = g[c + (k % 3 + 1) % 3];
        int b = g[c + (k % 3 + 2) % 3];
        if (v == kHidden && (a != b || a == kHidden)) {
            if (s.blind < 0) s.blind = k;
            int sum = (a < kHidden ? std::max(0, a) : 0) + (b < kHidden ? std::max(0, b) : 0);
            if (sum > best_neighbors) {
                best_neighbors = sum;
                s.flip = k;
            }
        }
        if (v == s.high && a != v && b != v && !has_positive_pair(other, v) && s.high_slot < 0) {
            s.high_slot = k;
        }
    }
    s.safe = (s.blind >= 0) && (s.high < 7 || s.high_slot >= 0);
    return s;
}

inline bool ordinary_rank(int x, const Grid& g, const Grid& other) {
    return !matches_exposed(g, x) && !has_positive_pair(other, x);
}

struct ScoredMove {
    int slot = -1;
    bool flip = false;
    double value = -1e18;
};

inline Action choose_classic(const View& v, const ClassicParams& base_p, bool force_stock,
                             bool force_reveal) {
    const Grid& own = v.me_board();
    const Grid& opp = v.opp_board();
    const bool final_reply = (v.closer >= 0);
    const int unknown = count_hidden(own);

    ClassicParams p = base_p;
    if (force_stock) p.guard = false;

    const double h_mean = v.mean_hidden();
    const int h_n = count_sum(v.hidden_counts);
    const int h_sum = weighted_sum(v.hidden_counts);
    const int s_n = count_sum(v.stock_counts);

    const double own_total = expected_board_sum(own, h_mean);
    const double opp_total = expected_board_sum(opp, h_mean);
    const double tempo = final_reply ? 0.0 : p.tempo;
    const double pair_weight = final_reply ? 0.0 : p.pair_weight;

    std::array<double, kNumRanks> feed{};
    std::array<double, kNumRanks> opponent_clear_gain{};
    std::array<bool, kNumRanks> opponent_pair{};
    if (p.denial && !final_reply) {
        for (int col = 0; col < kBoardSize; col += 3) {
            if (opp[col] == kEmptySlot) continue;
            for (int j = 0; j < 3; ++j) {
                int a = opp[col + (j + 1) % 3];
                int b = opp[col + (j + 2) % 3];
                int old = opp[col + j];
                if (a == b && a < kHidden && a != kEmptySlot) {
                    double gain = (old == kHidden ? h_mean : static_cast<double>(old)) + 2.0 * a;
                    int idx = rank_index(a);
                    feed[idx] = std::max(feed[idx], 0.7 * (gain - 4.0));
                    opponent_pair[idx] = true;
                    opponent_clear_gain[idx] = std::max(opponent_clear_gain[idx], gain);
                }
            }
        }
    }

    auto close_adjust = [&](bool closes, double after, double reply_gain = 5.0) -> double {
        if (!p.guard || !closes || final_reply) return 0.0;
        double margin = opp_total - reply_gain - after;
        return std::clamp(0.7 * margin, -12.0, 8.0) -
               std::clamp(after, 0.0, 12.0) * std::clamp((6.0 - margin) / 12.0, 0.0, 1.0);
    };

    auto eval_card = [&](int x, bool from_stock, const Counts& cur_h, int cur_hn, int cur_hsum,
                         const Counts& cur_s) -> ScoredMove {
        const double cur_hmean = (cur_hn > 0) ? static_cast<double>(cur_hsum) / cur_hn : h_mean;
        double cur_blind_feed = 0.0;
        if (cur_hn > 0) {
            for (int i = 0; i < kNumRanks; ++i) cur_blind_feed += cur_h[i] * feed[i];
            cur_blind_feed /= static_cast<double>(cur_hn);
        }

        ScoredMove best;
        auto offer = [&](int slot, bool flip, double val) {
            if (val > best.value) best = {slot, flip, val};
        };

        for (int k = 0; k < kBoardSize; ++k) {
            int old = own[k];
            if (old == kEmptySlot) continue;
            bool blind = (old == kHidden);
            if (force_reveal && !blind) continue;
            bool closes = blind && (unknown == 1);
            int col = k - k % 3;
            int a = own[col + (k % 3 + 1) % 3];
            int b = own[col + (k % 3 + 2) % 3];

            auto pair_value = [&](int val, int rem_copies) -> double {
                if (val == kHidden || val == kEmptySlot || val <= 0 || rem_copies <= 0) return 0.0;
                double w = pair_weight;
                if (p.mirror && !final_reply && opponent_pair[rank_index(val)]) w += 0.50;
                return (val == a || val == b) ? w * (2.0 * val + cur_hmean) * (rem_copies / 10.0)
                                              : 0.0;
            };

            // Option 1: place x into slot k (take or exchange)
            if (final_reply) {
                double before_ev = final_column_ev(old, a, b, cur_h, cur_hn, cur_hmean);
                double after_ev = final_column_ev(x, a, b, cur_h, cur_hn, cur_hmean);
                offer(k, false, before_ev - after_ev);
            } else {
                bool clear = (a == x && b == x);
                double base = blind ? cur_hmean : static_cast<double>(old);
                double raw = base - static_cast<double>(x) + (clear ? 3.0 * x : 0.0);
                double cost = clear ? feed[rank_index(x)]
                                    : (blind ? cur_blind_feed : feed[rank_index(old)]);
                double reply_gain = 5.0;
                if (p.counter && clear && x > 0 && opponent_pair[rank_index(x)]) {
                    cost = std::max(0.0, opponent_clear_gain[rank_index(x)] - 4.0);
                    reply_gain = std::max(reply_gain, opponent_clear_gain[rank_index(x)]);
                }
                double old_pair = is_rank(old) ? pair_value(old, cur_s[rank_index(old)]) : 0.0;
                double new_pair =
                    (!clear && !closes && pair_weight > 0.0) ? pair_value(x, cur_s[rank_index(x)]) : 0.0;
                double val = raw + (blind ? tempo : 0.0) + (new_pair - old_pair) - cost +
                             close_adjust(closes, own_total - raw, reply_gain);
                offer(k, false, val);
            }

            // Option 2: reject drawn card x and flip hidden slot k
            if (!from_stock || !blind) continue;
            if (final_reply) {
                // On final reply, rejecting x and flipping a hidden slot produces the exact same
                // post-final_flip board as leaving it for final_flip (0 net change).
                offer(k, true, 0.0);
            } else {
                double clear_prob = 0.0;
                double raw = 0.0;
                double cost = feed[rank_index(x)];
                if (a == b && a < kHidden && cur_hn > 0) {
                    clear_prob = static_cast<double>(cur_h[rank_index(a)]) / cur_hn;
                    raw = clear_prob * 3.0 * a;
                    double clear_cost = feed[rank_index(a)];
                    if (p.counter && a > 0 && opponent_pair[rank_index(a)]) {
                        clear_cost = std::max(0.0, opponent_clear_gain[rank_index(a)] - 4.0);
                    }
                    cost += (clear_cost - cost) * clear_prob;
                }
                double pair_bonus = 0.0;
                if (!closes && a != b && cur_hn > 0) {
                    auto rem_after_reveal = [&](int r) {
                        return std::max(0, cur_s[rank_index(r)] - (v.recycled ? 0 : 1));
                    };
                    if (a < kHidden) {
                        pair_bonus += pair_value(a, rem_after_reveal(a)) *
                                      static_cast<double>(cur_h[rank_index(a)]) / cur_hn;
                    }
                    if (b < kHidden) {
                        pair_bonus += pair_value(b, rem_after_reveal(b)) *
                                      static_cast<double>(cur_h[rank_index(b)]) / cur_hn;
                    }
                }
                double closing = close_adjust(closes, own_total - raw);
                if (p.counter && closes && clear_prob > 0.0 && a > 0 &&
                    opponent_pair[rank_index(a)]) {
                    double known_sum = own_total - h_mean;
                    double on_clear = close_adjust(
                        true, known_sum - 2.0 * a,
                        std::max(5.0, opponent_clear_gain[rank_index(a)]));
                    closing = clear_prob * on_clear;
                    if (clear_prob < 1.0) {
                        double miss_mean = (cur_hmean - clear_prob * a) / (1.0 - clear_prob);
                        closing += (1.0 - clear_prob) * close_adjust(true, known_sum + miss_mean);
                    }
                }
                offer(k, true, tempo + raw + pair_bonus - cost + closing);
            }
        }
        return best;
    };

    if (v.phase == Phase::drawn) {
        ScoredMove m = eval_card(v.drawn, true, v.hidden_counts, h_n, h_sum, v.stock_counts);
        return {m.flip ? Kind::reject : Kind::exchange, m.slot};
    }

    // Phase::pile
    if (v.stock_size <= 0 || s_n <= 0) {
        ScoredMove disc = eval_card(v.top(), false, v.hidden_counts, h_n, h_sum, v.stock_counts);
        return {Kind::take, disc.slot};
    }
    if (force_stock) {
        return {Kind::draw, -1};
    }

    ScoredMove disc = eval_card(v.top(), false, v.hidden_counts, h_n, h_sum, v.stock_counts);
    double stock_ev = 0.0;
    for (int i = 0; i < kNumRanks; ++i) {
        if (v.stock_counts[i] <= 0) continue;
        Counts next_s = v.stock_counts;
        --next_s[i];
        Counts next_h = v.hidden_counts;
        int next_hn = h_n;
        int next_hsum = h_sum;
        if (!v.recycled) {
            --next_h[i];
            --next_hn;
            next_hsum -= (i - 2);
        }
        ScoredMove m = eval_card(i - 2, true, next_h, next_hn, next_hsum, next_s);
        stock_ev += (static_cast<double>(v.stock_counts[i]) / s_n) * m.value;
    }

    if (disc.value > stock_ev + 1e-9) {
        return {Kind::take, disc.slot};
    }
    return {Kind::draw, -1};
}

}  // namespace detail

inline std::vector<std::string> baseline_names() {
    return {"patient", "v1", "v1-voluntary", "split", "mirror", "mirror-counter", "brisk"};
}

inline bool is_baseline_name(const std::string& name) {
    return name == "patient" || name == "v1" || name == "v1-voluntary" || name == "split" ||
           name == "mirror" || name == "mirror-counter" || name == "brisk" ||
           name == "tactical" || name == "counter" || name == "greedy";
}

inline Action classic(const View& v, const std::string& name) {
    detail::ClassicParams p = detail::classic_params(name);

    if (v.phase == Phase::opening) {
        const Grid& g = v.me_board();
        if (p.split) {
            if (g[0] == kHidden) return {Kind::reveal, 0};
            if (g[3] == kHidden) return {Kind::reveal, 3};
        }
        for (int k = 0; k < kBoardSize; ++k) {
            if (g[k] == kHidden) return {Kind::reveal, k};
        }
        throw std::logic_error("no hidden slot in opening phase");
    }

    const bool stock = (v.phase == Phase::drawn);
    const bool reply = (v.closer >= 0);
    const Grid& g = v.me_board();
    const Grid& other = v.opp_board();
    const int h = count_hidden(g);
    const int o = count_hidden(other);
    const bool escape = p.voluntary_escape && !reply && v.quiet >= 24;
    const bool force_reveal = p.voluntary_escape && !reply && v.quiet >= 48 && h > 0;

    if (escape) {
        if (!stock) {
            if (v.stock_size > 0) return {Kind::draw, -1};
        } else {
            return detail::choose_classic(v, p, true, force_reveal);
        }
    }

    const int x = stock ? v.drawn : v.top();
    if (p.guide && !reply && !escape && h >= 3 && o >= 3) {
        auto s = detail::safe_slots(g, other);
        if (s.safe && detail::ordinary_rank(x, g, other)) {
            int target = (s.high >= 7) ? s.high_slot : s.blind;
            if (stock) {
                return (x <= 2) ? Action{Kind::exchange, target} : Action{Kind::reject, s.flip};
            }
            if (x <= 1 || (x == 2 && s.high >= 9)) {
                return {Kind::take, target};
            }
            if (v.stock_size > 0) return {Kind::draw, -1};
        }
    }

    if (p.guide && !reply && !escape && h == 2 && o >= 2) {
        double mu = v.mean_hidden();
        double own_est = expected_board_sum(g, mu);
        if (own_est > 0.0 && own_est + 8.0 >= expected_board_sum(other, mu)) {
            p.tempo = -4.0;
        }
    }

    return detail::choose_classic(v, p, false, false);
}

inline Bot baseline(const std::string& name) {
    // Validate name eagerly so invalid names fail fast.
    (void)detail::classic_params(name);
    return [name](const View& v) { return classic(v, name); };
}

// ============================================================================
// Paired-deal runner with Welford paired SE and 95% confidence margin
// ============================================================================

struct MatchRecord {
    uint64_t seed = 0;
    int seat = 0;
    Status status = Status::finished;
    int own_total = 0;
    int other_total = 0;
    int rounds = 0;

    const char* outcome_str() const {
        if (status == Status::stalled_match) return "stalled_match";
        if (status == Status::stalled_round) return "stalled_round";
        if (own_total < other_total) return "win";
        if (own_total == other_total) return "tie";
        return "loss";
    }
};

struct RunResult {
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
    std::vector<MatchRecord> records;

    long long stalls() const { return stalled_rounds + stalled_matches; }
};

inline RunResult run(const Bot& a, const Bot& b, int pairs, uint64_t first_seed,
                     Limits limits = {}) {
    if (pairs < 1) {
        throw std::invalid_argument("pairs must be >= 1");
    }
    RunResult out;
    out.pairs = pairs;
    out.matches = static_cast<long long>(pairs) * 2;
    out.records.reserve(static_cast<size_t>(out.matches));

    double mean = 0.0;
    double m2 = 0.0;

    for (int k = 0; k < pairs; ++k) {
        uint64_t deal_seed = first_seed + static_cast<uint64_t>(k);
        double block = 0.0;
        for (int seat = 0; seat < 2; ++seat) {
            Outcome r = (seat == 0) ? match(a, b, mix64(deal_seed), nullptr, limits)
                                    : match(b, a, mix64(deal_seed), nullptr, limits);
            int mine = r.scores[seat];
            int theirs = r.scores[1 - seat];
            out.records.push_back({deal_seed, seat, r.status, mine, theirs, r.rounds});
            if (r.status == Status::stalled_round) {
                ++out.stalled_rounds;
            } else if (r.status == Status::stalled_match) {
                ++out.stalled_matches;
            } else if (mine < theirs) {
                ++out.wins;
                block += 1.0;
            } else if (mine == theirs) {
                ++out.ties;
                block += 0.5;
            } else {
                ++out.losses;
            }
        }
        double pair_score = block * 0.5;
        double delta = pair_score - mean;
        mean += delta / static_cast<double>(k + 1);
        double delta2 = pair_score - mean;
        m2 += delta * delta2;
    }

    out.win_share = mean;
    long long completed = out.wins + out.ties + out.losses;
    out.completed_share =
        (completed > 0)
            ? (static_cast<double>(out.wins) + 0.5 * static_cast<double>(out.ties)) /
                  static_cast<double>(completed)
            : std::numeric_limits<double>::quiet_NaN();
    if (pairs >= 2) {
        double var = m2 / static_cast<double>(pairs - 1);
        out.se = std::sqrt(var / static_cast<double>(pairs));
        out.margin95 = 1.96 * out.se;
    }
    return out;
}

}  // namespace skyjo
