#!/usr/bin/env python3
"""Checks the #HLQD answer path in src/HoloMesh.cpp, which needs the Arduino
core and so is not in the native tests (the answer's text and the "down"
decision are: test/test_lift_commands; WcbNode::send itself:
test/test_wcb_node). The answer must go to the WCB that asked, as an ensured
(ETM-tracked) unicast, WcbNode::send(sender, text) with its default
ensured=true; never as a broadcast, and not silenced by #HLZP0. An "hl"
bench command prints it instead.

Run: python3 -B -m unittest discover -s tools -p 'test_holomesh_hlqd.py' -v
"""
import os
import re
import unittest

SRC = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src", "HoloMesh.cpp")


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


class HoloMeshDownQuery(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with open(SRC, encoding="utf-8") as f:
            cls.code = strip_comments(f.read())
        cls.answer = function_body(cls.code, "answerDownQuery")

    def test_answer_function_exists(self):
        self.assertIsNotNone(self.answer, "src/HoloMesh.cpp has no answerDownQuery()")

    def test_answer_is_an_ensured_unicast_to_the_sender(self):
        # Exactly two arguments: the third (ensured) keeps its default, true.
        self.assertRegex(self.answer or "", r"s_node\.send\(\s*sender\s*,\s*\w+\s*\)")
        self.assertNotRegex(self.answer or "", r"s_node\.send\([^)]*,[^)]*,")

    def test_answer_is_never_a_broadcast(self):
        self.assertNotIn("broadcast(", self.answer or "")
        self.assertNotRegex(self.answer or "", r"\breply\(")

    def test_answer_is_not_silenced_by_replies_off(self):
        self.assertNotIn("replies", self.answer or "")

    def test_bench_prints_the_answer(self):
        self.assertRegex(self.answer or "", r"sender\s*==\s*LOCAL_SENDER")
        self.assertIn("Console.println(", self.answer or "")

    def test_answer_uses_the_shared_decision_and_text(self):
        self.assertIn("lift::isLiftDown(", self.answer or "")
        self.assertIn("lift::formatDownAnswer(", self.answer or "")

    def test_dispatch_runs_hlqd(self):
        dispatch = function_body(self.code, "dispatch") or ""
        self.assertIn("lift::parseDownQuery(", dispatch)
        self.assertIn("answerDownQuery(", dispatch)

    def test_hlqd_counts_as_ours_for_the_console_mirror(self):
        self.assertIn("lift::parseDownQuery(", function_body(self.code, "isOurs") or "")


if __name__ == "__main__":
    unittest.main()
