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
                      r"\s*&&\s*!\s*lowerLimit\.getRawState\(\)\s*\)\s*\{\s*enterErrorState\(",
                      self.down)
        # The raw pin too: a switch that is pressed but still debouncing (20 ms plus a loop pass) must not
        # count as missed; a signal shorted to GND never reads pressed, so it is still caught
        self.assertIsNotNone(m, "homed #HLD must enter ERROR when lowerSwitchMissed() and the raw pin is not pressed")
        self.assertLess(m.start(), self.down.find("setMotorSpeed("))
        self.assertGreater(m.start(), self.down.find("lowerLimit.isTriggered()"))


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
