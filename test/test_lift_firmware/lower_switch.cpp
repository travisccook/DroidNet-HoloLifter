// The lower switch reads pressed where the count says that the lift is not down (1.1.2). Either can be
// wrong: on 2026-12-29 a lift stood on its switch with a count 146 too high, and a switch whose plug or
// wire is off reads pressed at any height. So #HLD goes on down slowly until something settles it: the
// lift stops moving (it stands on the bottom), or the switch opens again, or the lift gets so much
// further down that the switch must be wrong.
#include "harness.h"

static bool rests(uint32_t ms = 30000) { return until(atRest, ms); }

// Homed, then raised to `at` by a goto.
static void homedAt(int at) {
  boot();
  homeLift();
  console("goto " + std::to_string(at));
  TEST_ASSERT_TRUE(rests());
  run(300);
}

static void lowerUntilBelow(int h) {
  console("down");
  TEST_ASSERT_TRUE(until([=] { return height() < h; }, 15000));
}

// Never harder than homing's own way down: the motor gets no more than this under a switch in doubt.
static int slowDown() { return MOTOR_HOMING_DOWN_SPEED / 2; }

// Runs until it rests, and checks on every pass that it lowers slowly and does not call itself down
static void restsSlowlyWithoutSayingDown() {
  run(60);   // the switch's debounce, and the slowing down
  while (!atRest()) {
    TEST_ASSERT_GREATER_OR_EQUAL(-slowDown() - 1, drive());
    TEST_ASSERT_LESS_OR_EQUAL(0, drive());
    TEST_ASSERT_TRUE_MESSAGE(motion.lowerSwitchDoubtful() || !motion.getLowerLimit(), "calls itself down on its way");
    if (!pass()) return;
  }
}

static void assertLanded() {
  run(300);
  TEST_ASSERT_EQUAL_MESSAGE(IDLE, state(), motion.getErrorMessage());
  TEST_ASSERT_TRUE(stillAndOff());
  TEST_ASSERT_TRUE(onLowerSwitch());
  TEST_ASSERT_TRUE(saysDown());
}

// The next raise and the next #HLD work as if nothing had happened, and the count is right again
static void assertWorksAsAlways() {
  console("up");
  TEST_ASSERT_TRUE(rests(45000));
  run(300);
  TEST_ASSERT_EQUAL_MESSAGE(IDLE, state(), motion.getErrorMessage());
  TEST_ASSERT_TRUE(motion.isHomed());
  TEST_ASSERT_GREATER_THAN(travel() - 120, height());
  TEST_ASSERT_INT_WITHIN(70, height(), motion.getPosition());
  TEST_ASSERT_FALSE(saysDown());
  console("down");
  TEST_ASSERT_TRUE(rests());
  assertLanded();
}

// ---- the count is wrong, the switch is right --------------------------------------

static int miscount = 0;

// 17:44 on 2026-12-29: homed, the count 146 too high, sent down. It stands on its switch: one #HLD is
// enough, and the count is right again.
static void test_a_count_a_little_too_high_is_set_right_by_the_landing() {
  homedAt(555);
  world.miscount(miscount);
  console("down");
  TEST_ASSERT_TRUE(rests());
  assertLanded();
  TEST_ASSERT_TRUE(motion.isHomed());
  TEST_ASSERT_INT_WITHIN_MESSAGE(35, height(), motion.getPosition(), "the count is still wrong");
  assertWorksAsAlways();
}

// 17:36: the count too high by more than any landing may put right by itself, since a lift jammed
// under a switch that lies would look the same. It doesn't call itself down, and it says what to do;
// any raise homes it first.
static const char* wayOut = "";
static void test_a_count_far_too_high_is_put_right_by_homing() {
  homedAt(555);
  world.miscount(357);
  console("down");
  TEST_ASSERT_TRUE(rests());
  run(300);
  TEST_ASSERT_EQUAL_MESSAGE(IDLE, state(), motion.getErrorMessage());
  TEST_ASSERT_TRUE(onLowerSwitch());
  TEST_ASSERT_FALSE(saysDown());
  TEST_ASSERT_FALSE_MESSAGE(motion.isHomed(), "a count known to be wrong still passes for homed");
  TEST_ASSERT_TRUE(printed("home it"));
  // DroidNet's show repeats its #HLD: the lift doesn't push against the bottom again and again
  world.watch();
  for (int i = 0; i < 20; i++) {
    console("down");
    run(500);
    TEST_ASSERT_TRUE(stillAndOff());
    TEST_ASSERT_FALSE(saysDown());
  }
  TEST_ASSERT_INT_WITHIN(1, lowest(), highest());
  console(wayOut);
  TEST_ASSERT_TRUE(rests(45000));
  TEST_ASSERT_EQUAL_MESSAGE(IDLE, state(), motion.getErrorMessage());
  TEST_ASSERT_TRUE(motion.isHomed());
  console("down");
  TEST_ASSERT_TRUE(rests());
  assertLanded();
  assertWorksAsAlways();
}

