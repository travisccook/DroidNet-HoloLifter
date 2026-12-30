#!/usr/bin/env python3
"""Checks how lib/MotionController/MotionController.cpp ends a #HLD, by reading
it. test/test_lift_firmware runs the same moves against a simulated lift, and
test/test_motion_profile the speed, the overrun guard and the relative-move
target.

Since 1.0.3 a #HLD always ends on the lower limit switch, homed or not, so
#HLQD can report the lift down after a normal retract: a homed #HLD slows to
the homing-down speed before the lower soft limit and runs on at that speed
until the switch stops it, instead of stopping at the soft limit. It stops
in ERROR if the switch has not triggered driftAllowance() below where homing
found it (1.1.0: a twentieth of the measured travel, or 40 plus a twentieth
of the rise since the position was last referenced when that is more;
1.0.3 used 40 alone, which the lift's counting drift overran), or stalls
below home with the switch's pin open. A relative move never goes the other
way.

Since 1.1.2 a press where the count doesn't say "down" ends nothing by itself:
feelForBottom() goes on down slowly until the lift stops moving, the switch
opens, or it is plain that the switch is stuck.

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
                      r"\s*HOME_OFFSET_COUNTS\s*,\s*driftAllowance\(\s*\)\s*\)"
                      r"\s*&&\s*!\s*lowerLimit\.getRawState\(\)\s*\)\s*\{\s*lowerSwitchError\(\s*false\s*\)\s*;",
                      self.down)
        # The raw pin too: a switch that is pressed but still debouncing (20 ms plus a loop pass) must not
        # count as missed; a signal shorted to GND never reads pressed, so it is still caught
        self.assertIsNotNone(m, "homed #HLD must enter ERROR when lowerSwitchMissed() and the raw pin is not pressed")
        self.assertLess(m.start(), self.down.rfind("setMotorSpeed("))   # the drive under an open switch
        self.assertGreater(m.start(), self.down.find("lowerLimit.isTriggered()"))


class StallBelowHomeIsTheMissedSwitch(unittest.TestCase):
    """1.1.0: a homed #HLD that stalls below home with the lower switch's pin still
    open has run onto its end stop under a switch that never read pressed, before the
    overrun check caught it. It is the same ERROR, so #HLX drops homing either way."""

    @classmethod
    def setUpClass(cls):
        with open(SRC, encoding="utf-8") as f:
            cls.code = strip_comments(f.read())
        cls.down = function_body(cls.code, "MotionController::handleManualDown") or ""

    def test_a_homed_down_stall_asks_stall_missed_lower_switch(self):
        m = re.search(r"if\s*\(\s*checkStall\(\)\s*\)\s*\{", self.down)
        self.assertIsNotNone(m)
        stall = braced_block(self.down, m.start())
        m2 = re.search(r"if\s*\(\s*motionprofile::stallMissedLowerSwitch\(\s*homed\s*,\s*ENCODER_READ\(encoder\)\s*,"
                       r"\s*HOME_OFFSET_COUNTS\s*,\s*lowerLimit\.getRawState\(\)\s*\)\s*\)\s*\{"
                       r"\s*lowerSwitchError\(\s*true\s*\)\s*;\s*\}\s*else\s*\{\s*enterErrorState\(\"Motor stalled\"\)\s*;",
                       stall)
        self.assertIsNotNone(m2, "a homed #HLD's stall below home with the pin open must be the missed switch")

    def test_only_a_down_reports_the_missed_switch(self):
        # two calls in handleManualDown (the overrun, the stall) and the definition
        self.assertEqual(2, self.down.count("lowerSwitchError("))
        self.assertEqual(3, self.code.count("lowerSwitchError("))


