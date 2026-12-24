#!/usr/bin/env python3
"""Checks the lift guard's wiring in src/, which needs the Arduino core and so
is not in the native tests (the guard itself: test/test_lift_guard). Every
mesh or "hl" line asks the guard before it runs; a refusal is printed and
broadcast and does not move the console mirror; the grant's and close-ask's
answer goes as #HLQD's does; every end that is not a line (the radio task's
early #HLS, the purge after it, maintenance, rejoin) ends the permission; and
NVS keeps the guard and hw in "hlguard".

Run: python3 -B -m unittest discover -s tools -p 'test_holomesh_guard.py' -v
"""
import os
import re
import unittest

SRC = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src")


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


def braced(text, start):
    """(body, end) of the first {...} block at or after `start`; end is just past
    its closing brace. ("", -1) if there is none."""
    i = text.find("{", start)
    if i < 0:
        return "", -1
    depth, j = 1, i + 1
    while depth and j < len(text):
        if text[j] == "{":
            depth += 1
        elif text[j] == "}":
            depth -= 1
        j += 1
    return text[i + 1:j - 1], j


def read(name):
    with open(os.path.join(SRC, name), encoding="utf-8") as f:
        return strip_comments(f.read())


def between(text, start, stops):
    """The text from `start` to the first of `stops` after it (or the end)."""
    i = text.find(start)
    if i < 0:
        return ""
    ends = [text.find(s, i + len(start)) for s in stops]
    ends = [e for e in ends if e >= 0]
    return text[i:min(ends)] if ends else text[i:]


def branch_body(text, word, sub=None):
    """The block after `strcmp(cmd, "<word>") == 0` (and, with `sub`, the inner
    `strcmp(arg, "<sub>") == 0` block); "" if there is none."""
    m = re.search(r'strcmp\(\s*cmd\s*,\s*"%s"\s*\)\s*==\s*0\s*\)' % re.escape(word), text)
    if not m:
        return ""
    body, _ = braced(text, m.end())
    if sub is None:
        return body
    m = re.search(r'strcmp\(\s*arg\s*,\s*"%s"\s*\)\s*==\s*0\s*\)' % re.escape(sub), body)
    if not m:
        return ""
    return braced(body, m.end())[0]


