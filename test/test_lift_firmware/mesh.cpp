// Lines over the WCB mesh: what they do to the lift, and what it answers.
#include <WebServer.h>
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

// What comes after the stop is meant to run, however close behind it
static void test_a_move_right_after_a_mesh_stop_runs() {
  Wcb wcb(1);
  bootWithMesh(wcb);
  wcb.say("#HLU");
  TEST_ASSERT_TRUE(until([] { return state() == MANUAL_UP; }, 500));
  TEST_ASSERT_TRUE(until(atRest, 15000));
  wcb.say("#HLG1500");
  run(400);
  wcb.say("#HLH");      // before the stop: dropped
  wcb.say("#HLS");
  wcb.say("#HLD");
  TEST_ASSERT_TRUE(until([] { return state() == MANUAL_DOWN; }, 100));
  TEST_ASSERT_TRUE(until(atRest, 15000));
  TEST_ASSERT_EQUAL(IDLE, state());
  TEST_ASSERT_TRUE(onLowerSwitch());
  TEST_ASSERT_TRUE(motion.isHomed());
}

static void test_the_last_of_two_mesh_stops_counts() {
  Wcb wcb(1), other(2);
  bootWithMesh(wcb);
  wcb.say("#HLS");
  wcb.say("#HLH");
  other.say("#HLS");
  run(1000);
  TEST_ASSERT_EQUAL(STOPPED, state());
  TEST_ASSERT_LESS_THAN(100, height());
  TEST_ASSERT_TRUE_MESSAGE(motion.isHomed(), "the #HLH before the last stop ran");
}

// The second stop finds the lift's 8 places taken: it is not queued, so nobody can tell which moves
// came before it. None runs.
static void test_a_mesh_stop_that_was_not_queued_drops_every_move() {
  Wcb wcb(1), other(2);
  bootWithMesh(wcb);
  wcb.say("#HLS");
  wcb.say("#HLU");
  for (int i = 0; i < 3; i++) { wcb.say("#HLP"); other.say("#HLP"); }
  other.say("#HLS");
  run(300);
  TEST_ASSERT_EQUAL(STOPPED, state());
  TEST_ASSERT_LESS_THAN(100, height());
}