// Already stranded so (by an older version's rule, or a STOP on the way): the next #HLD settles it
static void test_a_lift_resting_on_its_switch_with_a_wrong_count_is_set_right_by_a_down() {
  homedAt(555);
  console("down");
  TEST_ASSERT_TRUE(rests());
  run(300);
  world.miscount(120);
  console("down");
  TEST_ASSERT_TRUE(rests());
  assertLanded();
  // The switch point itself was not met on this move, so the count is right to within the lift's
  // way past its switch
  TEST_ASSERT_INT_WITHIN(60, height(), motion.getPosition());
  assertWorksAsAlways();
}

// ---- the switch is wrong, the count is right ----------------------------------------

static int heldAt = 0;

// Something presses the switch on the way down, and lets go further down: it lands as always
static void test_a_switch_held_for_a_stretch_does_not_end_a_down() {
  homedAt(1500);
  world.heldFrom = heldAt - 120;
  world.heldTo = heldAt;
  console("down");
  TEST_ASSERT_TRUE(until([] { return motion.getLowerLimit(); }, 15000));
  restsSlowlyWithoutSayingDown();
  assertLanded();
  TEST_ASSERT_INT_WITHIN(25, height(), motion.getPosition());
  world.heldFrom = world.heldTo = 0;
  assertWorksAsAlways();
}

static void test_a_switch_that_flickers_does_not_end_a_down() {
  homedAt(1500);
  lowerUntilBelow(heldAt);
  world.lowerWire = World::Wire::OFF;
  run(60);
  world.lowerWire = World::Wire::GOOD;
  TEST_ASSERT_TRUE(rests());
  assertLanded();
  assertWorksAsAlways();
}

// Not homed, there is no count to stop at: it goes down until it can't go on
static void assertAsFarDownAsItGoes() {
  run(300);
  assertError("Motor stalled and lower switch stuck pressed - check its plug");
  TEST_ASSERT_LESS_THAN(-50, height());
  TEST_ASSERT_FALSE(saysDown());
}

// Its plug comes off for good on the way down: the homed lift comes down by its count, and never as
// far as its end stop. It says what is wrong, and doesn't call itself down: only a count says so.
static void assertDownByItsCount() {
  run(300);
  assertError("Lower switch stuck pressed - check its plug");
  TEST_ASSERT_TRUE(motion.isHomed());
  TEST_ASSERT_INT_WITHIN(40, 0, height());
  TEST_ASSERT_GREATER_THAN(-50, lowest());
  TEST_ASSERT_FALSE(saysDown());
}

static void test_a_switch_that_stays_pressed_does_not_end_a_down() {
  homedAt(1500);
  lowerUntilBelow(heldAt);
  world.lowerWire = World::Wire::OFF;
  world.watch();
  restsSlowlyWithoutSayingDown();
  assertDownByItsCount();
  TEST_ASSERT_TRUE(printed("stays pressed"));
  // It doesn't rise far with a switch that can't end the way back down, and one down brings it back
  console("clear");
  console("up");
  TEST_ASSERT_TRUE(rests());
  assertError("Lower switch still pressed - check its plug then lower");
  TEST_ASSERT_LESS_THAN(LOWER_SWITCH_RISE_COUNTS + 60, height());
  TEST_ASSERT_FALSE(saysDown());
  console("clear");
  console("down");
  restsSlowlyWithoutSayingDown();
  assertAsFarDownAsItGoes();
  // Mended there: a clear, and it works as always
  world.lowerWire = World::Wire::GOOD;
  run(100);
  console("clear");
  assertWorksAsAlways();
}

// The switch starts to read pressed while the lift stands raised, for good
static void test_a_raised_lift_whose_switch_reads_pressed_comes_down() {
  homedAt(555);
  world.lowerWire = World::Wire::OFF;
  world.watch();
  run(300);
  TEST_ASSERT_FALSE(saysDown());
  console("down");
  restsSlowlyWithoutSayingDown();
  assertDownByItsCount();
}

