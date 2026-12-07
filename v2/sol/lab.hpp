#pragma once
#include "plain.hpp"
#include "final_reply.hpp"

namespace lab {
using arena::Action;
using arena::Kind;
using arena::Phase;
using arena::View;

struct Config {
    int scope = 1;
    int visible = 1;
    int visible2high = 9;
    int keep = 2;
    int high = 7;
    int min_own = 3;
    int min_other = 3;
    int pair_min = 4;
    int pair_cost = 0;
    int clear_min = 4;
    int feed_rule = 1;
    int protect = 1;
    int opening = 0;
    int blind = 0;
    int buffer = 0;
    int force_quiet = 0;
    int expose_style = 0;
    int pair_max = 12;
    int shared_clear = -1;
    int exact_last = 0;
};

inline int holes(const Grid& g) {
    return int(count(g.begin(), g.end(), hidden));
}

inline int pair_count(int a, int b, int x) {
    return (a == x) + (b == x);
}

inline pair<int,int> neighbors(const Grid& g, int k) {
    int c = k - k % 3;
    return {g[c + (k % 3 + 1) % 3], g[c + (k % 3 + 2) % 3]};
}

inline double pair_gain(const Grid& other, int x) {
    if (x < 0 || x > 12) return 0;
    double best = 0;
    for (int k = 0; k < 12; ++k) {
        auto [a,b] = neighbors(other, k);
        if (a == x && b == x) best = max(best, 2.0*x + (other[k] == hidden ? 5 : other[k]));
    }
    return best;
}

inline double feed(const Grid& other, int x, int mode) {
    double clear = pair_gain(other, x);
    if (mode == 0) return clear > 0 ? 100 : 0;
    double raw = clear;
    if (mode >= 2) {
        int high = 5;
        for (int k = 0; k < 12; ++k) {
            int old = other[k];
            if (old <= high || old >= hidden) continue;
            auto [a,b] = neighbors(other, k);
            if (a != old && b != old) high = old;
        }
        raw = max(raw, double(high-x));
    }
    return max(0.0, raw - 5) * (mode == 3 ? 0.5 : 1.0);
}

struct Early {
    int high = -3;
    int high_slot = -1;
    int blind_slot = -1;
    int flip = -1;
};

inline Early destinations(const View& v, const Config& c) {
    Early e;
    int best_flip = -100;
    int best_blind = -100;
    double highest = -100;
    for (int k = 0; k < 12; ++k) {
        int old = v.own()[k];
        if (old == empty_slot) continue;
        auto [a,b] = neighbors(v.own(), k);
        bool pair = a == b && a != hidden;
        int sum = (a < hidden ? max(0,a) : 0) + (b < hidden ? max(0,b) : 0);
        if (old == hidden) {
            int flip_score = sum;
            if (pair) flip_score += a >= 0 ? (c.blind == 4 ? 10 : -40) : -80;
            if (c.blind == 5) flip_score = -sum - (pair ? 40 : 0);
            if (flip_score > best_flip) {
                best_flip = flip_score;
                e.flip = k;
            }
            int target_score = 0;
            if (c.blind == 1) target_score = sum;
            if (c.blind == 2) target_score = -sum;
            if (c.blind == 3) target_score = 5*(a == hidden) + 5*(b == hidden);
            if (pair) target_score -= 60;
            if (target_score > best_blind) {
                best_blind = target_score;
                e.blind_slot = k;
            }
            continue;
        }
        bool protect = c.protect == 1 || (c.protect == 2 && old >= 4) ||
                       (c.protect == 3 && old <= 6);
        if (protect && (a == old || b == old)) continue;
        double value = old - feed(v.opp(), old, c.feed_rule);
        if (value > highest) {
            highest = value;
            e.high = old;
            e.high_slot = k;
        }
    }
    return e;
}

inline int tactical_target(const View& v, const Config& c, int x, int ordinary) {
    double best = -1e9;
    int target = ordinary;
    for (int k = 0; k < 12; ++k) {
        int old = v.own()[k];
        if (old == empty_slot || old == x) continue;
        auto [a,b] = neighbors(v.own(), k);
        int matches = pair_count(a,b,x);
        if (!matches) continue;
        double replacement = old == hidden ? 5 : old;
        if (matches == 2) {
            double benefit = replacement + 2*x - feed(v.opp(), x, c.feed_rule);
            int target_gain = c.shared_clear >= 0 && pair_gain(v.opp(), x) > 0
                ? c.shared_clear : c.clear_min;
            if (benefit >= target_gain && 30+benefit > best) {
                best = 30+benefit;
                target = k;
            }
        } else if (x >= c.pair_min && x <= c.pair_max && replacement-x >= -c.pair_cost &&
                   (old == hidden || !(a == old || b == old))) {
            double benefit = replacement-x + 0.35*(2*x+5)
                             - (old == hidden ? 0 : feed(v.opp(), old, c.feed_rule));
            if (benefit >= 1 && benefit > best) {
                best = benefit;
                target = k;
            }
        }
    }
    if (target != ordinary && ordinary >= 0 && best < 30) {
        int old = v.own()[ordinary];
        double common = (old == hidden ? 5 : old) - x -
                        (old == hidden ? 0 : feed(v.opp(), old, c.feed_rule));
        if (common > best) return ordinary;
    }
    return target;
}

inline int quiet_count(const View& v) {
    int seen[2]{};
    int quiet = 0;
    auto first = v.history.end();
    while (first != v.history.begin() && (first-1)->round == v.round) --first;
    for (; first != v.history.end(); ++first) {
        const auto& event = *first;
        if (event.type == arena::EventType::opening) seen[event.actor] |= 1 << event.slot;
        if (event.type != arena::EventType::move) continue;
        int bit = 1 << event.slot;
        quiet = (seen[event.actor] & bit) ? quiet+1 : 0;
        seen[event.actor] |= bit;
    }
    return quiet;
}

inline Action fallback(const View& v, const Config& c, bool force = false) {
    if (c.buffer == 0 && !force)
        return sol_final::override_move(v, arena::classic(v, "v1"), c.exact_last);
    bool stock = v.phase == Phase::drawn;
    Policy policy_here = policy("patient");
    Counts counts = v.unseen;
    int x = stock ? v.drawn : v.top();
    if (stock) ++counts[x+2];
    if (force) {
        policy_here.tempo = 100;
        policy_here.guard = false;
    } else if (v.closer < 0 && holes(v.own()) <= 2 && holes(v.opp()) >= 2) {
        double mean = mean_hidden(counts);
        double own = total(v.own(), mean);
        double opp = total(v.opp(), mean);
        if (own > 0 && own + 8 >= opp) policy_here.tempo = c.buffer;
    }
    auto best = choose(v.own(), v.opp(), counts, v.top(), policy_here, v.closer >= 0, stock);
    if (!stock) {
        if (best.take_discard) return {Kind::take, best.stock[x+2].slot};
        return {Kind::draw};
    }
    auto m = best.stock[x+2];
    return {m.flip ? Kind::reject : Kind::exchange, m.slot};
}

inline Action table(const View& v, const Config& c) {
    if (v.phase == Phase::opening) {
        int k = 0;
        while (v.own()[k] != hidden) ++k;
        if (c.opening && k == 1 && v.own()[0] <= c.opening - 2) k = 3;
        return {Kind::reveal, k};
    }
    if (c.force_quiet && v.closer < 0 && v.turn > c.force_quiet &&
        quiet_count(v) >= c.force_quiet) return fallback(v, c, true);
    if (v.closer >= 0 || holes(v.own()) < c.min_own || holes(v.opp()) < c.min_other)
        return fallback(v, c);

    bool stock = v.phase == Phase::drawn;
    int x = stock ? v.drawn : v.top();
    if (c.scope == 0) {
        auto s = safe_slots(v.own(), v.opp());
        if (!s.safe || !ordinary_rank(x,v.own(),v.opp())) return fallback(v,c);
        int k = s.high >= c.high ? s.high_slot : s.blind;
        if (stock) return x <= c.keep ? Action{Kind::exchange,k} : Action{Kind::reject,s.flip};
        return x <= c.visible || (x == c.visible+1 && s.high >= c.visible2high)
            ? Action{Kind::take,k} : Action{Kind::draw};
    }
    Early e = destinations(v,c);
    int requirement = c.high;
    if (c.expose_style == 1) requirement = max(3, c.high + x);
    if (c.expose_style == 2) requirement = max(3, c.high + x - 1);
    if (c.expose_style == 3 && stock) --requirement;
    if (c.expose_style == 4 && !stock) --requirement;
    if (c.expose_style == 5 || c.expose_style == 6) {
        double delta = total(v.own(),5) - total(v.opp(),5);
        int adjustment = delta > 8 ? -1 : delta < -8 ? 2 : 0;
        requirement += c.expose_style == 5 ? adjustment : -adjustment;
    }
    if (c.expose_style == 7) {
        int delta = holes(v.own()) - holes(v.opp());
        requirement += delta >= 2 ? 2 : delta <= -2 ? -1 : 0;
    }
    if (c.expose_style == 8 && v.turn <= 10) ++requirement;
    int k = e.high >= requirement ? e.high_slot : e.blind_slot;
    if (stock && x > c.keep) k = -1;
    if (!stock && x > c.visible && (x != c.visible+1 || e.high < c.visible2high)) k = -1;
    if (k >= 0 && v.own()[k] == hidden) {
        auto [a,b] = neighbors(v.own(), k);
        if (x < 0 && a == x && b == x && e.high_slot >= 0) k = e.high_slot;
    }
    if (c.scope == 2 && !ordinary_rank(x,v.own(),v.opp())) return fallback(v,c);
    k = tactical_target(v,c,x,k);
    if (k >= 0) return {stock ? Kind::exchange : Kind::take,k};
    return stock ? Action{Kind::reject,e.flip} : Action{Kind::draw};
}

inline arena::Bot bot(const string& name, int argc, char** argv) {
    if (name != "table" && name != "plain") throw runtime_error("unknown bot");
    Config c;
    sol_plain::EndConfig end;
    if (name == "plain") {
        c.high = 4;
        c.pair_min = 0;
        c.force_quiet = 24;
        int mask = 15;
        int* fields[] = {&end.buffer, &end.close_bonus, &end.close_penalty,
                         &end.feed_pct, &end.pair_pct, &end.match_points,
                         &end.stock_bias, &end.source, &c.min_own, &c.min_other,
                         &c.high, &c.pair_min, &c.force_quiet, &c.visible2high, &mask,
                         &end.close_style, &end.reserve, &c.exact_last, &c.expose_style,
                         &c.pair_max, &c.shared_clear, &c.visible, &c.blind, &c.protect};
        if (argc > int(sizeof(fields)/sizeof(fields[0]))) throw runtime_error("too many arguments");
        for (int i = 0; i < argc; ++i) *fields[i] = stoi(argv[i]);
        return [c,end,mask](const View& v) {
            if (v.phase == Phase::opening) return table(v,c);
            bool force = c.force_quiet && v.closer < 0 && v.turn > c.force_quiet &&
                         quiet_count(v) >= c.force_quiet;
            if ((force && (mask & 8)) || (v.closer >= 0 && (mask & 1)) ||
                (v.closer < 0 && !force &&
                 ((holes(v.own()) < c.min_own && (mask & 2)) ||
                  (holes(v.opp()) < c.min_other && (mask & 4)))))
                return sol_final::override_move(v, sol_plain::Endgame(v,end,force).move(), c.exact_last);
            return table(v,c);
        };
    }
    int* fields[] = {&c.scope, &c.visible, &c.visible2high, &c.keep, &c.high,
                     &c.min_own, &c.min_other, &c.pair_min, &c.pair_cost, &c.clear_min,
                     &c.feed_rule, &c.protect, &c.opening, &c.blind, &c.buffer, &c.force_quiet,
                     &c.expose_style, &c.pair_max, &c.shared_clear, &c.exact_last};
    if (argc > int(sizeof(fields)/sizeof(fields[0]))) throw runtime_error("too many arguments");
    for (int i = 0; i < argc; ++i) *fields[i] = stoi(argv[i]);
    return [c](const View& v) {return table(v,c);};
}
}  // namespace lab
