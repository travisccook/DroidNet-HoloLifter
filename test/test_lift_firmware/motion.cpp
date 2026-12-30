// Moves, stops and faults, run from the USB console.
#include "harness.h"

// ---- power-up -------------------------------------------------------------------

static void test_power_up_moves_nothing() {
  world.height = 1200;
  world.watch();
  boot();
  run(3000);
  TEST_ASSERT_EQUAL(IDLE, state());
  TEST_ASSERT_FALSE(motion.isHomed());
  TEST_ASSERT_FALSE(world.fan());
  TEST_ASSERT_EQUAL(1200, lowest());
  TEST_ASSERT_EQUAL(1200, highest());
}

static void test_a_motor_left_running_by_a_reset_stops_first() {
  // Only the ESP32 restarted: the motor driver still holds the last drive
  world.height = 500;
  world.driver.write(Driver::ENABLE, 1);
  world.driver.write(Driver::MA_DRIVE, 0x80 - 40);
  world.speed = 570;
  world.watch();
  boot();
  run(1000);
  TEST_ASSERT_TRUE(stillAndOff());
  TEST_ASSERT_LESS_THAN(530, highest());
}

// ---- homing ---------------------------------------------------------------------

static void assertHomedJustAboveTheBottom() {
  TEST_ASSERT_EQUAL(IDLE, state());
  TEST_ASSERT_TRUE(motion.isHomed());
  TEST_ASSERT_INT_WITHIN(20, SOFT_LIMIT_MARGIN, motion.getPosition());
  TEST_ASSERT_TRUE(stillAndOff());
  // Onto each switch once, never on to an end stop: a travel it knows needs no feeling for the bottom
  TEST_ASSERT_GREATER_OR_EQUAL(travel(), highest());
  TEST_ASSERT_LESS_THAN(travel() + 40, highest());
  TEST_ASSERT_LESS_OR_EQUAL(0, lowest());
  TEST_ASSERT_GREATER_THAN(-40, lowest());
}

static void test_home_from_the_bottom() {
  knownTravel(travel());
  boot();
  homeLift();
  run(500);
  assertHomedJustAboveTheBottom();
}

static void test_home_from_half_way() {
  knownTravel(travel());
  world.height = 1500;
  world.watch();
  boot();
  homeLift();
  run(500);
  assertHomedJustAboveTheBottom();
}

static void test_home_from_the_upper_switch_backs_off_and_finds_it_again() {
  knownTravel(travel());
  world.height = world.travel + 10;
  world.watch();
  boot();
  homeLift();
  run(500);
  assertHomedJustAboveTheBottom();
}

// ---- moves ----------------------------------------------------------------------

static void test_up_stops_at_the_soft_limit_short_of_the_switch() {
  boot();
  homeLift();
  world.watch();
  console("up");
  TEST_ASSERT_EQUAL(MANUAL_UP, state());
  TEST_ASSERT_TRUE(until(atRest, 15000));
  run(500);
  TEST_ASSERT_EQUAL(IDLE, state());
  TEST_ASSERT_LESS_THAN(travel(), highest());
  TEST_ASSERT_GREATER_THAN(travel() - 80, height());
}

static void test_up_before_homing_homes_first() {
  world.height = 700;
  boot();
  console("up");
  TEST_ASSERT_EQUAL(HOMING, state());
  TEST_ASSERT_TRUE(until([] { return state() == MANUAL_UP; }, 30000));
  TEST_ASSERT_TRUE(until(atRest, 15000));
  TEST_ASSERT_TRUE(motion.isHomed());
  TEST_ASSERT_GREATER_THAN(travel() - 80, height());
}

static void test_down_ends_on_the_lower_switch() {
  boot();
  homeLift();
  console("up");
  TEST_ASSERT_TRUE(until(atRest, 15000));
  console("down");
  TEST_ASSERT_EQUAL(MANUAL_DOWN, state());
  world.watch();
  TEST_ASSERT_TRUE(until(atRest, 15000));
  run(500);
  TEST_ASSERT_EQUAL(IDLE, state());
  TEST_ASSERT_TRUE(onLowerSwitch());
  TEST_ASSERT_GREATER_THAN(-40, lowest());
}

static void test_down_before_homing_ends_on_the_lower_switch_not_homed() {
  world.height = 900;
  boot();
  console("down");
  TEST_ASSERT_TRUE(until(atRest, 15000));
  TEST_ASSERT_EQUAL(IDLE, state());
  TEST_ASSERT_TRUE(onLowerSwitch());
  TEST_ASSERT_INT_WITHIN(25, height(), motion.getPosition());   // 0 is where the switch closed
  TEST_ASSERT_FALSE(motion.isHomed());
}

static void test_goto_reaches_its_target_both_ways() {
  boot();
  homeLift();
  console("goto 1500");
  TEST_ASSERT_TRUE(until(atRest, 15000));
  run(300);
  TEST_ASSERT_INT_WITHIN(15, 1500, motion.getPosition());
  console("goto 600");
  TEST_ASSERT_TRUE(until(atRest, 15000));
  run(300);
  TEST_ASSERT_INT_WITHIN(15, 600, motion.getPosition());
}

static void test_goto_outside_the_soft_limits_is_refused() {
  boot();
  homeLift();
  TEST_ASSERT_NOT_EQUAL(std::string::npos, console("goto 5000").find("ERROR Target 5000 above upper limit"));
  TEST_ASSERT_NOT_EQUAL(std::string::npos, console("goto 10").find("ERROR Target 10 below lower limit"));
  run(300);
  TEST_ASSERT_EQUAL(IDLE, state());
}

// A switch that presses early (a broken wire, or the lift counts less than it moves) ends a move up
// there, and only that one. A move down goes on, slowly, unless the count says too that it is down
// (lower_switch.cpp).
static void test_every_move_ends_on_the_switch_ahead() {
  boot();
  for (const char* move : {"up", "goto 2500"}) {
    homeLift();
    console(move);
    run(600);
    world.travel = world.height + 200;
    TEST_ASSERT_TRUE_MESSAGE(until(atRest, 1500), move);
    run(300);
    TEST_ASSERT_EQUAL_MESSAGE(IDLE, state(), move);
    TEST_ASSERT_INT_WITHIN_MESSAGE(60, travel(), height(), move);
    TEST_ASSERT_FALSE_MESSAGE(motion.isHomed(), move);   // the switch or the count is wrong (by_hand.cpp)
    world.travel = 2950;
    console("down");
    TEST_ASSERT_TRUE(until(atRest, 15000));
  }
  homeLift();
  console("goto 2500");
  until(atRest, 15000);
  console("goto 300");
  run(300);
  world.lowerWire = World::Wire::OFF;
  TEST_ASSERT_TRUE(until(atRest, 15000));
  run(300);
  TEST_ASSERT_EQUAL(IDLE, state());
  TEST_ASSERT_TRUE(stillAndOff());
  TEST_ASSERT_INT_WITHIN(30, 300, height());   // slowed down for the switch, not for its target
  TEST_ASSERT_FALSE(saysDown());
}

