// Lines over the WCB mesh: what they do to the lift, and what it answers.
#include <WebServer.h>
#include "WcbPacket.h"
#include "WcbRterm.h"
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

// On purpose: a move that arrives in the same pass of loop() as a #HLS (about 10 ms) never runs, before
// the stop or behind it, whoever sent it. One that was already on its way must not start the lift again.
static void test_a_mesh_stop_drops_every_move_that_arrives_with_it() {
  Wcb wcb(1), other(2);
  bootWithMesh(wcb);
  for (Wcb* mover : {&wcb, &other}) {
    for (const char* move : {"#HLU", "#HLD", "#HLH", "#HLG1500"}) {
      for (const char* place : {"before", "behind", "between two of"}) {
        char what[64];
        snprintf(what, sizeof(what), "%s %s the #HLS, from WCB %d", move, place, mover == &wcb ? 1 : 2);
        wcb.say("#HLU");
        run(600);
        TEST_ASSERT_GREATER_THAN_MESSAGE(0, drive(), what);
        if (strcmp(place, "before") != 0) wcb.say("#HLS");
        mover->say(move);
        if (strcmp(place, "behind") != 0) wcb.say("#HLS");
        pass();
        TEST_ASSERT_EQUAL_MESSAGE(0, drive(), what);
        run(100);
        world.watch();
        run(1500);
        TEST_ASSERT_EQUAL_MESSAGE(STOPPED, state(), what);
        TEST_ASSERT_TRUE_MESSAGE(stillAndOff(), what);
        TEST_ASSERT_INT_WITHIN_MESSAGE(2, lowest(), highest(), what);
        TEST_ASSERT_TRUE_MESSAGE(motion.isHomed(), what);
        mover->say("#HLD");   // pressed again, it runs
        TEST_ASSERT_TRUE_MESSAGE(until([] { return state() == MANUAL_DOWN; }, 100), what);
        TEST_ASSERT_TRUE_MESSAGE(until(atRest, 15000), what);
        TEST_ASSERT_TRUE_MESSAGE(onLowerSwitch(), what);
      }
    }
  }
}

// The move has the last of the lift's 8 places, and the stop finds none
static void test_a_mesh_stop_drops_a_move_at_the_end_of_a_full_queue() {
  Wcb wcb(1), other(2);
  bootWithMesh(wcb);
  for (int i = 0; i < 4; i++) wcb.say("#HLP");
  for (int i = 0; i < 3; i++) other.say("#HLP");
  other.say("#HLU");
  wcb.say("#HLS");
  run(300);
  TEST_ASSERT_EQUAL(STOPPED, state());
  TEST_ASSERT_TRUE(stillAndOff());
  TEST_ASSERT_LESS_THAN(100, height());
}

// A permission to rise that arrives with a stop ends with it, the guard node's own too
static void test_a_permission_that_arrives_with_a_mesh_stop_ends_with_it() {
  Wcb guard(2);
  bootWithMesh(guard);
  guard.say("#HLAG2");
  run(100);
  guard.say("#HLS");
  guard.say("#HLA7,60,p,@");
  run(100);
  guard.say("#HLU");
  run(500);
  TEST_ASSERT_EQUAL(STOPPED, state());
  TEST_ASSERT_LESS_THAN(100, height());
  TEST_ASSERT_EQUAL_STRING("@V,q,1", guard.ask("#HLA8,60,q,@", "@V,q,").c_str());
  guard.say("#HLU");   // asked for again, it holds
  TEST_ASSERT_TRUE(until([] { return state() == MANUAL_UP; }, 500));
}

