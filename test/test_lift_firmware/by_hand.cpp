// The lift moved with its motor off, by hand (1.1.2). On 2026-12-29 somebody lifted it from its lower
// switch to about 1,571 to reach the fan. It counted 736 of them, stayed "homed", met its upper switch
// at full speed with a count of 2,141, and kept that wrong count.
#include "harness.h"

static bool rests(uint32_t ms = 45000) { return until(atRest, ms); }

static void homedAt(int at) {
  boot();
  homeLift();
  console("goto " + std::to_string(at));
  TEST_ASSERT_TRUE(rests());
  run(1500);   // settled
}

static void homedAndDown() {
  boot();
  homeLift();
  console("down");
  TEST_ASSERT_TRUE(rests());
  run(1500);
  TEST_ASSERT_TRUE(saysDown());
}

static size_t times(const char* text) {
  size_t n = 0;
  for (size_t at = world.printed.find(text); at != std::string::npos; at = world.printed.find(text, at + 1)) n++;
  return n;
}

static const char* LOST = "moved with the motor off";

static void assertNotHomedAnyMore() {
  TEST_ASSERT_FALSE_MESSAGE(motion.isHomed(), "still trusts its count");
  TEST_ASSERT_EQUAL_MESSAGE(1, times(LOST), "says so once");
  TEST_ASSERT_NOT_EQUAL(std::string::npos, console("hl #HLQ").find("home=moved"));
}

// One `line`, and it works: homed, the count right, and it never ran onto its upper end stop
static void assertRaises(const char* line = "up") {
  world.watch();
  console(line);
  TEST_ASSERT_TRUE(rests());
  run(300);
  TEST_ASSERT_EQUAL_MESSAGE(IDLE, state(), motion.getErrorMessage());
  TEST_ASSERT_TRUE(motion.isHomed());
  TEST_ASSERT_INT_WITHIN(20, height(), motion.getPosition());
  TEST_ASSERT_LESS_THAN(travel() + 40, highest());
  TEST_ASSERT_FALSE(saysDown());
  TEST_ASSERT_EQUAL_MESSAGE(0, motion.movedAtRest(), "still speaks of the hand");
}

static void assertLowers() {
  console("down");
  TEST_ASSERT_TRUE(rests());
  run(300);
  TEST_ASSERT_EQUAL_MESSAGE(IDLE, state(), motion.getErrorMessage());
  TEST_ASSERT_TRUE(onLowerSwitch());
  TEST_ASSERT_TRUE(saysDown());
}

static void assertWorks() {
  assertRaises();
  assertLowers();
  assertRaises("goto 1500");
  assertLowers();
}

// ---- noticed: the count moved -----------------------------------------------------------

// The evening of 2026-12-29, 18:04 to 18:30, and what each next command makes of it
static const char* next = "";
static void test_lifted_by_hand_the_next_move_finds_its_switches() {
  homedAndDown();
  byHand(1571);
  TEST_ASSERT_INT_WITHIN(40, 733, motion.getPosition());
  assertNotHomedAnyMore();
  TEST_ASSERT_FALSE(saysDown());
  if (strcmp(next, "down") == 0) assertLowers();
  else assertRaises(next);
  assertWorks();
}

static double handFrom = 0, handTo = 0, handCounted = 0, handSpeed = 0;
static void test_any_hand_move_that_counts_is_noticed() {
  homedAt((int)handFrom);
  byHand(handTo, handCounted, handSpeed);
  TEST_ASSERT_INT_WITHIN(1, (int)handTo, height());
  assertNotHomedAnyMore();
  TEST_ASSERT_FALSE(saysDown());
  assertLowers();
  assertWorks();
}

// Down by hand onto the lower switch: the switch closed under no move of the lift's own, so it is not
// believed until a #HLD has felt the bottom. One is enough, whatever was counted on the way
static void test_put_down_by_hand_one_down_settles_it() {
  homedAt(1500);
  byHand(-10, handCounted);
  assertNotHomedAnyMore();
  TEST_ASSERT_TRUE(motion.getLowerLimit());
  TEST_ASSERT_FALSE(saysDown());
  assertLowers();
  assertWorks();
}

