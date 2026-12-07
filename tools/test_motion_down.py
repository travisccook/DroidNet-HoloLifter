#!/usr/bin/env python3
"""Checks how lib/MotionController/MotionController.cpp ends a #HLD. That file
needs the Arduino core and so is not in the native tests; the speed, the
overrun guard and the relative-move target are (test/test_motion_profile).

Since 1.0.3 a #HLD always ends on the lower limit switch, homed or not, so
#HLQD can report the lift down after a normal retract: a homed #HLD slows to
the homing-down speed before the lower soft limit and runs on at that speed
until the switch stops it, instead of stopping at the soft limit. It stops
in ERROR if the switch has not triggered driftTolerance(travel) below where
homing found it (1.1.0: a twentieth of the measured travel, at least
LOWER_SWITCH_OVERRUN_COUNTS; 1.0.3 used the 40 alone, which the lift's
counting drift overran). A relative move never goes the other way.

Run: python3 -B -m unittest discover -s tools -p 'test_motion_down.py' -v
"""
import os
import re
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "..", "lib", "MotionController", "MotionController.cpp")


def strip_comments(text):
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def function_body(text, name):
    """The body of the C++ function `name` (between its outer braces), or None."""
    m = re.search(r"\b%s\s*\([^)]*\)\s*\{" % re.escape(name), text)
    if not m:
        return None
    depth, i = 1, m.end()
    while depth and i < len(text):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
        i += 1
    return text[m.end():i - 1]


def braced_block(text, start):
    """The text between the first '{' at or after index `start` and its matching '}', or ""."""
    i = text.find("{", start)
    if i < 0:
        return ""
    depth, j = 1, i + 1
    while depth and j < len(text):
        if text[j] == "{":
            depth += 1
        elif text[j] == "}":
            depth -= 1
        j += 1
    return text[i + 1:j - 1]


