#pragma once

namespace sol_final {
using arena::Action;
using arena::Kind;
using arena::Phase;
using arena::View;

struct Equity {
    double win = 0;
    double raw = 0;
};

struct Choice {
    Action action{Kind::draw};
    Equity equity{-1, 0};

    void offer(Action next, Equity value) {
        if (value.win > equity.win + 1e-9 ||
            (abs(value.win-equity.win) < 1e-9 && value.raw < equity.raw-1e-9)) {
            action = next;
            equity = value;
        }
    }
};

struct LastReply {
    const View& view;
    int blind, known, closer;
    array<int, 15> remaining;

    LastReply(const View& v, int last, int opposing_raw)
        : view(v), blind(last), known(0), closer(opposing_raw), remaining(v.unseen) {
        for (int card : v.own()) if (card < hidden) known += card;
    }

    double credit(int raw) const {
        int us = view.scores[view.me] + raw;
        int them = view.scores[1-view.me] + closer * (raw <= closer ? 2 : 1);
        return us < them ? 1 : us == them ? .5 : 0;
    }

    int raw_score(int slot, int x, int hidden_rank) const {
        auto cell = [&](int k) {return k == slot ? x : k == blind ? hidden_rank : view.own()[k];};
        int raw = known + hidden_rank;
        if (slot >= 0) raw += x - (slot == blind ? hidden_rank : view.own()[slot]);
        int home = blind - blind%3;
        if (cell(home) == cell(home+1) && cell(home+1) == cell(home+2)) raw -= 3*cell(home);
        if (slot >= 0) {
            int away = slot - slot%3;
            if (away != home && cell(away) == cell(away+1) && cell(away+1) == cell(away+2))
                raw -= 3*cell(away);
        }
        return raw;
    }

    Equity equity(int slot, int x, bool condition) const {
        if (slot == blind) {
            int raw = raw_score(slot,x,0);
            return {credit(raw), double(raw)};
        }
        Equity value{};
        int n = 0;
        for (int i = 0; i < 15; ++i) {
            int count = remaining[i] - (condition && i == x+2);
            if (!count) continue;
            int raw = raw_score(slot,x,i-2);
            n += count;
            value.win += count * credit(raw);
            value.raw += count * raw;
        }
        return {value.win/n, value.raw/n};
    }

    Choice best(int x, bool stock, bool condition) const {
        Choice value;
        for (int k = 0; k < 12; ++k) {
            if (view.own()[k] == empty_slot) continue;
            value.offer({stock ? Kind::exchange : Kind::take,k}, equity(k,x,condition));
        }
        if (stock) value.offer({Kind::reject,blind}, equity(-1,x,condition));
        return value;
    }

    Action move(bool guaranteed_only, Action fallback) const {
        bool stock = view.phase == Phase::drawn;
        auto certain = best(stock ? view.drawn : view.top(), stock, false);
        if (guaranteed_only || stock)
            return !guaranteed_only || certain.equity.win >= 1.0 ? certain.action : fallback;
        Equity value{};
        int n = 0;
        for (int i = 0; i < 15; ++i) {
            if (!remaining[i]) continue;
            auto action = best(i-2,true,true);
            n += remaining[i];
            value.win += remaining[i] * action.equity.win;
            value.raw += remaining[i] * action.equity.raw;
        }
        certain.offer({Kind::draw}, {value.win/n, value.raw/n});
        return certain.action;
    }
};

inline Action override_move(const View& v, Action action, int mode) {
    if (!mode || v.closer < 0) return action;
    int last = -1, opposing_raw = 0;
    for (int k = 0; k < 12; ++k) {
        if (v.opp()[k] < hidden) opposing_raw += v.opp()[k];
        if (v.own()[k] != hidden) continue;
        if (last >= 0) return action;
        last = k;
    }
    if (last < 0 || v.scores[1-v.me] + opposing_raw < 100) return action;
    return LastReply(v,last,opposing_raw).move(mode == 1,action);
}
}  // namespace sol_final