// Its count is too low, so it stops too early. Cleared and sent down once more it goes by the end stop,
// not by the count.
static void test_a_zero_that_was_too_high_does_not_strand_it() {
  homedAt(1500);
  world.miscount(-190);
  lowerUntilBelow(700);
  world.lowerWire = World::Wire::OFF;
  TEST_ASSERT_TRUE(rests());
  assertError("Lower switch stuck pressed - check its plug");
  TEST_ASSERT_FALSE(saysDown());
  console("clear");
  console("down");
  restsSlowlyWithoutSayingDown();
  assertAsFarDownAsItGoes();
}

// The count jumps while the lift stands on its switch: no rise, so the next raise isn't refused
static void test_a_count_that_jumps_at_rest_does_not_refuse_the_next_raise() {
  homedAt(555);
  console("down");
  TEST_ASSERT_TRUE(rests());
  run(300);
  world.miscount(357);
  run(300);
  console(wayOut);
  TEST_ASSERT_TRUE(rests(45000));
  TEST_ASSERT_EQUAL_MESSAGE(IDLE, state(), motion.getErrorMessage());
  TEST_ASSERT_TRUE(motion.isHomed());
  TEST_ASSERT_GREATER_THAN(strcmp(wayOut, "home") == 0 ? 0 : 1000, height());
  TEST_ASSERT_FALSE(saysDown());
}

// A height below the lift is reached past a switch that reads pressed, too
static void test_a_goto_down_goes_on_past_a_switch_in_doubt() {
  homedAt(2500);
  world.heldFrom = 1000;
  world.heldTo = 1200;
  console("goto 600");
  TEST_ASSERT_TRUE(rests());
  run(300);
  TEST_ASSERT_EQUAL(IDLE, state());
  TEST_ASSERT_INT_WITHIN(20, 600, motion.getPosition());
  TEST_ASSERT_INT_WITHIN(20, 600, height());
  // Pressed for good, and its target reached under it
  console("goto 2500");
  TEST_ASSERT_TRUE(rests());
  console("goto 600");
  TEST_ASSERT_TRUE(until([] { return height() < 1600; }, 9000));
  world.lowerWire = World::Wire::OFF;
  TEST_ASSERT_TRUE(rests());
  run(300);
  TEST_ASSERT_EQUAL(IDLE, state());
  TEST_ASSERT_INT_WITHIN(20, 600, height());
  TEST_ASSERT_FALSE(saysDown());
}

// ... or just as a raise begins. The raise stops as one with the plug off would; a down that feels the
// bottom shows that it was no rise, and the next raise runs.
static void test_a_count_that_jumps_as_a_raise_begins_does_not_refuse_the_next_ones() {
  homedAt(555);
  console("down");
  TEST_ASSERT_TRUE(rests());
  run(300);
  console(wayOut);
  world.miscount(LOWER_SWITCH_RISE_COUNTS);
  TEST_ASSERT_TRUE(rests());
  assertError("Lower switch still pressed - check its plug then lower");
  TEST_ASSERT_LESS_THAN(40, height());
  console("clear");
  console("down");
  TEST_ASSERT_TRUE(rests());
  TEST_ASSERT_EQUAL_MESSAGE(IDLE, state(), motion.getErrorMessage());
  assertWorksAsAlways();
}

// ---- both, or a jam: it says so, and one Clear leads out ----------------------------------

// Jammed where the switch lies as well: this looks like the bottom, and only the count says no
static void test_a_jam_under_a_switch_that_lies_is_not_called_down() {
  homedAt(1500);
  lowerUntilBelow(heldAt);
  world.lowerWire = World::Wire::OFF;
  world.jammed = true;
  TEST_ASSERT_TRUE(rests(2000));
  run(300);
  TEST_ASSERT_TRUE(stillAndOff());
  TEST_ASSERT_FALSE(saysDown());
  for (const char* line : {"down", "clear", "down", "stop", "down"}) {
    console(line);
    run(1500);
    TEST_ASSERT_TRUE(stillAndOff());
    TEST_ASSERT_FALSE_MESSAGE(saysDown(), line);
  }
  // Free again, and the wire back on
  world.jammed = false;
  world.lowerWire = World::Wire::GOOD;
  run(PUSH_REST_MS);   // it has been pushed enough for now
  console("clear");
  console("down");
  TEST_ASSERT_TRUE(rests());
  assertLanded();
}

