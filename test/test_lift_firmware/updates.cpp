// A new version of the firmware, installed by an update: when it is kept, and what brings the old
// one back. The bootloader starts it on trial (world.onTrial): until the firmware marks itself
// valid, any restart or power-off starts the old version again.
#include <WebServer.h>
#include "RelayOtaCore.h"
#include "harness.h"

// What an update sends: an ESP32 image starts with 0xE9 and holds the marker of the firmware it is
static std::string image(const std::string& marker = relayota::IMAGE_MARKER) {
  return "\xE9" + std::string(4000, 'a') + marker + std::string(3000, 'b');
}

// A new version's first start, on the mesh with a WCB
static void bootOnTrial() {
  world.onTrial = true;
  configureMesh();
  boot();
}

static void test_a_new_version_is_kept_after_two_minutes_on_the_mesh() {
  Wcb wcb(1);
  bootOnTrial();
  run(110000);
  TEST_ASSERT_TRUE_MESSAGE(world.onTrial, "kept before its two minutes were over");
  TEST_ASSERT_TRUE(until([] { return !world.onTrial; }, 15000));
  TEST_ASSERT_TRUE(printed("[ota] new image marked valid"));
  TEST_ASSERT_FALSE(world.restarted);
}

static void test_a_restart_during_the_trial_brings_the_old_version_back() {
  Wcb wcb(1);
  bootOnTrial();
  TEST_ASSERT_TRUE(printed("a restart before that brings the old one back"));
  run(60000);
  wcb.say("#HLR");
  TEST_ASSERT_TRUE(until([] { return world.restarted; }, 500));
  TEST_ASSERT_TRUE(world.onTrial);
}

static void test_a_new_version_that_hears_no_mesh_goes_back_after_30_s() {
  bootOnTrial();
  homeLift();
  while (world.ms < 29000) run(10);
  TEST_ASSERT_FALSE(world.rolledBack);
  console("up");   // it may be on its way at that moment: the motor stops first
  while (!world.rolledBack && world.ms < 33000) {
    TEST_ASSERT_TRUE(motion.isMoving());
    run(10);
  }
  TEST_ASSERT_TRUE(world.rolledBack);
  TEST_ASSERT_EQUAL(0, drive());
}

// The mark erases flash, which stops the loop that watches the limit switches
static void test_a_new_version_is_not_kept_while_the_lift_moves() {
  Wcb wcb(1);
  bootOnTrial();
  run(10000);
  homeLift();
  console("speed 60");
  while (world.ms < 118000) run(10);
  console("up");
  while (motion.isMoving()) {
    TEST_ASSERT_TRUE(world.onTrial);
    run(10);
  }
  TEST_ASSERT_GREATER_THAN_MESSAGE(123500, (int)world.ms, "it stood still before the two minutes were over");
  run(100);
  TEST_ASSERT_FALSE(world.onTrial);
}

// It could not take the update that would repair it
static void test_a_new_version_without_the_update_task_is_not_kept() {
  Wcb wcb(1);
  fakeTasksRefused = 1;
  bootOnTrial();
  TEST_ASSERT_TRUE(printed("relay OTA DISABLED"));
  run(300000);
  TEST_ASSERT_TRUE(world.onTrial);
  TEST_ASSERT_FALSE(world.restarted);
}

static void test_a_mark_that_fails_is_tried_again() {
  Wcb wcb(1);
  world.markFailures = 1;   // the write fails; then it reports success although nothing is kept
  world.markLost = 1;
  bootOnTrial();
  run(125000);
  TEST_ASSERT_TRUE(printed("could not be marked valid"));
  TEST_ASSERT_FALSE(printed("[ota] new image marked valid"));
  run(30000);
  TEST_ASSERT_FALSE(printed("[ota] new image marked valid"));
  TEST_ASSERT_TRUE(until([] { return !world.onTrial; }, 35000));
  TEST_ASSERT_TRUE(printed("[ota] new image marked valid"));
}

// An update came in over the mesh or over Wi-Fi: a new version that finds neither can't read its
// settings, and nobody could reach it
static void test_a_new_version_that_finds_no_settings_goes_back() {
  world.onTrial = true;
  boot();
  run(31000);
  TEST_ASSERT_TRUE(world.rolledBack);
}

static void test_a_lift_updated_over_wifi_without_a_mesh_keeps_its_new_version() {
  world.onTrial = true;
  Preferences p;
  p.begin("hlmesh", false);
  p.putString("s2", "bench");   // either of the two networks
  boot();
  run(110000);
  TEST_ASSERT_TRUE(world.onTrial);
  TEST_ASSERT_TRUE(until([] { return !world.onTrial; }, 15000));
}

