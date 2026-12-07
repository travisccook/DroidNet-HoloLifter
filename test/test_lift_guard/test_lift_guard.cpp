#include <unity.h>
#include <stdio.h>
#include <string.h>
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
  return UNITY_END();
}
