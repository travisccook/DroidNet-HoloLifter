// Lifts that are not like ours: a shorter travel, more way under the switch, a drive that slips on its end
// stop, gears that spring back further. None of them may be refused for good, nor pushed without end. And a
// board that restarts by itself with the lift up.
#include "harness.h"

static bool rests(uint32_t ms = 45000) { return until(atRest, ms); }
static double a = 0;
static bool known = false;

static void lands() {
  console("down");
  TEST_ASSERT_TRUE(rests());
  run(300);
  TEST_ASSERT_EQUAL_MESSAGE(IDLE, state(), motion.getErrorMessage());
  TEST_ASSERT_TRUE(onLowerSwitch());
  TEST_ASSERT_TRUE(saysDown());
}

static void rises() {
  console("up");
  TEST_ASSERT_TRUE(rests());
  run(300);
  TEST_ASSERT_EQUAL_MESSAGE(IDLE, state(), motion.getErrorMessage());
  TEST_ASSERT_TRUE(motion.isHomed());
  TEST_ASSERT_GREATER_THAN(travel() - 130, height());
  TEST_ASSERT_FALSE(saysDown());
}

// ---- the drive slips on the end stop ------------------------------------------------------------

// Nothing stops moving there, so the feeling has no end by itself: it turned on for 30 s
static void test_a_slipping_drive_stops_soon() {
  world.slips = true;
  world.height = 500;
  if (known) knownTravel(travel());
  boot();
  console("down");
  TEST_ASSERT_TRUE(rests());
  run(300);
  assertError("No end stop");
  TEST_ASSERT_FALSE(saysDown());
  TEST_ASSERT_LESS_THAN(known ? 7000 : 1500, (int)world.pushedDownMs);
  // And not again and again
  world.pushedDownMs = 0;
  for (uint32_t since = world.ms; world.ms - since < 20000;) {
    console("clear");
    console("down");
    run(580);
  }
  TEST_ASSERT_LESS_THAN(3000, (int)world.pushedDownMs);
}

// It homes, as it did before 1.1.2, and rises; only a "down" it can't be sure of
static void test_a_slipping_drive_homes_and_rises() {
  world.slips = true;
  boot();
  homeLift();
  TEST_ASSERT_LESS_THAN(1500, (int)world.pushedDownMs);
  TEST_ASSERT_INT_WITHIN(60, height(), motion.getPosition());
  TEST_ASSERT_EQUAL_MESSAGE(0, keptTravel(), "nothing has proven it");
  for (int i = 0; i < 2; i++) {
    rises();
    TEST_ASSERT_INT_WITHIN(60, height(), motion.getPosition());
    world.pushedDownMs = 0;
    console("down");
    TEST_ASSERT_TRUE(rests());
    run(300);
    assertError("No end stop");
    TEST_ASSERT_TRUE(onLowerSwitch());
    TEST_ASSERT_LESS_THAN(1500, (int)world.pushedDownMs);
    console("clear");
  }
}

// With its travel proven it lands as ever, without a push; asked to make sure, it finds no end stop
static void test_a_drive_that_begins_to_slip_still_lands() {
  world.slips = true;
  knownTravel(travel());
  boot();
  homeLift();
  rises();
  lands();
  TEST_ASSERT_EQUAL(0, (int)world.pushedDownMs);
}

// The same lift, cleared and lowered again and again at its bottom: no press gets the whole travel to turn in
static void test_a_drive_that_begins_to_slip_is_not_driven_on() {
  world.slips = true;
  knownTravel(travel());
  boot();
  homeLift();
  lands();
  for (int i = 0; i < 3; i++) {
    run(PUSH_REST_MS + 1000);
    world.pushedDownMs = 0;
    console("clear");
    console("down");
    TEST_ASSERT_TRUE(rests());
    run(300);
    assertError("No end stop");
    TEST_ASSERT_LESS_THAN(1500, (int)world.pushedDownMs);
  }
  console("clear");
  rises();
}

// Its homing finds another travel than the one it knows, and slips: ERROR, once, and it homes by its switch
static void test_a_slipping_drive_with_another_travel_homes() {
  world.slips = true;
  knownTravel(3150);
  boot();
  console("home");
  TEST_ASSERT_TRUE(rests());
  run(300);
  assertError("No end stop");
  TEST_ASSERT_LESS_THAN(3000, (int)world.pushedDownMs);
  console("clear");
  homeLift();
  rises();
}