// The radio still hears while loop() is frozen. A #HLS that came then is a stop like any other; a move,
// the show's repeated #HLD above all, finds the lift in ERROR and does not start it again.
static void test_lines_that_arrive_while_the_firmware_is_frozen() {
  Wcb wcb(1);
  bootWithMesh(wcb);
  for (const char* line : {"#HLS", "#HLU", "#HLD", "#HLH", "#HLG300"}) {
    wcb.say("#HLU");
    TEST_ASSERT_TRUE_MESSAGE(until([] { return drive() > 0; }, 500), line);
    run(700);
    wcb.say(line);
    world.run(MOTOR_FAILSAFE_MS + 200);
    int stood = height();
    run(3000);
    TEST_ASSERT_EQUAL_MESSAGE(strcmp(line, "#HLS") == 0 ? STOPPED : ERROR, state(), line);
    TEST_ASSERT_INT_WITHIN_MESSAGE(1, stood, height(), line);
    if (state() == ERROR) {
      std::string status = wcb.ask("#HLQ", "#HL:STATUS");
      TEST_ASSERT_NOT_EQUAL_MESSAGE(std::string::npos, status.find("error=Firmware_froze_for_a_moment_-_move_ended"),
                                    status.c_str());
    }
    wcb.say("#HLX");
    wcb.say("#HLD");
    TEST_ASSERT_TRUE_MESSAGE(until([] { return state() == MANUAL_DOWN; }, 500), line);
    TEST_ASSERT_TRUE_MESSAGE(until(atRest, 15000), line);
    TEST_ASSERT_EQUAL_MESSAGE(IDLE, state(), line);
    TEST_ASSERT_TRUE_MESSAGE(onLowerSwitch(), line);
  }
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
  // The #HLD brings it down, and the reason comes with it
  do {
    TEST_ASSERT_EQUAL_STRING(";V,down,0", wcb.ask("#HLQDdown", ";V,").c_str());
  } while (state() == MANUAL_DOWN);
  TEST_ASSERT_LESS_THAN(0, height());
  std::string status = wcb.ask("#HLQ", "#HL:STATUS");
  TEST_ASSERT_NOT_EQUAL_MESSAGE(std::string::npos, status.find("limits=0,1"), status.c_str());
  TEST_ASSERT_NOT_EQUAL_MESSAGE(std::string::npos,
                                status.find("error=Motor_stalled_and_lower_switch_stuck_pressed_-_check_its_plug"), status.c_str());
}

// The wire comes off for good while homing lowers the lift, and somebody presses Clear and Lower
// without looking: the lines DroidNet's show writes then. It shuts its panel on a 1.
static void test_after_a_homing_cut_short_the_show_hears_not_down() {
  knownTravel(travel());   // homed on an earlier evening
  configureMesh();
  Wcb wcb(1);
  boot();
  wcb.say("#HLAG1");
  run(100);
  TEST_ASSERT_EQUAL_STRING("@V,p,1", wcb.ask("#HLA1,60,p,@", "@V,").c_str());
  wcb.say("#HLU");
  TEST_ASSERT_TRUE(until([] { return drive() < 0 && height() < 1500; }, 20000));
  world.lowerWire = World::Wire::OFF;
  run(60);
  while (state() != ERROR) TEST_ASSERT_EQUAL_STRING("@V,q,0", wcb.ask("#HLA1,0,q,@", "@V,").c_str());
  TEST_ASSERT_LESS_THAN(0, height());   // homing brought it down, and can't say so
  for (const char* line : {"#HLX", "#HLF0", "#HLX", "#HLD", "#HLD", "#HLD"}) {
    wcb.say(line);
    run(300);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("@V,q,0", wcb.ask("#HLA1,0,q,@", "@V,").c_str(), line);
    TEST_ASSERT_EQUAL_STRING_MESSAGE(";V,down,0", wcb.ask("#HLQDdown", ";V,").c_str(), line);
  }
  std::string status = wcb.ask("#HLQ", "#HL:STATUS");
  TEST_ASSERT_NOT_EQUAL_MESSAGE(std::string::npos,
                                status.find("error=Motor_stalled_and_lower_switch_stuck_pressed_-_check_its_plug"), status.c_str());
  // The wire mended, a Clear and a Raise home it, and the next Lower ends in a "down"
  world.lowerWire = World::Wire::GOOD;
  run(100);
  wcb.say("#HLX");
  run(100);
  TEST_ASSERT_EQUAL_STRING("@V,p,1", wcb.ask("#HLA2,60,p,@", "@V,").c_str());
  wcb.say("#HLU");
  TEST_ASSERT_TRUE(until([] { return state() == IDLE && motion.isHomed(); }, 45000));
  wcb.say("#HLD");
  TEST_ASSERT_TRUE(until([] { return state() == MANUAL_DOWN; }, 500));
  TEST_ASSERT_EQUAL_STRING("@V,q,0", wcb.ask("#HLA1,0,q,@", "@V,").c_str());
  TEST_ASSERT_TRUE(until([] { return state() == IDLE; }, 15000));
  TEST_ASSERT_TRUE(onLowerSwitch());
  TEST_ASSERT_EQUAL_STRING("@V,q,1", wcb.ask("#HLA1,0,q,@", "@V,").c_str());
}

