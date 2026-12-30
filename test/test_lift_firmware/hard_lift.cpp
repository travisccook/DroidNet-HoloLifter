// What an independent review of 1.1.2 found, on lifts that are stiffer, springier and deeper under their
// switch than the simulation's first guess (harness.h, LIFTS).
#include "harness.h"

static Lift lift = LIFTS[0];
static bool rests(uint32_t ms = 45000) { return until(atRest, ms); }

static void assertLanded() {
  run(300);
  TEST_ASSERT_EQUAL_MESSAGE(IDLE, state(), motion.getErrorMessage());
  TEST_ASSERT_TRUE(stillAndOff());
  TEST_ASSERT_TRUE_MESSAGE(onLowerSwitch(), lift.name);
  TEST_ASSERT_TRUE_MESSAGE(saysDown(), lift.name);
}

static void assertWorks() {
  console("up");
  TEST_ASSERT_TRUE(rests());
  run(300);
  TEST_ASSERT_EQUAL_MESSAGE(IDLE, state(), motion.getErrorMessage());
  TEST_ASSERT_TRUE(motion.isHomed());
  // A switch that flickers on the end stop may have zeroed the count there
  TEST_ASSERT_GREATER_THAN(travel() - 120 - (int)lift.endBelow, height());
  TEST_ASSERT_INT_WITHIN(45 + (int)lift.endBelow, height(), motion.getPosition());
  TEST_ASSERT_FALSE(saysDown());
  console("down");
  TEST_ASSERT_TRUE(rests());
  assertLanded();
}

// ---- 1. a zero over a switch that a cable holds near the bottom --------------------------------

// Pressed between `heldFrom` and `heldTo`, near enough to the bottom for homing to measure a whole travel.
// It took the cable for the bottom, and every #HLD after it ended there, "down", 227 up
static double heldFrom = 0, heldTo = 0;
static void test_homing_finds_the_bottom_under_a_held_switch() {
  useLift(lift);
  world.heldFrom = heldFrom;
  world.heldTo = heldTo;
  boot();
  homeLift();
  console("down");
  TEST_ASSERT_TRUE(rests());
  assertLanded();
  TEST_ASSERT_INT_WITHIN(45, height(), motion.getPosition());
}

// Homed well before: the cable comes later, and homing knows its travel
static void test_a_later_homing_is_not_shortened_by_a_held_switch() {
  useLift(lift);
  boot();
  homeLift();
  world.heldFrom = heldFrom;
  world.heldTo = heldTo;
  homeLift();
  TEST_ASSERT_INT_WITHIN(45, height(), motion.getPosition());
  console("down");
  TEST_ASSERT_TRUE(rests());
  assertLanded();
}

// A push onto the end stop is for a homing that has nothing to compare with
static void test_only_the_first_homing_feels_for_the_bottom() {
  useLift(lift);
  boot();
  homeLift();
  world.pushedDownMs = 0;
  for (int i = 0; i < 3; i++) homeLift();
  console("down");
  TEST_ASSERT_TRUE(rests());
  assertLanded();
  TEST_ASSERT_EQUAL(0, (int)world.pushedDownMs);
}

// What it has proven it keeps over a power cut: the first homing of the next evening doesn't push either
static void test_a_proven_travel_is_kept() {
  useLift(lift);
  world.commitMs = 400;   // the longest that a flash sector may take
  boot();
  homeLift();
  TEST_ASSERT_INT_WITHIN(45, travel(), keptTravel());
  for (int i = 0; i < 3; i++) homeLift();
  TEST_ASSERT_EQUAL(1, world.commits);   // the flash wears out
}

static void test_a_known_travel_needs_no_push() {
  useLift(lift);
  knownTravel(travel() + 20);
  boot();
  homeLift();
  TEST_ASSERT_EQUAL(0, (int)world.pushedDownMs);
  TEST_ASSERT_EQUAL(travel() + 20, keptTravel());   // nothing new, nothing written
}

