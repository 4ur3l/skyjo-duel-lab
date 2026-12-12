#pragma once
// Clean adapter wrapping the exact, byte-unmodified frozen V2 finalists:
//   - archive/v2/gemini/policy.hpp  ("v2-gemini-frozen")
//   - archive/v2/sol/policy.hpp     ("v2-sol-frozen")
// onto the v3 skyjo::View / skyjo::Action interface for head-to-head benchmarking.

#include "../engine.hpp"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wall"
#pragma clang diagnostic ignored "-Wextra"
#pragma clang diagnostic ignored "-Wpedantic"
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#pragma GCC diagnostic ignored "-Wpedantic"
#endif

#include "../../archive/v2/gemini/policy.hpp"
#include "../../archive/v2/sol/policy.hpp"

#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

#include <vector>

namespace skyjo {
namespace v2_adapters {

inline ::arena::Phase to_arena_phase(Phase p) {
    switch (p) {
        case Phase::opening: return ::arena::Phase::opening;
        case Phase::pile: return ::arena::Phase::pile;
        case Phase::drawn: return ::arena::Phase::drawn;
        case Phase::observation: return ::arena::Phase::observation;
    }
    return ::arena::Phase::observation;
}

inline ::arena::Kind to_arena_kind(Kind k) {
    switch (k) {
        case Kind::reveal: return ::arena::Kind::reveal;
        case Kind::take: return ::arena::Kind::take;
        case Kind::draw: return ::arena::Kind::draw;
        case Kind::exchange: return ::arena::Kind::exchange;
        case Kind::reject: return ::arena::Kind::reject;
    }
    return ::arena::Kind::reveal;
}

inline Kind from_arena_kind(::arena::Kind k) {
    switch (k) {
        case ::arena::Kind::reveal: return Kind::reveal;
        case ::arena::Kind::take: return Kind::take;
        case ::arena::Kind::draw: return Kind::draw;
        case ::arena::Kind::exchange: return Kind::exchange;
        case ::arena::Kind::reject: return Kind::reject;
    }
    return Kind::reveal;
}

inline ::arena::EventType to_arena_event_type(EventType t) {
    switch (t) {
        case EventType::deal: return ::arena::EventType::deal;
        case EventType::opening: return ::arena::EventType::opening;
        case EventType::first_player: return ::arena::EventType::first_player;
        case EventType::move: return ::arena::EventType::move;
        case EventType::clear: return ::arena::EventType::clear;
        case EventType::closing: return ::arena::EventType::closing;
        case EventType::final_flip: return ::arena::EventType::final_flip;
        case EventType::score: return ::arena::EventType::score;
        case EventType::recycle: return ::arena::EventType::recycle;
    }
    return ::arena::EventType::deal;
}

inline void populate_round_history(const View& v, std::vector<::arena::Event>& out) {
    out.clear();
    // Both frozen policies only inspect events belonging to v.round.
    auto it = v.history.end();
    while (it != v.history.begin() && (it - 1)->round == v.round) {
        --it;
    }
    out.reserve(static_cast<size_t>(v.history.end() - it));
    for (; it != v.history.end(); ++it) {
        ::arena::Event e;
        e.type = to_arena_event_type(it->type);
        e.round = it->round;
        e.actor = it->actor;
        e.slot = it->slot;
        e.rank = it->rank;
        e.old = it->old;
        e.kind = to_arena_kind(it->kind);
        e.points = it->points;
        out.push_back(e);
    }
}

template <class Fn>
inline Action call_frozen(const View& v, Fn&& fn) {
    auto legal = v.actions();
    if (legal.empty()) {
        throw std::invalid_argument("call_frozen: no legal actions in view");
    }
    thread_local std::vector<::arena::Event> round_history;
    populate_round_history(v, round_history);

    ::arena::View av{
        v.boards,
        v.unseen,
        v.discards,
        round_history,
        v.scores,
        v.me,
        v.round,
        v.turn,
        v.closer,
        v.stock_size,
        v.drawn,
        to_arena_phase(v.phase),
    };
    ::arena::Action raw = fn(av);
    Action act{from_arena_kind(raw.kind), raw.slot};
    if (!v.legal(act)) {
        return legal.front();
    }
    return act;
}

inline Action gemini_frozen_move(const View& v) {
    return call_frozen(v, [](const ::arena::View& av) { return ::gemini_move(av); });
}

inline Action sol_frozen_move(const View& v) {
    return call_frozen(v, [](const ::arena::View& av) { return ::sol_move(av); });
}

inline Bot gemini_frozen_bot() {
    return [](const View& v) { return gemini_frozen_move(v); };
}

inline Bot sol_frozen_bot() {
    return [](const View& v) { return sol_frozen_move(v); };
}

}  // namespace v2_adapters
}  // namespace skyjo