// Homed, but not on an end stop, and then lowered by hand without a count: 2,000 counts to go, by that count
static void test_a_slipping_drive_with_a_wrong_count_stops_soon() {
  world.slips = true;
  boot();
  homeLift();
  console("goto 2000");
  TEST_ASSERT_TRUE(rests());
  run(1500);
  byHand(-10, 0);
  world.pushedDownMs = 0;
  console("down");
  TEST_ASSERT_TRUE(rests());
  run(300);
  assertError("No end stop");
  TEST_ASSERT_LESS_THAN(1500, (int)world.pushedDownMs);
  console("clear");
  console("up");   // it still believes that it can go down by what the hand has done uncounted: once
  TEST_ASSERT_TRUE(rests());
  console("clear");
  rises();
}

// No travel known, not homed, and the switch reads pressed for good: down in steps, each with its clear, and
// never "down" on the strength of a press that has gone on for so long
static void test_without_a_known_travel_it_comes_down_in_steps() {
  world.height = a;
  world.lowerWire = World::Wire::OFF;
  boot();
  int steps = 0;
  while (height() > 0 && steps < 14) {
    int from = height();
    console("clear");
    console("down");
    TEST_ASSERT_TRUE(rests());
    run(300);
    TEST_ASSERT_LESS_THAN(from - 250, height() - (height() <= 0 ? 250 : 0));
    if (height() > 0) TEST_ASSERT_FALSE(saysDown());
    if (height() > 0) assertError("No end stop");
    run(PUSH_REST_MS);
    steps++;
  }
  TEST_ASSERT_LESS_OR_EQUAL(45, height());
}

// Homing met the stuck switch: no reason to doubt the travel it knows
static void test_after_a_homing_under_a_stuck_switch_it_comes_all_the_way_down() {
  knownTravel(travel());
  world.height = 2000;
  boot();
  console("home");
  TEST_ASSERT_TRUE(until([] { return drive() < 0 && height() < 1000; }, 20000));
  world.lowerWire = World::Wire::OFF;
  TEST_ASSERT_TRUE(rests());
  run(1500);
  TEST_ASSERT_LESS_OR_EQUAL(0, height());
  byHand(2500);
  console("clear");
  console("down");
  TEST_ASSERT_TRUE(rests());
  run(300);
  TEST_ASSERT_LESS_OR_EQUAL(0, height());
  TEST_ASSERT_FALSE(saysDown());
}

// Down once under a switch that is stuck, then put up again by hand, only partly counted: the whole way down
// is allowed again
static void test_put_up_by_hand_it_comes_all_the_way_down_again() {
  knownTravel(travel());
  world.height = 2000;
  world.lowerWire = World::Wire::OFF;
  boot();
  for (int i = 0; i < 3; i++) {
    console("clear");
    console("down");
    TEST_ASSERT_TRUE(rests());
    run(300);
    TEST_ASSERT_LESS_OR_EQUAL(0, height());
    TEST_ASSERT_FALSE(saysDown());
    run(1500);
    byHand(2900, a);
    TEST_ASSERT_FALSE(saysDown());
  }
}

// It knows no travel, but it has counted itself up from where it was switched on, so it can go down at least
// that far: one #HLD, or the homing itself, brings it to the bottom, and it is not homed on a false zero
static void test_the_height_it_has_counted_is_known_way_down() {
  boot();
  console(known ? "home" : "up");
  TEST_ASSERT_TRUE(until([] { return drive() < 0 && height() < a; }, 20000));
  if (!known) console("stop");
  world.lowerWire = World::Wire::OFF;
  if (!known) {
    run(300);
    console("clear");
    console("down");
  }
  TEST_ASSERT_TRUE(rests());
  run(300);
  assertError("Motor stalled and lower switch stuck pressed");
  TEST_ASSERT_FALSE(motion.isHomed());
  TEST_ASSERT_LESS_OR_EQUAL(0, height());
  TEST_ASSERT_FALSE(saysDown());
}

// ---- a shorter travel -----------------------------------------------------------------------------

static void test_a_short_lift_homes() {
  world.travel = a;
  boot();
  homeLift();
  TEST_ASSERT_INT_WITHIN(45, travel(), keptTravel());
  rises();
  lands();
  homeLift();
  rises();
  lands();
}