// Something else in that place of the flash is no travel, and one that is too long costs a word
static void test_a_wrong_kept_travel_does_no_harm() {
  useLift(lift);
  if (heldTo > 0) knownTravel((int)heldTo);
  else memset(world.eeprom, 0xFF, sizeof(world.eeprom));
  boot();
  if (heldTo > 3000) {   // refused until somebody says that the lift is another
    for (int i = 0; i < 2; i++) {
      console("home");
      TEST_ASSERT_TRUE(rests());
      assertError("Homing travel ");
      console("clear");
    }
    console("resettravel");
  }
  homeLift();
  if (heldTo != 2705) TEST_ASSERT_GREATER_THAN_MESSAGE(0, (int)world.pushedDownMs, "took it for a travel");
  TEST_ASSERT_INT_WITHIN(45, travel(), keptTravel());
  console("down");
  TEST_ASSERT_TRUE(rests());
  assertLanded();
}

// The plug comes off just above the bottom while homing lowers the lift, near enough to look like the
// bottom's own press. The switch doesn't open again on the way up, so the lift is not homed on it
static void test_homing_is_not_done_before_the_switch_has_opened() {
  useLift(lift);
  boot();
  world.eachMs.push_back([] { if (drive() < 0 && world.height < heldTo) world.lowerWire = World::Wire::OFF; });
  console("home");
  TEST_ASSERT_TRUE(rests());
  run(300);
  TEST_ASSERT_EQUAL(ERROR, state());
  TEST_ASSERT_FALSE(motion.isHomed());
  TEST_ASSERT_FALSE(saysDown());
  TEST_ASSERT_LESS_THAN(400, height());
  console("clear");
  console("down");
  TEST_ASSERT_TRUE(rests());
  TEST_ASSERT_TRUE(onLowerSwitch());
}

// Stopped on that way up, too: neither homed nor down
static void test_homing_stopped_before_the_switch_has_opened_is_nothing() {
  useLift(lift);
  world.endBelow = 60;
  boot();
  world.eachMs.push_back([] { if (drive() < 0 && world.height < 85) world.lowerWire = World::Wire::OFF; });
  console("home");
  TEST_ASSERT_TRUE(until([] { return motion.isHomed() && height() > 110; }, 30000));
  console("stop");
  run(300);
  TEST_ASSERT_EQUAL(STOPPED, state());
  TEST_ASSERT_FALSE(motion.isHomed());
  TEST_ASSERT_FALSE(saysDown());
}

// A switch that lets go a little later than the lift stands after homing is no fault: up to where it does.
// It stops at 40 by its count and may roll on by itself, so it needs its motor to get there
static void test_homing_waits_for_a_switch_that_lets_go_late() {
  useLift(lift);
  boot();
  // More than 200 counts above the end stop, it is a rise with a switch that is stuck
  static double late;
  late = min(110.0, 170 - lift.endBelow);
  static bool up;
  up = false;
  world.eachMs.push_back([] {
    if (drive() != 0) up = drive() > 0;
    world.lowerWire = up && world.height < late ? World::Wire::OFF : World::Wire::GOOD;
  });
  homeLift();
  TEST_ASSERT_FALSE(motion.getLowerLimit());
  TEST_ASSERT_LESS_THAN(150, height());
}

// A count that is too low by just as much as something holds the switch: both say "down". Nothing here can
// tell, but whoever sends #HLX and #HLD once more gets the lift down
static void test_a_clear_and_a_down_check_a_landing_again() {
  useLift(lift);
  boot();
  homeLift();
  console("goto 1500");
  TEST_ASSERT_TRUE(rests());
  world.miscount(-200);
  world.heldFrom = 100;
  world.heldTo = 215;
  console("down");
  TEST_ASSERT_TRUE(rests());
  run(300);
  TEST_ASSERT_GREATER_THAN(100, height());
  // The first finds that the count is wrong too, and may end in ERROR; it doesn't call itself down any more
  for (int i = 0; i < 2 && !onLowerSwitch(); i++) {
    console("clear");
    console("down");
    TEST_ASSERT_TRUE(rests());
    run(300);
    TEST_ASSERT_FALSE(saysDown() && !onLowerSwitch());
  }
  TEST_ASSERT_TRUE_MESSAGE(onLowerSwitch(), motion.getErrorMessage());
  world.heldFrom = world.heldTo = 0;
  console("clear");
  assertWorks();
}

// ---- 2. "it doesn't move" at a speed that doesn't move this lift ----------------------------------