static void test_turning_round_pauses_the_motor() {
  boot();
  homeLift();
  console("up");
  run(1500);
  int before = drive();
  TEST_ASSERT_GREATER_THAN(0, before);
  world.typed += "down\n";
  // Never straight from one direction to the other: the drive is 0 for REVERSAL_PAUSE_MS between them
  uint32_t zeroMs = 0, longest = 0;
  world.eachMs.push_back([&] { zeroMs = drive() == 0 ? zeroMs + 1 : 0; longest = std::max(longest, zeroMs); });
  TEST_ASSERT_TRUE(until([] { return drive() < 0; }, 2000));
  TEST_ASSERT_GREATER_OR_EQUAL(REVERSAL_PAUSE_MS - 10, longest);
}

// ---- stop -----------------------------------------------------------------------

static void test_stop_cuts_the_motor_and_the_fan_at_once() {
  boot();
  homeLift();
  console("relay on");
  TEST_ASSERT_TRUE(world.fan());
  for (const char* move : {"up", "goto 1500", "down", "home"}) {
    console(move);
    run(400);
    TEST_ASSERT_NOT_EQUAL_MESSAGE(0, drive(), move);
    console("relay on");
    world.typed += "stop\n";
    pass();
    TEST_ASSERT_EQUAL_MESSAGE(0, drive(), move);
    TEST_ASSERT_EQUAL_MESSAGE(STOPPED, state(), move);
    TEST_ASSERT_FALSE_MESSAGE(world.fan(), move);
    run(1000);
    TEST_ASSERT_TRUE_MESSAGE(stillAndOff(), move);
  }
}

static void test_a_stop_the_driver_missed_is_sent_again() {
  boot();
  homeLift();
  console("up");
  run(500);
  world.loseWrites = 2;
  console("stop");
  TEST_ASSERT_TRUE(until([] { return drive() == 0; }, MOTOR_REFRESH_MS + 20));
}

// ---- faults ---------------------------------------------------------------------

static void test_a_jam_stops_the_motor_and_the_fan() {
  for (const char* move : {"up", "goto 1500", "home"}) {
    if (!motion.isHomed()) { boot(); homeLift(); }
    console("relay on");
    console(move);
    run(600);
    world.jammed = true;
    uint32_t from = world.ms;
    TEST_ASSERT_TRUE_MESSAGE(until([] { return state() == ERROR; }, 1000), move);
    TEST_ASSERT_LESS_OR_EQUAL_MESSAGE(STALL_THRESHOLD_MS + 40, world.ms - from, move);
    assertError("Motor stalled");
    world.jammed = false;
    console("clear");
    console("down");
    until(atRest, 15000);
    if (!motion.isHomed()) homeLift();
  }
}

static void test_a_jam_on_the_way_down() {
  boot();
  homeLift();
  console("up");
  until(atRest, 15000);
  console("down");
  run(600);
  world.jammed = true;
  TEST_ASSERT_TRUE(until([] { return state() == ERROR; }, 1000));
  assertError("Motor stalled");
}

// The same command again and again (a dragged slider, a held button) must not keep the motor
// pushing into a jam.
static void test_a_repeated_move_does_not_hide_a_jam() {
  for (const char* move : {"up", "goto 2500", "home", "down", "goto 300"}) {
    if (!motion.isHomed()) { boot(); homeLift(); }
    console("goto 1500");
    TEST_ASSERT_TRUE(until(atRest, 15000));
    console(move);
    run(600);
    TEST_ASSERT_NOT_EQUAL_MESSAGE(0, drive(), move);
    world.jammed = true;
    uint32_t from = world.ms;
    while (state() != ERROR && world.ms - from < 5000) { console(move); run(100); }
    TEST_ASSERT_LESS_OR_EQUAL_MESSAGE(STALL_THRESHOLD_MS + 60, world.ms - from, move);
    assertError("Motor stalled");
    world.jammed = false;
    console("clear");
    if (!motion.isHomed()) homeLift();
  }
}

// ... nor one that only repeats what homing is to do next
static void test_a_repeated_raise_does_not_hide_a_jam_while_homing() {
  world.height = 1500;
  boot();
  console("up");
  TEST_ASSERT_TRUE(until([] { return drive() < 0; }, 20000));   // homing, on its way down
  run(300);
  world.jammed = true;
  uint32_t from = world.ms;
  while (state() != ERROR && world.ms - from < 5000) { console("up"); run(100); }
  TEST_ASSERT_LESS_OR_EQUAL(STALL_THRESHOLD_MS + 60, world.ms - from);
  assertError("Motor stalled during homing");
}

// A slider dragged to and fro for longer than one move may take is many moves
static void test_a_slider_dragged_for_a_minute_never_times_out() {
  boot();
  homeLift();
  console("goto 1500");
  TEST_ASSERT_TRUE(until(atRest, 15000));
  console("speed 50");
  for (uint32_t from = world.ms; world.ms - from < 60000;) {
    // Turned round long before the target, so the lift never rests
    console(height() < 1500 ? "goto 2900" : "goto 100");
    run(500);
    TEST_ASSERT_EQUAL_MESSAGE(MOVING_TO_TARGET, state(), motion.getErrorMessage());
  }
}

static void test_error_refuses_every_move_until_it_is_cleared() {
  boot();
  homeLift();
  console("up");
  run(600);
  world.jammed = true;
  until([] { return state() == ERROR; }, 1000);
  world.jammed = false;
  world.watch();
  for (const char* move : {"up", "down", "home", "goto 1500", "up 100", "down 100", "stop"}) {
    console(move);
    run(300);
    TEST_ASSERT_EQUAL_MESSAGE(ERROR, state(), move);
    TEST_ASSERT_TRUE_MESSAGE(stillAndOff(), move);
  }
  TEST_ASSERT_INT_WITHIN(1, highest(), lowest());
  console("clear");
  TEST_ASSERT_EQUAL(IDLE, state());
  console("down");
  TEST_ASSERT_EQUAL(MANUAL_DOWN, state());
}

static void test_homing_past_a_dead_upper_switch_ends_on_the_end_stop() {
  world.upperWire = World::Wire::GROUNDED;
  boot();
  console("home");
  TEST_ASSERT_TRUE(until(atRest, 20000));
  assertError("Motor stalled during homing");
}

// Where the lift was switched on, and where on its way its lower switch's wire comes off. The tests
// below run once for each pair.
static int switchedOnAt = 0, wireOffAt = 0;
static const char* pair() {
  static char text[64];
  snprintf(text, sizeof(text), "switched on at %d, the wire off at %d", switchedOnAt, wireOffAt);
  return text;
}

