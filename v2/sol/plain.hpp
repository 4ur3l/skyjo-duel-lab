#pragma once

namespace sol_plain {
using arena::Action;
using arena::Kind;
using arena::Phase;
using arena::View;

struct EndConfig {
    int buffer = -3;
    int close_bonus = 7;
    int close_penalty = 10;
    int feed_pct = 70;
    int pair_pct = 25;
    int match_points = 16;
    int stock_bias = 0;
    int source = 0;
    int close_style = 0;
    int reserve = 8;
};

struct Site {
    int old, a, b;
};

struct Choice {
    Action action{Kind::draw};
    double merit = -1e20;

    void consider(Action next, double value) {
        if (value > merit + 1e-9) {
            action = next;
            merit = value;
        }
    }
};

struct Endgame {
    const View& v;
    const EndConfig& c;
    bool forced;
    int own_h = 0, opp_h = 0, own_high = 5, opp_high = 5;
    double own = 0, opp = 0;
    double average_feed = 0;
    array<Site, 12> slots{};
    array<double, 15> feeds{};
    array<double, 15> opp_clear{};
    array<double, 15> own_clear{};

    Endgame(const View& view, const EndConfig& config, bool force)
        : v(view), c(config), forced(force) {
        for (int k = 0; k < 12; ++k) {
            int col = k - k % 3;
            int j1 = col + (k % 3 + 1) % 3;
            int j2 = col + (k % 3 + 2) % 3;
            int old = v.own()[k], theirs = v.opp()[k];
            slots[k] = {old, v.own()[j1], v.own()[j2]};
            own_h += old == hidden;
            opp_h += theirs == hidden;
            if (old != empty_slot) own += estimate(old);
            if (theirs != empty_slot) opp += estimate(theirs);
            if (old < hidden) own_high = max(own_high, old);
            if (theirs < hidden) opp_high = max(opp_high, theirs);
            if (theirs == empty_slot || v.opp()[j1] != v.opp()[j2]) continue;
            int rank = v.opp()[j1];
            if (rank >= 0 && rank <= 12)
                opp_clear[rank+2] = max(opp_clear[rank+2], estimate(theirs) + 2*rank);
        }
        for (Site s : slots) {
            if (s.a == s.b && s.a >= 0 && s.a < hidden && s.old != empty_slot)
                own_clear[s.a+2] = max(own_clear[s.a+2], estimate(s.old) + 2*s.a);
        }
        if (v.closer >= 0) return;
        for (int i = 0; i < 15; ++i) {
            feeds[i] = c.feed_pct * 0.01 * max(0.0, opp_clear[i] - 4);
            average_feed += feeds[i] * (i == 0 ? 0.033333 : i == 2 ? 0.10 : 0.0666667);
        }
    }

    static double estimate(int x) { return x == hidden ? 5 : x; }

    double pair_value(Site s, int x) const {
        if (x < 0 || x >= hidden || (s.a != x && s.b != x)) return 0;
        return c.pair_pct * 0.01 * (2*x + (s.a == x ? estimate(s.b) : estimate(s.a)));
    }

    double speed() const {
        if (forced || v.closer >= 0) return 0;
        if (own_h == 2 && opp_h >= 2 && own > 0 && own + c.reserve >= opp) return c.buffer;
        return 0;
    }

    static double soft_chance(double x, double half_width) {
        return clamp(0.5 + 0.5*x/half_width, 0.0, 1.0);
    }

    double match_bonus(double after, double reply, double double_prob, double uncertainty) const {
        if (!c.match_points) return 0;
        double us = v.scores[v.me] + after;
        double them = v.scores[1-v.me] + reply;
        double bonus = 0;
        for (int doubled = 0; doubled < 2; ++doubled) {
            double own_total = us + (doubled ? max(0.0, after) : 0);
            double chance_end = soft_chance(max(own_total, them) - 99.5, uncertainty);
            double chance_win = soft_chance(them - own_total, uncertainty);
            bonus += (doubled ? double_prob : 1-double_prob) *
                     c.match_points * chance_end * (2*chance_win-1);
        }
        return bonus;
    }

    double closes(double after, double costly_feed, bool uncertain) const {
        double reply_gain = max({3.0, .73*(opp_high-3), costly_feed});
        double reply = opp - reply_gain;
        double width = 5.0 + 1.0*min(6,opp_h) + (uncertain ? 3 : 0);
        double risk = soft_chance(after - reply, width);
        double lead_bonus = clamp(.55*(reply-after), -1.0*c.close_bonus, 1.0*c.close_bonus);
        if (c.close_style) {
            if (c.close_style == 1) reply = opp-5;
            double margin = reply-after;
            risk = clamp((6-margin)/12, 0.0, 1.0);
            lead_bonus = clamp(.7*margin, -12.0, double(c.close_bonus));
        }
        return lead_bonus - min(double(c.close_penalty), max(0.0, after)) * risk
               + match_bonus(after, reply, risk, width);
    }