static void test_a_stiff_lift_that_slows_down_is_not_on_the_bottom() {
  useLift(lift);
  world.height = 900;
  knownTravel(travel());   // homed on an earlier evening
  boot();
  world.eachMs.push_back([] { if (world.height < heldTo) world.lowerWire = World::Wire::OFF; });
  console("down");
  TEST_ASSERT_TRUE(rests());
  run(300);
  TEST_ASSERT_LESS_THAN_MESSAGE(0, height(), lift.name);
  TEST_ASSERT_FALSE(saysDown());
}

// Nor is it on its target's bottom: a goto down that slows for a press in doubt goes on to its target
static void test_a_goto_under_a_pressed_switch_reaches_its_target() {
  useLift(lift);
  boot();
  homeLift();
  console("up");
  TEST_ASSERT_TRUE(rests());
  console("goto 300");
  TEST_ASSERT_TRUE(until([] { return height() < 700; }, 5000));
  world.lowerWire = World::Wire::OFF;
  TEST_ASSERT_TRUE(rests());
  run(300);
  TEST_ASSERT_EQUAL_MESSAGE(IDLE, state(), motion.getErrorMessage());
  TEST_ASSERT_INT_WITHIN_MESSAGE(45, 300, height(), lift.name);
  TEST_ASSERT_FALSE(saysDown());
}

// ---- 3. "down" for one pass of loop() ----------------------------------------------------------

// Asked on every pass over the mesh, which is served before the motion code sees what the switches do
// (the console comes after it). A show closes a panel on one single 1
static Wcb* asker = nullptr;
static void neverDownWhile(const std::function<bool()>& going) {
  size_t answers = 0;
  while (going()) {
    bool up = height() > 45;
    asker->node.send(LIFT_ID, "#HLQDd");
    asker->heard.clear();
    if (!pass()) return;
    for (const std::string& line : asker->heard) {
      if (line.find(";V,d,") == std::string::npos) continue;
      answers++;
      TEST_ASSERT_FALSE_MESSAGE(up && line.find(";V,d,1") != std::string::npos, "says down, for a moment");
    }
  }
  TEST_ASSERT_GREATER_THAN(20, (int)answers);
}

static int offset = 0;   // ms: which pass the question falls into
static void bootWithAsker() {
  configureMesh();
  boot();
  asker = new Wcb(2);
  run(200 + offset);
}

static void test_never_down_not_even_for_one_pass() {
  useLift(lift);
  world.height = 900;
  bootWithAsker();
  world.eachMs.push_back([] { if (world.height < heldTo) world.lowerWire = World::Wire::OFF; });
  console("down");
  neverDownWhile([] { return !atRest(); });
}

static void test_never_down_at_rest_not_even_for_one_pass() {
  useLift(lift);
  bootWithAsker();
  homeLift();
  console("down");
  TEST_ASSERT_TRUE(rests());
  run(1500);
  byHand(1500);
  world.lowerWire = World::Wire::OFF;
  static uint32_t from;
  from = world.ms;
  neverDownWhile([] { return world.ms - from < 600; });
}

// The driver's failsafe ends the move in the very pass that sees the switch close: nobody has judged it
static void test_never_down_when_the_move_ends_as_the_switch_closes() {
  useLift(lift);
  world.height = 1500;
  boot();
  console("down");
  TEST_ASSERT_TRUE(until([] { return height() < 900; }, 5000));
  world.lowerWire = World::Wire::OFF;
  TEST_ASSERT_TRUE(until([] { return digitalRead(27) == HIGH && motion.getLowerLimit() == false && --offset < 0; }, 200));
  world.freezeAt = World::At::ENCODER;
  world.freezeMs = 600;
  TEST_ASSERT_TRUE(rests(3000));
  run(100);
  TEST_ASSERT_GREATER_THAN(200, height());
  TEST_ASSERT_FALSE(saysDown());
}

// The other way round: stopped just as it reaches its switch, it rolls onto it, and that is down
static void test_stopped_as_it_lands_it_is_down() {
  useLift(lift);
  boot();
  homeLift();
  console("up");
  TEST_ASSERT_TRUE(rests());
  console("down");
  TEST_ASSERT_TRUE(until([] { return digitalRead(27) == HIGH; }, 9000));
  TEST_ASSERT_FALSE(motion.getLowerLimit());
  console("stop");
  run(300);
  TEST_ASSERT_EQUAL(STOPPED, state());
  TEST_ASSERT_TRUE(saysDown());
}