class LandingRezeroes(unittest.TestCase):
    """1.1.0: up moves count fewer counts than down moves, so the position read at
    the lower switch fell on every trip. A homed #HLD that runs onto the switch sets
    the position back to HOME_OFFSET_COUNTS there, as homing did (referenceAtSwitch)."""

    @classmethod
    def setUpClass(cls):
        with open(SRC, encoding="utf-8") as f:
            cls.code = strip_comments(f.read())
        cls.down = function_body(cls.code, "MotionController::handleManualDown") or ""
        cls.landing = braced_block(cls.down, cls.down.find("lowerLimit.isTriggered()"))
        cls.feel = function_body(cls.code, "MotionController::feelForBottom") or ""
        cls.set_state = function_body(cls.code, "MotionController::setState") or ""

    def test_a_homed_landing_rezeroes_before_going_idle(self):
        # only a homed lift, and only where the count has the switch (1.1.2: anywhere else it feels for the bottom)
        self.assertRegex(self.landing, r"^\s*uint8_t\s+slow\s*=\s*feelForBottom\(\s*\)\s*;")
        # nor after a #HLX, or homed without its end stop: then it feels there too
        m = re.search(r"if\s*\(\s*homed\s*&&\s*homedSure\s*&&\s*!\s*recheck\s*&&\s*pos\s*<=\s*HOME_OFFSET_COUNTS\s*\+\s*LOWER_SWITCH_REZERO_ABOVE_COUNTS\s*\)\s*\{",
                      self.feel)
        self.assertIsNotNone(m)
        landed = braced_block(self.feel, m.start())
        self.assertRegex(landed, r"^\s*motor\.stop\(\s*\)\s*;")
        # before setState(IDLE): the rest supervision reads its baseline in the new frame
        self.assertRegex(landed, r"referenceAtSwitch\(\s*-\s*1\s*\)\s*;\s*endDown\(\s*\)\s*;")
        end = function_body(self.code, "MotionController::endDown") or ""
        self.assertRegex(end, r"^\s*motor\.stop\(\s*\)\s*;")
        self.assertRegex(end, r"setState\(\s*IDLE\s*\)\s*;")
        self.assertRegex(landed, r"return\s+0\s*;\s*$")

    def test_the_feel_never_drives_faster_than_homing_does(self):
        speeds = re.findall(r"return\s+([^;]+);", self.feel)
        self.assertEqual({"0", "strong || stiff || trying ? MOTOR_HOMING_DOWN_SPEED : LOWER_SWITCH_FEEL_SPEED"}, set(speeds))
        self.assertNotIn("setMotorSpeed(", self.feel)

    def test_switch_seen_open_only_once_past_the_trigger_check(self):
        # set on a pass where the switch read open, never in the landing block itself
        seen = self.down.find("switchSeenOpen = true")
        self.assertNotEqual(-1, seen)
        self.assertNotIn("switchSeenOpen = true", self.landing)
        self.assertGreater(seen, self.down.find("lowerLimit.isTriggered()"))
        self.assertLess(seen, self.down.rfind("setMotorSpeed("))

    def test_entering_a_manual_move_forgets_the_switch(self):
        m = re.search(r"if\s*\(\s*newState\s*==\s*MANUAL_UP\s*\|\|\s*newState\s*==\s*MANUAL_DOWN\s*\)\s*\{"
                      r"\s*beginMove\(\s*\)\s*;", self.set_state)
        self.assertIsNotNone(m, "setState() must clear switchSeenOpen (beginMove) when a manual move starts")
        begin = function_body(self.code, "MotionController::beginMove") or ""
        self.assertRegex(begin, r"switchSeenOpen\s*=\s*false\s*;")