// Runs until it rests. On the way it goes down no faster than homing does, and never calls itself down.
static void goesDownWithoutSayingDown() {
  run(60);   // the switch's debounce
  for (uint32_t from = world.ms; !atRest() && world.ms - from < 20000;) {
    TEST_ASSERT_GREATER_OR_EQUAL(-MOTOR_HOMING_DOWN_SPEED / 2 - 1, drive());
    TEST_ASSERT_FALSE_MESSAGE(saysDown(), pair());
  }
  TEST_ASSERT_TRUE(atRest());
  run(300);
  TEST_ASSERT_FALSE_MESSAGE(saysDown(), pair());
}

// The lower switch is mended with the lift at the bottom: one raise homes it, and it lands as always
static void worksAgainOnceMended() {
  world.lowerWire = World::Wire::GOOD;
  run(100);
  console("clear");
  console("up");
  TEST_ASSERT_TRUE(until(atRest, 45000));
  TEST_ASSERT_TRUE_MESSAGE(motion.isHomed(), motion.getErrorMessage());
  TEST_ASSERT_GREATER_THAN(travel() - 120, height());
  console("down");
  TEST_ASSERT_TRUE(until(atRest, 15000));
  run(300);
  TEST_ASSERT_TRUE(onLowerSwitch());
  TEST_ASSERT_TRUE_MESSAGE(saysDown(), pair());
}

// A switch that reads pressed part of the way (its wire opened) is not the end of the travel: homing
// must not set its zero, or its top, there. It goes on down, slowly, and ends in ERROR where it can't
// go on. Nor does the lift call itself down, however often somebody clears the error and sends it down.
static void test_homing_refuses_a_bottom_part_way_up() {
  world.height = switchedOnAt;
  knownTravel(travel());   // homed on an earlier evening
  boot();
  console("home");
  TEST_ASSERT_TRUE(until([] { return drive() < 0 && height() < wireOffAt; }, 20000));
  world.lowerWire = World::Wire::OFF;
  goesDownWithoutSayingDown();
  assertError("Motor stalled and lower switch stuck pressed - check its plug");
  TEST_ASSERT_FALSE(motion.isHomed());
  TEST_ASSERT_LESS_THAN(0, height());
  for (int i = 0; i < 3; i++) {
    console("clear");
    TEST_ASSERT_FALSE_MESSAGE(saysDown(), pair());
    console("down");
    goesDownWithoutSayingDown();
  }
  worksAgainOnceMended();
}

// What DroidNet's show sends for Lower while the lift does not say that it is down: a clear and a
// down, then a down twice a second for half a minute. The first feels for the bottom; after it nothing
// may move, and no answer may be "down".
static void lowerInVain() {
  run(300);
  console("clear");
  console("down");
  TEST_ASSERT_TRUE(until(atRest, 1000));
  world.watch();
  for (int i = 0; i < 60; i++) {
    console("down");
    run(500);
    TEST_ASSERT_TRUE(stillAndOff());
    TEST_ASSERT_FALSE(saysDown());
  }
  TEST_ASSERT_INT_WITHIN(1, lowest(), highest());
}

// Homing can meet a false top as well: the upper switch's wire opened for a moment. Back on its lower
// switch the lift can't tell which of the two ends was wrong, so it doesn't call itself down until it
// has homed. The raise that homes it must work at once: the show clears an error only when it lowers.
static uint32_t upperOffMs = 0;
static void test_after_a_false_top_a_raise_homes_it_again() {
  knownTravel(travel());   // homed on an earlier evening
  boot();
  console("home");
  TEST_ASSERT_TRUE(until([] { return height() > 1500; }, 20000));
  world.upperWire = World::Wire::OFF;
  run(upperOffMs);
  world.upperWire = World::Wire::GOOD;
  TEST_ASSERT_TRUE(until(atRest, 20000));
  assertError(upperOffMs < 1000 ? "Homing travel " : "Both limit switches triggered");   // still off as it lands
  TEST_ASSERT_TRUE(onLowerSwitch());
  TEST_ASSERT_FALSE(saysDown());
  lowerInVain();
  console("up");
  TEST_ASSERT_TRUE(until(atRest, 45000));
  TEST_ASSERT_TRUE_MESSAGE(motion.isHomed(), motion.getErrorMessage());
  console("down");
  TEST_ASSERT_TRUE(until(atRest, 15000));
  TEST_ASSERT_TRUE(saysDown());
}

// The same reading with the fan up: switched on raised, a loose lower wire makes contact as the lift
// starts to rise and opens again near there on the way down.
static void test_a_loose_wire_near_where_it_was_switched_on_is_no_bottom() {
  world.height = 1500;
  world.lowerWire = World::Wire::OFF;
  knownTravel(travel());   // homed on an earlier evening
  boot();
  console("home");
  TEST_ASSERT_TRUE(until([] { return height() > 1600; }, 20000));
  world.lowerWire = World::Wire::GOOD;
  TEST_ASSERT_TRUE(until([] { return drive() < 0 && height() < 1650; }, 20000));
  world.lowerWire = World::Wire::OFF;
  goesDownWithoutSayingDown();
  assertError("Motor stalled and lower switch stuck pressed");
  TEST_ASSERT_LESS_THAN(0, height());
  lowerInVain();
}

// A travel a little under the least that homing accepts: homing refuses it. The lift may be down on its
// switch, or on a cable that presses it, so it doesn't call itself down; and #HLD still works.
static void test_a_travel_just_too_short_still_lands() {
  world.travel = 1300;
  knownTravel(1500);
  boot();
  console("home");
  TEST_ASSERT_TRUE(until(atRest, 30000));
  assertError("Homing travel ");
  run(300);
  TEST_ASSERT_TRUE(onLowerSwitch());
  TEST_ASSERT_FALSE(saysDown());
  console("clear");
  console("down");
  run(1000);
  TEST_ASSERT_EQUAL(IDLE, state());
  TEST_ASSERT_TRUE(onLowerSwitch());
  TEST_ASSERT_FALSE(saysDown());
}

// ... nor where the wire comes off on the way up, homing or homed, however soon somebody presses STOP
static bool homedFirst = false;
static void test_a_wire_that_comes_off_on_the_way_up_is_no_landing() {
  world.height = switchedOnAt;
  knownTravel(travel());   // homed on an earlier evening
  boot();
  console("down");   // switched on raised, it learns here where its lowest place is
  TEST_ASSERT_TRUE(until(atRest, 15000));
  if (homedFirst) homeLift();
  console("up");
  TEST_ASSERT_TRUE(until([] { return height() > wireOffAt; }, 20000));
  world.lowerWire = World::Wire::OFF;
  run(60);
  console("stop");
  run(300);
  TEST_ASSERT_TRUE(motion.getLowerLimit());
  TEST_ASSERT_FALSE_MESSAGE(saysDown(), pair());
  for (const char* line : {"down", "stop", "clear", "down", "clear", "up", "stop", "clear", "down"}) {
    console(line);
    run(300);
    TEST_ASSERT_FALSE_MESSAGE(saysDown(), line);
  }
  // That last down brings it all the way
  goesDownWithoutSayingDown();
  TEST_ASSERT_EQUAL(ERROR, state());
  TEST_ASSERT_TRUE(printed("ower switch stuck pressed - check its plug"));
  TEST_ASSERT_LESS_THAN(40, height());
  worksAgainOnceMended();
}

