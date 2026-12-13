#include <unity.h>
#include <stdio.h>
#include <string.h>
#include <memory>
#include "LiftGuard.h"

using namespace lift;

void setUp() {}
void tearDown() {}

static void rejectAll(const char* const* lines, size_t n) {
  for (size_t i = 0; i < n; i++) {
    GuardLine g;
    TEST_ASSERT_FALSE_MESSAGE(parseGuardLine(lines[i], g), lines[i]);
  }
}
#define REJECT(...) do { const char* l[] = {__VA_ARGS__}; rejectAll(l, sizeof(l) / sizeof(l[0])); } while (0)

void test_parse_guard_set() {
  GuardLine g;
  TEST_ASSERT_TRUE(parseGuardLine("#HLAG2", g));
  TEST_ASSERT_EQUAL((int)GuardLine::Kind::SET_GUARD, (int)g.kind);
  TEST_ASSERT_EQUAL_UINT8(2, g.node);
  TEST_ASSERT_TRUE(parseGuardLine("#HLAG0", g));
  TEST_ASSERT_EQUAL_UINT8(0, g.node);
  TEST_ASSERT_TRUE(parseGuardLine("#HLAG20", g));
  TEST_ASSERT_EQUAL_UINT8(20, g.node);
  REJECT("#HLAG21", "#HLAG", "#HLAG02", "#HLAG-1", "#HLAG 2", "#HLAGx", "#HLAG2,");
}

void test_parse_grant() {
  GuardLine g;
  TEST_ASSERT_TRUE(parseGuardLine("#HLA1,10,hq0001,@", g));
  TEST_ASSERT_EQUAL((int)GuardLine::Kind::GRANT, (int)g.kind);
  TEST_ASSERT_EQUAL_UINT32(1, g.n);
  TEST_ASSERT_EQUAL_UINT16(10, g.s);
  TEST_ASSERT_EQUAL_STRING("hq0001", g.q.var);
  TEST_ASSERT_EQUAL_CHAR('@', g.q.cmdChar);
  TEST_ASSERT_TRUE(parseGuardLine("#HLA4294967295,600,v", g));
  TEST_ASSERT_EQUAL_UINT32(4294967295UL, g.n);
  TEST_ASSERT_EQUAL_UINT16(600, g.s);
  TEST_ASSERT_EQUAL_CHAR(';', g.q.cmdChar);
}

void test_parse_close_ask() {
  GuardLine g;
  TEST_ASSERT_TRUE(parseGuardLine("#HLA7,0,hq0002,@", g));
  TEST_ASSERT_EQUAL((int)GuardLine::Kind::CLOSE_ASK, (int)g.kind);
  TEST_ASSERT_EQUAL_UINT32(7, g.n);
  TEST_ASSERT_EQUAL_UINT16(0, g.s);
  TEST_ASSERT_EQUAL_STRING("hq0002", g.q.var);
}

void test_parse_refuses_bad_numbers_and_names() {
  REJECT("#HLA0,10,v", "#HLA4294967296,10,v", "#HLA01,10,v", "#HLA+1,10,v", "#HLA1,601,v", "#HLA1,00,v",
         "#HLA1,010,v", "#HLA1,10", "#HLA1,10,", "#HLA1,10,v,", "#HLA1,10,v,@@", "#HLA1,10,bad-name",
         "#HLA1,10,v,a", "#HLA1,10,v,^", "#HLA1,10,v,{", "#HLA1,10,1234567890123456", "#HLA1, 10,v");
}

void test_parse_fan_on() {
  GuardLine g;
  TEST_ASSERT_TRUE(parseGuardLine("#HLF1,1", g));
  TEST_ASSERT_EQUAL((int)GuardLine::Kind::FAN_ON, (int)g.kind);
  TEST_ASSERT_EQUAL_UINT32(1, g.n);
  TEST_ASSERT_TRUE(parseGuardLine("#HLF1,4294967295", g));
  TEST_ASSERT_EQUAL_UINT32(4294967295UL, g.n);
  REJECT("#HLF1", "#HLF1,", "#HLF1,0", "#HLF1,01", "#HLF1,4294967296", "#HLF1,5x");
}

void test_guard_lines_are_not_lift_commands() {
  const char* accepted[] = {"#HLAG2", "#HLAG0", "#HLA1,10,hq0001,@", "#HLA4294967295,600,v", "#HLA7,0,hq0002,@",
                            "#HLF1,1", "#HLF1,4294967295"};
  for (const char* l : accepted) {
    LiftCmd c;
    TEST_ASSERT_FALSE_MESSAGE(parseLift(l, c), l);
  }
  REJECT("#HLU", "#HLQDv", "#HLF1", "#HLA");
}