// Lifted and put down again: up and down may count differently
static void test_lifted_and_put_down_by_hand_one_down_settles_it() {
  homedAndDown();
  byHand(1571, 0.47);
  byHand(-10, handCounted);
  assertNotHomedAnyMore();
  TEST_ASSERT_FALSE(saysDown());
  assertLowers();
  assertWorks();
}

static void test_put_up_onto_the_upper_switch_by_hand() {
  homedAt(1500);
  byHand(travel() + 5, handCounted);
  TEST_ASSERT_FALSE(motion.isHomed());
  TEST_ASSERT_FALSE(saysDown());
  if (strcmp(next, "down") == 0) assertLowers();
  else assertRaises(next);
  assertWorks();
}

// Freed by hand after a jam, in ERROR: the count is no better there. Nor do #HLS and #HLX hide it, sent
// again and again while the hand moves the lift
static void test_a_hand_move_in_error_or_stopped_is_noticed() {
  homedAt(1500);
  console("up");
  run(200);
  world.jammed = true;
  TEST_ASSERT_TRUE(until([] { return state() == ERROR; }, 3000));
  run(1500);
  world.jammed = false;
  byHand(900);
  TEST_ASSERT_EQUAL(ERROR, state());
  assertNotHomedAnyMore();
  console("clear");
  assertLowers();
  assertRaises("goto 1500");
  run(1500);
  world.handTo = 1300;
  world.handCounted = 0.47;
  world.handSpeed = 50;
  while (world.handSpeed > 0) { console("stop"); run(400); console("clear"); run(400); }
  TEST_ASSERT_FALSE(motion.isHomed());
}

// ---- what isn't a hand move ----------------------------------------------------------------

static void test_settling_and_creep_keep_homing() {
  homedAt(2500);
  console("down");
  TEST_ASSERT_TRUE(until([] { return height() < 1500; }, 5000));
  console("stop");              // at full speed
  world.miscount(-60);          // it runs on for longer than the simulated one does
  run(1500);
  TEST_ASSERT_TRUE(motion.isHomed());
  byHand(height() - 15, 1, 1);  // 15 counts in 15 s: the most seen at rest
  run(60000);
  TEST_ASSERT_TRUE(motion.isHomed());
  TEST_ASSERT_EQUAL(0, times(LOST));
}

// A hand on the platform while it is down pushes it onto its end stop: it is still down
static void test_a_push_on_a_lift_that_is_down_changes_nothing() {
  homedAndDown();
  byHand(-58, 1);
  TEST_ASSERT_TRUE(saysDown());
  byHand(-5, 1);
  TEST_ASSERT_TRUE(saysDown());
  TEST_ASSERT_TRUE(motion.isHomed());
  TEST_ASSERT_EQUAL(0, times(LOST));
}

// ---- a switch that lies as well --------------------------------------------------------------

// Lifted by hand with the lower switch's plug off (a hand in there can do that): never "down"
static void test_lifted_by_hand_with_the_plug_off_is_never_down() {
  homedAndDown();
  world.lowerWire = World::Wire::OFF;
  byHand(1571, handCounted);
  assertNotHomedAnyMore();
  TEST_ASSERT_FALSE(saysDown());
  console("down");
  while (!atRest()) {
    TEST_ASSERT_TRUE(motion.lowerSwitchDoubtful());
    if (!pass()) break;
  }
  run(300);
  assertError("Motor stalled and lower switch stuck pressed");
  TEST_ASSERT_LESS_THAN(0, height());
  TEST_ASSERT_FALSE(saysDown());
}

// Switched on midway with the plug off, it takes the press for "down". Put down by hand by more than there
// is room for under a switch, it no longer does
static void test_put_down_by_hand_under_a_press_that_stays_is_not_down() {
  world.height = 1500;
  world.lowerWire = World::Wire::OFF;
  boot();
  run(1500);
  byHand(600);
  TEST_ASSERT_FALSE(saysDown());
  world.lowerWire = World::Wire::GOOD;
  run(100);
  assertLowers();
  assertWorks();
}