// ... nor where a homing is stopped on its way down: it has been to the upper switch, so the lift
// knows about how high it stands, wherever it was switched on
static void test_a_homing_stopped_on_its_way_down_is_no_landing() {
  world.height = switchedOnAt;
  knownTravel(travel());   // homed on an earlier evening
  boot();
  console("home");
  TEST_ASSERT_TRUE(until([] { return drive() < 0 && height() < wireOffAt; }, 20000));
  console("stop");
  world.lowerWire = World::Wire::OFF;
  run(300);
  TEST_ASSERT_FALSE_MESSAGE(saysDown(), pair());
  console("down");
  goesDownWithoutSayingDown();
  assertError("Motor stalled and lower switch stuck pressed - check its plug");
  TEST_ASSERT_LESS_THAN(0, height());
  worksAgainOnceMended();
}

// Every trip that does not reach the bottom takes the counts a little further below the true height
// (up moves count less than down moves on the lift). The upper switch sets them right.
static void test_trips_to_the_top_do_not_wear_the_height_away() {
  world.countsUp = 0.976;
  boot();
  homeLift();
  for (int trip = 0; trip < 60; trip++) {
    for (const char* move : {"up", "goto 1500"}) { console(move); TEST_ASSERT_TRUE(until(atRest, 15000)); }
  }
  TEST_ASSERT_TRUE(printed("re-anchored"));
  world.lowerWire = World::Wire::OFF;
  run(300);
  TEST_ASSERT_FALSE(saysDown());
}

// Nor may the counts add up to a height that isn't there, should they ever drift the other way
static void test_trips_onto_the_switch_do_not_add_up_to_a_height() {
  world.countsUp = 1.01;
  boot();
  homeLift();
  for (int trip = 0; trip < 20; trip++) {
    for (const char* move : {"up", "down"}) { console(move); TEST_ASSERT_TRUE(until(atRest, 15000)); }
    TEST_ASSERT_TRUE(onLowerSwitch());
    TEST_ASSERT_TRUE(saysDown());
  }
}

// The wire comes off on the way down. The lift goes on slowly and doesn't call itself down. Was it only
// loose, it lands as always; is it still off at the bottom, the lift says what is wrong.
static void test_a_lower_wire_that_comes_off_on_the_way_down() {
  knownTravel(travel());   // homed on an earlier evening
  boot();
  for (bool homed : {false, true}) {
    for (bool stillOff : {false, true}) {
      if (homed) {
        if (!motion.isHomed()) homeLift();
        console("goto 2000");
        TEST_ASSERT_TRUE(until(atRest, 15000));
      } else {
        console("home");
        TEST_ASSERT_TRUE(until([] { return height() > 2000; }, 20000));
        console("stop");   // so this round is not homed
      }
      run(300);
      console("down");
      TEST_ASSERT_TRUE(until([] { return height() < 1200; }, 15000));
      TEST_ASSERT_EQUAL(homed, motion.isHomed());
      world.lowerWire = World::Wire::OFF;
      run(300);
      TEST_ASSERT_EQUAL(MANUAL_DOWN, state());
      TEST_ASSERT_GREATER_THAN(800, height());
      TEST_ASSERT_FALSE(saysDown());
      if (stillOff) {
        goesDownWithoutSayingDown();
        TEST_ASSERT_EQUAL(ERROR, state());
        TEST_ASSERT_LESS_THAN(40, height());
        worksAgainOnceMended();
        continue;
      }
      world.lowerWire = World::Wire::GOOD;
      run(100);
      TEST_ASSERT_FALSE(saysDown());
      TEST_ASSERT_TRUE(until(atRest, 15000));
      TEST_ASSERT_EQUAL(IDLE, state());
      TEST_ASSERT_TRUE(onLowerSwitch());
      TEST_ASSERT_TRUE(saysDown());
    }
  }
}

// On an ordinary evening the answer is what the lower switch says, however far the counts have
// drifted: up moves count less than down moves on the lift.
static void test_on_ordinary_evenings_the_answer_is_the_switch() {
  world.height = switchedOnAt;
  world.countsUp = 0.976;
  boot();
  run(300);
  TEST_ASSERT_EQUAL_MESSAGE(onLowerSwitch(), saysDown(), pair());
  // STOP after so many ms; 0: the move runs to its end
  struct { const char* line; uint32_t stopAfter; } evening[] = {
    {"down", 0}, {"up", 2000}, {"down", 0}, {"up", 6500}, {"down", 300}, {"down", 0},
    {"up", 0}, {"down", 0}, {"up", 1200}, {"up", 0}, {"down", 900}, {"down", 0}, {"home", 0}, {"down", 0},
    {"goto 1500", 0}, {"goto 2500", 0}, {"goto 300", 0}, {"down", 0}, {"home", 7000}, {"down", 0},
  };
  for (int i = 0; i < 3; i++) {
    for (const auto& step : evening) {
      console(step.line);
      if (step.stopAfter) { run(step.stopAfter); console("stop"); }
      TEST_ASSERT_TRUE_MESSAGE(until(atRest, 45000), step.line);
      run(200);
      TEST_ASSERT_NOT_EQUAL_MESSAGE(ERROR, state(), motion.getErrorMessage());
      TEST_ASSERT_EQUAL_MESSAGE(onLowerSwitch(), saysDown(), step.line);
      if (strcmp(step.line, "down") == 0 && !step.stopAfter) TEST_ASSERT_TRUE_MESSAGE(saysDown(), pair());
    }
    homeLift();
    for (int sweep = 0; sweep < 20; sweep++) {   // a slider, for as long as it likes, meets no switch
      for (const char* move : {"goto 2000", "goto 1000"}) { console(move); TEST_ASSERT_TRUE(until(atRest, 15000)); }
    }
    TEST_ASSERT_FALSE(saysDown());
    console("down");
    TEST_ASSERT_TRUE(until(atRest, 15000));
    TEST_ASSERT_TRUE(saysDown());
  }
}

static void test_homing_refuses_a_top_part_way_up() {
  knownTravel(travel());   // homed on an earlier evening
  boot();
  console("home");
  TEST_ASSERT_TRUE(until([] { return world.height > 2400; }, 20000));
  world.upperWire = World::Wire::OFF;
  run(100);
  world.upperWire = World::Wire::GOOD;
  TEST_ASSERT_TRUE(until(atRest, 20000));
  assertError("Homing travel 2");
  TEST_ASSERT_FALSE(motion.isHomed());
}

