"""Offline regression tests against the actual interactive engine."""
import os
import unittest
from unittest.mock import patch

from play_analytics import public_config
from play_server import EngineProcess, ENGINE_BIN


class AnalyticsTests(unittest.TestCase):
    def test_config_fails_closed(self):
        with patch.dict(os.environ, {}, clear=True):
            self.assertIsNone(public_config())
            os.environ.update(POSTHOG_PROJECT_TOKEN="phx_" + "x" * 32, POSTHOG_REGION="us")
            self.assertIsNone(public_config())
            os.environ.update(POSTHOG_PROJECT_TOKEN="phc_" + "x" * 32, POSTHOG_REGION="invalid")
            self.assertIsNone(public_config())
            os.environ["POSTHOG_REGION"] = "eu"
            self.assertEqual(public_config(), {"region": "eu", "token": "phc_" + "x" * 32})

    def setUp(self):
        self.engine = EngineProcess(ENGINE_BIN)
        self.addCleanup(self.engine.close)

    def test_no_consent_then_resume_and_restart(self):
        state = self.engine.send({"cmd": "state"})
        self.assertNotIn("events", state)
        first = self.engine.send({"cmd": "action", **state["meta_advice"]["action"]})
        self.assertNotIn("events", first)
        second = self.engine.send({"cmd": "action", **first["meta_advice"]["action"]}, True)
        self.assertEqual(second["events"][0][0], "match_resumed")
        self.assertTrue(second["events"][1][1]["partial_match"])
        restart = self.engine.send({"cmd": "new_game"}, True)
        self.assertEqual(restart["events"][0][0], "match_restarted")
        self.assertEqual(self.engine.send({"cmd": "new_game"}, True)["events"], [])

    def test_complete_match(self):
        state = self.engine.send({"cmd": "new_game", "seed": 42}, True)
        invalid = self.engine.send({"cmd": "action", "kind": "draw"}, True)
        self.assertFalse(invalid["ok"])
        self.assertNotIn("events", invalid)
        turns = rounds = starts = finishes = 0
        ids = set()
        for _ in range(3000):
            if state["stage"] == "match_over":
                break
            if state["stage"] == "round_over":
                cmd = {"cmd": "next_round"}
            elif state["side"] == 1:
                cmd = {"cmd": "ai_step"}
            else:
                cmd = {"cmd": "action", **state["meta_advice"]["action"]}
                turns += cmd["kind"] in ("take", "exchange", "reject")
            state = self.engine.send(cmd, True)
            self.assertTrue(state["ok"])
            for name, props in state["events"]:
                ids.add(props["match_id"])
                self.assertFalse({"seed", "log", "human_board", "ai_board", "meta_advice"} & props.keys())
                if name == "match_started":
                    starts += 1
                    # Loading state on refresh may race config discovery.
                    refreshed = self.engine.send({"cmd": "state"})
                    self.assertNotIn("events", refreshed)
                elif name == "human_decision":
                    self.assertEqual(cmd["cmd"], "action")
                    self.assertEqual(props["human_turns"], turns)
                elif name == "round_finished":
                    rounds += 1
                elif name == "match_finished":
                    finishes += 1
                    self.assertEqual(props["human_turns"], turns)
                    self.assertFalse(props["partial_match"])
                    self.assertIn(props["result"], ("win", "loss", "tie"))
            self.assertEqual(self.engine.send({"cmd": "state"}, True)["events"], [])
        self.assertEqual((starts, finishes, len(ids)), (1, 1, 1))
        self.assertEqual(rounds, state["round"])
        self.assertGreater(turns, 5)


if __name__ == "__main__":
    unittest.main()
