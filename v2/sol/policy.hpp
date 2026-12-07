#pragma once
#include "../arena.hpp"

namespace sol {
using arena::Action;
using arena::Kind;
using arena::Phase;
using arena::View;

struct Column {
    int old, a, b;
};

inline Column column(const Grid& board, int slot) {
    int start = slot - slot % 3;
    return {board[slot], board[start + (slot % 3 + 1) % 3],
            board[start + (slot % 3 + 2) % 3]};
}

inline int estimated(int rank) {
    return rank == hidden ? 5 : rank;
}

inline bool same_exposed(int a, int b) {
    return a == b && a < hidden;
}

inline int opponent_clear(const Grid& board, int rank) {
    if (rank < 0) return 0;
    int gain = 0;
    for (int slot = 0; slot < 12; ++slot) {
        const auto [old, a, b] = column(board, slot);
        if (a == rank && b == rank) gain = max(gain, estimated(old) + 2*rank);
    }
    return gain;
}

inline int ordinary_feed(const Grid& opponent, int rank) {
    return max(0, opponent_clear(opponent, rank) - 5);
}

inline bool quiet_round(const View& v) {
    constexpr int limit = 24;
    if (v.turn <= limit) return false;
    auto event = v.history.end();
    while (event != v.history.begin() && (event-1)->round == v.round) --event;
    int shown[2]{}, quiet = 0;
    for (; event != v.history.end(); ++event) {
        if (event->type == arena::EventType::opening) {
            shown[event->actor] |= 1 << event->slot;
        } else if (event->type == arena::EventType::move) {
            int bit = 1 << event->slot;
            quiet = shown[event->actor] & bit ? quiet+1 : 0;
            shown[event->actor] |= bit;
        }
    }
    return quiet >= limit;
}

inline Action early_move(const View& v) {
    const auto& board = v.own();
    const auto& opponent = v.opp();
    bool stock = v.phase == Phase::drawn;
    int incoming = stock ? v.drawn : v.top();
    int high = -1, blind = -1, flip = -1;
    int high_merit = -100, blind_merit = -100, flip_merit = -100;
    for (int slot = 0; slot < 12; ++slot) {
        const auto [old, a, b] = column(board, slot);
        if (old == empty_slot) continue;
        if (old == hidden) {
            bool pair = same_exposed(a, b);
            int place = pair ? -60 : 0;
            if (place > blind_merit) {
                blind = slot;
                blind_merit = place;
            }
            int reveal = (a < hidden ? max(0,a) : 0) + (b < hidden ? max(0,b) : 0);
            if (pair) reveal -= a >= 0 ? 40 : 80;
            if (reveal > flip_merit) {
                flip = slot;
                flip_merit = reveal;
            }
        } else if (a != old && b != old) {
            int merit = old - ordinary_feed(opponent, old);
            if (merit > high_merit) {
                high = slot;
                high_merit = merit;
            }
        }
    }

    int ordinary = -1;
    if (incoming <= (stock ? 2 : 1)) {
        ordinary = high >= 0 && board[high] >= 4 ? high : blind;
        auto [old, a, b] = column(board, ordinary);
        if (old == hidden && incoming < 0 && a == incoming && b == incoming && high >= 0)
            ordinary = high;
    }

    int target = ordinary;
    double best = -1e9;
    for (int slot = 0; slot < 12; ++slot) {
        const auto [old, a, b] = column(board, slot);
        if (old == empty_slot || old == incoming) continue;
        if (a == incoming && b == incoming) {
            double merit = estimated(old) + 2*incoming - ordinary_feed(opponent, incoming);
            if (merit >= 4 && 30+merit > best) {
                best = 30+merit;
                target = slot;
            }
        } else if ((a == incoming || b == incoming) && incoming >= 0 &&
                   estimated(old) >= incoming && (old == hidden || (a != old && b != old))) {
            double merit = estimated(old)-incoming + .35*(2*incoming+5)
                           - (old == hidden ? 0 : ordinary_feed(opponent, old));
            if (merit >= 1 && merit > best) {
                best = merit;
                target = slot;
            }
        }
    }
    if (target != ordinary && ordinary >= 0 && best < 30) {
        int old = board[ordinary];
        double normal = estimated(old)-incoming - (old == hidden ? 0 : ordinary_feed(opponent, old));
        if (normal > best) target = ordinary;
    }
    if (target >= 0) return {stock ? Kind::exchange : Kind::take, target};
    return stock ? Action{Kind::reject, flip} : Action{Kind::draw};
}

struct RatedAction {
    Action action{Kind::draw};
    double merit = -1e20;

    void consider(Action next, double value) {
        if (value > merit + 1e-9) {
            action = next;
            merit = value;
        }
    }
};

class LateRound {
    const View& v;
    bool forced;
    int own_hidden = 0, opp_hidden = 0;
    int own_total = 0, opp_total = 0;
    double average_feed = 0;
    array<double, 15> feed{};

    static double pair_value(Column s, int rank) {
        if (rank < 0 || rank >= hidden || (s.a != rank && s.b != rank)) return 0;
        return .15 * (2*rank + (s.a == rank ? estimated(s.b) : estimated(s.a)));
    }

    double reveal_value() const {
        if (forced || v.closer >= 0) return 0;
        if (own_hidden == 2 && opp_hidden >= 2 && own_total > 0 && own_total+8 >= opp_total)
            return -3;
        return 0;
    }

    double close_value(double after) const {
        double margin = opp_total - 5 - after;
        double doubling = clamp((6-margin)/12, 0.0, 1.0);
        return clamp(.7*margin, -12.0, 8.0) - clamp(after, 0.0, 30.0)*doubling;
    }