// The switches were moved, or the board now sits in another lift: it says so once, and then goes by what it
// finds
static void test_a_lift_whose_travel_has_changed_is_refused_once() {
  world.travel = a;
  if (known) world.endBelow = 220;
  knownTravel(2950);
  boot();
  console("home");
  TEST_ASSERT_TRUE(rests());
  assertError(known ? "Motor stalled and lower switch stuck" : "Homing travel");
  TEST_ASSERT_FALSE(saysDown());
  console("clear");
  homeLift();
  if (!known) TEST_ASSERT_INT_WITHIN(45, travel(), keptTravel());
  rises();
  lands();
  if (known) return;
  world.pushedDownMs = 0;   // known again: nothing to feel for
  homeLift();
  TEST_ASSERT_EQUAL(0, (int)world.pushedDownMs);
}

// The upper switch's wire opens for a moment on the first homing of all: nothing says that it is no top. It
// costs height, not truth, and the next homing finds the rest
static void test_a_false_top_on_a_first_homing_costs_only_height() {
  boot();
  console("home");
  TEST_ASSERT_TRUE(until([] { return height() > a; }, 20000));
  world.upperWire = World::Wire::OFF;
  run(200);
  world.upperWire = World::Wire::GOOD;
  TEST_ASSERT_TRUE(rests());
  TEST_ASSERT_TRUE(motion.isHomed());
  TEST_ASSERT_INT_WITHIN(45, height(), motion.getPosition());
  console("up");
  TEST_ASSERT_TRUE(rests());
  run(300);
  TEST_ASSERT_EQUAL_MESSAGE(IDLE, state(), motion.getErrorMessage());
  TEST_ASSERT_FALSE(saysDown());
  lands();
  homeLift();
  TEST_ASSERT_INT_WITHIN(45, travel(), keptTravel());
  rises();
  lands();
}

// A kept travel that is too short proves nothing about a press further down: a cable holds the switch there
static void test_a_short_kept_travel_lets_no_cable_through() {
  knownTravel(1200);
  world.heldFrom = 100;
  world.heldTo = 250;
  boot();
  homeLift();
  TEST_ASSERT_INT_WITHIN(45, height(), motion.getPosition());
  TEST_ASSERT_INT_WITHIN(45, travel(), keptTravel());
  lands();
}

// Something holds the switch a little higher at every homing, each time too little to notice. What is compared
// stays the travel that was proven, or the zero would climb with it, and the lift would land higher and higher
static void test_the_kept_travel_does_not_creep() {
  boot();
  homeLift();
  int proven = keptTravel(), room = LOWER_SWITCH_FEEL_COUNTS - (int)world.endBelow, commits = world.commits;
  for (int i = 1; i <= 8; i++) {
    world.heldFrom = -10;
    world.heldTo = 30 * i;
    console("home");
    TEST_ASSERT_TRUE(rests());
    run(300);
    // Within 150 counts of the end stop it is a switch's own place, and proven again
    TEST_ASSERT_GREATER_THAN(proven - room, keptTravel());
    console("clear");
    console("down");
    TEST_ASSERT_TRUE(rests());
    run(300);
    if (saysDown()) TEST_ASSERT_LESS_OR_EQUAL(room + 5, height());
    console("clear");
  }
  TEST_ASSERT_LESS_OR_EQUAL(commits + 2, world.commits);
}

// Our lift, its travel known, jams on the way down where a cable holds its switch as well: no bottom
static void test_a_jam_under_a_held_switch_is_no_bottom() {
  knownTravel(2950);
  world.heldFrom = 600;
  world.heldTo = 860;
  boot();
  world.eachMs.push_back([] { world.jammed = drive() < 0 && world.height < 820 && world.height > 500; });
  console("home");
  TEST_ASSERT_TRUE(rests());
  run(300);
  TEST_ASSERT_EQUAL(ERROR, state());
  TEST_ASSERT_FALSE(motion.isHomed());
  TEST_ASSERT_FALSE(saysDown());
}

// ---- more way under the switch ----------------------------------------------------------------------

static void test_a_deep_lift_works() {
  world.endBelow = a;
  if (known) knownTravel(travel());
  boot();
  homeLift();
  TEST_ASSERT_INT_WITHIN(60, height(), motion.getPosition());
  for (int i = 0; i < 2; i++) {
    rises();
    lands();
    // Somebody clears and lowers it once more: it is down, and stays so
    console("clear");
    lands();
    run(PUSH_REST_MS + 1000);
    console("clear");
    lands();
    console("clear");
  }
  homeLift();
  rises();
}