class ReferenceAtSwitch(unittest.TestCase):
    """1.1.0: where a homed move runs onto a switch, the position is set to where homing
    found that switch: HOME_OFFSET_COUNTS + the travel at the upper one (re-anchor),
    HOME_OFFSET_COUNTS at the lower one (re-zero), within the drift allowed so far."""

    @classmethod
    def setUpClass(cls):
        with open(SRC, encoding="utf-8") as f:
            cls.code = strip_comments(f.read())
        cls.ref = function_body(cls.code, "MotionController::referenceAtSwitch") or ""
        cls.ref_head = re.search(r"void\s+MotionController::referenceAtSwitch\(\s*int8_t\s+dir\s*\)", cls.code)

    def test_only_a_homed_lift(self):
        self.assertIsNotNone(self.ref_head)
        self.assertRegex(self.ref, r"^\s*if\s*\(\s*!\s*homed\s*\)\s*\{?\s*return\s*;")

    def test_upper_switch_reanchors(self):
        m = re.search(r"if\s*\(\s*dir\s*>\s*0\s*\)\s*\{", self.ref)
        self.assertIsNotNone(m)
        upper = braced_block(self.ref, m.start())
        top = re.search(r"(\w+)\s*=\s*HOME_OFFSET_COUNTS\s*\+\s*homedTravel\s*;", upper)
        self.assertIsNotNone(top)
        m2 = re.search(r"if\s*\(\s*motionprofile::reanchorAtUpperSwitch\(\s*switchSeenOpen\s*,\s*\w+\s*,\s*%s\s*,"
                       r"\s*(\w+)\s*\)\s*\)\s*\{" % top.group(1), upper)
        self.assertIsNotNone(m2, "the upper switch must ask reanchorAtUpperSwitch()")
        self.assertRegex(self.ref, r"\b%s\s*=\s*driftAllowance\(\s*\)\s*;" % m2.group(1))
        branch = braced_block(upper, m2.start())
        self.assertRegex(branch, r"ENCODER_WRITE\(\s*encoder\s*,\s*%s\s*\)\s*;\s*positionReferenced\(\s*\)\s*;"
                         % top.group(1))
        self.assertIn("Console.printf(", branch)

    def test_lower_switch_rezeroes(self):
        m = re.search(r"if\s*\(\s*dir\s*>\s*0\s*\)\s*\{", self.ref)
        upper = braced_block(self.ref, m.start())
        lower = braced_block(self.ref, self.ref.find("else", m.start() + len(upper)))
        # no tolerance argument: the band above home is fixed (LOWER_SWITCH_REZERO_ABOVE_COUNTS),
        # never the drift allowance, which grows with the rise until a press at half height
        # would re-zero to home and pass a bottom check on the position
        m2 = re.search(r"if\s*\(\s*motionprofile::rezeroAtLowerSwitch\(\s*switchSeenOpen\s*,\s*\w+\s*,"
                       r"\s*HOME_OFFSET_COUNTS\s*\)\s*\)\s*\{", lower)
        self.assertIsNotNone(m2, "the lower switch must ask rezeroAtLowerSwitch(switchSeenOpen, pos, HOME_OFFSET_COUNTS)")
        self.assertNotIn("driftAllowance", lower)
        self.assertNotIn("allowed", lower)
        branch = braced_block(lower, m2.start())
        self.assertRegex(branch, r"ENCODER_WRITE\(\s*encoder\s*,\s*HOME_OFFSET_COUNTS\s*\)\s*;"
                                 r"\s*positionReferenced\(\s*\)\s*;")
        self.assertIn("Console.printf(", branch)

    def test_a_lower_press_above_the_band_keeps_the_position_and_says_so(self):
        m = re.search(r"if\s*\(\s*dir\s*>\s*0\s*\)\s*\{", self.ref)
        upper = braced_block(self.ref, m.start())
        lower = braced_block(self.ref, self.ref.find("else", m.start() + len(upper)))
        kept = re.search(r"else\s+if\s*\(\s*switchSeenOpen\s*\)\s*\{", lower)
        self.assertIsNotNone(kept)
        branch = braced_block(lower, kept.start())
        self.assertNotIn("ENCODER_WRITE(", branch)
        self.assertIn("position kept - check lower switch", branch)
        self.assertIn("LOWER_SWITCH_REZERO_ABOVE_COUNTS", branch, "the line names the band, not the allowance")

    def test_a_reference_starts_the_drift_again(self):
        body = function_body(self.code, "MotionController::positionReferenced") or ""
        # a re-zero drops a back-off start in the old frame
        self.assertRegex(body, r"homingBackoffUnfinished\s*=\s*false\s*;")
        self.assertRegex(body, r"riseSinceRef\s*=\s*0\s*;")
        self.assertRegex(body, r"riseTrackPos\s*=\s*ENCODER_READ\(\s*encoder\s*\)\s*;")

    def test_the_allowance_grows_with_the_rise(self):
        head = re.search(r"int32_t\s+MotionController::driftAllowance\(\s*\)\s*const\s*\{", self.code)
        self.assertIsNotNone(head)
        body = braced_block(self.code, head.start())
        self.assertRegex(body, r"return\s+motionprofile::driftAllowance\(\s*homedTravel\s*,\s*riseSinceRef\s*\)\s*;")
        # nothing sizes a check from the travel alone any more
        self.assertNotIn("driftTolerance(", self.code)

    def test_every_homed_write_is_a_reference(self):
        # homing's zero at the lower switch, the re-anchor, the re-zero, and the correction once
        # a homed lift has felt the bottom; not homed, that last write leaves the drift alone
        # (felt out, the lift stands below the switch then: home is where that closed). Homed without
        # its end stop, the zero is written once more where the switch lets go
        homing = function_body(self.code, "MotionController::homingFoundBottom") or ""
        self.assertRegex(homing, r"ENCODER_WRITE\(\s*encoder\s*,\s*HOME_OFFSET_COUNTS\s*\+\s*pos\s*-\s*pressedAt\s*\)\s*;"
                                 r"\s*positionReferenced\(\s*\)\s*;")
        self.assertEqual(5, self.code.count("ENCODER_WRITE("))
        self.assertEqual(5, self.code.count("positionReferenced();"))
        felt = function_body(self.code, "MotionController::feltTheBottom") or ""
        self.assertRegex(felt, r"ENCODER_WRITE\(\s*encoder\s*,\s*to\s*\)\s*;\s*feltAt\s*=\s*to\s*;"
                               r"\s*if\s*\(\s*homed\s*\)\s*\{\s*positionReferenced\(\s*\)\s*;")