// ---- 4. both switches read pressed -----------------------------------------------------------------

static void assertComesDownBetweenTwoPressedSwitches() {
  TEST_ASSERT_FALSE(saysDown());
  console("clear");
  console("down");
  while (!atRest()) {
    TEST_ASSERT_LESS_OR_EQUAL(0, drive());
    TEST_ASSERT_GREATER_OR_EQUAL(-MOTOR_HOMING_DOWN_SPEED / 2 - 1, drive());
    TEST_ASSERT_TRUE(!motion.getLowerLimit() || motion.lowerSwitchDoubtful());
    if (!pass()) return;
  }
  run(300);
  assertError(motion.getUpperLimit() ? "Both limit switches triggered" : "");
  if (!motion.getUpperLimit()) TEST_ASSERT_NOT_NULL(strstr(motion.getErrorMessage(), "lower switch stuck pressed") ?:
                                                    strstr(motion.getErrorMessage(), "Lower switch stuck pressed"));
  TEST_ASSERT_LESS_THAN_MESSAGE(45, height(), motion.getErrorMessage());
  TEST_ASSERT_FALSE(saysDown());
  // Only down is allowed so
  for (const char* line : {"up", "home", "goto 1500"}) {
    console("clear");
    int at = height();
    console(line);
    TEST_ASSERT_TRUE(rests());
    TEST_ASSERT_LESS_THAN_MESSAGE(at + LOWER_SWITCH_RISE_COUNTS + 60, height(), line);
  }
  world.lowerWire = world.upperWire = World::Wire::GOOD;
  run(100);
  console("clear");
  assertWorks();
}

// Up on its upper switch, and the lower one's plug comes off
static void test_a_lift_at_the_top_with_its_lower_wire_off_comes_down() {
  useLift(lift);
  boot();
  homeLift();
  byHand(travel() + 5, 0.9);
  world.lowerWire = World::Wire::OFF;
  run(100);
  assertComesDownBetweenTwoPressedSwitches();
}

// Their common ground off, anywhere, homed or not
static double from = 0;
static void test_both_switches_pressed_a_down_comes_down() {
  useLift(lift);
  if (from < 0) {
    world.height = -from;
    knownTravel(travel());   // homed on an earlier evening
  }
  if (from > 0) {
    boot();
    homeLift();
    console("goto " + std::to_string((int)from));
    TEST_ASSERT_TRUE(rests());
  }
  world.lowerWire = world.upperWire = World::Wire::OFF;
  if (from < 0) boot();
  run(100);
  assertComesDownBetweenTwoPressedSwitches();
}

// The upper switch's wire off, and the lower one right: down as fast as ever, onto its switch, and it says
// that the wiring is wrong. With both pressed nothing is certain, so it doesn't call itself down
static void test_a_down_with_the_upper_wire_off_lands() {
  useLift(lift);
  boot();
  homeLift();
  if (from < 0) {
    console("up");   // stays homed
  } else {
    console("goto 1500");
  }
  TEST_ASSERT_TRUE(rests());
  world.upperWire = World::Wire::OFF;
  run(300);
  console("down");
  TEST_ASSERT_TRUE(rests());
  run(300);
  assertError("Both limit switches triggered");
  TEST_ASSERT_TRUE(onLowerSwitch());
  TEST_ASSERT_FALSE(saysDown());
  world.upperWire = World::Wire::GOOD;
  run(100);
  console("clear");
  assertWorks();
}

// Homing gave up backing off from an upper switch that never let go. Down once, the wire mended and the lift
// at the top again, the next back-off starts from there, not from a height in the old count
static void test_a_landing_forgets_an_unfinished_back_off() {
  useLift(lift);
  world.height = 2900;
  world.upperWire = World::Wire::OFF;
  boot();
  console("home");
  TEST_ASSERT_TRUE(rests());
  assertError("Homing back-off too long");
  console("clear");
  console("down");
  TEST_ASSERT_TRUE(rests());
  run(300);
  TEST_ASSERT_TRUE(onLowerSwitch());
  byHand(travel() + 3, 1.0);
  world.upperWire = World::Wire::GOOD;
  run(1500);
  console("clear");
  homeLift();
}