// Switched on in the middle, or on its end stop
static void test_a_deep_lift_works_without_homing() {
  world.endBelow = 220;
  world.height = a;
  if (known) knownTravel(travel());
  boot();
  lands();
  run(PUSH_REST_MS + 1000);
  console("clear");
  lands();
  rises();
  lands();
}

// Not proven, a zero must not be believed: a cable holds the switch from high up down to near the bottom
// while the lift homes for the first time. No height above the bottom may be "down"
static void test_a_first_homing_under_a_held_switch_never_lies() {
  world.heldFrom = 0;
  world.heldTo = a;
  if (known) world.heldFrom = 100;
  boot();
  console("home");
  TEST_ASSERT_TRUE(rests());
  run(300);
  TEST_ASSERT_FALSE(saysDown() && height() > 45);
  world.lowerWire = World::Wire::OFF;   // at rest there, just above its zero
  run(300);
  TEST_ASSERT_FALSE(saysDown() && height() > 45);
  world.lowerWire = World::Wire::GOOD;
  run(300);
  for (int i = 0; i < 5; i++) {
    TEST_ASSERT_FALSE(saysDown() && height() > 45);
    if (i == 4) break;
    console("clear");
    console("down");
    TEST_ASSERT_TRUE(rests());
    run(PUSH_REST_MS + 500);
  }
  TEST_ASSERT_TRUE_MESSAGE(onLowerSwitch(), motion.getErrorMessage());
  world.heldTo = 0;
  console("clear");
  homeLift();
  TEST_ASSERT_INT_WITHIN(45, height(), motion.getPosition());
  rises();
  lands();
}

// Homed on a cable 120 up, and stopped just as it reaches it again: where its count has the switch, and no
// sign of being down, since that zero was never sure
static void test_stopped_on_a_zero_that_is_not_sure_it_is_not_down() {
  world.heldFrom = 0;
  world.heldTo = 120;
  boot();
  homeLift();
  TEST_ASSERT_GREATER_THAN(120, height());
  console("goto 600");
  TEST_ASSERT_TRUE(rests());
  console("down");
  TEST_ASSERT_TRUE(until([] { return digitalRead(27) == HIGH; }, 9000));
  console("stop");
  for (int i = 0; i < 30; i++) {
    TEST_ASSERT_FALSE(saysDown());
    run(10);
  }
  TEST_ASSERT_GREATER_THAN(50, height());
}

// Its lower wire off, it was raised until that ended, and then pushed down by hand: how far it may go down
// counts from there, or it stops short of its end stop, and the next raise, all mended, ends before the
// switch can open
static void test_lowered_by_hand_after_a_stopped_rise_it_rises_again() {
  world.endBelow = 122;
  world.height = 0;
  world.lowerWire = World::Wire::OFF;
  boot();
  console("up");
  TEST_ASSERT_TRUE(rests());
  run(1500);
  assertError("Lower switch still pressed");
  byHand(-10);
  run(1500);
  console("clear");
  console("down");
  TEST_ASSERT_TRUE(rests());
  run(300);
  assertError("Motor stalled and lower switch stuck");
  world.lowerWire = World::Wire::GOOD;
  console("clear");
  console("up");
  TEST_ASSERT_TRUE(rests());
  run(300);
  TEST_ASSERT_EQUAL(IDLE, state());
  TEST_ASSERT_GREATER_THAN(2 * travel() / 3, height());
}

// The rest after a way down without an end stop is for a lift that still stands there
static void test_moved_by_hand_it_need_not_rest() {
  world.height = 1500;
  world.lowerWire = World::Wire::OFF;
  boot();
  console("down");
  TEST_ASSERT_TRUE(rests());
  run(1500);
  assertError("No end stop");
  byHand(1400);
  run(1000);
  console("clear");
  console("down");
  run(1500);
  TEST_ASSERT_LESS_THAN(1350, height());
}

// Deeper than that, nothing tells its end stop from a drive that slips: it homes and rises, and says why it
// is not sure to be down
static void test_a_very_deep_lift_still_rises() {
  world.endBelow = 350;
  boot();
  homeLift();
  rises();
  console("down");
  TEST_ASSERT_TRUE(rests());
  run(300);
  assertError("No end stop");
  TEST_ASSERT_TRUE(onLowerSwitch());
  console("clear");
  rises();
}