class ManualDownEndsOnTheSwitch(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with open(SRC, encoding="utf-8") as f:
            cls.code = strip_comments(f.read())
        cls.down = function_body(cls.code, "MotionController::handleManualDown") or ""

    def test_handler_exists(self):
        self.assertTrue(self.down, "no MotionController::handleManualDown()")

    def test_no_stop_at_the_lower_soft_limit(self):
        # the soft-limit stop is what left a homed lift short of its switch
        self.assertNotIn("checkSoftLimits(", self.down)

    def test_speed_comes_from_manual_down_speed(self):
        self.assertRegex(self.down, r"setMotorSpeed\(\s*-\s*motionprofile::manualDownSpeed\(")
        self.assertIn("MOTOR_HOMING_DOWN_SPEED", self.down)
        self.assertNotIn("motionprofile::manualSpeed(", self.down)

    def test_switch_is_checked_before_driving(self):
        switch = self.down.find("lowerLimit.isTriggered()")
        drive = self.down.find("setMotorSpeed(")
        self.assertNotEqual(-1, switch)
        self.assertLess(switch, drive)

    def test_overrun_guard_stops_in_error_before_driving(self):
        m = re.search(r"if\s*\(\s*homed\s*&&\s*motionprofile::lowerSwitchMissed\(\s*ENCODER_READ\(encoder\)\s*,"
                      r"\s*HOME_OFFSET_COUNTS\s*,\s*motionprofile::driftTolerance\(\s*homedTravel\s*\)\s*\)"
                      r"\s*&&\s*!\s*lowerLimit\.getRawState\(\)\s*\)\s*\{\s*(?:lowerSwitchFault\s*=\s*true\s*;\s*)?"
                      r"enterErrorState\(",
                      self.down)
        # The raw pin too: a switch that is pressed but still debouncing (20 ms plus a loop pass) must not
        # count as missed; a signal shorted to GND never reads pressed, so it is still caught
        self.assertIsNotNone(m, "homed #HLD must enter ERROR when lowerSwitchMissed() and the raw pin is not pressed")
        self.assertLess(m.start(), self.down.find("setMotorSpeed("))
        self.assertGreater(m.start(), self.down.find("lowerLimit.isTriggered()"))


class LandingRezeroes(unittest.TestCase):
    """1.1.0: up moves count fewer counts than down moves, so the position read at
    the lower switch fell on every trip. A homed #HLD that runs onto the switch sets
    the position back to HOME_OFFSET_COUNTS there, as homing did."""

    @classmethod
    def setUpClass(cls):
        with open(SRC, encoding="utf-8") as f:
            cls.code = strip_comments(f.read())
        cls.down = function_body(cls.code, "MotionController::handleManualDown") or ""
        cls.landing = braced_block(cls.down, cls.down.find("lowerLimit.isTriggered()"))
        cls.set_state = function_body(cls.code, "MotionController::setState") or ""

    def test_a_homed_landing_rezeroes_before_going_idle(self):
        m = re.search(r"motionprofile::rezeroAtLowerSwitch\(\s*switchSeenOpen\s*,\s*\w+\s*,\s*HOME_OFFSET_COUNTS\s*,"
                      r"\s*motionprofile::driftTolerance\(\s*homedTravel\s*\)\s*\)\s*\)\s*\{",
                      self.landing)
        self.assertIsNotNone(m, "the landing must ask rezeroAtLowerSwitch() with the drift tolerance")
        branch = braced_block(self.landing, m.start())
        self.assertRegex(branch, r"ENCODER_WRITE\(\s*encoder\s*,\s*HOME_OFFSET_COUNTS\s*\)")
        self.assertIn("Console.printf(", branch, "the correction is printed (one line)")
        self.assertIn("homingBackoffUnfinished = false", branch, "a re-zero drops a back-off start in the old frame")
        # before setState(IDLE): the rest supervision reads its baseline in the new frame
        self.assertLess(self.landing.find("rezeroAtLowerSwitch("), self.landing.find("setState(IDLE)"))

    def test_only_a_homed_landing_rezeroes_this_way(self):
        # un-homed, the 1.0.3 zeroing stays (it zeroes wherever the switch stops it)
        self.assertRegex(self.landing, r"if\s*\(\s*!\s*homed\s*\)\s*\{")
        self.assertRegex(self.landing, r"else\s+if\s*\(\s*motionprofile::rezeroAtLowerSwitch\(")

    def test_switch_seen_open_only_once_past_the_trigger_check(self):
        # set on a pass where the switch read open, never in the landing block itself
        seen = self.down.find("switchSeenOpen = true")
        self.assertNotEqual(-1, seen)
        self.assertNotIn("switchSeenOpen = true", self.landing)
        self.assertGreater(seen, self.down.find("lowerLimit.isTriggered()"))
        self.assertLess(seen, self.down.find("setMotorSpeed("))

    def test_entering_a_manual_move_forgets_the_switch(self):
        m = re.search(r"if\s*\(\s*newState\s*==\s*MANUAL_UP\s*\|\|\s*newState\s*==\s*MANUAL_DOWN\s*\)\s*\{"
                      r"\s*switchSeenOpen\s*=\s*false\s*;", self.set_state)
        self.assertIsNotNone(m, "setState() must clear switchSeenOpen when a manual move starts")


class ClearAfterAMissedSwitchDropsHoming(unittest.TestCase):
    """1.1.0: #HLX after "Lower switch did not trigger" drops homing, so the next #HLD
    runs un-homed onto the switch and zeroes there (1.0.3 kept homing, and a lift
    stopped past the overrun line re-entered the ERROR on every #HLD)."""

    @classmethod
    def setUpClass(cls):
        with open(SRC, encoding="utf-8") as f:
            cls.code = strip_comments(f.read())
        cls.down = function_body(cls.code, "MotionController::handleManualDown") or ""
        cls.clear = function_body(cls.code, "MotionController::clearError") or ""

    def test_the_missed_switch_error_is_marked(self):
        missed = self.down.find("lowerSwitchMissed(")
        branch = braced_block(self.down, missed)
        self.assertRegex(branch, r"lowerSwitchFault\s*=\s*true\s*;")
        self.assertIn('enterErrorState("Lower switch did not trigger - check lower switch")', branch)
        self.assertEqual(1, self.code.count("lowerSwitchFault = true"), "only that error is marked")

    def test_clear_asks_homed_after_clear_and_drops_homing(self):
        self.assertRegex(self.clear, r"motionprofile::homedAfterClear\(\s*homed\s*,\s*lowerSwitchFault\s*\)")
        self.assertRegex(self.clear, r"lowerSwitchFault\s*=\s*false\s*;")
        self.assertIn("dropHoming()", self.clear)
        self.assertIn("Console.println(", self.clear, "the console says the lift is no longer homed")
        # only inside the ERROR/STOPPED branch, after the motor-missing refusal
        self.assertGreater(self.clear.find("homedAfterClear("), self.clear.find("motorMissing"))

    def test_drop_homing_forgets_the_travel(self):
        body = function_body(self.code, "MotionController::dropHoming") or ""
        for stmt in (r"homed\s*=\s*false", r"homedTravel\s*=\s*0"):
            self.assertRegex(body, stmt)


class RaiseReanchorsAtTheUpperSwitch(unittest.TestCase):
    """1.1.0: a homed #HLU that runs onto the upper switch sets the position to
    HOME_OFFSET_COUNTS + the homed travel there (where homing found that switch)."""

    @classmethod
    def setUpClass(cls):
        with open(SRC, encoding="utf-8") as f:
            cls.code = strip_comments(f.read())
        cls.up = function_body(cls.code, "MotionController::handleManualUp") or ""
        cls.top = braced_block(cls.up, cls.up.find("upperLimit.isTriggered()"))

    def test_a_homed_raise_reanchors_before_going_idle(self):
        self.assertRegex(self.top, r"if\s*\(\s*homed\s*\)")
        m = re.search(r"motionprofile::reanchorAtUpperSwitch\(\s*switchSeenOpen\s*,\s*\w+\s*,\s*(\w+)\s*,"
                      r"\s*motionprofile::driftTolerance\(\s*homedTravel\s*\)\s*\)\s*\)\s*\{", self.top)
        self.assertIsNotNone(m, "the stop on the upper switch must ask reanchorAtUpperSwitch()")
        self.assertRegex(self.top, r"\b%s\s*=\s*HOME_OFFSET_COUNTS\s*\+\s*homedTravel\s*;" % m.group(1))
        branch = braced_block(self.top, m.start())
        self.assertRegex(branch, r"ENCODER_WRITE\(\s*encoder\s*,\s*%s\s*\)" % m.group(1))
        self.assertIn("Console.printf(", branch)
        self.assertIn("homingBackoffUnfinished = false", branch)
        self.assertLess(self.top.find("reanchorAtUpperSwitch("), self.top.find("setState(IDLE)"))

    def test_switch_seen_open_only_once_past_the_upper_check(self):
        seen = self.up.find("switchSeenOpen = true")
        self.assertNotEqual(-1, seen)
        self.assertNotIn("switchSeenOpen = true", self.top)
        self.assertGreater(seen, self.up.find("upperLimit.isTriggered()"))
        self.assertLess(seen, self.up.find("setMotorSpeed("))

    def test_only_manual_up_reanchors(self):
        self.assertEqual(1, self.code.count("reanchorAtUpperSwitch("), "gotos and homing do not re-anchor")


class RelativeMovesNeverGoTheOtherWay(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with open(SRC, encoding="utf-8") as f:
            cls.code = strip_comments(f.read())

    def test_down_and_up_use_relative_target(self):
        for name, sign in (("MotionController::moveDown", "-"), ("MotionController::moveUp", "")):
            body = function_body(self.code, name) or ""
            self.assertRegex(body, r"motionprofile::relativeTarget\(\s*\w+\s*,\s*%sdistance\s*," % sign, name)


if __name__ == "__main__":
    unittest.main()