// The other slot holds the old version, the only way back: nothing may write there yet
static void test_no_update_over_wifi_while_on_trial() {
  Wcb wcb(1);
  bootOnTrial();
  run(15000);
  world.slot = "the old version";
  enterMaintenance();
  TEST_ASSERT_EQUAL(500, world.http->post("/api/ota", image()));
  TEST_ASSERT_EQUAL_STRING("{\"ok\":false,\"err\":\"the last update is still on trial: wait 2 minutes\"}", world.http->answer.c_str());
  TEST_ASSERT_EQUAL_STRING("the old version", world.slot.c_str());
  run(1000);
  TEST_ASSERT_FALSE(world.restarted);
  TEST_ASSERT_TRUE(until([] { return !world.onTrial; }, 120000));   // kept, in maintenance mode too
  TEST_ASSERT_EQUAL(200, world.http->post("/api/ota", image()));
  TEST_ASSERT_TRUE(world.slot == image());
  TEST_ASSERT_TRUE(until([] { return world.restarted; }, 1000));
}

// Another board's firmware for the same chip would start and stay: nobody could reach the lift again
static void test_another_boards_image_is_refused_over_wifi() {
  Wcb wcb(1);
  configureMesh();
  boot();
  enterMaintenance();
  for (const char* marker : {"", "DROIDNET-IMAGE:HoloFan:x", "DROIDNET-IMAGE:HoloLifter:thingplu"}) {
    // an upload of our own that broke off after its marker says nothing about the next file
    TEST_ASSERT_EQUAL(0, world.http->post("/api/ota", image(), 5700));
    TEST_ASSERT_EQUAL_MESSAGE(500, world.http->post("/api/ota", image(marker)), marker);
    TEST_ASSERT_EQUAL_STRING("{\"ok\":false,\"err\":\"not a HoloLifter image\"}", world.http->answer.c_str());
    TEST_ASSERT_FALSE(world.slotChosen);
  }
  run(1000);
  TEST_ASSERT_FALSE(world.restarted);
  TEST_ASSERT_EQUAL(200, world.http->post("/api/done", ""));   // and the lift is still there
  TEST_ASSERT_TRUE(until([] { return world.toLift != nullptr; }, 5000));
  TEST_ASSERT_NOT_EQUAL(0, wcb.ask("#HLQ", "#HL:STATUS").size());
}

static void test_our_own_image_is_taken_wherever_its_marker_lies() {
  configureMesh();
  boot();
  enterMaintenance();
  std::string own = "\xE9" + std::string(HTTP_RAW_BUFLEN - 12, 'D') + relayota::IMAGE_MARKER + std::string(100, 'b');   // across two blocks
  TEST_ASSERT_EQUAL(200, world.http->post("/api/ota", own));
  TEST_ASSERT_TRUE(world.slotChosen);
  TEST_ASSERT_TRUE(until([] { return world.restarted; }, 1000));
}

static void test_a_version_kept_before_is_left_alone() {
  configureMesh();
  boot();          // no WCB in range, no update: nothing to prove
  run(130000);
  TEST_ASSERT_FALSE(world.restarted);
  TEST_ASSERT_FALSE(printed("trial"));
  TEST_ASSERT_FALSE(printed("marked valid"));
}

void runUpdateTests() {
  RUN_FRESH(test_a_new_version_is_kept_after_two_minutes_on_the_mesh);
  RUN_FRESH(test_a_restart_during_the_trial_brings_the_old_version_back);
  RUN_FRESH(test_a_new_version_that_hears_no_mesh_goes_back_after_30_s);
  RUN_FRESH(test_a_new_version_is_not_kept_while_the_lift_moves);
  RUN_FRESH(test_a_new_version_without_the_update_task_is_not_kept);
  RUN_FRESH(test_a_mark_that_fails_is_tried_again);
  RUN_FRESH(test_a_new_version_that_finds_no_settings_goes_back);
  RUN_FRESH(test_a_lift_updated_over_wifi_without_a_mesh_keeps_its_new_version);
  RUN_FRESH(test_no_update_over_wifi_while_on_trial);
  RUN_FRESH(test_another_boards_image_is_refused_over_wifi);
  RUN_FRESH(test_our_own_image_is_taken_wherever_its_marker_lies);
  RUN_FRESH(test_a_version_kept_before_is_left_alone);
}