// ---- gears that spring back further than a rest that has moved ----------------------------------------

static const char* how = "";
static void test_springy_gears_do_not_reset_the_limit() {
  world.springBack = a;
  if (known) world.startsAt = 29, world.stopsAt = 27;
  boot();
  console("down");
  TEST_ASSERT_TRUE(rests());
  run(300);
  TEST_ASSERT_TRUE(saysDown());
  world.pushedDownMs = 0;
  int said = 0, asked = 0;
  for (uint32_t since = world.ms; world.ms - since < 20000;) {
    if (strcmp(how, "clear") == 0) console("clear");
    console("down");
    run(490);
    asked++;
    if (saysDown()) said++;
  }
  char what[100];
  snprintf(what, sizeof(what), "springs back %.0f, %s: pushed %d ms, down %d of %d", a, how, (int)world.pushedDownMs, said, asked);
  TEST_ASSERT_LESS_THAN_MESSAGE(3000, (int)world.pushedDownMs, what);
  TEST_ASSERT_GREATER_THAN_MESSAGE(asked - 6, said, what);
  run(PUSH_REST_MS);
  console("clear");
  rises();
  lands();
}

// A count that jumps up on the way down is no push either: the lift is moving, and the next #HLD goes
static void test_a_count_that_jumps_on_the_way_down_is_no_push() {
  knownTravel(travel());
  world.height = 2200;
  world.lowerWire = World::Wire::OFF;
  boot();
  console("down");
  for (int i = 0; i < 3; i++) {
    run(400);
    world.miscount(a);
  }
  run(600);
  console("stop");
  run(300);
  int from = height();
  console("down");
  run(1000);
  TEST_ASSERT_EQUAL_MESSAGE(MANUAL_DOWN, state(), motion.getErrorMessage());
  TEST_ASSERT_LESS_THAN(from - 100, height());
}

// The same where each push ends in an ERROR: the switch is stuck
static void test_springy_gears_under_a_stuck_switch() {
  world.springBack = a;
  world.height = 500;
  world.lowerWire = World::Wire::OFF;
  knownTravel(travel());
  boot();
  console("down");
  TEST_ASSERT_TRUE(rests());
  world.pushedDownMs = 0;
  for (uint32_t since = world.ms; world.ms - since < 20000;) {
    TEST_ASSERT_EQUAL(ERROR, state());
    TEST_ASSERT_FALSE(saysDown());
    console("clear");
    console("down");
    run(980);
  }
  TEST_ASSERT_LESS_THAN(3000, (int)world.pushedDownMs);
}

// Raised a little by its motor, it is not where it was felt any more: the next down goes down
static void test_raised_a_little_it_goes_down_again() {
  world.lowerWire = World::Wire::OFF;   // the switch can't tell
  world.height = -20;
  boot();
  console("down");
  TEST_ASSERT_TRUE(rests());
  run(300);
  console("up");
  TEST_ASSERT_TRUE(until([] { return height() > 25; }, 3000));
  console("stop");
  run(400);
  int from = height();
  TEST_ASSERT_LESS_THAN(100, from);
  console("down");
  TEST_ASSERT_TRUE(rests());
  run(300);
  TEST_ASSERT_LESS_THAN(from - 50, height());
}

// ---- a board that restarts by itself with the lift up ---------------------------------------------------

static int reason = 9;
static void test_a_restart_up_there_is_not_down() {
  boot();
  homeLift();
  if (a > 0) console("goto " + std::to_string((int)a));
  else console("up");
  TEST_ASSERT_TRUE(rests());
  run(500);
  world.lowerWire = World::Wire::OFF;
  if (known) run(500);   // off before the restart, or just as it restarts
  restartBoard(reason);
  for (int i = 0; i < 5; i++) {
    TEST_ASSERT_FALSE(saysDown());
    run(200);
  }
  // And again, before anybody has lowered it
  restartBoard(reason);
  TEST_ASSERT_FALSE(saysDown());
  world.lowerWire = World::Wire::GOOD;
  run(100);
  lands();
  restartBoard(reason);
  TEST_ASSERT_TRUE_MESSAGE(saysDown(), "it is down");
}

// It restarts while it goes down, and rolls onto its switch: 0 until a #HLD has made sure
static void test_a_restart_on_the_way_down() {
  boot();
  homeLift();
  console("goto 900");
  TEST_ASSERT_TRUE(rests());
  console("down");
  TEST_ASSERT_TRUE(until([] { return height() < 8; }, 5000));
  restartBoard(reason);
  run(200);
  TEST_ASSERT_TRUE(onLowerSwitch());
  lands();
}