class TheRiseSinceTheReference(unittest.TestCase):
    """1.1.0: update() adds the upward counts of every moving pass to riseSinceRef."""

    @classmethod
    def setUpClass(cls):
        with open(SRC, encoding="utf-8") as f:
            cls.code = strip_comments(f.read())

    def test_update_tracks_the_rise_first(self):
        body = function_body(self.code, "MotionController::update") or ""
        self.assertRegex(body, r"^\s*trackRise\(\s*\)\s*;")

    def test_only_moving_passes_count(self):
        body = function_body(self.code, "MotionController::trackRise") or ""
        m = re.search(r"if\s*\(\s*isMoving\(\)\s*\)\s*\{\s*riseSinceRef\s*=\s*motionprofile::addRise\(\s*riseSinceRef\s*,"
                      r"\s*(\w+)\s*-\s*riseTrackPos\s*\)\s*;\s*\}\s*riseTrackPos\s*=\s*\1\s*;", body)
        self.assertIsNotNone(m, "trackRise() must add the rise only while moving, and always move its baseline")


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
        body = function_body(self.code, "MotionController::lowerSwitchError") or ""
        self.assertRegex(body, r"^\s*lowerSwitchErrorState\(")
        self.assertIn('"Lower switch did not trigger - check lower switch"', body)
        self.assertIn('"Lower switch did not trigger (stalled) - check lower switch"', body)
        marked = function_body(self.code, "MotionController::lowerSwitchErrorState") or ""
        # with both switches pressed it is their wiring, whatever the down ended on
        self.assertRegex(marked, r"^\s*lowerSwitchFault\s*=\s*true\s*;\s*enterErrorState\(\s*motionprofile::wiringFault\("
                                 r"[^?]*\?\s*BOTH_PRESSED\s*:\s*message\s*\)\s*;")
        self.assertEqual(1, self.code.count("lowerSwitchFault = true"), "only errors about that switch are marked")
        # the missed switch, the three ends of a down under a switch stuck pressed (one of them: no end stop
        # came), the same again where it has been pushed enough or found none, and a down with both switches
        # pressed (1.1.2)
        self.assertEqual(8, self.code.count("lowerSwitchErrorState("))

    def test_clear_asks_homed_after_clear_and_drops_homing(self):
        m = re.search(r"bool\s+(\w+)\s*=\s*motionprofile::homedAfterClear\(\s*homed\s*,\s*lowerSwitchFault\s*\)\s*;",
                      self.clear)
        self.assertIsNotNone(m)
        self.assertRegex(self.clear, r"lowerSwitchFault\s*=\s*false\s*;")
        # dropHoming() only in the branch that the result guards: an unguarded call would drop
        # homing on every #HLX (after a stall, a timeout, or from STOPPED)
        guard = re.search(r"if\s*\(\s*homed\s*&&\s*!\s*%s\s*\)\s*\{" % m.group(1), self.clear)
        self.assertIsNotNone(guard, "dropHoming() must sit under if (homed && !%s)" % m.group(1))
        branch = braced_block(self.clear, guard.start())
        self.assertIn('dropHoming("lower")', branch)
        self.assertIn("Console.println(", branch, "the console says the lift is no longer homed")
        self.assertEqual(1, self.clear.count("dropHoming("))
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

    def test_a_raise_reanchors_before_going_idle(self):
        self.assertRegex(self.top, r"referenceAtSwitch\(\s*1\s*\)\s*;")
        self.assertLess(self.top.find("referenceAtSwitch("), self.top.find("setState(IDLE)"))

    def test_switch_seen_open_only_once_past_the_upper_check(self):
        seen = self.up.find("switchSeenOpen = true")
        self.assertNotEqual(-1, seen)
        self.assertNotIn("switchSeenOpen = true", self.top)
        self.assertGreater(seen, self.up.find("upperLimit.isTriggered()"))
        self.assertLess(seen, self.up.find("setMotorSpeed("))