static void test_an_unplugged_upper_switch_never_lets_it_rise() {
  world.upperWire = World::Wire::OFF;
  world.height = 1500;
  world.watch();
  boot();
  console("home");
  TEST_ASSERT_TRUE(until(atRest, 20000));
  assertError("Homing back-off too long");
  TEST_ASSERT_EQUAL(1500, highest());
}

// The lower switch's plug is off (it reads pressed): the lift must not rise to the top, from where no
// command could lower it, and must not take the reading for the bottom.
static void test_an_unplugged_lower_switch_stops_the_first_rise() {
  world.lowerWire = World::Wire::OFF;
  boot();
  world.watch();
  console("relay on");
  console("up");
  TEST_ASSERT_TRUE(until(atRest, 20000));
  assertError("Lower switch still pressed - check its plug then lower");
  run(500);
  TEST_ASSERT_GREATER_THAN(150, height());
  TEST_ASSERT_LESS_THAN(LOWER_SWITCH_RISE_COUNTS + 60, highest());
  // Cleared, it neither rises further nor calls itself down
  world.watch();
  for (const char* move : {"up", "home", "goto 1500"}) {
    console("clear");
    console(move);
    run(300);
    assertError("Lower switch still pressed");
    TEST_ASSERT_INT_WITHIN(1, lowest(), highest());
    TEST_ASSERT_FALSE(saysDown());
  }
  // A down brings it back to the bottom, and it says why it doesn't call itself down
  console("clear");
  console("down");
  goesDownWithoutSayingDown();
  assertError("Motor stalled and lower switch stuck pressed - check its plug");
  TEST_ASSERT_LESS_THAN(0, height());
  worksAgainOnceMended();
}

static void test_a_lower_switch_that_comes_unplugged_at_the_bottom_stops_the_next_rise() {
  boot();
  homeLift();
  console("down");
  TEST_ASSERT_TRUE(until(atRest, 15000));
  world.lowerWire = World::Wire::OFF;
  world.watch();
  for (const char* move : {"up", "goto 1500"}) {
    console(move);
    TEST_ASSERT_TRUE(until(atRest, 15000));
    assertError("Lower switch still pressed");
    run(300);
    TEST_ASSERT_LESS_THAN(LOWER_SWITCH_RISE_COUNTS + 60, highest());
    console("clear");
  }
}

// Setting the position to 0 is no rise: after a landing from half way up (not homed, so the
// position jumps from about -2,000 to 0 on the switch) the next raise runs as always.
static void test_a_landing_is_not_taken_for_a_rise() {
  world.height = 2000;
  boot();
  console("down");
  TEST_ASSERT_TRUE(until(atRest, 15000));
  TEST_ASSERT_INT_WITHIN(25, height(), motion.getPosition());
  console("up");
  TEST_ASSERT_TRUE(until([] { return state() == MANUAL_UP || state() == ERROR; }, 30000));
  TEST_ASSERT_EQUAL_MESSAGE(MANUAL_UP, state(), motion.getErrorMessage());
  TEST_ASSERT_TRUE(until(atRest, 15000));
  TEST_ASSERT_GREATER_THAN(travel() - 80, height());
}

static void test_down_past_a_dead_lower_switch_ends_in_error() {
  boot();
  homeLift();
  console("up");
  until(atRest, 15000);
  world.lowerWire = World::Wire::GROUNDED;
  console("down");
  TEST_ASSERT_TRUE(until(atRest, 20000));
  assertError("Lower switch did not trigger (stalled)");
}

static void test_a_missed_lower_switch_stops_it_before_a_far_end_stop() {
  knownTravel(travel());
  world.endBelow = 600;
  boot();
  homeLift();
  world.lowerWire = World::Wire::GROUNDED;
  console("down");
  TEST_ASSERT_TRUE(until(atRest, 20000));
  assertError("Lower switch did not trigger - check");
  TEST_ASSERT_GREATER_THAN(-220, lowest());
}

static void test_both_switches_pressed_is_a_wiring_fault() {
  boot();
  homeLift();
  console("up");
  run(600);
  world.upperWire = world.lowerWire = World::Wire::OFF;   // their common GND came off
  TEST_ASSERT_TRUE(until([] { return state() == ERROR; }, 100));
  assertError("Both limit switches triggered");
  console("clear");
  for (const char* move : {"up", "home", "goto 1500", "down 100"}) {   // down alone goes: hard_lift.cpp
    console(move);
    assertError("Both limit switches triggered");
    console("clear");
  }
}

static void test_homing_has_a_time_limit() {
  world.travel = 30000;
  world.height = 100;
  boot();
  console("home");
  uint32_t from = world.ms;
  TEST_ASSERT_TRUE(until(atRest, 60000));
  assertError("Homing timeout");
  TEST_ASSERT_UINT32_WITHIN(100, HOMING_TIMEOUT_MS, world.ms - from);
}

static void test_every_other_move_has_a_time_limit() {
  world.travel = 40000;
  world.height = 39000;
  boot();
  console("down");   // not homed: at the homing-down speed until the switch
  uint32_t from = world.ms;
  TEST_ASSERT_TRUE(until(atRest, 60000));
  assertError("Movement timeout");
  TEST_ASSERT_UINT32_WITHIN(100, MOVEMENT_TIMEOUT_MS, world.ms - from);
}

static void test_no_motor_driver_is_an_error_that_stays() {
  world.bus = World::Bus::SILENT;
  boot();
  assertError("Motor driver not found");
  world.bus = World::Bus::GOOD;
  console("clear");
  console("up");
  run(300);
  assertError("Motor driver not found");
}

// ---- the motor driver on its I2C wires ----------------------------------------------

// The driver keeps driving what it was last told. When nothing reaches it any more (a wire of its
// cable, or a firmware that hangs) it has to stop the motor by itself.
static void test_a_motor_the_lift_can_no_longer_reach_stops_by_itself() {
  for (World::Bus fault : {World::Bus::SILENT, World::Bus::STUCK}) {
    for (const char* move : {"up", "down"}) {
      if (!motion.isHomed()) { boot(); homeLift(); }
      console("speed 255");
      console(strcmp(move, "up") == 0 ? "down" : "up");
      TEST_ASSERT_TRUE(until(atRest, 15000));
      console("relay on");
      console(move);
      run(700);
      TEST_ASSERT_NOT_EQUAL(0, drive());
      world.bus = fault;
      TEST_ASSERT_TRUE_MESSAGE(until([] { return drive() == 0; }, MOTOR_FAILSAFE_MS + 60), move);
      TEST_ASSERT_TRUE_MESSAGE(until([] { return state() == ERROR; }, 100), move);
      run(3000);
      assertError("Motor driver does not answer");
      world.bus = World::Bus::GOOD;
      run(300);
      TEST_ASSERT_TRUE(stillAndOff());
      console("clear");
    }
  }
}