// Put up by hand onto the upper switch, sent down, and the lower one's plug comes off as the lift leaves it.
// Nothing is known of its height but that both read pressed at once, so neither is to be believed: stopped there,
// it is not down, and it comes down as under any switch that stays pressed
static void test_lifted_by_hand_a_wiring_fault_at_the_top_is_not_down() {
  homedAndDown();
  byHand(travel() + 5, handCounted);
  console("down");
  TEST_ASSERT_TRUE(until([] { return height() < travel() + 3; }, 3000));
  world.lowerWire = World::Wire::OFF;
  TEST_ASSERT_TRUE(until([] { return !motion.getUpperLimit(); }, 3000));
  console("stop");
  run(300);
  TEST_ASSERT_GREATER_THAN(travel() - 150, height());
  TEST_ASSERT_FALSE(saysDown());
  console("down");
  TEST_ASSERT_TRUE(rests());
  run(300);
  assertError("Motor stalled and lower switch stuck pressed");
  TEST_ASSERT_TRUE(onLowerSwitch());
  TEST_ASSERT_FALSE(saysDown());
  world.lowerWire = World::Wire::GOOD;
  run(50);
  console("clear");
  assertWorks();
}

// A raise refused since the lower switch stayed pressed: a small push down by hand is no reason to believe
// that switch again
static void test_after_a_refused_raise_a_push_down_does_not_make_it_down() {
  homedAndDown();
  world.lowerWire = World::Wire::OFF;
  console("up");
  TEST_ASSERT_TRUE(rests());
  assertError("Lower switch still pressed");
  run(1500);
  TEST_ASSERT_GREATER_THAN(150, height());
  TEST_ASSERT_FALSE(saysDown());
  byHand(height() - 28, 1);
  TEST_ASSERT_FALSE(saysDown());
  byHand(height() - 28, 1);
  TEST_ASSERT_FALSE(saysDown());
  world.lowerWire = World::Wire::GOOD;
  run(50);
  console("clear");
  assertLowers();
  assertWorks();
}

// ---- the count barely moved: only a switch can give it away ----------------------------------

// Onto the upper switch: pressed there, with a count far below it. One of the two is wrong
static void test_onto_the_upper_switch_uncounted_is_noticed() {
  homedAt(1500);
  byHand(travel() + 5, 0.01);
  TEST_ASSERT_FALSE(motion.isHomed());
  TEST_ASSERT_NOT_EQUAL(std::string::npos, console("hl #HLQ").find("home=upper"));
  assertLowers();
  assertWorks();
}

// Onto the lower switch: it reads pressed far above home, as with a cable holding it, so the homed count
// is kept until the next #HLD. That finds the bottom and drops it; the next raise homes
static void test_onto_the_lower_switch_uncounted_is_noticed_by_the_next_down() {
  homedAt(1500);
  byHand(-10, 0.01);
  TEST_ASSERT_FALSE(saysDown());
  console("down");
  TEST_ASSERT_TRUE(rests());
  run(300);
  TEST_ASSERT_EQUAL(IDLE, state());
  TEST_ASSERT_FALSE(motion.isHomed());
  TEST_ASSERT_FALSE(saysDown());
  assertWorks();
}

// Between the switches nothing gives it away. The next raise meets the upper switch too early, which ends
// the wrong count; the next #HLD misses the lower one where it was, and its second try lands
static void test_uncounted_between_the_switches_shows_at_the_next_switch() {
  homedAndDown();
  byHand(1571, 0.01);
  TEST_ASSERT_TRUE_MESSAGE(motion.isHomed(), "noticed after all? then say so in the docs");
  TEST_ASSERT_FALSE(saysDown());
  world.watch();
  console(next);
  TEST_ASSERT_TRUE(rests());
  run(300);
  TEST_ASSERT_FALSE(saysDown());
  if (strcmp(next, "up") == 0) {
    TEST_ASSERT_EQUAL_MESSAGE(IDLE, state(), motion.getErrorMessage());
    TEST_ASSERT_FALSE(motion.isHomed());
  } else {
    assertError("Lower switch did not trigger");
    console("clear");
  }
  assertLowers();
  assertWorks();
}

// ---- the upper switch where the count doesn't have it --------------------------------------------