// The guard node stops the lift and asks for the next rise in one breath
static void test_a_permission_asked_for_right_after_a_stop_holds() {
  Wcb guard(2);
  bootWithMesh(guard);
  guard.say("#HLAG2");
  run(100);
  guard.say("#HLS");
  guard.say("#HLA7,60,p,@");
  TEST_ASSERT_TRUE(until([&] { return guard.last("@V,p,") == "@V,p,1"; }, 500));
  guard.say("#HLU");
  TEST_ASSERT_TRUE(until([] { return state() == MANUAL_UP; }, 500));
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

// A panel closes over the fan on these answers. With its plug off the lower switch reads pressed at
// any height: where the lift knows it cannot be down, it says so. What the switch reads stays in
// #HLQ and #HLL.
static void test_a_raised_lift_never_answers_down() {
  Wcb wcb(1);
  bootWithMesh(wcb);
  wcb.say("#HLAG1");
  run(100);
  TEST_ASSERT_EQUAL_STRING("@V,p,1", wcb.ask("#HLA1,60,p,@", "@V,").c_str());
  wcb.say("#HLU");
  run(300);
  TEST_ASSERT_TRUE(until(atRest, 15000));
  world.lowerWire = World::Wire::OFF;
  run(300);
  TEST_ASSERT_EQUAL_STRING("#HL:LIMITS upper=0 lower=1", wcb.ask("#HLL", "#HL:LIMITS").c_str());
  TEST_ASSERT_EQUAL_STRING(";V,down,0", wcb.ask("#HLQDdown", ";V,").c_str());
  TEST_ASSERT_EQUAL_STRING("@V,q,0", wcb.ask("#HLA1,0,q,@", "@V,").c_str());
}

static void test_an_unplugged_lift_not_yet_homed_answers_not_down_after_it_rose() {
  world.lowerWire = World::Wire::OFF;
  configureMesh();
  Wcb wcb(1);
  boot();
  wcb.say("#HLU");
  TEST_ASSERT_TRUE(until([] { return state() == ERROR; }, 15000));
  for (const char* line : {"#HLX", "#HLD"}) {
    TEST_ASSERT_EQUAL_STRING_MESSAGE(";V,down,0", wcb.ask("#HLQDdown", ";V,").c_str(), line);
    wcb.say(line);
    run(300);
  }
  TEST_ASSERT_EQUAL_STRING(";V,down,0", wcb.ask("#HLQDdown", ";V,").c_str());
  std::string status = wcb.ask("#HLQ", "#HL:STATUS");
  TEST_ASSERT_NOT_EQUAL_MESSAGE(std::string::npos, status.find("limits=0,1"), status.c_str());
  TEST_ASSERT_NOT_EQUAL_MESSAGE(std::string::npos, status.find("error=Lower_switch_still_pressed_-_check_its_plug"), status.c_str());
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

// ---- the radio ------------------------------------------------------------------------

static void test_a_radio_that_fails_at_power_up_is_tried_again() {
  configureMesh();
  world.espNowFailures = 2;
  Wcb wcb(1);
  boot();
  TEST_ASSERT_NULL(world.toLift);
  TEST_ASSERT_TRUE(until([] { return world.toLift != nullptr; }, 15000));
  TEST_ASSERT_NOT_EQUAL(0, wcb.ask("#HLQ", "#HL:STATUS").size());
  wcb.say("#HLD");
  TEST_ASSERT_TRUE(until([] { return state() == MANUAL_DOWN || onLowerSwitch(); }, 500));
}

// Starting the radio takes the loop's time: never while the lift moves
static void test_the_radio_is_not_tried_while_the_lift_moves() {
  configureMesh();
  world.espNowFailures = 1000;
  boot();
  run(12000);
  TEST_ASSERT_GREATER_THAN(2, world.espNowStarts);
  console("up");   // homes, then rises
  int before = world.espNowStarts;
  TEST_ASSERT_TRUE(until(atRest, 30000));
  TEST_ASSERT_EQUAL(before, world.espNowStarts);
  run(6000);
  TEST_ASSERT_GREATER_THAN(before, world.espNowStarts);
}

static void test_without_a_mesh_password_the_radio_stays_off() {
  boot();
  run(20000);
  TEST_ASSERT_EQUAL(0, world.espNowStarts);
}

static void test_back_from_maintenance_it_is_on_the_mesh_again() {
  Wcb wcb(1);
  bootWithMesh(wcb);
  enterMaintenance();
  TEST_ASSERT_NULL(world.toLift);
  TEST_ASSERT_EQUAL(0, world.driver.reg[Driver::ENABLE]);
  console("up");                       // the driver is off: nothing moves
  run(1000);
  assertError("Motor stalled");
  console("clear");
  world.espNowFailures = 1;            // the first try on the way back fails
  TEST_ASSERT_EQUAL(200, world.http->post("/api/done", ""));
  TEST_ASSERT_TRUE(until([] { return world.toLift != nullptr; }, 10000));
  TEST_ASSERT_NOT_EQUAL(0, wcb.ask("#HLQ", "#HL:STATUS").size());
  wcb.say("#HLU");
  TEST_ASSERT_TRUE(until([] { return state() == MANUAL_UP; }, 500));
  TEST_ASSERT_TRUE(until(atRest, 15000));
  TEST_ASSERT_GREATER_THAN(travel() - 80, height());
}

// By itself, not through the retry: that one's line means the radio had failed
static void test_maintenance_ends_on_the_mesh_without_the_retry() {
  Wcb wcb(1);
  bootWithMesh(wcb);
  enterMaintenance();
  TEST_ASSERT_EQUAL(200, world.http->post("/api/done", ""));
  TEST_ASSERT_TRUE(until([] { return world.toLift != nullptr; }, 1000));
  run(10000);
  TEST_ASSERT_FALSE(printed("[mesh] radio is down"));
  TEST_ASSERT_NOT_EQUAL(0, wcb.ask("#HLQ", "#HL:STATUS").size());
}

static void test_maintenance_before_the_mesh_ever_ran() {
  configureMesh();
  world.espNowFailures = 1;
  Wcb wcb(1);
  boot();
  enterMaintenance();
  TEST_ASSERT_EQUAL(200, world.http->post("/api/done", ""));
  TEST_ASSERT_TRUE(until([] { return world.toLift != nullptr; }, 10000));
  TEST_ASSERT_NOT_EQUAL(0, wcb.ask("#HLQ", "#HL:STATUS").size());
}

void runMeshTests() {
  RUN_FRESH(test_mesh_lines_move_the_lift);
  RUN_FRESH(test_a_mesh_stop_cuts_the_motor_and_the_fan_at_once);
  RUN_FRESH(test_a_mesh_stop_drops_the_moves_queued_before_it);
  RUN_FRESH(test_a_move_right_after_a_mesh_stop_runs);
  RUN_FRESH(test_the_last_of_two_mesh_stops_counts);
  RUN_FRESH(test_a_mesh_stop_that_was_not_queued_drops_every_move);
  RUN_FRESH(test_a_permission_asked_for_right_after_a_stop_holds);
  RUN_FRESH(test_a_mesh_stop_gets_through_a_full_queue);
  RUN_FRESH(test_the_mesh_cannot_move_a_lift_in_error);
  RUN_FRESH(test_the_answers_say_where_the_lift_is);
  RUN_FRESH(test_a_raised_lift_never_answers_down);
  RUN_FRESH(test_an_unplugged_lift_not_yet_homed_answers_not_down_after_it_rose);
  RUN_FRESH(test_the_usb_bench_command_runs_mesh_lines);
  RUN_FRESH(test_a_radio_that_fails_at_power_up_is_tried_again);
  RUN_FRESH(test_the_radio_is_not_tried_while_the_lift_moves);
  RUN_FRESH(test_without_a_mesh_password_the_radio_stays_off);
  RUN_FRESH(test_back_from_maintenance_it_is_on_the_mesh_again);
  RUN_FRESH(test_maintenance_ends_on_the_mesh_without_the_retry);
  RUN_FRESH(test_maintenance_before_the_mesh_ever_ran);
}