// ... also where the count alone would let it pass: the switch closed further up than any landing, and
// the lift slid on a little before it jammed
static void test_a_jam_a_little_below_the_press_is_not_called_down() {
  homedAt(1500);
  lowerUntilBelow(250);
  world.lowerWire = World::Wire::OFF;
  TEST_ASSERT_TRUE(until([] { return height() < 145; }, 2000));
  world.jammed = true;
  TEST_ASSERT_TRUE(rests(2000));
  run(300);
  TEST_ASSERT_EQUAL(IDLE, state());
  TEST_ASSERT_GREATER_THAN(100, height());
  for (const char* line : {"stop", "clear", "down", "clear", "down"}) {
    TEST_ASSERT_FALSE_MESSAGE(saysDown(), line);
    console(line);
    run(1000);
  }
  TEST_ASSERT_FALSE(saysDown());
}

// Free again while the switch still reads pressed: repeated downs don't push, a clear and a down do
static void test_a_clear_gives_the_next_down_another_try() {
  homedAt(1500);
  lowerUntilBelow(700);
  world.lowerWire = World::Wire::OFF;
  world.jammed = true;
  TEST_ASSERT_TRUE(rests(2000));
  world.jammed = false;
  run(300);
  int at = height();
  for (int i = 0; i < 5; i++) { console("down"); run(500); }
  TEST_ASSERT_INT_WITHIN(1, at, height());
  console("clear");
  console("down");
  restsSlowlyWithoutSayingDown();
  assertAsFarDownAsItGoes();
}

// Down on its end stop under a switch that has read pressed for a long way: the count is too high and
// the switch is wrong. An ERROR that says so, not a push without end.
static void test_a_wrong_count_and_a_wrong_switch_end_in_error() {
  homedAt(1500);
  world.miscount(400);
  lowerUntilBelow(600);
  world.lowerWire = World::Wire::OFF;
  TEST_ASSERT_TRUE(rests());
  assertError("Motor stalled and lower switch stuck pressed");
  TEST_ASSERT_FALSE(saysDown());
  // The plug back on: one Clear, and the lift homes at the next raise
  world.lowerWire = World::Wire::GOOD;
  run(100);
  console("clear");
  TEST_ASSERT_FALSE(motion.isHomed());
  assertWorksAsAlways();
}

// ---- the push onto the bottom --------------------------------------------------------

static double endBelow = 60;

// How long the motor drives the lift against its end stop, and how hard at most
struct Push { uint32_t ms = 0; int hardest = 0; };
static Push pushUntilItRests() {
  Push push;
  while (!atRest()) {
    uint32_t from = world.ms;
    int driven = drive();
    if (!pass()) break;
    if (driven < 0 && world.height <= -world.endBelow + 0.5) {
      push.ms += world.ms - from;
      push.hardest = min(push.hardest, driven);
    }
  }
  return push;
}

// Come down onto a switch that is right, with a count that is wrong: no harder than homing's own way
// down, for a quarter of a second, after as long at the slowest speed that has moved the lift
static void test_the_bottom_is_felt_for_gently() {
  world.endBelow = endBelow;
  homedAt(1500);
  world.miscount(146);
  console("down");
  Push push = pushUntilItRests();
  TEST_ASSERT_GREATER_OR_EQUAL(-slowDown() - 1, push.hardest);
  TEST_ASSERT_LESS_THAN(2 * LOWER_SWITCH_FEEL_STALL_MS + 60, push.ms);
  assertLanded();
}

// Standing there, not homed: half a second in all, for a lift that is slow to start
static void test_the_bottom_is_felt_for_gently_from_rest() {
  world.height = -world.endBelow;
  boot();
  console("down");
  Push push = pushUntilItRests();
  TEST_ASSERT_GREATER_OR_EQUAL(-slowDown() - 1, push.hardest);
  TEST_ASSERT_LESS_THAN(STALL_THRESHOLD_MS + 60, push.ms);
  assertLanded();
}

// No push at all where the count and the switch agree
static void test_an_ordinary_landing_never_meets_the_end_stop() {
  homedAt(1500);
  console("down");
  TEST_ASSERT_EQUAL(0, pushUntilItRests().ms);
  assertLanded();
}

