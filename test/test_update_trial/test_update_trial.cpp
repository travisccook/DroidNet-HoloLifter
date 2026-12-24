// Host tests for lib/RelayOta/UpdateTrial.h: when a new version is kept. test_lift_firmware runs it
// in the whole firmware.
// Copyright (c) 2026 Travis Cook. SPDX-License-Identifier: MIT
#include <unity.h>
#include "UpdateTrial.h"

using relayota::TRIAL_RETRY_MS;
using relayota::TRIAL_RUN_MS;
using relayota::trialNeedsMesh;
using relayota::UpdateTrial;

void setUp() {}
void tearDown() {}

static UpdateTrial onTrial(uint32_t now) {
  UpdateTrial t;
  t.begin(true, now);
  return t;
}

static void test_it_takes_the_mesh_and_two_minutes_in_any_order() {
  UpdateTrial t = onTrial(500);
  TEST_ASSERT_FALSE(t.keep(true, true, 500 + TRIAL_RUN_MS));
  t.meshHeard();
  TEST_ASSERT_TRUE(t.keep(true, true, 500 + TRIAL_RUN_MS));

  t = onTrial(500);
  t.meshHeard();
  TEST_ASSERT_FALSE(t.keep(true, true, 500 + TRIAL_RUN_MS - 1));
  TEST_ASSERT_TRUE(t.keep(true, true, 500 + TRIAL_RUN_MS));
}

static void test_not_while_the_lift_moves_or_no_update_can_reach_it() {
  UpdateTrial t = onTrial(0);
  t.meshHeard();
  TEST_ASSERT_FALSE(t.keep(true, false, TRIAL_RUN_MS));
  TEST_ASSERT_FALSE(t.keep(false, true, TRIAL_RUN_MS + 10));
  TEST_ASSERT_TRUE(t.keep(true, true, TRIAL_RUN_MS + 20));
}

static void test_kept_once() {
  UpdateTrial t = onTrial(0);
  t.meshHeard();
  TEST_ASSERT_TRUE(t.keep(true, true, TRIAL_RUN_MS));
  t.marked(true, TRIAL_RUN_MS);
  TEST_ASSERT_FALSE(t.keep(true, true, TRIAL_RUN_MS + 10));
  TEST_ASSERT_FALSE(t.keep(true, true, 10 * TRIAL_RUN_MS));
}

static void test_a_failed_mark_is_due_again_after_a_pause() {
  UpdateTrial t = onTrial(0);
  t.meshHeard();
  TEST_ASSERT_TRUE(t.keep(true, true, TRIAL_RUN_MS));
  t.marked(false, TRIAL_RUN_MS);
  TEST_ASSERT_FALSE(t.keep(true, true, TRIAL_RUN_MS + TRIAL_RETRY_MS - 1));
  TEST_ASSERT_TRUE(t.keep(true, true, TRIAL_RUN_MS + TRIAL_RETRY_MS));
}

static void test_a_wait_that_is_over_stays_over_when_the_clock_wraps() {
  UpdateTrial t = onTrial(0);
  TEST_ASSERT_FALSE(t.keep(true, true, TRIAL_RUN_MS));   // no mesh yet
  t.meshHeard();
  TEST_ASSERT_TRUE(t.keep(true, true, 5));               // 49.7 days later
}

static void test_a_version_kept_before_has_nothing_to_prove() {
  UpdateTrial t;
  t.begin(false, 0);
  t.meshHeard();
  TEST_ASSERT_FALSE(t.keep(true, true, TRIAL_RUN_MS));
}

static void test_only_a_lift_used_over_wifi_does_without_the_mesh() {
  TEST_ASSERT_TRUE(trialNeedsMesh(true, true));
  TEST_ASSERT_TRUE(trialNeedsMesh(true, false));
  TEST_ASSERT_FALSE(trialNeedsMesh(false, true));
  TEST_ASSERT_TRUE_MESSAGE(trialNeedsMesh(false, false), "it can't read its settings");
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_it_takes_the_mesh_and_two_minutes_in_any_order);
  RUN_TEST(test_not_while_the_lift_moves_or_no_update_can_reach_it);
  RUN_TEST(test_kept_once);
  RUN_TEST(test_a_failed_mark_is_due_again_after_a_pause);
  RUN_TEST(test_a_wait_that_is_over_stays_over_when_the_clock_wraps);
  RUN_TEST(test_a_version_kept_before_has_nothing_to_prove);
  RUN_TEST(test_only_a_lift_used_over_wifi_does_without_the_mesh);
  return UNITY_END();
}