// A wire that is broken for a moment. If the driver has stopped the motor meanwhile, the move does not
// go on when the wire holds again. Shorter outages change nothing.
static void test_a_move_never_goes_on_after_an_outage_of_the_bus() {
  boot();
  homeLift();
  int went = 0, ended = 0;
  for (World::Bus fault : {World::Bus::SILENT, World::Bus::STUCK}) {
    for (const char* move : {"up", "goto 900", "goto 2100", "down"}) {
      for (uint32_t ms = 60; ms < 1300; ms += 60) {
        std::string what = std::string(move) + ", " + std::to_string(ms) + " ms";
        console(strcmp(move, "up") == 0 || strcmp(move, "goto 2100") == 0 ? "down" : "up");
        TEST_ASSERT_TRUE(until(atRest, 15000));
        console(move);
        run(600);
        world.driver.reg[Driver::FSAFE_FAULTS] = 0;
        world.bus = fault;
        run(ms);
        world.bus = World::Bus::GOOD;
        bool stopped = world.driver.reg[Driver::FSAFE_FAULTS] != 0;
        if (stopped) {
          run(100);   // the platform coasts to rest
          int stood = height();
          run(2000);
          assertError("Motor driver does not answer");
          TEST_ASSERT_INT_WITHIN_MESSAGE(1, stood, height(), what.c_str());
          ended++;
        } else {
          TEST_ASSERT_TRUE_MESSAGE(until(atRest, 15000), what.c_str());
          if (ms <= 300) TEST_ASSERT_EQUAL_MESSAGE(IDLE, state(), what.c_str());
          went += state() == IDLE;
        }
        console("clear");
      }
    }
  }
  TEST_ASSERT_GREATER_THAN(40, went);
  TEST_ASSERT_GREATER_THAN(80, ended);
}

static void test_a_move_with_a_dead_bus_ends_before_it_starts() {
  boot();
  homeLift();
  for (World::Bus fault : {World::Bus::SILENT, World::Bus::STUCK}) {
    world.bus = fault;
    run(3000);
    TEST_ASSERT_EQUAL(IDLE, state());
    int stood = height();
    console("up");
    run(100);
    assertError("Motor driver does not answer");
    world.bus = World::Bus::GOOD;
    run(1000);
    TEST_ASSERT_EQUAL(stood, height());
    console("clear");
    console("up");
    run(1000);
    TEST_ASSERT_GREATER_THAN(stood + 200, height());
    console("down");
    TEST_ASSERT_TRUE(until(atRest, 15000));
    TEST_ASSERT_EQUAL_MESSAGE(IDLE, state(), motion.getErrorMessage());
  }
}

// Before 1.1.1 nobody looked at whether the driver takes a write. Should Wire always say no, although
// the driver hears everything, the lift moves as it did then.
static void test_a_driver_that_is_never_heard_to_answer_still_moves_the_lift() {
  world.mute = true;
  boot();
  homeLift();
  for (const char* move : {"up", "goto 900", "down"}) {
    console(move);
    TEST_ASSERT_TRUE(until(atRest, 15000));
    TEST_ASSERT_EQUAL_MESSAGE(IDLE, state(), motion.getErrorMessage());
  }
  TEST_ASSERT_TRUE(onLowerSwitch());
  console("up");
  run(700);
  world.run(MOTOR_FAILSAFE_MS + 100);
  run(1000);
  assertError("Firmware froze");
}

// Every speed reaches the driver as its own library sends it
static void test_the_drive_is_the_one_the_library_sends() {
  boot();
  SCMD library;
  library.settings.I2CAddress = 0x5D;
  for (int speed = -MOTOR_MAX_SPEED; speed <= MOTOR_MAX_SPEED; speed++) {
    library.setDrive(0, speed < 0, (uint8_t)abs(speed));
    uint8_t want = world.driver.reg[Driver::MA_DRIVE];
    motor.stop();
    TEST_ASSERT_EQUAL(0x80, world.driver.reg[Driver::MA_DRIVE]);
    motor.setSpeed(speed);
    TEST_ASSERT_EQUAL_MESSAGE(want, world.driver.reg[Driver::MA_DRIVE], std::to_string(speed).c_str());
  }
  motor.stop();
}

static void test_a_firmware_that_hangs_leaves_no_motor_running() {
  boot();
  homeLift();
  console("up");
  run(700);
  TEST_ASSERT_GREATER_THAN(0, drive());
  world.run(MOTOR_FAILSAFE_MS + 20);   // no loop() any more
  TEST_ASSERT_EQUAL(0, drive());
}

static void test_the_failsafe_never_cuts_into_a_move() {
  boot();
  world.driver.reg[Driver::FSAFE_FAULTS] = 0;
  homeLift();
  for (const char* line : {"up", "down", "goto 1500", "speed 60", "goto 2500", "down"}) {
    console(line);
    TEST_ASSERT_TRUE_MESSAGE(until(atRest, 30000), line);
    TEST_ASSERT_EQUAL_MESSAGE(IDLE, state(), line);
  }
  run(5000);
  TEST_ASSERT_EQUAL(0, world.driver.reg[Driver::FSAFE_FAULTS]);
}

// ---- a firmware that freezes for a moment -------------------------------------------

struct Frozen { const char* before; const char* move; uint32_t after; uint32_t freeze; };
static Frozen frozen;

// The firmware freezes in the middle of a move for longer than the driver waits, so the driver has
// stopped the motor. The move does not go on when the firmware does: a hand may be near the lift by
// then. It ends in ERROR, since a lift that is only stopped obeys the next "down", and DroidNet's
// show sends one twice a second.
static void test_a_move_ends_when_the_firmware_froze() {
  std::string what = std::string(frozen.move) + " frozen after " + std::to_string(frozen.after) + " ms";
  boot();
  if (*frozen.before) homeLift();
  console(frozen.before);
  TEST_ASSERT_TRUE(until(atRest, 15000));
  console("relay on");
  console(frozen.move);
  run(frozen.after);
  TEST_ASSERT_TRUE_MESSAGE(motion.isMoving() && drive() != 0, what.c_str());
  world.run(frozen.freeze);
  TEST_ASSERT_EQUAL_MESSAGE(0, drive(), what.c_str());
  world.watch();
  int stood = height();
  for (int i = 0; i < 8; i++) {
    run(400);
    console(i % 2 ? "down" : frozen.move);
    assertError("Firmware froze");
  }
  TEST_ASSERT_INT_WITHIN_MESSAGE(1, stood, lowest(), what.c_str());
  TEST_ASSERT_INT_WITHIN_MESSAGE(1, stood, highest(), what.c_str());
  console("clear");
  console("down");
  TEST_ASSERT_TRUE(until(atRest, 15000));
  TEST_ASSERT_EQUAL_MESSAGE(IDLE, state(), motion.getErrorMessage());
  TEST_ASSERT_TRUE_MESSAGE(onLowerSwitch() && saysDown(), what.c_str());
}