class HoloMeshGuard(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.main = read("main.cpp")
        cls.code = read("HoloMesh.cpp")
        cls.dispatch = function_body(cls.code, "dispatch") or ""

    def test_guard_store_is_hlguard(self):
        prefs = read("GuardPrefs.cpp")
        self.assertRegex(prefs, r'begin\(\s*"hlguard"\s*,\s*false\s*\)')
        self.assertRegex(prefs, r'putUChar\(\s*"guard"\s*,')
        self.assertRegex(prefs, r'putULong\(\s*"hw"\s*,')
        self.assertRegex(prefs, r'getUChar\(\s*"guard"\s*,\s*0\s*\)')
        self.assertRegex(prefs, r'getULong\(\s*"hw"\s*,\s*0\s*\)')
        self.assertIn('"[guard] save failed"', prefs)
        self.assertRegex(read("GuardPrefs.h"), r"class\s+GuardPrefs\s*:\s*public\s+lift::GuardStore")

    def test_guard_begins_before_the_mesh(self):
        setup = function_body(self.code, "holoMeshSetup") or ""
        pw = setup.find("password[0]")
        self.assertGreaterEqual(pw, 0, "holoMeshSetup no longer tests the mesh password")
        for call in ("s_guardStore.begin(", "s_guard.begin("):
            i = setup.find(call)
            self.assertGreaterEqual(i, 0, "holoMeshSetup does not call %s)" % call)
            self.assertLess(i, pw, "%s) comes after the mesh password test" % call)

    def test_guard_lines_are_ours(self):
        self.assertIn("parseGuardLine(", function_body(self.code, "isOurs") or "")

    def test_dispatch_asks_the_guard_first(self):
        on_line = self.dispatch.find("s_guard.onLine(")
        self.assertGreaterEqual(on_line, 0, "dispatch does not ask the guard")
        self.assertLess(on_line, self.dispatch.find("parseLift("), "parseLift( runs before the guard is asked")
        for action in ("REFUSE", "ANSWER", "DONE", "RUN_END_ONLY"):
            self.assertIn("GuardAction::" + action, self.dispatch)

    def test_refusal_prints_broadcasts_and_keeps_the_mirror(self):
        self.assertIn('"[guard] refused %s from node %u', self.dispatch)
        refuse = between(self.dispatch, "GuardAction::REFUSE", ["return"])
        self.assertIn("formatRefused(", refuse)
        self.assertRegex(refuse, r"\breply\(")
        self.assertEqual(self.dispatch.count("setTarget("), 1, "dispatch must set the mirror target once")
        i = self.dispatch.find("GuardAction::REFUSE")
        ret = self.dispatch.find("return", i)
        self.assertGreaterEqual(i, 0)
        self.assertLess(ret, self.dispatch.find("setTarget("), "a refusal moves the console mirror")
        self.assertNotIn("setTarget(", function_body(self.code, "dispatchMesh") or "")

    def test_guard_answer_is_an_ensured_unicast(self):
        answer = between(self.dispatch, "GuardAction::ANSWER", ["GuardAction::"])
        self.assertIn("formatGuardAnswer(", answer)
        # Exactly two arguments: the third (ensured) keeps its default, true.
        self.assertRegex(answer, r"s_node\.send\(\s*sender\s*,\s*\w+\s*\)")
        self.assertNotRegex(answer, r"s_node\.send\([^)]*,[^)]*,")
        self.assertNotIn("broadcast(", answer)
        self.assertNotRegex(answer, r"\breply\(")
        self.assertNotIn("replies", answer)
        self.assertIn("Console.println(", answer)
        self.assertIn('"[guard] answer to node %u not sent', answer)

    def test_numbered_fan_on_runs_the_relay(self):
        fan = self.dispatch.find("GuardLine::Kind::FAN_ON")
        self.assertGreaterEqual(fan, 0)
        self.assertGreater(self.dispatch.find("setHolofanPower(true)", fan), fan)

    def test_console_lines_print_the_note(self):
        gate = self.dispatch.find("wouldGate(")
        self.assertGreaterEqual(gate, 0)
        self.assertGreater(self.dispatch.find("holoGuardConsoleMove(", gate), gate)
        self.assertNotIn("console move, not checked", self.dispatch)
        move = function_body(self.code, "holoGuardConsoleMove") or ""
        self.assertIn('"[guard] console move, not checked"', move)
        self.assertEqual(self.code.count("console move, not checked"), 1, "the note has one text, one site")

    def test_console_ends(self):
        for word, sub in (("stop", None), ("down", None), ("relay", "off"), ("holofan", "off")):
            body = branch_body(self.main, word, sub)
            self.assertIn("holoGuardEnd(", body, "%s %s does not end the permission" % (word, sub or ""))

    def test_console_moves_print_the_note(self):
        for word, sub in (("up", None), ("home", None), ("goto", None), ("relay", "on"), ("holofan", "on")):
            body = branch_body(self.main, word, sub)
            self.assertIn("holoGuardConsoleMove(", body, "%s %s does not print the note" % (word, sub or ""))
        pos = branch_body(self.main, "pos", None)
        report_at = pos.find("position=")
        self.assertGreater(report_at, 0)
        self.assertIn("holoGuardConsoleMove(", pos[:report_at])
        report = pos[report_at:]
        self.assertNotIn("holoGuardConsoleMove(", report)

    def test_console_guard_word(self):
        self.assertIn("holoGuardConsole(", branch_body(self.main, "guard", None))
        self.assertIn("guard [<node>|off]", self.main)
        console = function_body(self.code, "holoGuardConsole") or ""
        self.assertRegex(console, r'"#HLAG')
        self.assertIn("dispatch(LOCAL_SENDER", console)
        self.assertIn("guard=%u hw=%", console)
        self.assertIn("ERROR Usage: guard [<1-20>|off]", console)

    def test_radio_stop_records_every_sender(self):
        peek = function_body(self.code, "onPeek") or ""
        mark = peek.find("s_stopFrom.fetch_or(")
        self.assertGreaterEqual(mark, 0, "onPeek does not record the sender")
        self.assertLess(mark, peek.find("s_stop.store("), "the sender's bit must land before the stop flag")
        take = function_body(self.code, "holoMeshTakeStop") or ""
        stop = take.find("s_stop.exchange(")
        senders = take.find("s_stopFrom.exchange(0")
        self.assertGreaterEqual(stop, 0)
        self.assertGreater(senders, stop, "the senders are taken before the stop flag")
        self.assertGreater(take.find("s_purgeFrom |=", senders), senders)
        self.assertGreater(take.find("endStops(", senders), senders)
        ends = function_body(self.code, "endStops") or ""
        loop = re.search(r"\b(for|while)\s*\(", ends)
        self.assertIsNotNone(loop, "endStops has no loop over the senders")
        body, after = braced(ends, loop.end())
        self.assertRegex(body, r"holoGuardEnd\(\s*\w+\s*\)")
        self.assertRegex(ends[after:], r"holoGuardEnd\(\s*\)", "no bare holoGuardEnd() after the loop")

    def test_purge_ends_again(self):
        loop = function_body(self.code, "holoMeshLoop") or ""
        purge_at = loop.find("if (s_purgeMoves)")
        self.assertGreaterEqual(purge_at, 0)
        purge, _ = braced(loop, purge_at)
        for_at = re.search(r"\bfor\s*\(", purge)
        self.assertIsNotNone(for_at)
        drained, after = braced(purge, for_at.end())
        down = drained.find("Cmd::DOWN")
        self.assertGreaterEqual(down, 0, "the purge does not single out a dropped #HLD")
        self.assertRegex(drained[down:], r"holoGuardEnd\(\s*queued\[i\]\.sender\s*\)")
        rest = purge[after:]
        again = rest.find("endStops(s_purgeFrom)")
        self.assertGreaterEqual(again, 0, "no end after the purge with each STOP's sender")
        self.assertRegex(rest[again:], r"s_purgeFrom\s*=\s*0\s*;")

    def test_tick_before_the_queue(self):
        loop = function_body(self.code, "holoMeshLoop") or ""
        tick = loop.find("s_guard.tick(")
        self.assertGreaterEqual(tick, 0)
        self.assertLess(tick, loop.find("popCommand("))

    def test_every_rejoin_and_maintenance_ends(self):
        rejoins = [m.end() for m in re.finditer(r"\.rejoin\(\)", self.code)]
        self.assertGreaterEqual(len(rejoins), 1, "expected meshStart's: the maintenance return and the radio retry")
        for at in rejoins:
            stops = [self.code.find(s, at) for s in ("}", "break;", "case ")]
            end = min(s for s in stops if s >= 0)
            self.assertIn("holoGuardEnd(", self.code[at:end], "a rejoin() is not followed by holoGuardEnd()")
        maint = function_body(self.code, "maintLoop") or ""
        for action in ("LEAVE_MESH_AND_JOIN", "RETURN_TO_MESH"):
            case = between(maint, "maint::Action::" + action, ["case "])
            self.assertIn("holoGuardEnd(", case, "%s does not end the permission" % action)

    def test_info_reports_the_guard(self):
        snap = function_body(self.code, "snapshot") or ""
        self.assertRegex(snap, r"s\.guard\s*=")
        self.assertRegex(snap, r"s\.hw\s*=")
        self.assertRegex(snap, r"s\.perm\s*=[^;]*permN\(\s*millis\(\)\s*\)")


if __name__ == "__main__":
    unittest.main()