void test_guard_answer_text() {
  char out[32];
  DownQuery q;
  strcpy(q.var, "hq0042"); q.cmdChar = '@';
  TEST_ASSERT_EQUAL_INT(11, formatGuardAnswer(q, 2, out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("@V,hq0042,2", out);
  TEST_ASSERT_EQUAL_INT(11, formatGuardAnswer(q, 0, out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("@V,hq0042,0", out);
  TEST_ASSERT_EQUAL_INT(11, formatGuardAnswer(q, 1, out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("@V,hq0042,1", out);
  TEST_ASSERT_EQUAL_INT(-1, formatGuardAnswer(q, 3, out, sizeof(out)));
  TEST_ASSERT_EQUAL_INT(-1, formatGuardAnswer(q, 2, out, 11));
  TEST_ASSERT_EQUAL_INT(11, formatGuardAnswer(q, 2, out, 12));
  DownQuery d;
  strcpy(d.var, "liftdown"); d.cmdChar = ';';
  TEST_ASSERT_EQUAL_INT(13, formatGuardAnswer(d, 1, out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING(";V,liftdown,1", out);
  DownQuery l;
  strcpy(l.var, "123456789012345"); l.cmdChar = '@';
  TEST_ASSERT_EQUAL_INT(20, formatGuardAnswer(l, 2, out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("@V,123456789012345,2", out);
}

void test_refused_text() {
  char out[64];
  TEST_ASSERT_TRUE(LiftGuard::formatRefused("#HLU", 1, out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("#HL:REFUSED #HLU node=1", out);
  TEST_ASSERT_TRUE(LiftGuard::formatRefused("#HLF1,4294967295", 20, out, sizeof(out)));
  TEST_ASSERT_EQUAL_STRING("#HL:REFUSED #HLF1,4294967295 node=20", out);
  TEST_ASSERT_EQUAL(36, strlen(out));
  TEST_ASSERT_NOT_EQUAL('{', out[0]);
  TEST_ASSERT_NULL(strchr(out, '^'));
  char small[36];
  TEST_ASSERT_FALSE(LiftGuard::formatRefused("#HLF1,4294967295", 20, small, sizeof(small)));
  char fits[37];
  TEST_ASSERT_TRUE(LiftGuard::formatRefused("#HLF1,4294967295", 20, fits, sizeof(fits)));
}

// ---- The guard's state: permission numbers, the saved guard and hw, the ends ----

struct FakeStore : GuardStore {
  uint8_t  guard;
  uint32_t hw;
  bool     fail = false;   // every save fails
  int      guardWrites = 0;
  int      hwWrites = 0;
  FakeStore(uint8_t g, uint32_t h) : guard(g), hw(h) {}
  uint8_t  loadGuard() override { return guard; }
  uint32_t loadHw() override { return hw; }
  bool saveGuard(uint8_t node) override {
    if (fail) return false;
    guard = node;
    guardWrites++;
    return true;
  }
  bool saveHw(uint32_t v) override {
    if (fail) return false;
    hw = v;
    hwWrites++;
    return true;
  }
};

// The lift snapshots of the shared fixture's table
static Status snap(State state, int32_t pos, bool homed, bool upper, bool lower, bool fan) {
  Status s;
  s.state = state; s.pos = pos; s.homed = homed; s.upper = upper; s.lower = lower; s.fan = fan;
  return s;
}
static Status down()     { return snap(State::IDLE, -13, true, false, true, false); }
static Status lowering() { return snap(State::MOVING_DOWN, 800, true, false, false, false); }
static Status landing()  { return snap(State::MOVING_DOWN, -10, true, false, true, false); }
static Status fault()    { return snap(State::ERROR, 900, true, false, false, false); }

static const uint32_t T = 1000;   // the clock, where a test does not move it

static GuardResult send(LiftGuard& g, uint8_t from, const char* line, const Status& s = down(), uint32_t now = T) {
  return g.onLine(from, line, s, now);
}

// "#HLA<n>,10,v,@" from the guard node 2
static GuardResult grant(LiftGuard& g, uint32_t n, const Status& s = down(), uint32_t now = T) {
  char line[32];
  snprintf(line, sizeof(line), "#HLA%lu,10,v,@", (unsigned long)n);
  return g.onLine(2, line, s, now);
}

#define ASSERT_ACTION(a, r) TEST_ASSERT_EQUAL_MESSAGE((int)(a), (int)(r).action, "action")
#define ASSERT_ANSWER(d, r) do {                       \
    GuardResult r_ = (r);                              \
    ASSERT_ACTION(GuardAction::ANSWER, r_);            \
    TEST_ASSERT_EQUAL_UINT8_MESSAGE((d), r_.answer, "answer"); \
  } while (0)
#define ASSERT_FLOORS(g, rise, fan) do {               \
    TEST_ASSERT_EQUAL_UINT32_MESSAGE((rise), (g).riseFloor(), "riseFloor"); \
    TEST_ASSERT_EQUAL_UINT32_MESSAGE((fan), (g).fanFloor(), "fanFloor");    \
  } while (0)
// hw in RAM and in the store, and how many times the store was written
#define ASSERT_HW(g, st, v, writes) do {               \
    TEST_ASSERT_EQUAL_UINT32_MESSAGE((v), (g).hw(), "hw");        \
    TEST_ASSERT_EQUAL_UINT32_MESSAGE((v), (st).hw, "stored hw");  \
    TEST_ASSERT_EQUAL_MESSAGE((writes), (st).hwWrites, "hwWrites"); \
  } while (0)

void test_begin_loads_the_store() {
  FakeStore st(2, 9);
  LiftGuard g(st);
  g.begin();
  TEST_ASSERT_EQUAL_UINT8(2, g.guardNode());
  ASSERT_HW(g, st, 9, 0);
  ASSERT_FLOORS(g, 9, 9);
  TEST_ASSERT_EQUAL_UINT32(0, g.permN(T));
  TEST_ASSERT_FALSE(g.foreignStop());
  TEST_ASSERT_EQUAL(0, st.guardWrites);
}

void test_stored_guard_above_20_reads_as_off() {
  const uint8_t damaged[] = {21, 255};
  for (uint8_t v : damaged) {
    FakeStore st(v, 3);
    LiftGuard g(st);
    g.begin();
    TEST_ASSERT_EQUAL_UINT8(0, g.guardNode());
    TEST_ASSERT_EQUAL_UINT32(3, g.hw());
    TEST_ASSERT_EQUAL(0, st.guardWrites);
  }
  FakeStore top(20, 3);
  LiftGuard g(top);
  g.begin();
  TEST_ASSERT_EQUAL_UINT8(20, g.guardNode());
}

void test_guard_off_answers_2_and_changes_nothing() {
  FakeStore st(0, 0);
  LiftGuard g(st);
  g.begin();
  GuardResult r = send(g, 2, "#HLA1,10,v,@");
  ASSERT_ANSWER(2, r);
  TEST_ASSERT_EQUAL_STRING("v", r.reply.var);
  TEST_ASSERT_EQUAL_CHAR('@', r.reply.cmdChar);
  ASSERT_ANSWER(2, send(g, 2, "#HLA1,0,v,@"));
  ASSERT_HW(g, st, 0, 0);
  ASSERT_FLOORS(g, 0, 0);
  TEST_ASSERT_EQUAL_UINT32(0, g.permN(T));
  ASSERT_ACTION(GuardAction::RUN, send(g, 1, "#HLS"));
  TEST_ASSERT_FALSE(g.foreignStop());
}

void test_answer_2_to_any_node_but_the_guard() {
  FakeStore st(2, 5);
  LiftGuard g(st);
  g.begin();
  ASSERT_ANSWER(1, grant(g, 6));
  const uint8_t others[] = {1, 0};
  for (uint8_t from : others) {
    ASSERT_ANSWER(2, send(g, from, "#HLA7,10,v,@"));
    ASSERT_ANSWER(2, send(g, from, "#HLA7,0,v,@"));
  }
  ASSERT_HW(g, st, 6, 1);
  ASSERT_FLOORS(g, 5, 5);
  TEST_ASSERT_EQUAL_UINT32(6, g.permN(T));
}

void test_set_guard_saves_then_sets() {
  FakeStore st(2, 4);
  LiftGuard g(st);
  g.begin();
  ASSERT_ACTION(GuardAction::DONE, send(g, 5, "#HLAG3"));
  TEST_ASSERT_EQUAL_UINT8(3, g.guardNode());
  TEST_ASSERT_EQUAL_UINT8(3, st.guard);
  TEST_ASSERT_EQUAL(1, st.guardWrites);
  ASSERT_ACTION(GuardAction::DONE, send(g, 5, "#HLAG3"));   // the same node again: no write
  TEST_ASSERT_EQUAL(1, st.guardWrites);
  ASSERT_ACTION(GuardAction::DONE, send(g, 0, "#HLAG0"));   // the console
  TEST_ASSERT_EQUAL_UINT8(0, g.guardNode());
  TEST_ASSERT_EQUAL_UINT8(0, st.guard);
  TEST_ASSERT_EQUAL(2, st.guardWrites);
  TEST_ASSERT_EQUAL(0, st.hwWrites);
}

void test_set_guard_save_failure_keeps_the_old_node() {
  FakeStore st(2, 4);
  LiftGuard g(st);
  g.begin();
  ASSERT_ANSWER(1, grant(g, 5));
  st.fail = true;
  ASSERT_ACTION(GuardAction::DONE, send(g, 2, "#HLAG3"));
  TEST_ASSERT_EQUAL_UINT8(2, g.guardNode());
  TEST_ASSERT_EQUAL_UINT8(2, st.guard);
  TEST_ASSERT_EQUAL_UINT32(5, g.permN(T));
  ASSERT_FLOORS(g, 4, 4);
}

void test_guard_change_ends_the_permission() {
  FakeStore st(2, 3);
  LiftGuard g(st);
  g.begin();
  ASSERT_ANSWER(1, grant(g, 4));
  ASSERT_FLOORS(g, 3, 3);
  ASSERT_ACTION(GuardAction::DONE, send(g, 2, "#HLAG3"));
  TEST_ASSERT_EQUAL_UINT32(0, g.permN(T));
  ASSERT_FLOORS(g, 4, 4);
  TEST_ASSERT_FALSE(g.foreignStop());
  g.endFrom(1, T);   // a stop from a node other than the new guard node 3
  TEST_ASSERT_TRUE(g.foreignStop());
  ASSERT_ACTION(GuardAction::DONE, send(g, 2, "#HLAG2"));
  TEST_ASSERT_TRUE(g.foreignStop());   // only the guard node's #HLQD clears it
}

void test_grant_granted() {
  FakeStore st(2, 4);
  LiftGuard g(st);
  g.begin();
  GuardResult r = send(g, 2, "#HLA5,10,v,@");
  ASSERT_ANSWER(1, r);
  TEST_ASSERT_EQUAL_STRING("v", r.reply.var);
  TEST_ASSERT_EQUAL_CHAR('@', r.reply.cmdChar);
  ASSERT_HW(g, st, 5, 1);
  TEST_ASSERT_EQUAL_UINT32(5, g.permN(T));
  ASSERT_FLOORS(g, 4, 4);
  // Any other line runs and changes nothing
  ASSERT_ACTION(GuardAction::RUN, send(g, 1, "#HLQ"));
  ASSERT_ACTION(GuardAction::RUN, send(g, 1, "#HLX"));
  TEST_ASSERT_EQUAL_UINT32(5, g.permN(T));
  ASSERT_FLOORS(g, 4, 4);
  TEST_ASSERT_FALSE(g.foreignStop());
}

void test_grant_refusals() {
  FakeStore st(2, 10);
  LiftGuard g(st);
  g.begin();
  ASSERT_ANSWER(0, grant(g, 10));   // at the floor
  ASSERT_HW(g, st, 10, 0);
  ASSERT_ANSWER(0, grant(g, 9));    // below it
  ASSERT_HW(g, st, 10, 0);
  ASSERT_ANSWER(1, grant(g, 12));
  ASSERT_HW(g, st, 12, 1);
  ASSERT_ANSWER(0, grant(g, 11));   // older than the live permission
  ASSERT_HW(g, st, 12, 1);
  TEST_ASSERT_EQUAL_UINT32(12, g.permN(T));
  g.endFrom(1, T);                  // another node's stop
  TEST_ASSERT_TRUE(g.foreignStop());
  ASSERT_ANSWER(0, grant(g, 13));   // the foreign stop is pending
  ASSERT_HW(g, st, 12, 1);
  ASSERT_ACTION(GuardAction::RUN, send(g, 2, "#HLQDv,@"));
  TEST_ASSERT_FALSE(g.foreignStop());
  ASSERT_ANSWER(0, grant(g, 14, fault()));
  ASSERT_HW(g, st, 12, 1);
  TEST_ASSERT_EQUAL_UINT32(0, g.permN(T));
  ASSERT_ANSWER(1, grant(g, 14));   // ERROR was the only reason
}

void test_grant_same_or_newer_number_while_live() {
  FakeStore st(2, 4);
  LiftGuard g(st);
  g.begin();
  ASSERT_ANSWER(1, grant(g, 5, down(), 0));   // live until 10000
  TEST_ASSERT_EQUAL_UINT32(5, g.permN(9999));
  ASSERT_ANSWER(1, grant(g, 5, down(), 5000));   // 10 s from now
  TEST_ASSERT_EQUAL_UINT32(5, g.permN(14999));
  TEST_ASSERT_EQUAL_UINT32(0, g.permN(15000));
  ASSERT_ANSWER(1, grant(g, 6, down(), 6000));
  TEST_ASSERT_EQUAL_UINT32(6, g.permN(6000));
  ASSERT_HW(g, st, 6, 2);
  ASSERT_ACTION(GuardAction::RUN, send(g, 2, "#HLF1,6", down(), 15999));
  ASSERT_FLOORS(g, 4, 4);
  // Expired at 16000: the next line ends it before it is judged, retiring 6
  ASSERT_ACTION(GuardAction::REFUSE, send(g, 2, "#HLF1,6", down(), 16000));
  ASSERT_FLOORS(g, 6, 6);
}

void test_grant_at_or_below_hw_writes_nothing() {
  FakeStore st(2, 4);
  LiftGuard g(st);
  g.begin();
  ASSERT_ANSWER(1, grant(g, 5));
  ASSERT_HW(g, st, 5, 1);
  ASSERT_ANSWER(1, grant(g, 5));
  ASSERT_HW(g, st, 5, 1);
}

void test_grant_save_failure_answers_0() {
  FakeStore st(2, 4);
  LiftGuard g(st);
  g.begin();
  st.fail = true;
  ASSERT_ANSWER(0, grant(g, 5));
  ASSERT_HW(g, st, 4, 0);
  TEST_ASSERT_EQUAL_UINT32(0, g.permN(T));
  ASSERT_FLOORS(g, 4, 4);
  // A refused grant changes nothing (no end, 5.3): a live older permission
  // runs on to its own end when a newer grant's save fails
  st.fail = false;
  ASSERT_ANSWER(1, grant(g, 5));
  st.fail = true;
  ASSERT_ANSWER(0, grant(g, 6, down(), T + 1000));
  ASSERT_HW(g, st, 5, 1);
  TEST_ASSERT_EQUAL_UINT32(5, g.permN(T + 1000));
  ASSERT_FLOORS(g, 4, 4);
  ASSERT_ACTION(GuardAction::RUN, send(g, 2, "#HLU", down(), T + 1000));
}

void test_refused_grant_never_raises_hw() {
  FakeStore st(2, 100);
  LiftGuard g(st);
  g.begin();
  g.endFrom(1, T);
  ASSERT_ANSWER(0, grant(g, 101));
  ASSERT_HW(g, st, 100, 0);
  ASSERT_FLOORS(g, 100, 100);
}

void test_close_ask_answers() {
  FakeStore st(2, 7);
  LiftGuard g(st);
  g.begin();
  ASSERT_ANSWER(1, send(g, 2, "#HLA7,0,k,@", down()));
  ASSERT_HW(g, st, 7, 0);
  GuardResult r = send(g, 2, "#HLA8,0,k,@", lowering());
  ASSERT_ANSWER(0, r);
  TEST_ASSERT_EQUAL_STRING("k", r.reply.var);
  TEST_ASSERT_EQUAL_CHAR('@', r.reply.cmdChar);
  ASSERT_HW(g, st, 8, 1);
  ASSERT_FLOORS(g, 8, 7);
  ASSERT_ANSWER(1, send(g, 2, "#HLA8,0,k,@", landing()));   // fix 1
  ASSERT_HW(g, st, 8, 1);
}

void test_close_ask_ends_only_an_older_or_equal_permission() {
  FakeStore st(2, 30);
  LiftGuard g(st);
  g.begin();
  ASSERT_ANSWER(1, grant(g, 31));
  ASSERT_ANSWER(0, send(g, 2, "#HLA30,0,k,@", down()));
  TEST_ASSERT_EQUAL_UINT32(31, g.permN(T));
  ASSERT_FLOORS(g, 30, 30);
  ASSERT_ANSWER(1, send(g, 2, "#HLA31,0,k,@", down()));
  TEST_ASSERT_EQUAL_UINT32(0, g.permN(T));
  ASSERT_FLOORS(g, 31, 30);
  ASSERT_HW(g, st, 31, 1);
}

void test_close_ask_save_failure() {
  FakeStore st(2, 10);
  LiftGuard g(st);
  g.begin();
  ASSERT_ANSWER(1, grant(g, 11));
  ASSERT_HW(g, st, 11, 1);
  TEST_ASSERT_EQUAL_UINT32(11, g.permN(T));
  st.fail = true;
  ASSERT_ANSWER(0, send(g, 2, "#HLA12,0,k,@", down()));
  ASSERT_HW(g, st, 11, 1);
  ASSERT_FLOORS(g, 12, 10);   // the floor and the end applied in RAM
  TEST_ASSERT_EQUAL_UINT32(0, g.permN(T));
}

void test_end_after_failed_close_ask_save_keeps_rise_floor() {
  FakeStore st(2, 10);
  LiftGuard g(st);
  g.begin();
  ASSERT_ANSWER(1, grant(g, 11));
  st.fail = true;
  ASSERT_ANSWER(0, send(g, 2, "#HLA12,0,k,@", down()));
  ASSERT_ACTION(GuardAction::RUN, send(g, 2, "#HLS"));
  ASSERT_FLOORS(g, 12, 11);
  st.fail = false;
  ASSERT_ANSWER(0, grant(g, 12));
  ASSERT_HW(g, st, 11, 1);
}

void test_fan_on_numbers_run_or_refuse() {
  FakeStore st(2, 4);
  LiftGuard g(st);
  g.begin();
  ASSERT_ANSWER(1, grant(g, 5));   // hw 5, fanFloor 4
  ASSERT_ACTION(GuardAction::RUN, send(g, 2, "#HLF1,5"));
  ASSERT_ACTION(GuardAction::REFUSE, send(g, 2, "#HLF1,4"));   // at the floor
  ASSERT_ACTION(GuardAction::REFUSE, send(g, 2, "#HLF1,6"));   // above hw
  ASSERT_ACTION(GuardAction::REFUSE, send(g, 1, "#HLF1,5"));   // not the guard node
  ASSERT_ACTION(GuardAction::RUN, send(g, 0, "#HLF1,4"));      // the console
  ASSERT_FLOORS(g, 4, 4);
  ASSERT_HW(g, st, 5, 1);
  TEST_ASSERT_EQUAL_UINT32(5, g.permN(T));
  FakeStore offStore(0, 5);
  LiftGuard off(offStore);
  off.begin();
  ASSERT_ACTION(GuardAction::RUN, send(off, 3, "#HLF1,9"));
  ASSERT_FLOORS(off, 5, 5);
  ASSERT_HW(off, offStore, 5, 0);
}

void test_full_ends_from_each_sender() {
  const char* lines[] = {"#HLS", "#HLD", "#HLF0"};
  const uint8_t senders[] = {0, 1, 2, 3};
  char msg[32];
  for (const char* line : lines) {
    for (uint8_t from : senders) {
      snprintf(msg, sizeof(msg), "%s from %u", line, (unsigned)from);
      FakeStore st(2, 4);
      LiftGuard g(st);
      g.begin();
      ASSERT_ANSWER(1, grant(g, 5));
      TEST_ASSERT_EQUAL_MESSAGE((int)GuardAction::RUN, (int)send(g, from, line, down()).action, msg);
      TEST_ASSERT_EQUAL_UINT32_MESSAGE(0, g.permN(T), msg);
      TEST_ASSERT_EQUAL_UINT32_MESSAGE(5, g.riseFloor(), msg);
      TEST_ASSERT_EQUAL_UINT32_MESSAGE(5, g.fanFloor(), msg);
      TEST_ASSERT_EQUAL_MESSAGE(from == 1 || from == 3, g.foreignStop(), msg);
    }
  }
}

void test_foreign_stop_cleared_by_the_guard_nodes_ask() {
  FakeStore st(2, 5);
  LiftGuard g(st);
  g.begin();
  ASSERT_ACTION(GuardAction::RUN, send(g, 1, "#HLS"));
  TEST_ASSERT_TRUE(g.foreignStop());
  ASSERT_ACTION(GuardAction::RUN, send(g, 2, "#HLQDv,@"));
  TEST_ASSERT_FALSE(g.foreignStop());
}

void test_foreign_stop_survives_another_nodes_ask() {
  FakeStore st(2, 5);
  LiftGuard g(st);
  g.begin();
  ASSERT_ACTION(GuardAction::RUN, send(g, 1, "#HLS"));
  ASSERT_ACTION(GuardAction::RUN, send(g, 1, "#HLQDliftdown"));
  TEST_ASSERT_TRUE(g.foreignStop());
  ASSERT_ACTION(GuardAction::RUN, send(g, 0, "#HLQDv,@"));
  TEST_ASSERT_TRUE(g.foreignStop());
  ASSERT_ANSWER(0, grant(g, 6));
}

void test_end_and_end_from() {
  FakeStore st(2, 4);
  LiftGuard g(st);
  g.begin();
  ASSERT_ANSWER(1, grant(g, 5));
  g.end(T);
  TEST_ASSERT_EQUAL_UINT32(0, g.permN(T));
  ASSERT_FLOORS(g, 5, 5);
  TEST_ASSERT_FALSE(g.foreignStop());
  g.endFrom(2, T);
  TEST_ASSERT_FALSE(g.foreignStop());
  g.endFrom(1, T);
  TEST_ASSERT_TRUE(g.foreignStop());
  g.end(T);
  TEST_ASSERT_TRUE(g.foreignStop());   // end() leaves it as it is
  FakeStore offStore(0, 4);
  LiftGuard off(offStore);
  off.begin();
  off.endFrom(1, T);
  TEST_ASSERT_FALSE(off.foreignStop());
}

void test_early_stops_from_two_senders_set_foreign_stop() {
  FakeStore a(2, 5);
  LiftGuard first(a);
  first.begin();
  first.endFrom(2, T);
  first.endFrom(1, T);
  TEST_ASSERT_TRUE(first.foreignStop());
  FakeStore b(2, 5);
  LiftGuard second(b);
  second.begin();
  second.endFrom(1, T);
  second.endFrom(2, T);
  TEST_ASSERT_TRUE(second.foreignStop());
}

void test_reboot_keeps_hw_and_retires_everything() {
  FakeStore st(2, 4);
  LiftGuard before(st);
  before.begin();
  ASSERT_ANSWER(1, grant(before, 5));
  LiftGuard after(st);
  after.begin();
  TEST_ASSERT_EQUAL_UINT8(2, after.guardNode());
  ASSERT_HW(after, st, 5, 1);
  ASSERT_FLOORS(after, 5, 5);
  TEST_ASSERT_EQUAL_UINT32(0, after.permN(T));
  TEST_ASSERT_FALSE(after.foreignStop());
  ASSERT_ANSWER(0, send(after, 2, "#HLA5,10,v,@"));
  after.endFrom(1, T);
  LiftGuard again(st);
  again.begin();
  TEST_ASSERT_FALSE(again.foreignStop());   // clear at boot
}

// ---- The gate, fix 2, expiry and ERROR ----

static Status mid()          { return snap(State::IDLE, 1000, true, false, false, false); }
static Status rising()       { return snap(State::MOVING_UP, 800, true, false, false, true); }
static Status downNotHomed() { return snap(State::IDLE, 0, false, false, true, false); }

// Each line, sent from `from` on lift `s`, gets action `a`
static void expectEach(LiftGuard& g, uint8_t from, GuardAction a, const Status& s, const char* const* lines, size_t n) {
  char msg[48];
  for (size_t i = 0; i < n; i++) {
    snprintf(msg, sizeof(msg), "%s from %u", lines[i], (unsigned)from);
    TEST_ASSERT_EQUAL_MESSAGE((int)a, (int)send(g, from, lines[i], s).action, msg);
  }
}
#define EXPECT_EACH(g, from, a, s, ...) do {                                    \
    const char* l_[] = {__VA_ARGS__};                                           \
    expectEach((g), (from), (a), (s), l_, sizeof(l_) / sizeof(l_[0]));          \
  } while (0)

void test_gate_upward_lines() {
  struct Up { const char* line; Status s; };
  const Up ups[] = {{"#HLU", down()}, {"#HLH", down()}, {"#HLG2000", down()}, {"#HLG50", downNotHomed()},
                    {"#HLG-100", downNotHomed()}};   // not homed: it homes going up first
  const uint8_t senders[] = {1, 2, 3};
  char msg[48];
  for (int live = 0; live <= 1; live++) {
    FakeStore st(2, 5);
    LiftGuard g(st);
    g.begin();
    if (live) ASSERT_ANSWER(1, grant(g, 6));
    for (const Up& u : ups) {
      for (uint8_t from : senders) {
        snprintf(msg, sizeof(msg), "%s from %u, live %d", u.line, (unsigned)from, live);
        GuardAction want = live && from == 2 ? GuardAction::RUN : GuardAction::REFUSE;
        TEST_ASSERT_EQUAL_MESSAGE((int)want, (int)send(g, from, u.line, u.s).action, msg);
      }
    }
    // A refused line changes nothing
    TEST_ASSERT_EQUAL_UINT32(live ? 6 : 0, g.permN(T));
    ASSERT_FLOORS(g, 5, 5);
    ASSERT_HW(g, st, live ? 6u : 5u, live);
    TEST_ASSERT_FALSE(g.foreignStop());
  }
}

void test_bare_fan_on_is_always_refused_from_the_mesh() {
  FakeStore st(2, 5);
  LiftGuard g(st);
  g.begin();
  ASSERT_ANSWER(1, grant(g, 6));
  EXPECT_EACH(g, 1, GuardAction::REFUSE, down(), "#HLF1");
  EXPECT_EACH(g, 2, GuardAction::REFUSE, down(), "#HLF1");   // the guard node, its permission live
  EXPECT_EACH(g, 3, GuardAction::REFUSE, down(), "#HLF1");
  TEST_ASSERT_EQUAL_UINT32(6, g.permN(T));
  ASSERT_FLOORS(g, 5, 5);
}

void test_gate_lets_down_and_other_lines_through() {
  FakeStore st(2, 5);
  LiftGuard g(st);
  g.begin();
  EXPECT_EACH(g, 1, GuardAction::RUN, down(), "#HLD", "#HLS", "#HLF0", "#HLX", "#HLQ", "#HLI", "#HLQDv", "#HLZP1",
              "#HLR", "#HLV128", "#HLSAVE", "#HLP", "#HLL", "#HLE", "#HL?", "#HLM50", "#HLON", "#HLOF", "#HLLOAD",
              "#HLCFGRST");
  // Down, or to where it is, on a homed lift
  EXPECT_EACH(g, 1, GuardAction::RUN, mid(), "#HLG500", "#HLG1000", "#HLG-100");
  TEST_ASSERT_EQUAL_UINT32(0, g.permN(T));
}

void test_console_is_never_gated() {
  FakeStore st(2, 5);
  LiftGuard g(st);
  g.begin();
  EXPECT_EACH(g, 0, GuardAction::RUN, down(), "#HLU", "#HLH", "#HLG5000", "#HLF1", "#HLF1,99");
  EXPECT_EACH(g, 0, GuardAction::RUN, downNotHomed(), "#HLG50");
  ASSERT_HW(g, st, 5, 0);
  ASSERT_FLOORS(g, 5, 5);
  TEST_ASSERT_EQUAL_UINT32(0, g.permN(T));
}

void test_guard_off_gates_nothing() {
  FakeStore st(0, 0);
  LiftGuard g(st);
  g.begin();
  EXPECT_EACH(g, 7, GuardAction::RUN, down(), "#HLU", "#HLH", "#HLG5000", "#HLF1", "#HLF1,3");
  EXPECT_EACH(g, 7, GuardAction::RUN, downNotHomed(), "#HLG50");
  ASSERT_HW(g, st, 0, 0);
}

// 1.1.0: #HLX after "Lower switch did not trigger" drops homing, so the lift can
// be lowered onto its switch. That opens no way up: on a lift that is not homed,
// every #HLG counts as upward (it homes going up first), as #HLU and #HLH do.
static Status shortNotHomed() { return snap(State::IDLE, -50, false, false, false, false); }

void test_a_lift_unhomed_by_the_clear_rises_only_with_permission() {
  FakeStore st(2, 5);
  LiftGuard g(st);
  g.begin();
  EXPECT_EACH(g, 1, GuardAction::REFUSE, shortNotHomed(), "#HLU", "#HLH", "#HLG-100", "#HLG-50", "#HLG500");
  EXPECT_EACH(g, 2, GuardAction::REFUSE, shortNotHomed(), "#HLU", "#HLH", "#HLG-100", "#HLG-50", "#HLG500");
  EXPECT_EACH(g, 1, GuardAction::RUN, shortNotHomed(), "#HLX", "#HLD");
  TEST_ASSERT_TRUE(g.foreignStop());   // node 1's #HLD is a stop from another WCB, as on a homed lift
  ASSERT_ACTION(GuardAction::RUN, send(g, 2, "#HLQDv,@", shortNotHomed()));
  ASSERT_ANSWER(1, grant(g, 6, shortNotHomed()));
  EXPECT_EACH(g, 1, GuardAction::REFUSE, shortNotHomed(), "#HLU", "#HLG500");
  EXPECT_EACH(g, 2, GuardAction::RUN, shortNotHomed(), "#HLU", "#HLH", "#HLG500");
}

void test_mesh_down_while_lowering_is_end_only() {
  FakeStore st(2, 5);
  LiftGuard g(st);
  g.begin();
  ASSERT_ANSWER(1, grant(g, 6));
  ASSERT_ACTION(GuardAction::RUN_END_ONLY, send(g, 1, "#HLD", lowering()));
  TEST_ASSERT_EQUAL_UINT32(0, g.permN(T));   // the line still ends the permission
  ASSERT_FLOORS(g, 6, 6);
  TEST_ASSERT_TRUE(g.foreignStop());
  ASSERT_ACTION(GuardAction::RUN_END_ONLY, send(g, 2, "#HLD", lowering()));   // the guard node's too
  ASSERT_ACTION(GuardAction::RUN, send(g, 1, "#HLD", rising()));              // lowering only
  EXPECT_EACH(g, 1, GuardAction::RUN, lowering(), "#HLS", "#HLF0");          // #HLD only
  ASSERT_ACTION(GuardAction::RUN, send(g, 2, "#HLQDv,@"));
  ASSERT_ANSWER(1, grant(g, 7));
  ASSERT_ACTION(GuardAction::RUN, send(g, 0, "#HLD", lowering()));   // the console's runs, and ends
  TEST_ASSERT_EQUAL_UINT32(0, g.permN(T));
  ASSERT_FLOORS(g, 7, 7);
  TEST_ASSERT_FALSE(g.foreignStop());
  FakeStore offStore(0, 0);
  LiftGuard off(offStore);
  off.begin();
  ASSERT_ACTION(GuardAction::RUN_END_ONLY, send(off, 1, "#HLD", lowering()));
  TEST_ASSERT_FALSE(off.foreignStop());
  ASSERT_ACTION(GuardAction::RUN, send(off, 0, "#HLD", lowering()));
}

void test_tick_expiry() {
  FakeStore st(2, 5);
  LiftGuard g(st);
  g.begin();
  ASSERT_ANSWER(1, grant(g, 6, down(), 1000));   // 10 s from 1000
  TEST_ASSERT_EQUAL_UINT32(6, g.permN(10999));
  g.tick(10999, down());
  TEST_ASSERT_EQUAL_UINT32(6, g.permN(10999));
  ASSERT_FLOORS(g, 5, 5);
  g.tick(11000, down());
  TEST_ASSERT_EQUAL_UINT32(0, g.permN(11000));
  ASSERT_FLOORS(g, 6, 6);
  ASSERT_HW(g, st, 6, 1);
  ASSERT_ANSWER(1, grant(g, 7, down(), 20000));
  ASSERT_ACTION(GuardAction::RUN, send(g, 2, "#HLU", down(), 29999));
  ASSERT_ACTION(GuardAction::REFUSE, send(g, 2, "#HLU", down(), 30000));   // onLine sees the expiry itself
  ASSERT_FLOORS(g, 7, 7);
}

void test_permission_expiry_across_millis_wrap() {
  const uint32_t at = 4294962296UL;   // 5 s before millis() wraps
  FakeStore st(2, 5);
  LiftGuard g(st);
  g.begin();
  ASSERT_ANSWER(1, grant(g, 6, down(), at));   // 10 s: until 5000 after the wrap
  const uint32_t live[] = {at, 4294967295UL, 0, 4999};
  for (uint32_t now : live) TEST_ASSERT_EQUAL_UINT32(6, g.permN(now));
  TEST_ASSERT_EQUAL_UINT32(0, g.permN(5000));
  ASSERT_ACTION(GuardAction::RUN, send(g, 2, "#HLU", down(), 0));
  g.tick(4999, down());
  TEST_ASSERT_EQUAL_UINT32(6, g.permN(4999));
  g.tick(5000, down());
  TEST_ASSERT_EQUAL_UINT32(0, g.permN(5000));
  ASSERT_FLOORS(g, 6, 6);
}

void test_tick_error_ends_once() {
  FakeStore st(2, 5);
  LiftGuard g(st);
  g.begin();
  ASSERT_ANSWER(1, grant(g, 6));
  g.tick(T, fault());
  TEST_ASSERT_EQUAL_UINT32(0, g.permN(T));
  ASSERT_FLOORS(g, 6, 6);
  g.tick(T + 100, fault());   // again: no change, no write
  TEST_ASSERT_EQUAL_UINT32(0, g.permN(T + 100));
  ASSERT_FLOORS(g, 6, 6);
  ASSERT_HW(g, st, 6, 1);
  TEST_ASSERT_EQUAL(0, st.guardWrites);
  TEST_ASSERT_FALSE(g.foreignStop());
  // A line does tick's work first: on a lift in ERROR it ends the permission
  ASSERT_ANSWER(1, grant(g, 7));
  ASSERT_ACTION(GuardAction::RUN, send(g, 1, "#HLX", fault()));
  TEST_ASSERT_EQUAL_UINT32(0, g.permN(T));
  ASSERT_FLOORS(g, 7, 7);
  // The end holds while ERROR lasts: a close-ask's fan-on number is retired
  // by the next line before it can count
  ASSERT_ANSWER(0, send(g, 2, "#HLA8,0,k,@", fault()));
  ASSERT_FLOORS(g, 8, 7);
  ASSERT_ACTION(GuardAction::REFUSE, send(g, 2, "#HLF1,8", fault()));
  ASSERT_FLOORS(g, 8, 8);
}

void test_would_gate() {
  FakeStore st(2, 5);
  LiftGuard g(st);
  g.begin();
  const Status at100 = snap(State::IDLE, 100, true, false, false, false);
  const char* gated[] = {"#HLU", "#HLH", "#HLF1", "#HLF1,3", "#HLG5000"};
  const char* notGated[] = {"#HLG50", "#HLG100", "#HLD", "#HLQ", "#HLS", "#HLF0", "#HLQDv", "#HLA6,10,v,@",
                            "#HLAG3", "#HLF1,0"};
  for (const char* l : gated) TEST_ASSERT_TRUE_MESSAGE(g.wouldGate(l, at100), l);
  for (const char* l : notGated) TEST_ASSERT_FALSE_MESSAGE(g.wouldGate(l, at100), l);
  TEST_ASSERT_TRUE(g.wouldGate("#HLG-100", downNotHomed()));   // not homed: it homes going up first
  FakeStore offStore(0, 5);
  LiftGuard off(offStore);
  off.begin();
  for (const char* l : gated) TEST_ASSERT_FALSE_MESSAGE(off.wouldGate(l, at100), l);
  TEST_ASSERT_FALSE(off.wouldGate("#HLG-100", downNotHomed()));
}

// ---- The shared fixture test/fixtures/lift-guard-cases.json, every case replayed ----

#include "guard_cases.inc"   // written from the fixture by python3 tools/gen_guard_cases.py

static const char* doName(GuardAction a) {
  switch (a) {
    case GuardAction::RUN:          return "run";
    case GuardAction::RUN_END_ONLY: return "run_end_only";
    case GuardAction::REFUSE:       return "refuse";
    case GuardAction::ANSWER:       return "answer";
    case GuardAction::DONE:         return "none";
  }
  return "?";
}

static char s_where[96];
static const char* where(const GuardCase& k, size_t i, const char* what) {
  snprintf(s_where, sizeof(s_where), "case \"%s\" step %u: %s", k.name, (unsigned)i, what);
  return s_where;
}

// The line the lift sends back for a line step: a guard answer, a #HLQD's answer, or none
static const char* answerFor(const char* line, const GuardResult& r, const Status& s, char* out, size_t n) {
  DownQuery q;
  int len;
  if (r.action == GuardAction::ANSWER) len = formatGuardAnswer(r.reply, r.answer, out, n);
  else if (r.action == GuardAction::RUN && parseDownQuery(line, q)) len = formatDownAnswer(q, isLiftDown(s), out, n);
  else return nullptr;
  return len < 0 ? "(does not fit)" : out;
}

static void checkState(const GuardCase& k, size_t i, const LiftGuard& g, const CaseCheck& c, uint32_t at) {
  if (c.guard >= 0) TEST_ASSERT_EQUAL_UINT8_MESSAGE(c.guard, g.guardNode(), where(k, i, "guard"));
  if (c.hw >= 0) TEST_ASSERT_EQUAL_UINT32_MESSAGE(c.hw, g.hw(), where(k, i, "hw"));
  if (c.riseFloor >= 0) TEST_ASSERT_EQUAL_UINT32_MESSAGE(c.riseFloor, g.riseFloor(), where(k, i, "riseFloor"));
  if (c.fanFloor >= 0) TEST_ASSERT_EQUAL_UINT32_MESSAGE(c.fanFloor, g.fanFloor(), where(k, i, "fanFloor"));
  if (c.permN >= 0) TEST_ASSERT_EQUAL_UINT32_MESSAGE(c.permN, g.permN(at), where(k, i, "permN"));
  if (c.foreignStop >= 0) TEST_ASSERT_EQUAL_MESSAGE(c.foreignStop == 1, g.foreignStop(), where(k, i, "foreignStop"));
}

// A fresh store holding the case's guard and hw, saves succeeding; then each step in order
static void replay(const GuardCase& k) {
  FakeStore st(k.guard, k.hw);
  std::unique_ptr<LiftGuard> g(new LiftGuard(st));
  g->begin();
  for (size_t i = 0; i < k.count; i++) {
    const CaseStep& p = k.steps[i];
    const Status s = snap(p.lift.state, p.lift.pos, p.lift.homed, p.lift.upper, p.lift.lower, p.lift.fan);
    switch (p.kind) {
      case StepKind::LINE: {
        GuardResult r = g->onLine(p.from, p.line, s, p.at);
        TEST_ASSERT_EQUAL_STRING_MESSAGE(p.expectDo, doName(r.action), where(k, i, "do"));
        char answer[48], refused[64];
        const char* sent = answerFor(p.line, r, s, answer, sizeof(answer));
        TEST_ASSERT_EQUAL_STRING_MESSAGE(p.answer, sent, where(k, i, "answer"));
        bool refuse = r.action == GuardAction::REFUSE;
        if (refuse) TEST_ASSERT_TRUE_MESSAGE(LiftGuard::formatRefused(p.line, p.from, refused, sizeof(refused)),
                                             where(k, i, "refused does not fit"));
        TEST_ASSERT_EQUAL_STRING_MESSAGE(p.refused, refuse ? refused : nullptr, where(k, i, "refused"));
        break;
      }
      case StepKind::TICK:   g->tick(p.at, s); break;
      case StepKind::REBOOT: g.reset(new LiftGuard(st)); g->begin(); break;
      case StepKind::STORE:  st.fail = !p.storeOk; break;
      case StepKind::CHECK:  checkState(k, i, *g, p.check, p.at); break;
      case StepKind::END:    g->endFrom(p.from, p.at); break;
    }
  }
}

void test_fixture_cases() {
  for (size_t c = 0; c < GUARD_CASE_COUNT; c++) replay(GUARD_CASES[c]);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_parse_guard_set);
  RUN_TEST(test_parse_grant);
  RUN_TEST(test_parse_close_ask);
  RUN_TEST(test_parse_refuses_bad_numbers_and_names);
  RUN_TEST(test_parse_fan_on);
  RUN_TEST(test_guard_lines_are_not_lift_commands);
  RUN_TEST(test_guard_answer_text);
  RUN_TEST(test_refused_text);
  RUN_TEST(test_begin_loads_the_store);
  RUN_TEST(test_stored_guard_above_20_reads_as_off);
  RUN_TEST(test_guard_off_answers_2_and_changes_nothing);
  RUN_TEST(test_answer_2_to_any_node_but_the_guard);
  RUN_TEST(test_set_guard_saves_then_sets);
  RUN_TEST(test_set_guard_save_failure_keeps_the_old_node);
  RUN_TEST(test_guard_change_ends_the_permission);
  RUN_TEST(test_grant_granted);
  RUN_TEST(test_grant_refusals);
  RUN_TEST(test_grant_same_or_newer_number_while_live);
  RUN_TEST(test_grant_at_or_below_hw_writes_nothing);
  RUN_TEST(test_grant_save_failure_answers_0);
  RUN_TEST(test_refused_grant_never_raises_hw);
  RUN_TEST(test_close_ask_answers);
  RUN_TEST(test_close_ask_ends_only_an_older_or_equal_permission);
  RUN_TEST(test_close_ask_save_failure);
  RUN_TEST(test_end_after_failed_close_ask_save_keeps_rise_floor);
  RUN_TEST(test_fan_on_numbers_run_or_refuse);
  RUN_TEST(test_full_ends_from_each_sender);
  RUN_TEST(test_foreign_stop_cleared_by_the_guard_nodes_ask);
  RUN_TEST(test_foreign_stop_survives_another_nodes_ask);
  RUN_TEST(test_end_and_end_from);
  RUN_TEST(test_early_stops_from_two_senders_set_foreign_stop);
  RUN_TEST(test_reboot_keeps_hw_and_retires_everything);
  RUN_TEST(test_gate_upward_lines);
  RUN_TEST(test_bare_fan_on_is_always_refused_from_the_mesh);
  RUN_TEST(test_gate_lets_down_and_other_lines_through);
  RUN_TEST(test_console_is_never_gated);
  RUN_TEST(test_guard_off_gates_nothing);
  RUN_TEST(test_a_lift_unhomed_by_the_clear_rises_only_with_permission);
  RUN_TEST(test_mesh_down_while_lowering_is_end_only);
  RUN_TEST(test_tick_expiry);
  RUN_TEST(test_permission_expiry_across_millis_wrap);
  RUN_TEST(test_tick_error_ends_once);
  RUN_TEST(test_would_gate);
  RUN_TEST(test_fixture_cases);
  return UNITY_END();
}