    double reply_adjust(double after, bool uncertain, int extra_holes) const {
        if (opp <= 0) return 0;
        double raw_opp = opp;
        double band = uncertain ? 6 + 1.0*extra_holes : 0;
        double chance_double = band > 0 ? soft_chance(raw_opp + .5 - after, band)
                                        : double(after <= raw_opp);
        double own_score = v.scores[v.me] + after;
        double opp_score = v.scores[1-v.me] + raw_opp;
        double bonus = 0;
        if (c.match_points) {
            for (int doubled = 0; doubled < 2; ++doubled) {
                double them = opp_score + (doubled ? raw_opp : 0);
                double end = band > 0 ? soft_chance(max(own_score, them) - 99.5, band)
                                      : double(max(own_score, them) >= 100);
                double win = band > 0 ? soft_chance(them - own_score, band)
                                      : them > own_score ? 1 : them == own_score ? .5 : 0;
                bonus += (doubled ? chance_double : 1-chance_double) *
                         c.match_points * end * (2*win-1);
            }
        }
        return 0.65 * raw_opp * chance_double + bonus;
    }

    Choice best(int x, bool stock) const {
        Choice result;
        for (int k = 0; k < 12; ++k) {
            Site s = slots[k];
            if (s.old == empty_slot || (forced && s.old != hidden)) continue;
            bool blind = s.old == hidden;
            bool clears = s.a == x && s.b == x;
            bool close = blind && own_h == 1 && v.closer < 0;
            double raw = estimate(s.old) - x + (clears ? 3*x : 0);
            double opponent_feed = clears ? feeds[x+2] : blind ? average_feed : feeds[s.old+2];
            double out_clear = clears ? opp_clear[x+2] : blind ? average_feed : opp_clear[s.old+2];
            double merit = raw - opponent_feed + (blind ? speed() : 0);
            if (v.closer >= 0)
                merit += reply_adjust(own-raw, own_h > int(blind), own_h-int(blind));
            else if (close)
                merit += closes(own-raw, out_clear, false);
            else
                merit += (clears ? 0 : pair_value(s,x)) - pair_value(s,s.old);
            result.consider({stock ? Kind::exchange : Kind::take,k},merit);
            if (!stock || !blind) continue;
            constexpr double hit = 0.0666667;
            bool natural_clear = s.a == s.b && s.a != hidden;
            double flip_gain = natural_clear ? 3*s.a*hit : 0;
            double flip_feed = natural_clear
                ? (1-hit)*feeds[x+2] + hit*feeds[s.a+2] : feeds[x+2];
            merit = flip_gain - flip_feed + speed();
            if (v.closer >= 0)
                merit += reply_adjust(own-flip_gain, true, own_h);
            else if (close)
                merit += closes(own-flip_gain, opp_clear[x+2], true);
            else if (!natural_clear)
                merit += hit * (pair_value(s,s.a) + pair_value(s,s.b));
            result.consider({Kind::reject,k},merit);
        }
        return result;
    }

    double stock_merit() const {
        if (c.source == 0) {
            double stock = 0;
            for (int i = 0; i < 15; ++i) {
                double weight = i == 0 ? 1 : i == 2 ? 3 : 2;
                stock += weight*best(i-2,true).merit / 30;
            }
            return stock;
        }
        if (c.source == 1 || c.source == 4) {
            double stock = .2*best(-1,true).merit + .2*best(2,true).merit
                         + (4./15)*best(6,true).merit + (5./15)*best(10,true).merit;
            if (c.source == 4) return stock;
            for (int x = 0; x <= 12; ++x) {
                if (x == 2 || x == 6 || x == 10 || own_clear[x+2] <= 5) continue;
                double proxy = max(0.0, estimate(own_high) - x);
                stock += max(0.0, own_clear[x+2] - proxy - 5) / 15;
            }
            return stock;
        }
        if (c.source == 3) {
            return .333333*best(0,true).merit + .666667*best(7,true).merit;
        }
        if (c.source == 5) {
            return .2*best(-1,true).merit + (4./15)*best(3,true).merit +
                   (8./15)*best(9,true).merit;
        }
        double stock = max(2.0, .75*(own_high-3));
        for (double clear : own_clear) if (clear > stock) stock += (clear-stock)/15;
        if (v.closer >= 0) stock += reply_adjust(own-stock, true, own_h);
        return stock;
    }

    Action move() const {
        if (v.phase == Phase::drawn) return best(v.drawn,true).action;
        auto take = best(v.top(),false);
        return take.merit > stock_merit() + c.stock_bias ? take.action : Action{Kind::draw};
    }
};
}  // namespace sol_plain
