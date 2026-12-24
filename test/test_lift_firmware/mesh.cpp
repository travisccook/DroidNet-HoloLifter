// Lines over the WCB mesh: what they do to the lift, and what it answers.
#include "harness.h"

// Boots on the mesh with a WCB on it, and homes.
static void bootWithMesh(Wcb& wcb) {
  configureMesh();
  boot();
  wcb.say("#HLH");
  TEST_ASSERT_TRUE(until([] { return state() == HOMING; }, 500));
  TEST_ASSERT_TRUE(until(atRest, 30000));
  TEST_ASSERT_TRUE(motion.isHomed());
}

static void test_mesh_lines_move_the_lift() {
  Wcb wcb(1);
  bootWithMesh(wcb);
  wcb.say("#HLU");
  TEST_ASSERT_TRUE(until([] { return state() == MANUAL_UP; }, 500));
  TEST_ASSERT_TRUE(until([] { return drive() > 0; }, 200));
  TEST_ASSERT_TRUE(until(atRest, 15000));
  TEST_ASSERT_GREATER_THAN(travel() - 80, height());
  wcb.say("#HLD");
  TEST_ASSERT_TRUE(until([] { return state() == MANUAL_DOWN; }, 500));
  TEST_ASSERT_TRUE(until([] { return drive() < 0; }, 200));
  TEST_ASSERT_TRUE(until(atRest, 15000));
  TEST_ASSERT_TRUE(onLowerSwitch());
  wcb.say("#HLG1500");
  TEST_ASSERT_TRUE(until([] { return state() == MOVING_TO_TARGET; }, 500));
  TEST_ASSERT_TRUE(until(atRest, 15000));
  TEST_ASSERT_INT_WITHIN(20, 1500, height());
}

static void test_a_mesh_stop_cuts_the_motor_and_the_fan_at_once() {
  Wcb wcb(1);
  bootWithMesh(wcb);
  for (const char* move : {"#HLU", "#HLG1500", "#HLD", "#HLH"}) {
    wcb.say(move);
    run(600);
    console("relay on");
    TEST_ASSERT_NOT_EQUAL_MESSAGE(0, drive(), move);
    wcb.say("#HLS");
    TEST_ASSERT_TRUE_MESSAGE(until([] { return drive() == 0; }, 30), move);
    TEST_ASSERT_EQUAL_MESSAGE(STOPPED, state(), move);
    TEST_ASSERT_FALSE_MESSAGE(world.fan(), move);
    run(1000);
    TEST_ASSERT_TRUE_MESSAGE(stillAndOff(), move);
  }
}

static void test_a_mesh_stop_drops_the_moves_queued_before_it() {
  Wcb wcb(1);
  bootWithMesh(wcb);
  wcb.say("#HLU");      // all three land while the loop is busy elsewhere
  wcb.say("#HLG1500");
  wcb.say("#HLS");
  world.run(40);
  run(1000);
  TEST_ASSERT_EQUAL(STOPPED, state());
  TEST_ASSERT_TRUE(stillAndOff());
  TEST_ASSERT_LESS_THAN(100, height());
}

// The lift buffers 8 frames. A stop that finds them all taken is not queued, but it still stops.
static void test_a_mesh_stop_gets_through_a_full_queue() {
  Wcb wcb(1), other(2), third(3);
  bootWithMesh(wcb);
  wcb.say("#HLU");
  run(600);
  TEST_ASSERT_GREATER_THAN(0, drive());
  for (int i = 0; i < 4; i++) {
    wcb.say("#HLP");
    other.say("#HLP");
    third.say("#HLP");
  }
  other.say("#HLS");
  TEST_ASSERT_TRUE(until([] { return drive() == 0; }, 30));
  TEST_ASSERT_EQUAL(STOPPED, state());
}

static void test_the_mesh_cannot_move_a_lift_in_error() {
  Wcb wcb(1);
  bootWithMesh(wcb);
  wcb.say("#HLU");
  run(600);
  console("relay on");
  world.jammed = true;
  TEST_ASSERT_TRUE(until([] { return state() == ERROR; }, 1000));
  assertError("Motor stalled");
  world.jammed = false;
  world.watch();
  for (const char* line : {"#HLU", "#HLD", "#HLH", "#HLG1500", "#HLS"}) {
    wcb.say(line);
    run(300);
    TEST_ASSERT_EQUAL_MESSAGE(ERROR, state(), line);
  }
  TEST_ASSERT_INT_WITHIN(1, highest(), lowest());
  wcb.say("#HLX");
  TEST_ASSERT_TRUE(until([] { return state() == IDLE; }, 300));
}

static void test_the_answers_say_where_the_lift_is() {
  Wcb wcb(1);
  bootWithMesh(wcb);
  wcb.say("#HLD");
  run(1500);
  TEST_ASSERT_EQUAL_STRING(";V,down,1", wcb.ask("#HLQDdown", ";V,").c_str());
  TEST_ASSERT_EQUAL_STRING("#HL:LIMITS upper=0 lower=1", wcb.ask("#HLL", "#HL:LIMITS").c_str());
  wcb.say("#HLG1500");
  run(300);
  TEST_ASSERT_EQUAL_STRING(";V,down,0", wcb.ask("#HLQDdown", ";V,").c_str());
  TEST_ASSERT_TRUE(until(atRest, 15000));
  std::string status = wcb.ask("#HLQ", "#HL:STATUS");
  TEST_ASSERT_NOT_EQUAL_MESSAGE(std::string::npos, status.find("state=IDLE"), status.c_str());
  TEST_ASSERT_NOT_EQUAL_MESSAGE(std::string::npos, status.find("homed=1"), status.c_str());
  TEST_ASSERT_NOT_EQUAL_MESSAGE(std::string::npos, status.find("limits=0,0 fan=0"), status.c_str());
}

static void test_the_usb_bench_command_runs_mesh_lines() {
  boot();   // no mesh password: the mesh is off
  homeLift();
  console("hl #HLU");
  run(600);
  TEST_ASSERT_GREATER_THAN(0, drive());
  TEST_ASSERT_NOT_EQUAL(std::string::npos, console("hl #HLQ").find("#HL:STATUS state=MOVING_UP"));
  console("hl #HLS");
  TEST_ASSERT_EQUAL(0, drive());
  TEST_ASSERT_EQUAL(STOPPED, state());
}

void runMeshTests() {
  RUN_FRESH(test_mesh_lines_move_the_lift);
  RUN_FRESH(test_a_mesh_stop_cuts_the_motor_and_the_fan_at_once);
  RUN_FRESH(test_a_mesh_stop_drops_the_moves_queued_before_it);
  RUN_FRESH(test_a_mesh_stop_gets_through_a_full_queue);
  RUN_FRESH(test_the_mesh_cannot_move_a_lift_in_error);
  RUN_FRESH(test_the_answers_say_where_the_lift_is);
  RUN_FRESH(test_the_usb_bench_command_runs_mesh_lines);
}