// Homing met a false top (the upper switch's wire opened for a moment). The show's Lower can't end with a
// "down" then, but its next Raise, which clears no error, homes the lift, and the Lower after it does.
static void test_after_a_false_top_the_shows_raise_homes_the_lift() {
  knownTravel(travel());   // homed on an earlier evening
  configureMesh();
  Wcb wcb(1);
  boot();
  wcb.say("#HLAG1");
  run(100);
  TEST_ASSERT_EQUAL_STRING("@V,p,1", wcb.ask("#HLA1,60,p,@", "@V,").c_str());
  wcb.say("#HLU");
  TEST_ASSERT_TRUE(until([] { return height() > 1500; }, 20000));
  world.upperWire = World::Wire::OFF;
  run(200);
  world.upperWire = World::Wire::GOOD;
  TEST_ASSERT_TRUE(until([] { return state() == ERROR; }, 20000));
  run(300);
  for (const char* line : {"#HLF0", "#HLX", "#HLD", "#HLD", "#HLD"}) {
    wcb.say(line);
    run(300);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("@V,q,0", wcb.ask("#HLA1,0,q,@", "@V,").c_str(), line);
  }
  TEST_ASSERT_EQUAL_STRING("@V,p,1", wcb.ask("#HLA2,60,p,@", "@V,").c_str());
  wcb.say("#HLU");
  TEST_ASSERT_TRUE(until([] { return motion.isHomed() && state() == IDLE; }, 45000));
  wcb.say("#HLX");
  wcb.say("#HLD");
  TEST_ASSERT_TRUE(until([] { return state() == MANUAL_DOWN; }, 500));
  TEST_ASSERT_TRUE(until([] { return state() == IDLE; }, 15000));
  TEST_ASSERT_EQUAL_STRING("@V,q,1", wcb.ask("#HLA2,0,q,@", "@V,").c_str());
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

// ---- why it is not homed, and why it restarted (1.1.2) ---------------------------------------

// DroidNet reads #HL:STATUS and #HL:INFO to the end of the line and drops one with anything more on it
// (scripts/holofan_lift_link.py, 3.5.0), so both stay as they were and the rest goes in a line of its own
static void test_a_restart_says_why_and_the_status_line_stays_as_it_was() {
  world.resetReason = 9;
  configureMesh();
  boot();
  TEST_ASSERT_TRUE(printed("rst=9"));
  Wcb wcb(1);
  std::string status = wcb.ask("#HLQ", "#HL:STATUS");
  run(200);
  TEST_ASSERT_EQUAL_STRING("#HL:STATUS state=IDLE pos=0 target=0 homed=0 speed=128 limits=0,1 fan=0", status.c_str());
  std::string why = wcb.last("#HL:BOOT");
  TEST_ASSERT_EQUAL_STRING("#HL:BOOT rst=9 up=1 home=boot moved=0", why.c_str());
  std::string info = wcb.ask("#HLI", "#HL:INFO");
  run(200);
  TEST_ASSERT_EQUAL_STRING(" perm=0", info.substr(info.rfind(' ')).c_str());
  TEST_ASSERT_EQUAL_STRING("#HL:BOOT rst=9", wcb.last("#HL:BOOT").substr(0, 14).c_str());
}

// ... and as a console line to the first WCB that sends the lift anything, once: DroidNet logs those, and a
// restart that nobody watched (18:30 on 2026-12-29) is found there
static void test_the_first_wcb_to_speak_is_told_of_the_restart_once() {
  static std::vector<std::string> consoleTo1;
  world.resetReason = 9;
  configureMesh();
  boot();
  world.onAir.push_back([](const uint8_t* data, size_t len) {
    if (len != sizeof(wcb::RtermPacket)) return;
    const wcb::RtermPacket* p = (const wcb::RtermPacket*)data;
    if (p->packetType == wcb::PKT_RTERM && p->destId == 1) consoleTo1.push_back(std::string(p->text, p->textLen));
  });
  Wcb wcb(1);
  run(3000);
  TEST_ASSERT_EQUAL(0, consoleTo1.size());
  auto told = [] {
    int n = 0;
    for (const std::string& line : consoleTo1) n += line.find("(rst=9): the supply voltage dipped") != std::string::npos;
    return n;
  };
  wcb.ask("#HLQ", "#HL:STATUS");
  run(200);
  TEST_ASSERT_EQUAL(1, told());
  wcb.ask("#HLQ", "#HL:STATUS");
  run(200);
  TEST_ASSERT_EQUAL(1, told());
}

// Homed, the second line has nothing to say, and a lift that moves is asked several times a second
static void test_the_second_line_comes_only_at_rest_and_not_homed() {
  Wcb wcb(1);
  bootWithMesh(wcb);
  TEST_ASSERT_FALSE(wcb.ask("#HLQ", "#HL:STATUS").empty());
  run(200);
  TEST_ASSERT_EQUAL_STRING("", wcb.last("#HL:BOOT").c_str());
  run(1500);
  byHand(1571);
  std::string status = wcb.ask("#HLQ", "#HL:STATUS");
  TEST_ASSERT_NOT_EQUAL_MESSAGE(std::string::npos, status.find(" homed=0 "), status.c_str());
  run(200);
  std::string why = wcb.last("#HL:BOOT");
  TEST_ASSERT_NOT_EQUAL_MESSAGE(std::string::npos, why.find(" home=moved moved=7"), why.c_str());
  wcb.say("#HLD");
  TEST_ASSERT_TRUE(until([] { return state() == MANUAL_DOWN; }, 500));
  TEST_ASSERT_FALSE(wcb.ask("#HLQ", "#HL:STATUS").empty());
  run(200);
  TEST_ASSERT_EQUAL(MANUAL_DOWN, state());
  TEST_ASSERT_EQUAL_STRING("", wcb.last("#HL:BOOT").c_str());
}

// The guard: a height below the lift needs no permission, but one that homes first is a rise
static void test_after_a_hand_move_a_lower_height_needs_permission_too() {
  Wcb guard(2);
  bootWithMesh(guard);
  guard.say("#HLAG2");
  run(100);
  TEST_ASSERT_EQUAL_STRING("@V,a,1", guard.ask("#HLA7,60,a,@", "@V,a,").c_str());
  guard.say("#HLG1500");
  run(5000);
  guard.say("#HLA7,0,a,@");   // the permission ends
  run(1500);
  guard.say("#HLG1000");
  run(3000);
  TEST_ASSERT_INT_WITHIN(20, 1000, height());
  byHand(1900);
  TEST_ASSERT_FALSE(guard.ask("#HLG500", "#HL:REFUSED").empty());
  run(1000);
  TEST_ASSERT_INT_WITHIN(1, 1900, height());
  guard.say("#HLD");
  TEST_ASSERT_TRUE(until([] { return state() == MANUAL_DOWN; }, 500));
  TEST_ASSERT_TRUE(until(atRest, 15000));
  TEST_ASSERT_TRUE(onLowerSwitch());
}

void runMeshTests() {
  RUN_FRESH(test_a_restart_says_why_and_the_status_line_stays_as_it_was);
  RUN_FRESH(test_the_first_wcb_to_speak_is_told_of_the_restart_once);
  RUN_FRESH(test_the_second_line_comes_only_at_rest_and_not_homed);
  RUN_FRESH(test_after_a_hand_move_a_lower_height_needs_permission_too);
  RUN_FRESH(test_mesh_lines_move_the_lift);
  RUN_FRESH(test_a_mesh_stop_cuts_the_motor_and_the_fan_at_once);
  RUN_FRESH(test_a_mesh_stop_drops_the_moves_queued_before_it);
  RUN_FRESH(test_a_mesh_stop_drops_every_move_that_arrives_with_it);
  RUN_FRESH(test_a_mesh_stop_drops_a_move_at_the_end_of_a_full_queue);
  RUN_FRESH(test_a_permission_that_arrives_with_a_mesh_stop_ends_with_it);
  RUN_FRESH(test_a_mesh_stop_gets_through_a_full_queue);
  RUN_FRESH(test_lines_that_arrive_while_the_firmware_is_frozen);
  RUN_FRESH(test_the_mesh_cannot_move_a_lift_in_error);
  RUN_FRESH(test_the_answers_say_where_the_lift_is);
  RUN_FRESH(test_a_raised_lift_never_answers_down);
  RUN_FRESH(test_an_unplugged_lift_not_yet_homed_answers_not_down_after_it_rose);
  RUN_FRESH(test_after_a_homing_cut_short_the_show_hears_not_down);
  RUN_FRESH(test_after_a_false_top_the_shows_raise_homes_the_lift);
  RUN_FRESH(test_the_usb_bench_command_runs_mesh_lines);
  RUN_FRESH(test_a_radio_that_fails_at_power_up_is_tried_again);
  RUN_FRESH(test_the_radio_is_not_tried_while_the_lift_moves);
  RUN_FRESH(test_without_a_mesh_password_the_radio_stays_off);
  RUN_FRESH(test_back_from_maintenance_it_is_on_the_mesh_again);
  RUN_FRESH(test_maintenance_ends_on_the_mesh_without_the_retry);
  RUN_FRESH(test_maintenance_before_the_mesh_ever_ran);
}
