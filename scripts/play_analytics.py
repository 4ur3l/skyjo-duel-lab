"""Optional PostHog configuration and game events. No network or persistent storage."""

import os
import re
import secrets


def public_config():
    token = os.environ.get("POSTHOG_PROJECT_TOKEN", "")
    region = os.environ.get("POSTHOG_REGION", "")
    # Never expose a personal API key or accept an arbitrary script host.
    if region not in ("us", "eu") or not re.fullmatch(r"phc_[A-Za-z0-9_-]{16,128}", token):
        return None
    return {"token": token, "region": region}


def outcome(scores):
    human, bot = scores
    return "win" if human < bot else "loss" if human > bot else "tie"


class MatchEvents:
    """Called under the engine lock, after successful commands only."""

    def __init__(self):
        self.reset()

    def reset(self):
        self.match_id = None
        self.turns = 0
        self.mixed = False
        self.partial = False

    def events(self, command, state):
        cmd = command.get("cmd")
        events = []
        if cmd == "new_game":
            if self.match_id:
                events.append(("match_restarted", {"match_id": self.match_id, "human_turns": self.turns}))
            self.reset()
            return events

        if cmd == "set_opponent":
            if self.match_id:
                self.mixed = True
            return [("opponent_selected", {"opponent": state["opponent"]})]

        if cmd not in ("action", "ai_step", "next_round"):
            return events

        if cmd == "action" and not self.match_id:
            self.match_id = secrets.token_hex(16)
            # Consent may have been given partway through a game.
            self.partial = not (state["round"] == 1 and command.get("kind") == "reveal"
                                and state["opening_step"] == 1)
            events.append(("match_resumed" if self.partial else "match_started", {
                "match_id": self.match_id, "opponent": state["opponent"],
            }))
        if not self.match_id:
            return events

        kind = command.get("kind") if cmd == "action" else None
        completed = kind in ("take", "exchange", "reject")
        if completed:
            self.turns += 1
        common = {"match_id": self.match_id, "human_turns": self.turns, "round_number": state["round"],
                  "opponent": state["opponent"], "mixed_opponents": self.mixed, "partial_match": self.partial}
        if kind in ("reveal", "draw", "take", "exchange", "reject"):
            events.append(("human_decision", {**common, "action": kind, "completed_turn": completed}))

        stage = state["stage"]
        if stage in ("round_over", "match_over"):
            events.append(("round_finished", {**common, "result": outcome(state["round_points"])}))
        if stage == "match_over":
            events.append(("match_finished", {**common, "result": outcome(state["scores"])}))
        elif stage in ("stalled_match", "stalled_round"):
            events.append(("match_stalled", common))
        if stage in ("match_over", "stalled_match", "stalled_round"):
            self.reset()
        return events