    double reply_value(double after, int remaining_hidden) const {
        if (opp_total <= 0) return 0;
        double chance = remaining_hidden
            ? clamp(.5 + .5*(opp_total + .5 - after)/(6+remaining_hidden), 0.0, 1.0)
            : double(after <= opp_total);
        return .65 * opp_total * chance;
    }

    RatedAction best(int incoming, bool stock) const {
        RatedAction result;
        for (int slot = 0; slot < 12; ++slot) {
            const auto s = column(v.own(), slot);
            if (s.old == empty_slot || (forced && s.old != hidden)) continue;
            bool blind = s.old == hidden;
            bool clears = s.a == incoming && s.b == incoming;
            bool closes = blind && own_hidden == 1 && v.closer < 0;
            double saving = estimated(s.old)-incoming + (clears ? 3*incoming : 0);
            double cost = clears ? feed[incoming+2] : blind ? average_feed : feed[s.old+2];
            double merit = saving - cost + (blind ? reveal_value() : 0);
            if (v.closer >= 0) merit += reply_value(own_total-saving, own_hidden-int(blind));
            else if (closes) merit += close_value(own_total-saving);
            else merit += (clears ? 0 : pair_value(s,incoming)) - pair_value(s,s.old);
            result.consider({stock ? Kind::exchange : Kind::take,slot},merit);
            if (!stock || !blind) continue;

            constexpr double hit = .0666667;
            bool natural_clear = same_exposed(s.a,s.b);
            double gain = natural_clear ? 3*s.a*hit : 0;
            double discarded = natural_clear ? (1-hit)*feed[incoming+2] + hit*feed[s.a+2]
                                              : feed[incoming+2];
            double flip_merit = gain - discarded + reveal_value();
            if (v.closer >= 0) flip_merit += reply_value(own_total-gain, own_hidden);
            else if (closes) flip_merit += close_value(own_total-gain);
            else if (!natural_clear) flip_merit += hit*(pair_value(s,s.a) + pair_value(s,s.b));
            result.consider({Kind::reject,slot},flip_merit);
        }
        return result;
    }

    double stock_merit() const {
        return .333333*best(0,true).merit + .666667*best(7,true).merit;
    }

public:
    LateRound(const View& view, bool force) : v(view), forced(force) {
        for (int slot = 0; slot < 12; ++slot) {
            int old = v.own()[slot];
            int theirs = v.opp()[slot];
            own_hidden += old == hidden;
            opp_hidden += theirs == hidden;
            if (old != empty_slot) own_total += estimated(old);
            if (theirs != empty_slot) opp_total += estimated(theirs);

        }
        if (v.closer >= 0) return;
        for (int i = 0; i < 15; ++i) {
            feed[i] = 70 * .01 * max(0, opponent_clear(v.opp(),i-2)-4);
            average_feed += feed[i] * (i == 0 ? .033333 : i == 2 ? .10 : .0666667);
        }
    }

    Action move() const {
        if (v.phase == Phase::drawn) return best(v.drawn,true).action;
        auto take = best(v.top(),false);
        return take.merit > stock_merit()+2 ? take.action : Action{Kind::draw};
    }
};

inline int finished_score(Grid board, int blind, int rank, Action action, int incoming) {
    board[blind] = rank;
    if (action.kind != Kind::reject) board[action.slot] = incoming;
    int points = 0;
    for (int start = 0; start < 12; start += 3) {
        int a = board[start], b = board[start+1], c = board[start+2];
        if (a != empty_slot && !(a == b && b == c)) points += a+b+c;
    }
    return points;
}

inline Action take_certain_match_win(const View& v, Action fallback) {
    if (v.closer < 0 || count(v.own().begin(),v.own().end(),hidden) != 1) return fallback;
    int rival = 0;
    for (int rank : v.opp()) if (rank != empty_slot) rival += rank;
    if (v.scores[1-v.me]+rival < 100) return fallback;

    int blind = int(find(v.own().begin(),v.own().end(),hidden)-v.own().begin());
    bool stock = v.phase == Phase::drawn;
    int incoming = stock ? v.drawn : v.top();
    RatedAction best;
    auto check = [&](Action action) {
        double score = 0;
        for (int i = 0; i < 15; ++i) {
            if (!v.unseen[i]) continue;
            int own = finished_score(v.own(),blind,i-2,action,incoming);
            int their_total = v.scores[1-v.me] + rival*(own <= rival ? 2 : 1);
            if (v.scores[v.me]+own >= their_total) return;
            score += v.unseen[i]*own;
        }
        best.consider(action,-score);
    };
    for (int slot = 0; slot < 12; ++slot)
        if (v.own()[slot] != empty_slot) check({stock ? Kind::exchange : Kind::take,slot});
    if (stock) check({Kind::reject,blind});
    return best.merit > -1e20 ? best.action : fallback;
}

inline Action move(const View& v) {
    if (v.phase == Phase::opening) {
        int first = 0;
        while (v.own()[first] != hidden) ++first;
        return {Kind::reveal, first};
    }
    bool force = v.closer < 0 && quiet_round(v);
    if (v.closer < 0 && !force &&
        count(v.own().begin(), v.own().end(), hidden) >= 3 &&
        count(v.opp().begin(), v.opp().end(), hidden) >= 3)
        return early_move(v);
    return take_certain_match_win(v,LateRound(v,force).move());
}
}  // namespace sol

inline arena::Action sol_move(const arena::View& v) {
    return sol::move(v);
}