// ---- 5. pushing on the end stop again and again --------------------------------------------------

static const char* how = "";
static bool homedFirst = false;
static void test_repeated_downs_do_not_keep_pushing() {
  useLift(lift);
  boot();
  if (homedFirst) homeLift();
  console("down");
  TEST_ASSERT_TRUE(rests());
  run(300);
  static uint32_t seed = 7;
  if (strcmp(how, "flicker") == 0) {
    world.eachMs.push_back([] {
      if (world.ms % 70 == 0) {
        seed = seed * 1103515245u + 12345u;
        world.lowerWire = (seed >> 16) & 1 ? World::Wire::GROUNDED : World::Wire::GOOD;
      }
    });
  }
  world.pushedDownMs = 0;
  for (uint32_t since = world.ms; world.ms - since < 20000;) {
    if (strcmp(how, "clear and down") == 0) {
      console("clear");
      console("down");
      run(580);
    } else if (strcmp(how, "down and stop") == 0) {
      console("clear");
      console("down");
      run(390);
      console("stop");
      run(200);
    } else {
      if (state() == ERROR) console("clear");
      console("down");
      run(490);
    }
  }
  char what[120];
  snprintf(what, sizeof(what), "%s, %s: pushed %d ms of 20 s", lift.name, how, (int)world.pushedDownMs);
  TEST_ASSERT_LESS_THAN_MESSAGE(3000, (int)world.pushedDownMs, what);
  // Left alone, one more down still tells the truth
  world.eachMs.clear();
  world.lowerWire = World::Wire::GOOD;
  run(PUSH_REST_MS + 1000);
  console("clear");
  console("down");
  TEST_ASSERT_TRUE(rests());
  assertLanded();
  assertWorks();
}

// Jammed half way, and somebody presses Clear and Lower again and again. Once it has been pushed enough,
// the answer is the same ERROR without the push, never a quiet IDLE, and after a while it tries again
static void test_repeated_downs_on_a_jam_stay_an_error() {
  useLift(lift);
  boot();
  homeLift();
  console("goto 1500");
  TEST_ASSERT_TRUE(rests());
  console("down");
  TEST_ASSERT_TRUE(until([] { return height() < 900; }, 5000));
  if (homedFirst) {
    world.lowerWire = World::Wire::OFF;
    TEST_ASSERT_TRUE(until([] { return height() < 600; }, 5000));
  }
  world.jammed = true;
  TEST_ASSERT_TRUE(rests());
  world.pushedDownMs = 0;
  for (int i = 0; i < 12; i++) {
    TEST_ASSERT_EQUAL(ERROR, state());
    TEST_ASSERT_NOT_NULL(strstr(motion.getErrorMessage(), "otor stalled"));
    TEST_ASSERT_FALSE(saysDown());
    console("clear");
    console("down");
    TEST_ASSERT_TRUE(rests(800));
  }
  TEST_ASSERT_LESS_THAN(1300, (int)world.pushedDownMs);
  world.jammed = false;
  run(PUSH_REST_MS);
  console("clear");
  console("down");
  TEST_ASSERT_TRUE(rests());
  TEST_ASSERT_LESS_THAN(45, height());
}

// One push never uses up the limit: put up by hand right after it, with nothing counted, the next #HLD goes
static void test_after_one_push_a_down_still_goes() {
  useLift(lift);
  if (heldTo > 0) world.endBelow = heldTo;  // a short way under the switch makes the longest push
  boot();
  homeLift();
  console("goto 1700");
  TEST_ASSERT_TRUE(rests());
  run(1500);
  byHand(-10, 0);        // on its switch, and the count says 1700
  console("goto 1500");
  TEST_ASSERT_TRUE(rests());
  TEST_ASSERT_GREATER_THAN(0, (int)world.pushedDownMs);
  run(500);
  byHand(700, 0);
  console("down");
  TEST_ASSERT_TRUE(rests());
  run(300);
  TEST_ASSERT_TRUE_MESSAGE(onLowerSwitch(), motion.getErrorMessage());
}

