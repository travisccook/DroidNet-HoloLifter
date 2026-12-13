// Host tests for lib/RelayOta/LineMailbox.h: the single-producer, single-consumer line queue
// that carries the core-0 OTA task's log lines to the loop task, which mirrors them to the mesh.
// Copyright (c) 2026 Travis Cook. SPDX-License-Identifier: MIT
#include <unity.h>
#include <stdio.h>
#include <string.h>
#include "LineMailbox.h"

using relayota::LineMailbox;

void setUp() {}
void tearDown() {}

void test_empty_pops_nothing() {
  LineMailbox<4, 16> m;
  char out[16] = "x";
  TEST_ASSERT_FALSE(m.pop(out, sizeof out));
  TEST_ASSERT_EQUAL_STRING("x", out);
}

void test_fifo_order() {
  LineMailbox<4, 16> m;
  TEST_ASSERT_TRUE(m.push("one"));
  TEST_ASSERT_TRUE(m.push("two"));
  TEST_ASSERT_TRUE(m.push("three"));
  char out[16];
  TEST_ASSERT_TRUE(m.pop(out, sizeof out)); TEST_ASSERT_EQUAL_STRING("one", out);
  TEST_ASSERT_TRUE(m.pop(out, sizeof out)); TEST_ASSERT_EQUAL_STRING("two", out);
  TEST_ASSERT_TRUE(m.pop(out, sizeof out)); TEST_ASSERT_EQUAL_STRING("three", out);
  TEST_ASSERT_FALSE(m.pop(out, sizeof out));
}

void test_wraps_around() {
  LineMailbox<4, 16> m;
  char out[16], want[16];
  for (int i = 0; i < 25; i++) {          // many times round a ring of 4
    snprintf(want, sizeof want, "line %d", i);
    TEST_ASSERT_TRUE(m.push(want));
    TEST_ASSERT_TRUE(m.pop(out, sizeof out));
    TEST_ASSERT_EQUAL_STRING(want, out);
  }
  TEST_ASSERT_EQUAL_UINT32(0, m.takeDropped());
}

void test_full_drops_and_counts() {
  LineMailbox<4, 16> m;
  for (int i = 0; i < 4; i++) TEST_ASSERT_TRUE(m.push("keep"));
  TEST_ASSERT_FALSE(m.push("lost"));
  TEST_ASSERT_FALSE(m.push("lost"));
  TEST_ASSERT_EQUAL_UINT32(2, m.takeDropped());
  TEST_ASSERT_EQUAL_UINT32(0, m.takeDropped());   // counted once
  char out[16];
  for (int i = 0; i < 4; i++) { TEST_ASSERT_TRUE(m.pop(out, sizeof out)); TEST_ASSERT_EQUAL_STRING("keep", out); }
  TEST_ASSERT_FALSE(m.pop(out, sizeof out));        // the dropped lines never appear
  TEST_ASSERT_TRUE(m.push("room again"));
}

void test_long_line_truncated() {
  LineMailbox<2, 8> m;                    // 7 characters + NUL
  TEST_ASSERT_TRUE(m.push("0123456789"));
  char out[16];
  TEST_ASSERT_TRUE(m.pop(out, sizeof out));
  TEST_ASSERT_EQUAL_STRING("0123456", out);
}

void test_small_output_buffer_truncates_safely() {
  LineMailbox<2, 16> m;
  m.push("abcdefghij");
  char out[4];
  TEST_ASSERT_TRUE(m.pop(out, sizeof out));
  TEST_ASSERT_EQUAL_STRING("abc", out);
}

void test_null_line_is_ignored() {
  LineMailbox<2, 16> m;
  TEST_ASSERT_FALSE(m.push(nullptr));
  char out[16];
  TEST_ASSERT_FALSE(m.pop(out, sizeof out));
  TEST_ASSERT_EQUAL_UINT32(0, m.takeDropped());
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_empty_pops_nothing);
  RUN_TEST(test_fifo_order);
  RUN_TEST(test_wraps_around);
  RUN_TEST(test_full_drops_and_counts);
  RUN_TEST(test_long_line_truncated);
  RUN_TEST(test_small_output_buffer_truncates_safely);
  RUN_TEST(test_null_line_is_ignored);
  return UNITY_END();
}