// More way under the switch than LOWER_SWITCH_FEEL_COUNTS allows for: the lift takes its switch for
// stuck. It ends in ERROR at the bottom, doesn't call itself down, and a clear and a raise lead out.
static void test_a_longer_way_under_the_switch_ends_in_error_not_in_a_lie() {
  world.endBelow = 180;
  knownTravel(travel());
  homedAt(1500);
  world.miscount(200);
  console("down");
  Push push = pushUntilItRests();
  TEST_ASSERT_GREATER_OR_EQUAL(-slowDown() - 1, push.hardest);
  TEST_ASSERT_LESS_THAN(2 * LOWER_SWITCH_FEEL_STALL_MS + 60, push.ms);
  TEST_ASSERT_EQUAL(ERROR, state());
  TEST_ASSERT_FALSE(saysDown());
  console("clear");
  assertWorksAsAlways();
}

// ---- STOP ---------------------------------------------------------------------------

static void test_a_stop_ends_it_at_once() {
  homedAt(1500);
  lowerUntilBelow(700);
  world.lowerWire = World::Wire::OFF;
  run(100);
  TEST_ASSERT_LESS_THAN(0, drive());
  console("stop");
  TEST_ASSERT_EQUAL(0, drive());
  TEST_ASSERT_EQUAL(STOPPED, state());
  int stoppedAt = height();
  run(1000);
  TEST_ASSERT_INT_WITHIN(40, stoppedAt, height());
  TEST_ASSERT_GREATER_THAN(400, height());
  TEST_ASSERT_FALSE(saysDown());
  console("down");
  TEST_ASSERT_TRUE(rests());
  run(300);
  TEST_ASSERT_INT_WITHIN(40, 0, height());
}

// ---- the switch closes with the lift at rest ----------------------------------------------

// Not homed, it doesn't know how high it stands, but it knows that it did not run onto the switch
static void test_a_press_at_rest_is_not_a_landing() {
  world.height = 900;
  boot();
  console("down");
  TEST_ASSERT_TRUE(until([] { return height() < 500; }, 5000));
  console("stop");
  run(300);
  world.lowerWire = World::Wire::OFF;
  run(300);
  TEST_ASSERT_TRUE(motion.getLowerLimit());
  TEST_ASSERT_FALSE(saysDown());
}

// ---- switched on or restarted while raised: there is no count to go by --------------------------

static int bootAt = 0;

// Lowered after a restart half way, the switch pressed by something on the way: it isn't the bottom
static void test_not_homed_a_held_switch_is_no_landing() {
  world.height = bootAt;
  world.heldFrom = heldAt - 120;
  world.heldTo = heldAt;
  boot();
  console("down");
  TEST_ASSERT_TRUE(until([] { return motion.getLowerLimit(); }, 15000));
  restsSlowlyWithoutSayingDown();
  assertLanded();
  world.heldFrom = world.heldTo = 0;
  assertWorksAsAlways();
}

// ... or pressed for good. The lift goes down as far as it can and says that its switch is stuck; it
// never calls itself down.
static void test_not_homed_a_stuck_switch_is_never_called_down() {
  world.height = bootAt;
  world.lowerWire = World::Wire::OFF;
  knownTravel(travel());   // homed on an earlier evening
  boot();
  console("down");
  restsSlowlyWithoutSayingDown();
  assertError("Motor stalled and lower switch stuck pressed");
  TEST_ASSERT_LESS_THAN(0, height());
  for (const char* line : {"clear", "down", "clear", "down"}) {
    console(line);
    TEST_ASSERT_TRUE(rests());
    run(300);
    TEST_ASSERT_FALSE_MESSAGE(saysDown(), line);
  }
}

// A lift that is slow to start is not on the bottom because the least speed doesn't move it
static void test_a_stiff_lift_at_rest_is_not_on_the_bottom() {
  world.height = 600;
  world.lowerWire = World::Wire::OFF;
  world.startsAt = 25;   // of 127: more than the slowest speed gives, less than homing's
  knownTravel(travel());   // homed on an earlier evening
  boot();
  console("down");
  TEST_ASSERT_TRUE(rests());
  assertAsFarDownAsItGoes();
}

// The first #HLD of an evening on a lift that is down: it says so within a second, and pushes against
// its end stop once, not at every #HLD
static void test_not_homed_and_down_it_lands_once() {
  world.height = -20;
  boot();
  run(300);
  TEST_ASSERT_TRUE(saysDown());
  console("down");
  TEST_ASSERT_TRUE(rests(1000));
  assertLanded();
  world.watch();
  for (int i = 0; i < 10; i++) {
    console("down");
    run(500);
    TEST_ASSERT_TRUE(saysDown());
    TEST_ASSERT_TRUE(stillAndOff());
  }
  TEST_ASSERT_INT_WITHIN(1, lowest(), highest());
  assertWorksAsAlways();
}