// A real power loss keeps nothing: as before, 1 until the first #HLD
static void test_a_power_up_is_as_before() {
  boot();
  homeLift();
  console("up");
  TEST_ASSERT_TRUE(rests());
  world.lowerWire = World::Wire::OFF;
  run(500);
  restartBoard(1);
  TEST_ASSERT_TRUE(saysDown());
}

void runOtherLiftTests() {
  for (bool k : {false, true}) { known = k; RUN_FRESH(test_a_slipping_drive_stops_soon); }
  RUN_FRESH(test_a_slipping_drive_homes_and_rises);
  RUN_FRESH(test_a_drive_that_begins_to_slip_still_lands);
  RUN_FRESH(test_a_drive_that_begins_to_slip_is_not_driven_on);
  RUN_FRESH(test_a_slipping_drive_with_another_travel_homes);
  RUN_FRESH(test_a_slipping_drive_with_a_wrong_count_stops_soon);
  RUN_FRESH(test_after_a_homing_under_a_stuck_switch_it_comes_all_the_way_down);
  for (double part : {0.2, 0.47, 1.0}) { a = part; RUN_FRESH(test_put_up_by_hand_it_comes_all_the_way_down_again); }
  for (double h : {700.0, 2937.0}) { a = h; RUN_FRESH(test_without_a_known_travel_it_comes_down_in_steps); }

  for (bool k : {false, true}) {
    known = k;
    for (double h : {2600.0, 1500.0, 700.0}) { a = h; RUN_FRESH(test_the_height_it_has_counted_is_known_way_down); }
  }

  for (double t : {1000.0, 1800.0, 2600.0, 3500.0}) { a = t; RUN_FRESH(test_a_short_lift_homes); }
  for (bool deep : {false, true}) {
    known = deep;
    for (double t : {1000.0, 1800.0, 2600.0}) { a = t; RUN_FRESH(test_a_lift_whose_travel_has_changed_is_refused_once); }
  }
  for (double t : {900.0, 2400.0}) { a = t; RUN_FRESH(test_a_false_top_on_a_first_homing_costs_only_height); }
  RUN_FRESH(test_a_short_kept_travel_lets_no_cable_through);
  RUN_FRESH(test_the_kept_travel_does_not_creep);
  RUN_FRESH(test_a_jam_under_a_held_switch_is_no_bottom);

  for (bool k : {false, true}) {
    known = k;
    for (double d : {60.0, 140.0, 170.0, 220.0, 280.0}) { a = d; RUN_FRESH(test_a_deep_lift_works); }
    for (double h : {900.0, -100.0, -219.0}) { a = h; RUN_FRESH(test_a_deep_lift_works_without_homing); }
    for (double h : {150.0, 230.0, 350.0, 500.0, 900.0}) { a = h; RUN_FRESH(test_a_first_homing_under_a_held_switch_never_lies); }
    for (double s : {25.0, 40.0, 60.0, 80.0}) {
      for (const char* h : {"clear", "down"}) { a = s; how = h; RUN_FRESH(test_springy_gears_do_not_reset_the_limit); }
    }
  }
  RUN_FRESH(test_stopped_on_a_zero_that_is_not_sure_it_is_not_down);
  RUN_FRESH(test_lowered_by_hand_after_a_stopped_rise_it_rises_again);
  RUN_FRESH(test_moved_by_hand_it_need_not_rest);
  RUN_FRESH(test_a_very_deep_lift_still_rises);
  for (double s : {25.0, 40.0, 60.0, 80.0}) { a = s; RUN_FRESH(test_springy_gears_under_a_stuck_switch); }
  RUN_FRESH(test_raised_a_little_it_goes_down_again);
  for (double jump : {60.0, 146.0, 360.0}) { a = jump; RUN_FRESH(test_a_count_that_jumps_on_the_way_down_is_no_push); }

  for (int r : {3, 4, 5, 9}) {
    reason = r;
    for (bool k : {false, true}) {
      known = k;
      for (double h : {0.0, 1500.0}) { a = h; RUN_FRESH(test_a_restart_up_there_is_not_down); }
    }
    RUN_FRESH(test_a_restart_on_the_way_down);
  }
  RUN_FRESH(test_a_power_up_is_as_before);
}