// The raise of 18:30:23: the count too low by 839. It ends on the switch, and the wrong count with it
static void test_a_raise_that_meets_its_switch_too_early_drops_the_count() {
  homedAt(1500);
  console(next);
  run(50);
  world.miscount(-839);
  TEST_ASSERT_TRUE(rests());
  run(300);
  TEST_ASSERT_EQUAL_MESSAGE(IDLE, state(), motion.getErrorMessage());
  TEST_ASSERT_TRUE(motion.getUpperLimit());
  TEST_ASSERT_FALSE_MESSAGE(motion.isHomed(), "keeps the wrong count");
  TEST_ASSERT_NOT_EQUAL(std::string::npos, console("hl #HLQ").find("home=upper"));
  TEST_ASSERT_FALSE(saysDown());
  assertLowers();
  assertWorks();
}

// The switch lies instead (its plug comes off): not a reference either. A raise says what is wrong, and
// a down still brings the lift down
static void test_a_loose_upper_wire_on_the_way_up_is_named_by_the_next_raise() {
  homedAt(500);
  console("up");
  TEST_ASSERT_TRUE(until([] { return height() > 1500; }, 9000));
  world.upperWire = World::Wire::OFF;
  TEST_ASSERT_TRUE(rests());
  run(300);
  TEST_ASSERT_FALSE(motion.isHomed());
  int at = height();
  console("up");
  TEST_ASSERT_TRUE(rests());
  assertError("Homing back-off too long - check upper switch wiring");
  TEST_ASSERT_LESS_OR_EQUAL(at, height());
  world.upperWire = World::Wire::GOOD;
  console("clear");
  assertLowers();
  assertWorks();
}

void runByHandTests() {
  for (const char* line : {"up", "down", "home", "goto 1500"}) { next = line; RUN_FRESH(test_lifted_by_hand_the_next_move_finds_its_switches); }
  struct Hand { double from, to, counted, speed; };
  for (Hand h : {Hand{1500, 2400, 0.47, 800}, Hand{1500, 600, 0.47, 800}, Hand{1500, 1420, 0.47, 2}, Hand{1500, 1580, 0.47, 2},
                 Hand{1500, 600, 1, 3000}, Hand{600, 2400, 0.05, 800}, Hand{40, 2900, 1.2, 800}}) {
    handFrom = h.from, handTo = h.to, handCounted = h.counted, handSpeed = h.speed;
    RUN_FRESH(test_any_hand_move_that_counts_is_noticed);
  }
  for (double part : {0.1, 0.47, 1.0}) {
    handCounted = part;
    RUN_FRESH(test_put_down_by_hand_one_down_settles_it);
    RUN_FRESH(test_lifted_and_put_down_by_hand_one_down_settles_it);
    RUN_FRESH(test_lifted_by_hand_with_the_plug_off_is_never_down);
    for (const char* line : {"up", "down"}) { next = line; RUN_FRESH(test_put_up_onto_the_upper_switch_by_hand); }
  }
  RUN_FRESH(test_a_hand_move_in_error_or_stopped_is_noticed);
  RUN_FRESH(test_settling_and_creep_keep_homing);
  RUN_FRESH(test_a_push_on_a_lift_that_is_down_changes_nothing);
  RUN_FRESH(test_put_down_by_hand_under_a_press_that_stays_is_not_down);
  for (double part : {0.2, 0.47, 1.0}) { handCounted = part; RUN_FRESH(test_lifted_by_hand_a_wiring_fault_at_the_top_is_not_down); }
  RUN_FRESH(test_after_a_refused_raise_a_push_down_does_not_make_it_down);
  RUN_FRESH(test_onto_the_upper_switch_uncounted_is_noticed);
  RUN_FRESH(test_onto_the_lower_switch_uncounted_is_noticed_by_the_next_down);
  for (const char* line : {"up", "down"}) { next = line; RUN_FRESH(test_uncounted_between_the_switches_shows_at_the_next_switch); }
  for (const char* line : {"up", "goto 2900"}) { next = line; RUN_FRESH(test_a_raise_that_meets_its_switch_too_early_drops_the_count); }
  RUN_FRESH(test_a_loose_upper_wire_on_the_way_up_is_named_by_the_next_raise);
}