class GotosReReference(unittest.TestCase):
    """1.1.0: a homed goto that runs onto the switch ahead takes it as the position
    reference too. Gotos stop at their targets, short of the switches, so a lift moved
    by a slider drifts until a rise meets the upper switch; without this, the drift grew
    on and a later #HLD stopped in "Lower switch did not trigger"."""

    @classmethod
    def setUpClass(cls):
        with open(SRC, encoding="utf-8") as f:
            cls.code = strip_comments(f.read())
        cls.goto = function_body(cls.code, "MotionController::handleMovingToTarget") or ""
        cls.start = function_body(cls.code, "MotionController::gotoPosition") or ""

    def test_a_goto_stopped_by_a_switch_references_it(self):
        m = re.search(r"if\s*\(\s*checkLimits\(\s*moveDir\s*\)\s*\)\s*\{\s*referenceAtSwitch\(\s*moveDir\s*\)\s*;"
                      r"\s*setState\(\s*IDLE\s*\)\s*;", self.goto)
        self.assertIsNotNone(m, "a goto stopped by checkLimits() must call referenceAtSwitch(moveDir) first")

    def test_switch_seen_open_once_past_the_limit_check(self):
        seen = self.goto.find("switchSeenOpen = true")
        self.assertNotEqual(-1, seen)
        limits = self.goto.find("checkLimits(moveDir)")
        self.assertGreater(seen, limits + len(braced_block(self.goto, limits)))
        self.assertLess(seen, self.goto.find("setMotorSpeed("))

    def test_a_goto_from_rest_or_turning_round_forgets_the_switch(self):
        m = re.search(r"int8_t\s+(\w+)\s*=\s*\(\s*target\s*>=\s*ENCODER_READ\(encoder\)\s*\)\s*\?\s*1\s*:\s*-1\s*;", self.start)
        self.assertIsNotNone(m)
        d = m.group(1)
        forget = re.search(r"if\s*\(\s*state\s*!=\s*MOVING_TO_TARGET\s*\|\|\s*%s\s*!=\s*moveDir\s*\)\s*\{"
                           r"\s*beginMove\(\s*\)\s*;\s*\}" % d, self.start)
        self.assertIsNotNone(forget)
        self.assertLess(forget.start(), self.start.find("moveDir = %s" % d))
        self.assertLess(forget.start(), self.start.find("setState(MOVING_TO_TARGET)"))

    def test_homing_never_references(self):
        homing = function_body(self.code, "MotionController::handleHoming") or ""
        self.assertNotIn("referenceAtSwitch(", homing)
        # handleManualUp, feelForBottom, handleMovingToTarget and the definition
        self.assertEqual(4, self.code.count("referenceAtSwitch("))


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
