#!/usr/bin/env python3
"""Writes test/test_lift_guard/guard_cases.inc, the C++ form of the lift
guard's shared fixture test/fixtures/lift-guard-cases.json, for the native
suite's test_fixture_cases. The fixture is written by hand; this tool only
turns it into C++ (tools/test_gen_guard_cases.py checks the .inc is current).

    python3 tools/gen_guard_cases.py           write the .inc
    python3 tools/gen_guard_cases.py --check   exit 1 if the .inc differs from what it would write

A check, reboot or store step has no time of its own: it carries the
previous step's, so a check reads permN at that time.
"""
import json
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FIXTURE = os.path.join(ROOT, "test", "fixtures", "lift-guard-cases.json")
INC = os.path.join(ROOT, "test", "test_lift_guard", "guard_cases.inc")

HEADER = """\
// Generated from test/fixtures/lift-guard-cases.json by tools/gen_guard_cases.py: do not edit.
// Included by test_lift_guard.cpp only. A check, reboot or store step carries the previous step's time.

enum class StepKind : uint8_t { LINE, TICK, REBOOT, STORE, CHECK, END };
struct StepLift { lift::State state; int32_t pos; bool homed, upper, lower, fan; };
struct CaseCheck { int16_t guard; int64_t hw, riseFloor, fanFloor, permN; int8_t foreignStop; };  // -1: not checked
struct CaseStep {
  StepKind kind; uint32_t at; uint8_t from; const char* line; StepLift lift;
  const char* expectDo;          // "run" "run_end_only" "refuse" "answer" "none"
  const char* answer;            // nullptr for null
  const char* refused;           // nullptr for null
  bool storeOk; CaseCheck check;
};
struct GuardCase { const char* name; uint8_t guard; uint32_t hw; const CaseStep* steps; size_t count; };
"""
KINDS = ("line", "tick", "reboot", "store", "check", "end")
CHECK_ORDER = ("guard", "hw", "riseFloor", "fanFloor", "permN", "foreignStop")
NO_LIFT = {"state": "IDLE", "pos": 0, "homed": False, "upper": False, "lower": False, "fan": False}


def c_str(s):
    if s is None:
        return "nullptr"
    if not all(" " <= ch <= "~" for ch in s):
        raise ValueError("not printable ASCII: %r" % s)
    return '"%s"' % s.replace("\\", "\\\\").replace('"', '\\"')


def c_bool(b):
    return "true" if b else "false"


def c_lift(lift):
    return "{lift::State::%s, %d, %s, %s, %s, %s}" % (
        lift["state"], lift["pos"], c_bool(lift["homed"]), c_bool(lift["upper"]), c_bool(lift["lower"]),
        c_bool(lift["fan"]))


def c_check(check):
    def field(k):
        if k not in check:
            return "-1"
        v = check[k]
        return ("1" if v else "0") if k == "foreignStop" else str(v)
    return "{%s}" % ", ".join(field(k) for k in CHECK_ORDER)


def c_step(step, at):
    kind = next(k for k in KINDS if k in step)
    expect = step.get("expect", {})
    return "{StepKind::%s, %d, %d, %s, %s, %s, %s, %s, %s, %s}" % (
        kind.upper(), at, step.get("from", 0), c_str(step.get("line")), c_lift(step.get("lift", NO_LIFT)),
        c_str(expect.get("do")), c_str(expect.get("answer")), c_str(expect.get("refused")),
        c_bool(step.get("store", "ok") == "ok"), c_check(step.get("check", {})))


def render(fixture):
    """The .inc's text for the parsed fixture: deterministic, LF line ends."""
    out = [HEADER]
    entries = []
    for i, case in enumerate(fixture["cases"]):
        array = "CASE_%02d_STEPS" % i
        out.append("\n// %s\nstatic const CaseStep %s[] = {\n" % (case["name"], array))
        at = 0
        for step in case["steps"]:
            at = step.get("at", at)
            out.append("  %s,\n" % c_step(step, at))
        out.append("};\n")
        entries.append("  {%s, %d, %d, %s, sizeof(%s) / sizeof(%s[0])},\n" % (
            c_str(case["name"]), case["guard"], case["hw"], array, array, array))
    out.append("\nstatic const GuardCase GUARD_CASES[] = {\n")
    out.extend(entries)
    out.append("};\nstatic const size_t GUARD_CASE_COUNT = sizeof(GUARD_CASES) / sizeof(GUARD_CASES[0]);\n")
    return "".join(out)


def main(argv=None):
    args = sys.argv[1:] if argv is None else argv
    if args not in ([], ["--check"]):
        print("usage: gen_guard_cases.py [--check]", file=sys.stderr)
        return 2
    with open(FIXTURE, encoding="utf-8") as f:
        text = render(json.load(f))
    if args:
        current = None
        if os.path.exists(INC):
            with open(INC, encoding="utf-8", newline="") as f:
                current = f.read()
        if current != text:
            print("guard_cases.inc is not current: run python3 tools/gen_guard_cases.py", file=sys.stderr)
            return 1
        return 0
    with open(INC, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
