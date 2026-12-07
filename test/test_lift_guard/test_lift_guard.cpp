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
  return UNITY_END();
}
