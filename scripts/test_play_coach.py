"""Play real matches through the arena's offline JSON interface."""
import unittest

from play_server import ENGINE_BIN, EngineProcess


class PlayCoachTests(unittest.TestCase):
    def setUp(self):
        self.engine = EngineProcess(ENGINE_BIN)
        self.addCleanup(self.engine.close)

    def test_experimental_opponents(self):
        policies = self.engine.send({"cmd": "policies"})["policies"]
        before = self.engine.send({"cmd": "state"})
        self.assertEqual(before["opponent"], "v3-meta")
        for opponent in ("v5-human", "v5-meta"):
            self.assertIn(opponent, policies)
            state = self.engine.send({"cmd": "set_opponent", "opponent": opponent})
            self.assertEqual(state["opponent"], opponent)
            for field in ("turn", "human_board", "ai_board", "v5_human_advice", "v5_advice"):
                self.assertEqual(state[field], before[field])

    def test_human_coach_matches(self):
        coverage = set()
        coaches = ("human_advice", "meta_advice", "v4_advice", "v4_no_search_advice",
                   "v5_human_advice", "v5_advice")
        # Seed 11 includes a final stock draw after a negative close.
        matches = [("v3-meta", 42), ("v4-human", 42), ("v4-human", 11),
                   ("v4-meta", 42), ("v4-no-search", 42), ("v5-human", 42), ("v5-meta", 42)]
        for opponent, seed in matches:
            with self.subTest(opponent=opponent, seed=seed):
                coach = {"v5-human": "v5_human_advice", "v5-meta": "v5_advice"}.get(opponent, "human_advice")
                state = self.engine.send({"cmd": "new_game", "opponent": opponent, "seed": seed})
                first_log_entry = state["log"][0]
                self.assertEqual(len(state["log"]), 1)
                for _ in range(3000):
                    self.assertTrue(state["ok"], state.get("error"))
                    self.assertEqual(state["opponent"], opponent)
                    self.assertEqual(state["log"][0], first_log_entry)
                    if state["stage"] == "playing" and state["side"] == 0:
                        for field in coaches:
                            advice = state[field]
                            self.assertIn(advice["action"], state["legal_actions"])
                            self.assertTrue(advice["headline"].strip())
                            self.assertTrue(advice["explanation"].strip())
                            if field != "meta_advice":
                                self.assertTrue(advice["estimate"].strip())
                        full = state["v4_advice"]
                        if full["action"] != state["v4_no_search_advice"]["action"]:
                            coverage.add("search changes move")
                            self.assertIn("Monte Carlo", full["explanation"])
                        self.assertIn("V4 Human", full["estimate"])
                        self.assertIn("V5 Human", state["v5_advice"]["estimate"])
                        if state["v5_human_advice"]["action"] != state["human_advice"]["action"]:
                            coverage.add("V5 table change")
                            self.assertIn("V4 Human", state["v5_human_advice"]["estimate"])
                        if state["v5_advice"]["action"] != full["action"]:
                            coverage.add("V5 research change")
                        move = state[coach]["action"]
                        if move != state["meta_advice"]["action"]:
                            coverage.add("different advice")
                        if state["closer"] == 1:
                            coverage.add("final reply")
                        elif state["hidden_left"][0] == 1:
                            coverage.add("last hidden")
                        coverage.add(move["kind"])
                        state = self.engine.send({"cmd": "action", **move})
                        continue

                    for field in coaches:
                        self.assertIsNone(state[field])
                    self.assertEqual(state["legal_actions"], [])
                    self.assertEqual(state["drawn"], -99)
                    if state["stage"] == "match_over":
                        break
                    if state["stage"] == "round_over":
                        state = self.engine.send({"cmd": "next_round"})
                        continue

                    self.assertEqual(state["stage"], "playing")
                    before = state
                    state = self.engine.send({"cmd": "ai_step"})
                    if (state["stage"] == "playing" and state["side"] == 1
                            and state["phase"] == "drawn"):
                        coverage.add("private draw")
                        # Decrementing a single rank here would reveal the
                        # opponent's card before they decide how to play it.
                        for field in ("hidden_counts", "stock_counts", "unseen", "expected_sums"):
                            self.assertEqual(state[field], before[field], field)

                self.assertEqual(state["stage"], "match_over")
                self.assertGreaterEqual(max(state["scores"]), 100)
                self.assertGreater(len(state["log"]), 24)

        self.assertEqual(coverage, {
            "reveal", "take", "draw", "exchange", "reject", "last hidden",
            "final reply", "private draw", "different advice", "search changes move",
            "V5 table change", "V5 research change",
        })


if __name__ == "__main__":
    unittest.main()