// ---- homing -----------------------------------------------------------------------------

// The switch pressed for a stretch, or for a moment, while homing lowers the lift: homing goes on to
// the real bottom by itself
static void test_homing_goes_on_past_a_held_switch() {
  world.height = bootAt;
  world.heldFrom = heldAt - 120;
  world.heldTo = heldAt;
  boot();
  homeLift();
  run(300);
  TEST_ASSERT_INT_WITHIN(25, height(), motion.getPosition());
  world.heldFrom = world.heldTo = 0;
  console("down");
  TEST_ASSERT_TRUE(rests());
  assertLanded();
}

static void test_homing_goes_on_past_a_flicker() {
  boot();
  console("home");
  TEST_ASSERT_TRUE(until([] { return drive() < 0 && height() < heldAt; }, 20000));
  world.lowerWire = World::Wire::OFF;
  run(60);
  world.lowerWire = World::Wire::GOOD;
  TEST_ASSERT_TRUE(rests());
  TEST_ASSERT_TRUE_MESSAGE(motion.isHomed(), motion.getErrorMessage());
  run(300);
  TEST_ASSERT_INT_WITHIN(25, height(), motion.getPosition());
}

void runLowerSwitchTests() {
  for (double below : {40, 60, 80}) { endBelow = below; RUN_FRESH(test_the_bottom_is_felt_for_gently); }
  RUN_FRESH(test_the_bottom_is_felt_for_gently_from_rest);
  RUN_FRESH(test_an_ordinary_landing_never_meets_the_end_stop);
  RUN_FRESH(test_a_longer_way_under_the_switch_ends_in_error_not_in_a_lie);
  for (const char* line : {"up", "home", "goto 1500"}) { wayOut = line; RUN_FRESH(test_a_count_that_jumps_at_rest_does_not_refuse_the_next_raise); }
  for (const char* line : {"up", "home", "goto 1500"}) { wayOut = line; RUN_FRESH(test_a_count_that_jumps_as_a_raise_begins_does_not_refuse_the_next_ones); }
  for (int by : {45, 80, 146, 200}) { miscount = by; RUN_FRESH(test_a_count_a_little_too_high_is_set_right_by_the_landing); }
  for (const char* line : {"home", "up", "goto 1500"}) { wayOut = line; RUN_FRESH(test_a_count_far_too_high_is_put_right_by_homing); }
  RUN_FRESH(test_a_lift_resting_on_its_switch_with_a_wrong_count_is_set_right_by_a_down);
  for (int at : {1200, 600, 450, 357}) {
    heldAt = at;
    RUN_FRESH(test_a_switch_held_for_a_stretch_does_not_end_a_down);
    RUN_FRESH(test_a_switch_that_flickers_does_not_end_a_down);
    RUN_FRESH(test_a_switch_that_stays_pressed_does_not_end_a_down);
    RUN_FRESH(test_a_jam_under_a_switch_that_lies_is_not_called_down);
    RUN_FRESH(test_homing_goes_on_past_a_flicker);
    for (int from : {0, 353, 1500}) { bootAt = from; RUN_FRESH(test_homing_goes_on_past_a_held_switch); }
  }
  RUN_FRESH(test_a_raised_lift_whose_switch_reads_pressed_comes_down);
  RUN_FRESH(test_a_zero_that_was_too_high_does_not_strand_it);
  RUN_FRESH(test_a_goto_down_goes_on_past_a_switch_in_doubt);
  RUN_FRESH(test_a_wrong_count_and_a_wrong_switch_end_in_error);
  RUN_FRESH(test_a_stop_ends_it_at_once);
  RUN_FRESH(test_a_jam_a_little_below_the_press_is_not_called_down);
  RUN_FRESH(test_a_clear_gives_the_next_down_another_try);
  RUN_FRESH(test_a_press_at_rest_is_not_a_landing);
  RUN_FRESH(test_a_stiff_lift_at_rest_is_not_on_the_bottom);
  for (int at : {600, 357}) { bootAt = 900; heldAt = at; RUN_FRESH(test_not_homed_a_held_switch_is_no_landing); }
  for (int from : {600, 2000}) { bootAt = from; RUN_FRESH(test_not_homed_a_stuck_switch_is_never_called_down); }
  RUN_FRESH(test_not_homed_and_down_it_lands_once);
}
