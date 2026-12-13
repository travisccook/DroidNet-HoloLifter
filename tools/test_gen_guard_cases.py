#!/usr/bin/env python3
"""Checks the lift guard's shared fixture, test/fixtures/lift-guard-cases.json
(DroidNet's DevLift tests replay a byte-identical copy), and that
test/test_lift_guard/guard_cases.inc is what tools/gen_guard_cases.py writes
from it. The native suite test_lift_guard replays the .inc against LiftGuard.

Run: python3 -B -m unittest discover -s tools -p 'test_gen_guard_cases.py' -v
"""
import json
import os
import re
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
ROOT = os.path.dirname(HERE)
FIXTURE = os.path.join(ROOT, "test", "fixtures", "lift-guard-cases.json")
INC = os.path.join(ROOT, "test", "test_lift_guard", "guard_cases.inc")

STATES = {"IDLE", "HOMING", "MOVING", "MOVING_UP", "MOVING_DOWN", "STOPPED", "ERROR"}
DOS = {"run", "run_end_only", "refuse", "answer", "none"}
LIFT_KEYS = {"state", "pos", "homed", "upper", "lower", "fan"}
CHECK_KEYS = {"guard", "hw", "riseFloor", "fanFloor", "permN", "foreignStop"}
STEP_KEYS = {   # each step kind's key, and the step's keys
    "line": {"at", "from", "line", "lift", "expect"},
    "tick": {"at", "tick", "lift"},
    "reboot": {"reboot"},
    "store": {"store"},
    "check": {"check"},
    "end": {"at", "end", "from"},
}
REQUIRED = ["DC F1", "RC B1", "R1-radio B1", "R1-radio B2", "R1-build B1", "R2-radio I1", "fence poll", "AR B1",
            "AR I1", "AR I2", "AO I1", "AO I2", "RW-radio I2", "5.11 on the droid", "ERROR every pass"]
IPV4 = re.compile(r"(?<![\d.])\d{1,3}(?:\.\d{1,3}){3}(?![\d.])")
U32_MAX = 4294967295


def is_int(v, lo, hi):
    return type(v) is int and lo <= v <= hi   # not a bool


def strings(value):
    """Every string in a parsed JSON value, keys included."""
    if isinstance(value, str):
        yield value
    elif isinstance(value, list):
        for v in value:
            yield from strings(v)
    elif isinstance(value, dict):
        for k, v in value.items():
            yield k
            yield from strings(v)


class GuardFixture(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.raw = None
        if os.path.exists(FIXTURE):
            with open(FIXTURE, "rb") as f:
                cls.raw = f.read()

    def fixture(self):
        self.assertIsNotNone(self.raw, "no test/fixtures/lift-guard-cases.json")
        return json.loads(self.raw.decode("utf-8"))

    def test_inc_is_current(self):
        import gen_guard_cases
        self.assertTrue(os.path.exists(INC), "no test/test_lift_guard/guard_cases.inc")
        with open(INC, encoding="utf-8", newline="") as f:
            inc = f.read()
        self.assertEqual(gen_guard_cases.render(self.fixture()), inc,
                         "guard_cases.inc is not current: run python3 tools/gen_guard_cases.py")

    def test_file_is_utf8_lf_json(self):
        self.fixture()
        self.raw.decode("utf-8")
        self.assertNotIn(b"\r", self.raw)
        self.assertTrue(self.raw.endswith(b"\n"), "no trailing newline")
        self.assertFalse(self.raw.endswith(b"\n\n"), "more than one trailing newline")

    def check_lift(self, lift, where):
        self.assertEqual(LIFT_KEYS, set(lift), where)
        self.assertIn(lift["state"], STATES, where)
        self.assertTrue(is_int(lift["pos"], -2**31, 2**31 - 1), where)
        for k in ("homed", "upper", "lower", "fan"):
            self.assertIs(type(lift[k]), bool, where)

    def check_step(self, step, where):
        kinds = [k for k in STEP_KEYS if k in step]
        self.assertEqual(1, len(kinds), where + ": not exactly one kind")
        kind = kinds[0]
        self.assertEqual(STEP_KEYS[kind], set(step), where)
        if "at" in step:
            self.assertTrue(is_int(step["at"], 0, U32_MAX), where)
        if "from" in step:
            self.assertTrue(is_int(step["from"], 0, 20), where)
        if "lift" in step:
            self.check_lift(step["lift"], where)
        if kind == "line":
            self.assertIs(type(step["line"]), str, where)
            expect = step["expect"]
            self.assertEqual({"do", "answer", "refused"}, set(expect), where)
            self.assertIn(expect["do"], DOS, where)
            for k in ("answer", "refused"):
                self.assertTrue(expect[k] is None or type(expect[k]) is str, where)
        elif kind in ("tick", "reboot", "end"):
            self.assertIs(step[kind], True, where)
        elif kind == "store":
            self.assertIn(step["store"], ("ok", "fail"), where)
        else:
            check = step["check"]
            self.assertTrue(check and set(check) <= CHECK_KEYS, where)
            for k, v in check.items():
                if k == "foreignStop":
                    self.assertIs(type(v), bool, where)
                else:
                    self.assertTrue(is_int(v, 0, 20 if k == "guard" else U32_MAX), where)

    def test_shape(self):
        fx = self.fixture()
        self.assertEqual({"version", "cases"}, set(fx))
        self.assertEqual(1, fx["version"])
        self.assertTrue(fx["cases"])
        for case in fx["cases"]:
            name = case.get("name")
            self.assertEqual({"name", "source", "firmware", "guard", "hw", "steps"}, set(case), name)
            self.assertTrue(type(name) is str and name, name)
            self.assertTrue(type(case["source"]) is str and case["source"], name)
            self.assertEqual("1.1.0", case["firmware"], name)
            self.assertTrue(is_int(case["guard"], 0, 20), name)
            self.assertTrue(is_int(case["hw"], 0, U32_MAX), name)
            self.assertTrue(case["steps"], name)
            last = 0
            for i, step in enumerate(case["steps"]):
                where = "%s, step %d" % (name, i)
                self.check_step(step, where)
                if "at" in step:
                    self.assertGreaterEqual(step["at"], last, where + ": at goes down")
                    last = step["at"]

    def test_required_cases(self):
        names = [c["name"] for c in self.fixture()["cases"]]
        for name in REQUIRED:
            self.assertIn(name, names)
        self.assertEqual(len(names), len(set(names)), "names are not unique")

    def test_nothing_private(self):
        for s in strings(self.fixture()):
            self.assertIsNone(IPV4.search(s), s)
            self.assertNotIn(".local", s)
            self.assertNotIn("/", s)


if __name__ == "__main__":
    unittest.main()