// The same wherever in its work it froze: a motor that its driver has stopped gets no drive again.
static void test_it_ends_wherever_the_firmware_froze() {
  boot();
  homeLift();
  for (const char* move : {"up", "down", "goto 2400", "goto 300", "home"}) {
    for (World::At place : {World::At::ENCODER, World::At::BUS}) {
      for (int skip = 0; skip < 6; skip++) {
        std::string what = std::string(move) + (place == World::At::BUS ? ", write " : ", reading ") + std::to_string(skip);
        console(move);
        run(700);
        TEST_ASSERT_TRUE_MESSAGE(motion.isMoving(), what.c_str());
        world.freezeMs = MOTOR_FAILSAFE_MS + 200;
        world.freezeSkip = skip;
        world.freezeAt = place;
        TEST_ASSERT_TRUE_MESSAGE(until([] { return world.freezeAt == World::At::NOWHERE; }, 1500), what.c_str());
        // Frozen in the write of a drive, that one still goes out, for one pass
        if (place == World::At::BUS) pass();
        TEST_ASSERT_EQUAL_MESSAGE(ERROR, state(), what.c_str());
        TEST_ASSERT_EQUAL_MESSAGE(0, drive(), what.c_str());
        assertError("Firmware froze");
        console("clear");
        // Back to the end this move starts from
        console(strcmp(move, "down") == 0 || strcmp(move, "goto 300") == 0 ? "up" : "down");
        TEST_ASSERT_TRUE(until(atRest, 30000));
        TEST_ASSERT_EQUAL_MESSAGE(IDLE, state(), motion.getErrorMessage());
      }
    }
    if (strcmp(move, "up") == 0 || strcmp(move, "goto 2400") == 0) {   // the next one goes down
      console("up");
      TEST_ASSERT_TRUE(until(atRest, 30000));
    }
  }
}

// Shorter hold-ups (the flash being erased for a setting) change nothing. In between the check comes
// first: the driver's clock is its own, and counts in steps of 10 ms.
static void test_only_a_freeze_the_driver_may_have_noticed_ends_a_move() {
  boot();
  homeLift();
  bool ended = false, went = false;
  for (uint32_t freeze = 0; freeze < MOTOR_FAILSAFE_MS + 60; freeze += 7) {
    console("up");
    run(600);
    uint32_t silence = world.driver.quietMs + freeze;
    world.run(freeze);
    pass();
    char what[40];
    snprintf(what, sizeof(what), "%lu ms without a write", (unsigned long)silence);
    if (silence >= MOTOR_FAILSAFE_MS - 10) {
      TEST_ASSERT_EQUAL_MESSAGE(ERROR, state(), what);
      ended = true;
    } else if (silence <= MOTOR_FAILSAFE_MS - 50) {
      TEST_ASSERT_EQUAL_MESSAGE(MANUAL_UP, state(), what);
      went = true;
    }
    console("clear");
    TEST_ASSERT_TRUE(until(atRest, 15000));
    console("down");
    TEST_ASSERT_TRUE(until(atRest, 15000));
    TEST_ASSERT_EQUAL_MESSAGE(IDLE, state(), what);
  }
  TEST_ASSERT_TRUE(ended && went);
}

static void test_a_freeze_at_rest_ends_nothing() {
  boot();
  homeLift();
  for (const char* move : {"up", "goto 700", "home", "down"}) {
    world.run(5000);
    console(move);
    TEST_ASSERT_TRUE(until(atRest, 30000));
    TEST_ASSERT_EQUAL_MESSAGE(IDLE, state(), motion.getErrorMessage());
  }
  TEST_ASSERT_TRUE(onLowerSwitch());
}

// Only the driver lost its power for a moment: it comes back with its outputs off and no failsafe.
static void test_a_driver_that_restarted_works_again_at_the_next_move() {
  boot();
  homeLift();
  world.driver.powerOn();
  run(300);
  console("up");
  TEST_ASSERT_TRUE(until(atRest, 15000));
  TEST_ASSERT_EQUAL_MESSAGE(IDLE, state(), motion.getErrorMessage());
  TEST_ASSERT_GREATER_THAN(travel() - 80, height());
  console("down");
  run(500);
  world.driver.powerOn();   // in the middle of a move: it ends in ERROR, and the next one works
  TEST_ASSERT_TRUE(until([] { return state() == ERROR; }, 1000));
  assertError("Motor stalled");
  console("clear");
  console("down");
  TEST_ASSERT_TRUE(until(atRest, 15000));
  TEST_ASSERT_EQUAL(IDLE, state());
  TEST_ASSERT_TRUE(onLowerSwitch());
  TEST_ASSERT_NOT_EQUAL(0, world.driver.reg[Driver::FSAFE_TIME]);
}

static void test_a_driver_switched_off_by_hand_stays_off() {
  boot();
  homeLift();
  console("disable");
  for (const char* move : {"up", "down", "home"}) {
    console(move);
    TEST_ASSERT_TRUE(until(atRest, 2000));
    assertError("Motor stalled");
    TEST_ASSERT_EQUAL(0, world.driver.reg[Driver::ENABLE]);
    console("clear");
  }
  console("enable");
  homeLift();
}

// The driver's failsafe restarts its I2C port now and then while an ESP32 boots: one missed answer
// must not leave the lift without a motor until somebody restarts it.
static void test_a_driver_that_misses_the_first_question_is_found() {
  world.bus = World::Bus::SILENT;
  world.eachMs.push_back([] { if (world.ms == 1015) world.bus = World::Bus::GOOD; });
  boot();
  TEST_ASSERT_EQUAL_MESSAGE(IDLE, state(), motion.getErrorMessage());
  homeLift();
}

// Before an update over the mesh the driver must say that it is off. No answer is not a yes,
// whatever the library makes of it.
static void test_the_driver_is_off_only_when_it_says_so() {
  boot();
  homeLift();
  TEST_ASSERT_TRUE(motor.maintDisableConfirmed());
  TEST_ASSERT_EQUAL(0, world.driver.reg[Driver::ENABLE]);
  motor.maintRestore();
  TEST_ASSERT_EQUAL(1, world.driver.reg[Driver::ENABLE]);
  world.garbage = 0x00;
  for (World::Bus fault : {World::Bus::SILENT, World::Bus::STUCK}) {
    world.bus = fault;
    TEST_ASSERT_FALSE(motor.maintDisableConfirmed());
  }
  world.bus = World::Bus::GOOD;
  world.loseWrites = 5;   // the stop and the "off" of two tries
  TEST_ASSERT_TRUE(motor.maintDisableConfirmed());
}