// Nor does #HLX #HLD in turn: for PUSH_REST_MS the bottom stays found
static void test_a_felt_landing_holds_over_a_clear() {
  useLift(lift);
  world.height = -20;
  boot();
  console("down");
  TEST_ASSERT_TRUE(rests());
  run(300);
  world.pushedDownMs = 0;
  for (int i = 0; i < 12; i++) {
    console("clear");
    TEST_ASSERT_TRUE(saysDown());
    console("down");
    run(580);
    TEST_ASSERT_TRUE(saysDown());
  }
  TEST_ASSERT_EQUAL(0, (int)world.pushedDownMs);
}

// After a landing found by feel, the show's repeated #HLD doesn't push at all, and the answer stays 1
static void test_a_felt_landing_holds() {
  useLift(lift);
  world.height = -20;
  boot();
  console("down");
  TEST_ASSERT_TRUE(rests());
  run(300);
  world.pushedDownMs = 0;
  for (int i = 0; i < 40; i++) {
    TEST_ASSERT_TRUE(saysDown());
    console("down");
    run(490);
  }
  TEST_ASSERT_EQUAL(0, (int)world.pushedDownMs);
}

void runHardLiftTests() {
  for (const Lift& l : LIFTS) {
    lift = l;
    struct Held { double from, to; };
    for (Held h : {Held{100, 250}, Held{30, 120}, Held{150, 240}}) {
      heldFrom = h.from, heldTo = h.to;
      RUN_FRESH(test_homing_finds_the_bottom_under_a_held_switch);
      RUN_FRESH(test_a_later_homing_is_not_shortened_by_a_held_switch);
    }
    RUN_FRESH(test_only_the_first_homing_feels_for_the_bottom);
    RUN_FRESH(test_a_proven_travel_is_kept);
    RUN_FRESH(test_a_known_travel_needs_no_push);
    for (double wrong : {0.0, 1200.0, 2705.0, 3400.0, 2000000000.0}) { heldTo = wrong; RUN_FRESH(test_a_wrong_kept_travel_does_no_harm); }
    for (double at : {20.0, 60.0, 90.0, 200.0}) { heldTo = at; RUN_FRESH(test_homing_is_not_done_before_the_switch_has_opened); }
    RUN_FRESH(test_a_clear_and_a_down_check_a_landing_again);
    for (double at : {357.0, 700.0}) {
      heldTo = at;
      RUN_FRESH(test_a_stiff_lift_that_slows_down_is_not_on_the_bottom);
      for (int o = 0; o < 10; o += 3) { offset = o; RUN_FRESH(test_never_down_not_even_for_one_pass); }
    }
    for (int o = 0; o < 10; o += 3) { offset = o; RUN_FRESH(test_never_down_at_rest_not_even_for_one_pass); }
    for (int o = 0; o < 3; o++) { offset = o; RUN_FRESH(test_never_down_when_the_move_ends_as_the_switch_closes); }
    RUN_FRESH(test_a_lift_at_the_top_with_its_lower_wire_off_comes_down);
    for (double f : {1500.0, 2900.0, -1500.0, -2960.0}) { from = f; RUN_FRESH(test_both_switches_pressed_a_down_comes_down); }
    for (const char* h : {"clear and down", "down and stop", "flicker", "down"}) {
      for (bool first : {false, true}) { how = h; homedFirst = first; RUN_FRESH(test_repeated_downs_do_not_keep_pushing); }
    }
    RUN_FRESH(test_a_felt_landing_holds);
    RUN_FRESH(test_a_felt_landing_holds_over_a_clear);
    for (double deep : {0, 30, 46}) { heldTo = deep; RUN_FRESH(test_after_one_push_a_down_still_goes); }
    for (bool off : {false, true}) { homedFirst = off; RUN_FRESH(test_repeated_downs_on_a_jam_stay_an_error); }
    RUN_FRESH(test_homing_waits_for_a_switch_that_lets_go_late);
    RUN_FRESH(test_homing_stopped_before_the_switch_has_opened_is_nothing);
    RUN_FRESH(test_a_goto_under_a_pressed_switch_reaches_its_target);
    RUN_FRESH(test_stopped_as_it_lands_it_is_down);
    RUN_FRESH(test_a_landing_forgets_an_unfinished_back_off);
    for (double f : {-1.0, 1.0}) { from = f; RUN_FRESH(test_a_down_with_the_upper_wire_off_lands); }
  }
}