// Switched off for an update or for maintenance, no move switches it on.
static void test_no_move_switches_on_a_driver_held_off() {
  boot();
  homeLift();
  motor.maintDisable();
  console("up");
  TEST_ASSERT_TRUE(until(atRest, 2000));
  assertError("Motor stalled");
  TEST_ASSERT_EQUAL(0, world.driver.reg[Driver::ENABLE]);
  motor.maintRestore();
  console("clear");
  world.driver.powerOn();   // given back: a move looks after a restarted driver again
  console("up");
  TEST_ASSERT_TRUE(until(atRest, 15000));
  TEST_ASSERT_GREATER_THAN(travel() - 80, height());
}

void runMotionTests() {
  RUN_FRESH(test_power_up_moves_nothing);
  RUN_FRESH(test_a_motor_left_running_by_a_reset_stops_first);
  RUN_FRESH(test_home_from_the_bottom);
  RUN_FRESH(test_home_from_half_way);
  RUN_FRESH(test_home_from_the_upper_switch_backs_off_and_finds_it_again);
  RUN_FRESH(test_up_stops_at_the_soft_limit_short_of_the_switch);
  RUN_FRESH(test_up_before_homing_homes_first);
  RUN_FRESH(test_down_ends_on_the_lower_switch);
  RUN_FRESH(test_down_before_homing_ends_on_the_lower_switch_not_homed);
  RUN_FRESH(test_goto_reaches_its_target_both_ways);
  RUN_FRESH(test_goto_outside_the_soft_limits_is_refused);
  RUN_FRESH(test_every_move_ends_on_the_switch_ahead);
  RUN_FRESH(test_turning_round_pauses_the_motor);
  RUN_FRESH(test_stop_cuts_the_motor_and_the_fan_at_once);
  RUN_FRESH(test_a_stop_the_driver_missed_is_sent_again);
  RUN_FRESH(test_a_jam_stops_the_motor_and_the_fan);
  RUN_FRESH(test_a_jam_on_the_way_down);
  RUN_FRESH(test_a_repeated_move_does_not_hide_a_jam);
  RUN_FRESH(test_a_repeated_raise_does_not_hide_a_jam_while_homing);
  RUN_FRESH(test_a_slider_dragged_for_a_minute_never_times_out);
  RUN_FRESH(test_error_refuses_every_move_until_it_is_cleared);
  RUN_FRESH(test_homing_past_a_dead_upper_switch_ends_on_the_end_stop);
  for (int at : {0, 1500, 2600}) {
    switchedOnAt = at;
    // Switched on raised, it knows the bottom to within about 450 counts only (docs/SERIAL_COMMANDS.md)
    for (wireOffAt = 2800; wireOffAt >= (at ? 800 : 300); wireOffAt -= 500) RUN_FRESH(test_homing_refuses_a_bottom_part_way_up);
    for (wireOffAt = 2700; wireOffAt >= 500; wireOffAt -= 1100) RUN_FRESH(test_a_homing_stopped_on_its_way_down_is_no_landing);
    RUN_FRESH(test_on_ordinary_evenings_the_answer_is_the_switch);
  }
  switchedOnAt = 0;
  wireOffAt = 430;   // risen from its lowest place, it knows its height better than "homing came from the top"
  RUN_FRESH(test_a_homing_stopped_on_its_way_down_is_no_landing);
  RUN_FRESH(test_trips_to_the_top_do_not_wear_the_height_away);
  RUN_FRESH(test_trips_onto_the_switch_do_not_add_up_to_a_height);
  for (uint32_t ms : {200, 15000}) { upperOffMs = ms; RUN_FRESH(test_after_a_false_top_a_raise_homes_it_again); }
  RUN_FRESH(test_a_loose_wire_near_where_it_was_switched_on_is_no_bottom);
  RUN_FRESH(test_a_travel_just_too_short_still_lands);
  for (int at : {0, 2600}) {
    switchedOnAt = at;
    for (bool homed : {false, true}) {
      homedFirst = homed;
      for (wireOffAt = 300; wireOffAt < 2800; wireOffAt += 800) RUN_FRESH(test_a_wire_that_comes_off_on_the_way_up_is_no_landing);
    }
  }
  RUN_FRESH(test_a_lower_wire_that_comes_off_on_the_way_down);
  RUN_FRESH(test_homing_refuses_a_top_part_way_up);
  RUN_FRESH(test_an_unplugged_upper_switch_never_lets_it_rise);
  RUN_FRESH(test_an_unplugged_lower_switch_stops_the_first_rise);
  RUN_FRESH(test_a_lower_switch_that_comes_unplugged_at_the_bottom_stops_the_next_rise);
  RUN_FRESH(test_a_landing_is_not_taken_for_a_rise);
  RUN_FRESH(test_down_past_a_dead_lower_switch_ends_in_error);
  RUN_FRESH(test_a_missed_lower_switch_stops_it_before_a_far_end_stop);
  RUN_FRESH(test_both_switches_pressed_is_a_wiring_fault);
  RUN_FRESH(test_homing_has_a_time_limit);
  RUN_FRESH(test_every_other_move_has_a_time_limit);
  RUN_FRESH(test_no_motor_driver_is_an_error_that_stays);
  RUN_FRESH(test_a_motor_the_lift_can_no_longer_reach_stops_by_itself);
  RUN_FRESH(test_a_move_never_goes_on_after_an_outage_of_the_bus);
  RUN_FRESH(test_a_move_with_a_dead_bus_ends_before_it_starts);
  RUN_FRESH(test_a_driver_that_is_never_heard_to_answer_still_moves_the_lift);
  RUN_FRESH(test_the_drive_is_the_one_the_library_sends);
  RUN_FRESH(test_a_firmware_that_hangs_leaves_no_motor_running);
  RUN_FRESH(test_the_failsafe_never_cuts_into_a_move);
  for (Frozen f : std::vector<Frozen>{{"down", "up", 700, 700}, {"up", "down", 700, 700}, {"down", "goto 2000", 700, 700},
                                      {"up", "goto 500", 700, 700}, {"down", "home", 700, 700}, {"down", "home", 7000, 700},
                                      {"", "up", 700, 700}, {"", "goto 1000", 7000, 700}, {"", "home", 7000, 60000},
                                      {"up", "down", 700, 5000}, {"down", "up", 700, 60000}}) {
    frozen = f;
    RUN_FRESH(test_a_move_ends_when_the_firmware_froze);
  }
  RUN_FRESH(test_it_ends_wherever_the_firmware_froze);
  RUN_FRESH(test_only_a_freeze_the_driver_may_have_noticed_ends_a_move);
  RUN_FRESH(test_a_freeze_at_rest_ends_nothing);
  RUN_FRESH(test_a_driver_that_restarted_works_again_at_the_next_move);
  RUN_FRESH(test_a_driver_switched_off_by_hand_stays_off);
  RUN_FRESH(test_a_driver_that_misses_the_first_question_is_found);
  RUN_FRESH(test_the_driver_is_off_only_when_it_says_so);
  RUN_FRESH(test_no_move_switches_on_a_driver_held_off);
}
