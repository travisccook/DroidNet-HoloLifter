#include <unity.h>
#include "MotionProfile.h"
#include "motion_config.h"

using namespace motionprofile;

void setUp() {}
void tearDown() {}

// The firmware's constants; cruise 255 unless a test says otherwise
static const uint8_t CRUISE = 255, FLOOR = MOTOR_APPROACH_SPEED, SAFE = MOTOR_HOMING_SPEED;
static const int32_t RAMP = DECEL_RAMP_COUNTS, DEADBAND = POSITION_DEADBAND;

// floor + (255 - floor) * d / ramp: the documented ramp
static uint8_t ramp(int32_t d) { return (uint8_t)(FLOOR + (int32_t)(255 - FLOOR) * d / RAMP); }

void test_full_cruise_outside_ramp() {
  TEST_ASSERT_EQUAL_UINT8(255, approachSpeed(10 * RAMP, CRUISE, FLOOR, RAMP));
  TEST_ASSERT_EQUAL_UINT8(255, approachSpeed(RAMP, CRUISE, FLOOR, RAMP));
}

void test_ramps_down_linearly_inside_ramp() {
  // halfway through the ramp: halfway between floor and cruise
  TEST_ASSERT_EQUAL_UINT8(ramp(RAMP / 2), approachSpeed(RAMP / 2, CRUISE, FLOOR, RAMP));
  TEST_ASSERT_TRUE(approachSpeed(RAMP / 3, CRUISE, FLOOR, RAMP) < approachSpeed(2 * RAMP / 3, CRUISE, FLOOR, RAMP));
}

void test_never_below_floor_before_stop_point() {
  // the old P-loop fell to ~23 here and stalled going up
  TEST_ASSERT_EQUAL_UINT8(ramp(1), approachSpeed(1, CRUISE, FLOOR, RAMP));
  TEST_ASSERT_TRUE(ramp(1) < FLOOR + 2);
  for (int32_t d = 1; d <= RAMP; d++)
    TEST_ASSERT_TRUE(approachSpeed(d, CRUISE, FLOOR, RAMP) >= FLOOR);
}

void test_zero_at_or_past_stop_point() {
  TEST_ASSERT_EQUAL_UINT8(0, approachSpeed(0, CRUISE, FLOOR, RAMP));
  TEST_ASSERT_EQUAL_UINT8(0, approachSpeed(-5, CRUISE, FLOOR, RAMP));
}

void test_low_cruise_is_never_exceeded() {
  const uint8_t slow = FLOOR + 30;
  TEST_ASSERT_EQUAL_UINT8(slow, approachSpeed(10 * RAMP, slow, FLOOR, RAMP));
  TEST_ASSERT_EQUAL_UINT8(slow, approachSpeed(RAMP / 3, slow, FLOOR, RAMP));  // ramp(RAMP/3) > slow
  // a cruise below the floor wins: the user's speed is the ceiling
  TEST_ASSERT_EQUAL_UINT8(FLOOR / 2, approachSpeed(5, FLOOR / 2, FLOOR, RAMP));
}

void test_zero_ramp_means_cruise_until_stop() {
  TEST_ASSERT_EQUAL_UINT8(255, approachSpeed(1, CRUISE, FLOOR, 0));
}

void test_goto_speed_sign_follows_direction() {
  TEST_ASSERT_EQUAL_INT16(255, gotoSpeed(10 * RAMP, +1, CRUISE, FLOOR, RAMP, DEADBAND));
  TEST_ASSERT_EQUAL_INT16(-255, gotoSpeed(-10 * RAMP, -1, CRUISE, FLOOR, RAMP, DEADBAND));
}

void test_goto_holds_floor_on_final_approach() {
  // 78 counts short going up: the bench stall point of the old loop
  TEST_ASSERT_TRUE(gotoSpeed(78, +1, CRUISE, FLOOR, RAMP, DEADBAND) >= FLOOR);
  TEST_ASSERT_TRUE(gotoSpeed(-78, -1, CRUISE, FLOOR, RAMP, DEADBAND) <= -FLOOR);
}

void test_goto_arrives_inside_deadband() {
  TEST_ASSERT_EQUAL_INT16(0, gotoSpeed(DEADBAND, +1, CRUISE, FLOOR, RAMP, DEADBAND));
  TEST_ASSERT_EQUAL_INT16(0, gotoSpeed(-DEADBAND, -1, CRUISE, FLOOR, RAMP, DEADBAND));
  TEST_ASSERT_EQUAL_INT16(0, gotoSpeed(0, +1, CRUISE, FLOOR, RAMP, DEADBAND));
}

void test_goto_never_reverses_after_crossing_target() {
  // overshot the target: arrive, do not hunt back
  TEST_ASSERT_EQUAL_INT16(0, gotoSpeed(-40, +1, CRUISE, FLOOR, RAMP, DEADBAND));
  TEST_ASSERT_EQUAL_INT16(0, gotoSpeed(40, -1, CRUISE, FLOOR, RAMP, DEADBAND));
}

void test_manual_unhomed_runs_at_safe_speed() {
  // before homing there are no soft limits: never the set speed (255)
  TEST_ASSERT_EQUAL_UINT8(SAFE, manualSpeed(false, 5000, 255, FLOOR, RAMP, SAFE));
  TEST_ASSERT_EQUAL_UINT8(SAFE, manualSpeed(false, -5, 255, FLOOR, RAMP, SAFE));
  // a set speed below the safe speed is kept
  TEST_ASSERT_EQUAL_UINT8(SAFE / 2, manualSpeed(false, 5000, SAFE / 2, FLOOR, RAMP, SAFE));
}

void test_manual_homed_ramps_to_soft_limit() {
  TEST_ASSERT_EQUAL_UINT8(255, manualSpeed(true, 10 * RAMP, 255, FLOOR, RAMP, SAFE));
  TEST_ASSERT_EQUAL_UINT8(ramp(RAMP / 2), manualSpeed(true, RAMP / 2, 255, FLOOR, RAMP, SAFE));
  TEST_ASSERT_EQUAL_UINT8(0, manualSpeed(true, 0, 255, FLOOR, RAMP, SAFE));
}

void test_v1_margin_doubles_on_load() {
  // config v1 applied the margin twice; v2 applies it once
  TEST_ASSERT_EQUAL_INT32(40, marginFromStored(1, 20));
  TEST_ASSERT_EQUAL_INT32(40, marginFromStored(2, 40));
  TEST_ASSERT_EQUAL_INT32(20, marginFromStored(2, 20));
}

void test_up_before_homing_homes_first() {
  // a closed panel may be above: never drive up blind
  TEST_ASSERT_TRUE(homeBeforeManual(+1, false));
  TEST_ASSERT_FALSE(homeBeforeManual(+1, true));
}

void test_down_never_homes_first() {
  // down runs slowly onto the lower switch instead
  TEST_ASSERT_FALSE(homeBeforeManual(-1, false));
  TEST_ASSERT_FALSE(homeBeforeManual(-1, true));
}

void test_target_in_range_is_inclusive() {
  TEST_ASSERT_TRUE(targetInRange(40, 40, 2945));
  TEST_ASSERT_TRUE(targetInRange(2945, 40, 2945));
  TEST_ASSERT_TRUE(targetInRange(1500, 40, 2945));
}

void test_target_outside_soft_limits_is_refused() {
  // a goto queued before homing is checked against the new limits
  TEST_ASSERT_FALSE(targetInRange(39, 40, 2945));
  TEST_ASSERT_FALSE(targetInRange(2946, 40, 2945));
  TEST_ASSERT_FALSE(targetInRange(-120, 40, 2945));
}

void test_both_switches_triggered_is_a_wiring_fault() {
  // NC switches: a broken wire or lost common GND reads triggered
  TEST_ASSERT_TRUE(wiringFault(true, true));
  TEST_ASSERT_FALSE(wiringFault(true, false));
  TEST_ASSERT_FALSE(wiringFault(false, true));
  TEST_ASSERT_FALSE(wiringFault(false, false));
}

void test_backoff_continues_while_on_upper_switch() {
  TEST_ASSERT_EQUAL_INT((int)Backoff::CONTINUE, (int)backoffStep(true, false, 10, HOMING_BACKOFF_MAX_COUNTS));
}

void test_backoff_done_when_upper_switch_releases() {
  TEST_ASSERT_EQUAL_INT((int)Backoff::DONE, (int)backoffStep(false, false, 10, HOMING_BACKOFF_MAX_COUNTS));
}

void test_backoff_faults_on_lower_switch() {
  // driving down onto the lower switch: the upper "trigger" was a fault
  TEST_ASSERT_EQUAL_INT((int)Backoff::FAULT_LOWER, (int)backoffStep(true, true, 10, HOMING_BACKOFF_MAX_COUNTS));
  TEST_ASSERT_EQUAL_INT((int)Backoff::FAULT_LOWER, (int)backoffStep(false, true, 10, HOMING_BACKOFF_MAX_COUNTS));
}

void test_backoff_faults_past_the_distance_cap() {
  TEST_ASSERT_EQUAL_INT((int)Backoff::FAULT_DISTANCE,
                        (int)backoffStep(true, false, HOMING_BACKOFF_MAX_COUNTS, HOMING_BACKOFF_MAX_COUNTS));
  TEST_ASSERT_EQUAL_INT((int)Backoff::CONTINUE,
                        (int)backoffStep(true, false, HOMING_BACKOFF_MAX_COUNTS - 1, HOMING_BACKOFF_MAX_COUNTS));
}

void test_backoff_cap_ignores_encoder_sign() {
  // an inverted encoder counts the back-off up instead of down
  TEST_ASSERT_EQUAL_INT((int)Backoff::FAULT_DISTANCE,
                        (int)backoffStep(true, false, -HOMING_BACKOFF_MAX_COUNTS, HOMING_BACKOFF_MAX_COUNTS));
  TEST_ASSERT_EQUAL_INT((int)Backoff::CONTINUE,
                        (int)backoffStep(true, false, -(HOMING_BACKOFF_MAX_COUNTS - 1), HOMING_BACKOFF_MAX_COUNTS));
}

void test_drive_write_on_change() {
  TEST_ASSERT_TRUE(driveWriteDue(0, 80, 0, MOTOR_REFRESH_MS));
  TEST_ASSERT_TRUE(driveWriteDue(80, -80, 0, MOTOR_REFRESH_MS));
}

void test_drive_write_refreshes_unchanged_speed() {
  // SCMD writes are fire-and-forget: re-send so a lost write is repaired
  TEST_ASSERT_FALSE(driveWriteDue(80, 80, MOTOR_REFRESH_MS - 1, MOTOR_REFRESH_MS));
  TEST_ASSERT_TRUE(driveWriteDue(80, 80, MOTOR_REFRESH_MS, MOTOR_REFRESH_MS));
}

void test_rest_stop_refreshes_periodically() {
  TEST_ASSERT_FALSE(restStopDue(MOTOR_REFRESH_MS - 1, 0, false, MOTOR_REFRESH_MS, REST_DRIFT_COUNTS));
  TEST_ASSERT_TRUE(restStopDue(MOTOR_REFRESH_MS, 0, false, MOTOR_REFRESH_MS, REST_DRIFT_COUNTS));
}

void test_rest_stop_now_on_drift_or_limit() {
  TEST_ASSERT_FALSE(restStopDue(0, REST_DRIFT_COUNTS, false, MOTOR_REFRESH_MS, REST_DRIFT_COUNTS));
  TEST_ASSERT_TRUE(restStopDue(0, REST_DRIFT_COUNTS + 1, false, MOTOR_REFRESH_MS, REST_DRIFT_COUNTS));
  TEST_ASSERT_TRUE(restStopDue(0, -(REST_DRIFT_COUNTS + 1), false, MOTOR_REFRESH_MS, REST_DRIFT_COUNTS));
  TEST_ASSERT_TRUE(restStopDue(0, 0, true, MOTOR_REFRESH_MS, REST_DRIFT_COUNTS));
}

void test_margin_range_with_known_travel() {
  // [SOFT_LIMIT_MARGIN_MIN, travel/2]: never at or past the switches
  TEST_ASSERT_TRUE(marginInRange(SOFT_LIMIT_MARGIN_MIN, 2985));
  TEST_ASSERT_TRUE(marginInRange(2985 / 2, 2985));
  TEST_ASSERT_FALSE(marginInRange(SOFT_LIMIT_MARGIN_MIN - 1, 2985));
  TEST_ASSERT_FALSE(marginInRange(0, 2985));
  TEST_ASSERT_FALSE(marginInRange(-200, 2985));
  TEST_ASSERT_FALSE(marginInRange(2985 / 2 + 1, 2985));
}

void test_margin_range_before_homing_uses_fixed_bounds() {
  // travel unknown: [SOFT_LIMIT_MARGIN_MIN, SOFT_LIMIT_MARGIN_MAX_UNHOMED]
  TEST_ASSERT_TRUE(marginInRange(SOFT_LIMIT_MARGIN_MAX_UNHOMED, 0));
  TEST_ASSERT_FALSE(marginInRange(SOFT_LIMIT_MARGIN_MAX_UNHOMED + 1, 0));
  TEST_ASSERT_FALSE(marginInRange(100000, 0));
  TEST_ASSERT_FALSE(marginInRange(0, 0));
}

void test_margin_clamped_into_range() {
  TEST_ASSERT_EQUAL_INT32(SOFT_LIMIT_MARGIN_MIN, clampMargin(0, 2985));
  TEST_ASSERT_EQUAL_INT32(SOFT_LIMIT_MARGIN_MIN, clampMargin(-200, 2985));
  TEST_ASSERT_EQUAL_INT32(2985 / 2, clampMargin(100000, 2985));
  TEST_ASSERT_EQUAL_INT32(60, clampMargin(60, 2985));
  TEST_ASSERT_EQUAL_INT32(SOFT_LIMIT_MARGIN_MIN, clampMargin(20, 0));   // corrupt/old value before homing
}

void test_loaded_margin_only_clamped_to_minimum_before_homing() {
  // the 500 cap is for #HLM before homing only; homing enforces travel/2
  TEST_ASSERT_EQUAL_INT32(700, clampMargin(700, 0));                    // homed #HLM700, after a reboot
  TEST_ASSERT_EQUAL_INT32(700, clampMargin(clampMargin(700, 0), 2985)); // ...survives homing
  TEST_ASSERT_EQUAL_INT32(600, clampMargin(marginFromStored(1, 300), 0)); // v1 300 doubled, not cut to 500
  TEST_ASSERT_EQUAL_INT32(2985 / 2, clampMargin(clampMargin(100000, 0), 2985));
}

void test_limit_blocks_commanded_direction() {
  // by the commanded direction, so the first tick never drives into a switch
  TEST_ASSERT_TRUE(limitBlocks(+1, true, false));
  TEST_ASSERT_TRUE(limitBlocks(-1, false, true));
  TEST_ASSERT_FALSE(limitBlocks(+1, false, true));   // moving away from the lower switch
  TEST_ASSERT_FALSE(limitBlocks(-1, true, false));   // moving away from the upper switch
  TEST_ASSERT_FALSE(limitBlocks(0, true, true));
}

void test_reversal_pauses_after_recent_opposite_drive() {
  TEST_ASSERT_EQUAL_UINT32(REVERSAL_PAUSE_MS, reversalPauseMs(+1, 0, -80, REVERSAL_PAUSE_MS));
  TEST_ASSERT_EQUAL_UINT32(REVERSAL_PAUSE_MS - 30, reversalPauseMs(-1, 30, 255, REVERSAL_PAUSE_MS));
}

void test_no_pause_same_direction_stop_or_settled() {
  TEST_ASSERT_EQUAL_UINT32(0, reversalPauseMs(+1, 0, 80, REVERSAL_PAUSE_MS));     // same direction
  TEST_ASSERT_EQUAL_UINT32(0, reversalPauseMs(+1, 0, 0, REVERSAL_PAUSE_MS));      // stopping
  TEST_ASSERT_EQUAL_UINT32(0, reversalPauseMs(0, 0, -80, REVERSAL_PAUSE_MS));     // never driven
  TEST_ASSERT_EQUAL_UINT32(0, reversalPauseMs(+1, REVERSAL_PAUSE_MS, -80, REVERSAL_PAUSE_MS));  // coasted out
}

void test_speed_clamped_to_approach_floor() {
  // below the approach speed the lift stalls uphill
  TEST_ASSERT_EQUAL_UINT8(MOTOR_APPROACH_SPEED, clampSpeed(0));
  TEST_ASSERT_EQUAL_UINT8(MOTOR_APPROACH_SPEED, clampSpeed(20));
  TEST_ASSERT_EQUAL_UINT8(MOTOR_APPROACH_SPEED, clampSpeed(-5));
  TEST_ASSERT_EQUAL_UINT8(128, clampSpeed(128));
  TEST_ASSERT_EQUAL_UINT8(MOTOR_MAX_SPEED, clampSpeed(255));
  TEST_ASSERT_EQUAL_UINT8(MOTOR_MAX_SPEED, clampSpeed(300));   // not truncated to 44
}

void test_backoff_start_kept_until_switch_releases() {
  // re-homing (#HLH, stop + #HLH) mid back-off must not restart the cap
  TEST_ASSERT_EQUAL_INT32(2900, backoffStart(true, 2900, 2800));
  TEST_ASSERT_EQUAL_INT32(2800, backoffStart(false, 2900, 2800));
}

void test_homing_travel_must_be_nearly_the_whole_lift() {
  // a lower wire that opens part-way up makes stage 1 "find" the lower switch there
  TEST_ASSERT_FALSE(travelPlausible(0, 2990));
  TEST_ASSERT_FALSE(travelPlausible(1500, 2990));
  TEST_ASSERT_FALSE(travelPlausible(2690, 2990));
  // good homings on the lift: 2,990 at first, 2,936 and about 2,876 later
  TEST_ASSERT_TRUE(travelPlausible(2876, 2990));
  TEST_ASSERT_TRUE(travelPlausible(2990, 2876));
  // none known: another lift may be shorter (1.1.1 refused any under 2,700)
  TEST_ASSERT_TRUE(travelPlausible(1000, 0));
  TEST_ASSERT_TRUE(travelPlausible(HOMING_TRAVEL_MIN_COUNTS, 0));
  TEST_ASSERT_FALSE(travelPlausible(HOMING_TRAVEL_MIN_COUNTS - 1, 0));
  TEST_ASSERT_FALSE(travelPlausible(0, 0));
  // the soft limits need room for both margins inside any travel accepted
  TEST_ASSERT_TRUE(HOMING_TRAVEL_MIN_COUNTS >= 2 * SOFT_LIMIT_MARGIN_MIN);
}

// ---- #HLD ends on the lower switch (1.0.3) ----------------------------------
// Before 1.0.3 a homed #HLD stopped at the lower soft limit, a margin above
// the point where homing zeroed the position on the lower switch, so the
// switch was open there and #HLQD answered 0 after every homed down.

static const uint8_t SEEK = MOTOR_HOMING_DOWN_SPEED;
static const int32_t SWITCH_POS = 0;                          // HOME_OFFSET_COUNTS
static const int32_t SOFT_LOWER = SWITCH_POS + SOFT_LIMIT_MARGIN;

void test_manual_down_homed_slows_to_seek_speed_before_soft_limit() {
  TEST_ASSERT_EQUAL_UINT8(255, manualDownSpeed(true, 10 * RAMP, 255, SEEK, RAMP));
  TEST_ASSERT_TRUE(manualDownSpeed(true, RAMP / 2, 255, SEEK, RAMP) < 255);
  for (int32_t d = 1; d <= RAMP; d++)
    TEST_ASSERT_TRUE(manualDownSpeed(true, d, 255, SEEK, RAMP) >= SEEK);
  TEST_ASSERT_EQUAL_UINT8(SEEK, manualDownSpeed(true, 1, 255, SEEK, RAMP));
}

void test_manual_down_homed_runs_on_below_soft_limit() {
  // at or below the soft limit: on at the homing-down speed, not 0
  TEST_ASSERT_EQUAL_UINT8(SEEK, manualDownSpeed(true, 0, 255, SEEK, RAMP));
  TEST_ASSERT_EQUAL_UINT8(SEEK, manualDownSpeed(true, -SOFT_LIMIT_MARGIN, 255, SEEK, RAMP));
  TEST_ASSERT_EQUAL_UINT8(SEEK, manualDownSpeed(true, -1000, 255, SEEK, RAMP));
}

void test_manual_down_unhomed_runs_at_seek_speed() {
  TEST_ASSERT_EQUAL_UINT8(SEEK, manualDownSpeed(false, 5000, 255, SEEK, RAMP));
  TEST_ASSERT_EQUAL_UINT8(SEEK, manualDownSpeed(false, 0, 255, SEEK, RAMP));
  TEST_ASSERT_EQUAL_UINT8(SEEK, manualDownSpeed(false, -5, 255, SEEK, RAMP));
}

void test_manual_down_never_above_set_speed() {
  const uint8_t slow = MOTOR_APPROACH_SPEED;   // the lowest #HLV, below SEEK
  TEST_ASSERT_TRUE(slow < SEEK);
  TEST_ASSERT_EQUAL_UINT8(slow, manualDownSpeed(true, 10 * RAMP, slow, SEEK, RAMP));
  TEST_ASSERT_EQUAL_UINT8(slow, manualDownSpeed(true, 1, slow, SEEK, RAMP));
  TEST_ASSERT_EQUAL_UINT8(slow, manualDownSpeed(true, -5, slow, SEEK, RAMP));
  TEST_ASSERT_EQUAL_UINT8(slow, manualDownSpeed(false, 5000, slow, SEEK, RAMP));
}

// A travel as homing measures it on a lift (switch to switch, counted down)
static const int32_t TRAVEL = 2985;

// From the top all the way to the overrun guard the drive never drops to 0:
// only the lower switch (or the guard) ends a homed #HLD.
void test_manual_down_homed_never_stops_short_of_the_switch() {
  const int32_t tol = driftTolerance(TRAVEL);
  for (int32_t pos = 3000; pos >= SWITCH_POS - tol; pos--) {
    TEST_ASSERT_TRUE(manualDownSpeed(true, pos - SOFT_LOWER, 128, SEEK, RAMP) > 0);
    TEST_ASSERT_FALSE(lowerSwitchMissed(pos, SWITCH_POS, tol));
  }
}

// ---- The counted position drifts (1.1.0) -------------------------------------
// On a lift, up moves counted 25-50 fewer counts than down moves over the same
// distance, so the position read at the lower switch fell by about that much
// on every trip. The fixed 40-count overrun check of 1.0.3 then stopped normal
// descents in ERROR with the switch pressed 45-50 counts below where homing
// found it. The tolerance now grows with the measured travel.

void test_drift_tolerance_is_a_twentieth_of_the_travel() {
  TEST_ASSERT_EQUAL_INT32(20, DRIFT_TOLERANCE_TRAVEL_DIV);
  TEST_ASSERT_EQUAL_INT32(TRAVEL / 20, driftTolerance(TRAVEL));   // 149
  TEST_ASSERT_EQUAL_INT32(500, driftTolerance(10000));
}

void test_drift_tolerance_never_below_the_fixed_overrun() {
  TEST_ASSERT_EQUAL_INT32(LOWER_SWITCH_OVERRUN_COUNTS, driftTolerance(0));    // not homed
  TEST_ASSERT_EQUAL_INT32(LOWER_SWITCH_OVERRUN_COUNTS, driftTolerance(-5));
  TEST_ASSERT_EQUAL_INT32(LOWER_SWITCH_OVERRUN_COUNTS, driftTolerance(2 * SOFT_LIMIT_MARGIN_MIN));
  TEST_ASSERT_EQUAL_INT32(LOWER_SWITCH_OVERRUN_COUNTS,
                          driftTolerance(LOWER_SWITCH_OVERRUN_COUNTS * DRIFT_TOLERANCE_TRAVEL_DIV + 19));
  TEST_ASSERT_EQUAL_INT32(LOWER_SWITCH_OVERRUN_COUNTS + 1,
                          driftTolerance((LOWER_SWITCH_OVERRUN_COUNTS + 1) * DRIFT_TOLERANCE_TRAVEL_DIV));
}

// The descents that ended in ERROR: the switch pressed 45-50 counts (and up
// to 60) below where homing found it is a drifted count, not a missed switch.
void test_a_drifted_descent_is_not_a_missed_switch() {
  const int32_t tol = driftTolerance(TRAVEL);
  for (int32_t pos = SWITCH_POS; pos >= SWITCH_POS - 60; pos--)
    TEST_ASSERT_FALSE(lowerSwitchMissed(pos, SWITCH_POS, tol));
  TEST_ASSERT_TRUE(lowerSwitchMissed(SWITCH_POS - 41, SWITCH_POS, LOWER_SWITCH_OVERRUN_COUNTS));  // 1.0.3 did
}

// A switch that never reads pressed is still caught, just past the tolerance
void test_a_dead_lower_switch_is_still_caught() {
  const int32_t tol = driftTolerance(TRAVEL);
  TEST_ASSERT_FALSE(lowerSwitchMissed(SWITCH_POS - tol, SWITCH_POS, tol));
  TEST_ASSERT_TRUE(lowerSwitchMissed(SWITCH_POS - tol - 1, SWITCH_POS, tol));
  TEST_ASSERT_TRUE(lowerSwitchMissed(SWITCH_POS - 1000, SWITCH_POS, tol));
}

// A homed #HLD that runs onto the lower switch takes the switch as the
// position reference again, as homing did: the drift never outlives a trip.
void test_landing_on_the_lower_switch_rezeroes() {
  const int32_t tol = driftTolerance(TRAVEL), band = LOWER_SWITCH_REZERO_ABOVE_COUNTS;
  TEST_ASSERT_TRUE(rezeroAtLowerSwitch(true, -49, SWITCH_POS));   // the drifted landings
  TEST_ASSERT_TRUE(rezeroAtLowerSwitch(true, -23, SWITCH_POS));
  TEST_ASSERT_TRUE(rezeroAtLowerSwitch(true, SWITCH_POS, SWITCH_POS));
  TEST_ASSERT_TRUE(rezeroAtLowerSwitch(true, SWITCH_POS + 3, SWITCH_POS));   // a re-anchored descent
  TEST_ASSERT_TRUE(rezeroAtLowerSwitch(true, SWITCH_POS + band, SWITCH_POS));
  // below the overrun line, the raw pin was already pressed (debouncing): the
  // check let it land, so it counts
  TEST_ASSERT_TRUE(rezeroAtLowerSwitch(true, SWITCH_POS - tol - 15, SWITCH_POS));
  TEST_ASSERT_TRUE(rezeroAtLowerSwitch(true, 140, 100));             // measured from switchPos
}

// Pressed far above where homing found it: a broken or unplugged lower wire
// (it reads pressed), not the switch. The position is kept.
void test_lower_switch_pressed_far_above_keeps_the_position() {
  TEST_ASSERT_FALSE(rezeroAtLowerSwitch(true, SWITCH_POS + LOWER_SWITCH_REZERO_ABOVE_COUNTS + 1, SWITCH_POS));
  TEST_ASSERT_FALSE(rezeroAtLowerSwitch(true, 1500, SWITCH_POS));
  TEST_ASSERT_FALSE(rezeroAtLowerSwitch(true, 141, 100));
}

// The band above home: fixed, no wider than the smallest overrun allowance,
// and under the 100-count margin of a bottom check on the position (a lift
// re-zeroed from inside the band was within that margin anyway).
void test_the_band_above_home_is_small_and_fixed() {
  TEST_ASSERT_TRUE(LOWER_SWITCH_REZERO_ABOVE_COUNTS >= 0);
  TEST_ASSERT_TRUE(LOWER_SWITCH_REZERO_ABOVE_COUNTS <= LOWER_SWITCH_OVERRUN_COUNTS);
  TEST_ASSERT_TRUE(LOWER_SWITCH_REZERO_ABOVE_COUNTS < 100);
}

// The drift makes the lower switch read BELOW home (up moves count short),
// never above it, so only a few counts above home are a landing. A switch
// pressed higher is a broken or flickering wire however far the lift has
// risen since the last reference: the position is kept, so a bottom check
// on it (pos within 100 counts) still sees a raised lift. The allowance for
// the drift grows with the rise (about 190 counts after one full raise, 440
// after that and 5,000 counts of gotos, 1,500 after ten full sweeps); the
// band above home does not.
void test_lower_switch_pressed_above_the_band_keeps_the_position_at_any_rise() {
  const int32_t rises[] = {0, TRAVEL, TRAVEL + 5000, 10 * 2 * TRAVEL, 50000, INT32_MAX};
  const int32_t pressedAt[] = {SWITCH_POS + LOWER_SWITCH_REZERO_ABOVE_COUNTS + 1, 180, 400, 1400, 2900};
  for (int32_t rise : rises) {
    const int32_t allowance = driftAllowance(TRAVEL, rise);
    TEST_ASSERT_TRUE(allowance > LOWER_SWITCH_REZERO_ABOVE_COUNTS);
    for (int32_t pos : pressedAt) {
      TEST_ASSERT_FALSE(lowerSwitchMissed(pos, SWITCH_POS, allowance));   // the #HLD stops on it
      TEST_ASSERT_FALSE(rezeroAtLowerSwitch(true, pos, SWITCH_POS));      // and keeps the position
    }
    // below home the allowance still decides how far a landing may be
    TEST_ASSERT_FALSE(lowerSwitchMissed(SWITCH_POS - allowance, SWITCH_POS, allowance));
    TEST_ASSERT_TRUE(rezeroAtLowerSwitch(true, SWITCH_POS - allowance, SWITCH_POS));
  }
}

// A #HLD that starts on the switch (pressed before the move) meets no new
// reference: the lift is where the last landing left it, coast included.
void test_a_down_that_starts_on_the_switch_keeps_the_position() {
  TEST_ASSERT_FALSE(rezeroAtLowerSwitch(false, -8, SWITCH_POS));
  TEST_ASSERT_FALSE(rezeroAtLowerSwitch(false, -49, SWITCH_POS));
  TEST_ASSERT_FALSE(rezeroAtLowerSwitch(false, SWITCH_POS, SWITCH_POS));
}

// 50 counts lost on every trip: with the re-zero no landing is ever more than
// one trip's drift away, where without it the fourth trip crosses the line.
void test_rezero_keeps_the_drift_to_one_trip() {
  const int32_t tol = driftTolerance(TRAVEL), perTrip = 50;
  int32_t onSwitch = SWITCH_POS;   // counted position where the lift last met the switch
  for (int trip = 0; trip < 20; trip++) {
    int32_t landing = onSwitch - perTrip;
    TEST_ASSERT_FALSE(lowerSwitchMissed(landing, SWITCH_POS, tol));
    onSwitch = rezeroAtLowerSwitch(true, landing, SWITCH_POS) ? SWITCH_POS : landing;
  }
  TEST_ASSERT_TRUE(lowerSwitchMissed(SWITCH_POS - 4 * perTrip, SWITCH_POS, tol));
}

// ---- #HLX after "Lower switch did not trigger" (1.1.0) -----------------------
// 1.0.3 kept homing through #HLX. A lift that had stopped in that ERROR just
// short of its switch, already past the overrun line, re-entered it on every
// later #HLD without moving: it could not be lowered onto its switch until a
// reboot dropped homing. Clearing that ERROR now drops homing itself.

void test_clearing_a_missed_lower_switch_drops_homing() {
  TEST_ASSERT_FALSE(homedAfterClear(true, true));
  TEST_ASSERT_FALSE(homedAfterClear(false, true));
}

void test_clearing_any_other_error_keeps_homing() {
  TEST_ASSERT_TRUE(homedAfterClear(true, false));    // a stall, a timeout, ... (as in 1.0.3)
  TEST_ASSERT_FALSE(homedAfterClear(false, false));  // never homes by itself
}

// The stranded lift: 50 counts below home, its switch open. Homed, every #HLD
// was a missed switch at once; after the clear it runs un-homed: no overrun
// check, at the homing-down speed, onto the switch (which zeroes the position
// there). Up still homes first, through the guard's gate like any #HLU.
void test_after_the_clear_down_runs_onto_the_switch_and_up_homes_first() {
  TEST_ASSERT_TRUE(lowerSwitchMissed(-50, SWITCH_POS, LOWER_SWITCH_OVERRUN_COUNTS));   // 1.0.3: refused at once
  const bool homed = homedAfterClear(true, true);
  TEST_ASSERT_EQUAL_UINT8(SEEK, manualDownSpeed(homed, -50 - SOFT_LOWER, 255, SEEK, RAMP));
  TEST_ASSERT_FALSE(homeBeforeManual(-1, homed));
  TEST_ASSERT_TRUE(homeBeforeManual(+1, homed));
}

// ---- A homed #HLU that runs onto the upper switch (1.1.0) --------------------
// Raises from a drifted position met the upper switch 46-71 counts below where
// homing found it (6-31 short of the soft limit), and the descent after each
// counted within a few counts of homing's travel. The switch is a reference
// too: there the position becomes HOME_OFFSET_COUNTS + travel again.

static const int32_t TOP = SWITCH_POS + TRAVEL;   // where homing found the upper switch

void test_raise_onto_the_upper_switch_reanchors() {
  const int32_t tol = driftTolerance(TRAVEL);
  TEST_ASSERT_TRUE(reanchorAtUpperSwitch(true, TOP - 48, TOP, tol));   // the drifted raises
  TEST_ASSERT_TRUE(reanchorAtUpperSwitch(true, TOP - 71, TOP, tol));
  TEST_ASSERT_TRUE(reanchorAtUpperSwitch(true, TOP, TOP, tol));
  TEST_ASSERT_TRUE(reanchorAtUpperSwitch(true, TOP - tol, TOP, tol));
  TEST_ASSERT_TRUE(reanchorAtUpperSwitch(true, TOP + 10, TOP, tol));
}

// Pressed far below where homing found it: a broken or unplugged upper wire
// reads pressed anywhere. The position is kept.
void test_upper_switch_pressed_far_below_keeps_the_position() {
  const int32_t tol = driftTolerance(TRAVEL);
  TEST_ASSERT_FALSE(reanchorAtUpperSwitch(true, TOP - tol - 1, TOP, tol));
  TEST_ASSERT_FALSE(reanchorAtUpperSwitch(true, 1500, TOP, tol));
}

void test_an_up_that_starts_on_the_switch_keeps_the_position() {
  const int32_t tol = driftTolerance(TRAVEL);
  TEST_ASSERT_FALSE(reanchorAtUpperSwitch(false, TOP - 48, TOP, tol));
  TEST_ASSERT_FALSE(reanchorAtUpperSwitch(false, TOP, TOP, tol));
}

// A descent that counts homing's travel from the switch: re-anchored, it lands
// at home; without, it inherits the raise's shortfall (past 1.0.3's 40).
void test_reanchored_descent_lands_at_home() {
  const int32_t tol = driftTolerance(TRAVEL), counted = TRAVEL - 3, raisedTo = TOP - 48;
  const int32_t top = reanchorAtUpperSwitch(true, raisedTo, TOP, tol) ? TOP : raisedTo;
  TEST_ASSERT_EQUAL_INT32(SWITCH_POS + 3, top - counted);
  TEST_ASSERT_TRUE(lowerSwitchMissed(raisedTo - counted, SWITCH_POS, LOWER_SWITCH_OVERRUN_COUNTS));
  TEST_ASSERT_FALSE(lowerSwitchMissed(raisedTo - counted, SWITCH_POS, tol));
}

// ---- Gotos, and the drift since the last reference (1.1.0) -------------------
// A Home slider sends #HLG40 ... #HLG2940. A goto stops at its target, short of
// both switches, so most gotos meet no reference, and every rise still counts
// short. The allowance for the drift grows with the counted rise since the
// position was last referenced (homing, or a switch a homed move ran onto): a
// twentieth of it on top of LOWER_SWITCH_OVERRUN_COUNTS, never less than
// driftTolerance(travel). The worst rise seen counted 71 short in about 2,950
// (2.4 %), under half of that twentieth.

void test_drift_allowance_starts_at_the_travel_tolerance() {
  TEST_ASSERT_EQUAL_INT32(driftTolerance(TRAVEL), driftAllowance(TRAVEL, 0));
  TEST_ASSERT_EQUAL_INT32(driftTolerance(TRAVEL), driftAllowance(TRAVEL, SOFT_LIMIT_MARGIN));  // homing's own rise
  TEST_ASSERT_EQUAL_INT32(LOWER_SWITCH_OVERRUN_COUNTS, driftAllowance(0, 0));
  TEST_ASSERT_EQUAL_INT32(LOWER_SWITCH_OVERRUN_COUNTS, driftAllowance(0, -500));   // never below
}

void test_drift_allowance_grows_with_the_rise_since_the_reference() {
  // one full rise that met no switch (stopped at the soft limit)
  TEST_ASSERT_EQUAL_INT32(LOWER_SWITCH_OVERRUN_COUNTS + TRAVEL / DRIFT_TOLERANCE_TRAVEL_DIV,
                          driftAllowance(TRAVEL, TRAVEL));
  TEST_ASSERT_EQUAL_INT32(LOWER_SWITCH_OVERRUN_COUNTS + 50000 / DRIFT_TOLERANCE_TRAVEL_DIV,
                          driftAllowance(TRAVEL, 50000));
  TEST_ASSERT_TRUE(driftAllowance(TRAVEL, INT32_MAX) > driftAllowance(TRAVEL, 50000));   // no overflow
}

void test_the_rise_counts_only_upward_counts() {
  TEST_ASSERT_EQUAL_INT32(5, addRise(0, 5));
  TEST_ASSERT_EQUAL_INT32(5, addRise(5, -3));
  TEST_ASSERT_EQUAL_INT32(5, addRise(5, 0));
  TEST_ASSERT_EQUAL_INT32(INT32_MAX, addRise(INT32_MAX - 2, 5));   // saturates
}

// A lift for the slider runs: real is where it is (the switches at SWITCH_POS
// and TOP), counted what the encoder says, rise the counted rise since the
// last reference. A rise of n real counts counts n * loss / 2950 short (seen:
// 25 to 71); down moves count true.
struct SimLift {
  int32_t real, counted, rise, loss;
};
static SimLift homedAtSoftLower(int32_t loss) { return {SOFT_LOWER, SOFT_LOWER, SOFT_LIMIT_MARGIN, loss}; }
static const int32_t LOSSES[] = {25, 71};

static int32_t countedRise(const SimLift& l, int32_t realRise) { return realRise - realRise * l.loss / 2950; }

// A goto. Up: until the count reaches target, or until the upper switch,
// where the goto re-anchors when reanchor is set and reanchorAtUpperSwitch()
// agrees (1.1.0 before this fix: no re-anchor in a goto). Down: to target.
static void simGoto(SimLift& l, int32_t target, bool reanchor) {
  if (target < l.counted) {
    l.real -= l.counted - target;
    l.counted = target;
    return;
  }
  int32_t realRise = 0;
  while (countedRise(l, realRise) < target - l.counted && l.real + realRise < TOP) realRise++;
  const int32_t counted = l.counted + countedRise(l, realRise);
  l.rise += counted - l.counted;
  l.real += realRise;
  l.counted = counted;
  if (l.real >= TOP && reanchor && reanchorAtUpperSwitch(true, l.counted, TOP, driftAllowance(TRAVEL, l.rise))) {
    l.counted = TOP;
    l.rise = 0;
  }
}

// A #HLD from where the lift is: whether it lands on its switch (not missed
// on any pass before the switch, coast included) and re-zeroes there.
static bool simDownLands(const SimLift& l, int32_t allowance) {
  const int32_t coast = 25;   // counted past the trigger before the debounced stop (seen 10-25)
  const int32_t landing = l.counted - (l.real - SWITCH_POS) - coast;
  return !lowerSwitchMissed(landing, SWITCH_POS, allowance)
      && rezeroAtLowerSwitch(true, landing, SWITCH_POS);
}

// Thirty full-height slider sweeps (#HLG2940, #HLG40), with a #HLD possible
// after each. Once the drift passes the soft limit's margin, the rise meets
// the upper switch, and a goto now re-anchors there too. Before (no re-anchor
// in a goto, the allowance fixed at the travel's twentieth) a #HLD after a
// few sweeps stopped in "Lower switch did not trigger".
void test_full_height_goto_sweeps_still_land() {
  for (int32_t loss : LOSSES) {
    SimLift l = homedAtSoftLower(loss);
    bool reanchored = false;
    for (int sweep = 0; sweep < 30; sweep++) {
      simGoto(l, 2940, true);
      reanchored = reanchored || (l.counted == TOP && l.rise == 0);
      simGoto(l, SOFT_LOWER, true);
      TEST_ASSERT_TRUE(simDownLands(l, driftAllowance(TRAVEL, l.rise)));
      TEST_ASSERT_TRUE(l.real - l.counted <= SOFT_LIMIT_MARGIN + loss);   // a margin and one rise at most
    }
    TEST_ASSERT_TRUE(reanchored);

    SimLift old = homedAtSoftLower(loss);
    int sweeps = 0;
    while (sweeps < 30 && simDownLands(old, driftTolerance(TRAVEL))) {
      simGoto(old, 2940, false);
      simGoto(old, SOFT_LOWER, false);
      sweeps++;
    }
    TEST_ASSERT_TRUE(sweeps < 10);
  }
}

// Thirty sweeps between 1000 and 2000 meet no switch at all: only the
// allowance grown with the rise lets the #HLD after them land. A #HLU after
// them meets the upper switch far below where homing found it and still
// takes it as the reference (not "one of the two is wrong, so not homed any more").
void test_partial_goto_sweeps_still_land() {
  for (int32_t loss : LOSSES) {
    SimLift l = homedAtSoftLower(loss);
    for (int sweep = 0; sweep < 30; sweep++) {
      simGoto(l, 2000, true);
      TEST_ASSERT_TRUE(l.real < TOP);   // never met the upper switch
      simGoto(l, 1000, true);
      TEST_ASSERT_TRUE(simDownLands(l, driftAllowance(TRAVEL, l.rise)));
    }
    TEST_ASSERT_FALSE(simDownLands(l, driftTolerance(TRAVEL)));   // the fixed allowance: ERROR

    const int32_t atSwitch = l.counted + countedRise(l, TOP - l.real);
    const int32_t rise = l.rise + (atSwitch - l.counted);
    TEST_ASSERT_TRUE(atSwitch < TOP - driftTolerance(TRAVEL));
    TEST_ASSERT_TRUE(reanchorAtUpperSwitch(true, atSwitch, TOP, driftAllowance(TRAVEL, rise)));
  }
}

// A homed #HLD that stalls below home with the lower switch's pin still open
// has run onto its end stop under a switch that never read pressed: the same
// fault as lowerSwitchMissed(), whichever comes first, so #HLX drops homing
// after either.
void test_a_stall_below_home_with_the_pin_open_is_a_missed_switch() {
  TEST_ASSERT_TRUE(stallMissedLowerSwitch(true, SWITCH_POS - 1, SWITCH_POS, false));
  TEST_ASSERT_TRUE(stallMissedLowerSwitch(true, SWITCH_POS - 100, SWITCH_POS, false));
  TEST_ASSERT_TRUE(stallMissedLowerSwitch(true, 99, 100, false));   // measured from switchPos
}

void test_other_stalls_stay_motor_stalled() {
  TEST_ASSERT_FALSE(stallMissedLowerSwitch(true, SWITCH_POS, SWITCH_POS, false));         // not below home
  TEST_ASSERT_FALSE(stallMissedLowerSwitch(true, 1500, SWITCH_POS, false));               // jammed mid-travel
  TEST_ASSERT_FALSE(stallMissedLowerSwitch(true, SWITCH_POS - 100, SWITCH_POS, true));    // the pin reads pressed
  TEST_ASSERT_FALSE(stallMissedLowerSwitch(false, SWITCH_POS - 100, SWITCH_POS, false));  // not homed
}

// A lower switch that never triggers (its signal shorted to GND reads "not
// triggered"): the guard stops the move just past the overrun.
void test_lower_switch_missed_only_past_the_overrun() {
  TEST_ASSERT_FALSE(lowerSwitchMissed(SOFT_LOWER, SWITCH_POS, LOWER_SWITCH_OVERRUN_COUNTS));
  TEST_ASSERT_FALSE(lowerSwitchMissed(SWITCH_POS, SWITCH_POS, LOWER_SWITCH_OVERRUN_COUNTS));
  TEST_ASSERT_FALSE(lowerSwitchMissed(SWITCH_POS - LOWER_SWITCH_OVERRUN_COUNTS, SWITCH_POS,
                                      LOWER_SWITCH_OVERRUN_COUNTS));
  TEST_ASSERT_TRUE(lowerSwitchMissed(SWITCH_POS - LOWER_SWITCH_OVERRUN_COUNTS - 1, SWITCH_POS,
                                     LOWER_SWITCH_OVERRUN_COUNTS));
  // measured from where homing found the switch
  TEST_ASSERT_FALSE(lowerSwitchMissed(60, 100, 40));
  TEST_ASSERT_TRUE(lowerSwitchMissed(59, 100, 40));
}

void test_relative_move_clamped_to_soft_limit_ahead() {
  TEST_ASSERT_EQUAL_INT32(1500, relativeTarget(1000, 500, 40, 2945));
  TEST_ASSERT_EQUAL_INT32(500, relativeTarget(1000, -500, 40, 2945));
  TEST_ASSERT_EQUAL_INT32(2945, relativeTarget(2800, 500, 40, 2945));
  TEST_ASSERT_EQUAL_INT32(40, relativeTarget(300, -500, 40, 2945));
  TEST_ASSERT_EQUAL_INT32(40, relativeTarget(40, -500, 40, 2945));   // at the limit: stays
}

// A homed #HLD now rests on the lower switch, below the lower soft limit:
// "down 500" there must not become a move up to the soft limit.
void test_relative_move_never_goes_the_other_way() {
  TEST_ASSERT_EQUAL_INT32(5, relativeTarget(5, -500, 40, 2945));        // not 40 (up)
  TEST_ASSERT_EQUAL_INT32(-8, relativeTarget(-8, -500, 40, 2945));
  TEST_ASSERT_EQUAL_INT32(2990, relativeTarget(2990, 500, 40, 2945));   // coasted past the upper one
  // that target is out of range, so gotoPosition() refuses it: no move
  TEST_ASSERT_FALSE(targetInRange(relativeTarget(5, -500, 40, 2945), 40, 2945));
  TEST_ASSERT_FALSE(targetInRange(relativeTarget(2990, 500, 40, 2945), 40, 2945));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_full_cruise_outside_ramp);
  RUN_TEST(test_ramps_down_linearly_inside_ramp);
  RUN_TEST(test_never_below_floor_before_stop_point);
  RUN_TEST(test_zero_at_or_past_stop_point);
  RUN_TEST(test_low_cruise_is_never_exceeded);
  RUN_TEST(test_zero_ramp_means_cruise_until_stop);
  RUN_TEST(test_goto_speed_sign_follows_direction);
  RUN_TEST(test_goto_holds_floor_on_final_approach);
  RUN_TEST(test_goto_arrives_inside_deadband);
  RUN_TEST(test_goto_never_reverses_after_crossing_target);
  RUN_TEST(test_manual_unhomed_runs_at_safe_speed);
  RUN_TEST(test_manual_homed_ramps_to_soft_limit);
  RUN_TEST(test_v1_margin_doubles_on_load);
  RUN_TEST(test_up_before_homing_homes_first);
  RUN_TEST(test_down_never_homes_first);
  RUN_TEST(test_target_in_range_is_inclusive);
  RUN_TEST(test_target_outside_soft_limits_is_refused);
  RUN_TEST(test_both_switches_triggered_is_a_wiring_fault);
  RUN_TEST(test_backoff_continues_while_on_upper_switch);
  RUN_TEST(test_backoff_done_when_upper_switch_releases);
  RUN_TEST(test_backoff_faults_on_lower_switch);
  RUN_TEST(test_backoff_faults_past_the_distance_cap);
  RUN_TEST(test_backoff_cap_ignores_encoder_sign);
  RUN_TEST(test_drive_write_on_change);
  RUN_TEST(test_drive_write_refreshes_unchanged_speed);
  RUN_TEST(test_rest_stop_refreshes_periodically);
  RUN_TEST(test_rest_stop_now_on_drift_or_limit);
  RUN_TEST(test_margin_range_with_known_travel);
  RUN_TEST(test_margin_range_before_homing_uses_fixed_bounds);
  RUN_TEST(test_margin_clamped_into_range);
  RUN_TEST(test_loaded_margin_only_clamped_to_minimum_before_homing);
  RUN_TEST(test_limit_blocks_commanded_direction);
  RUN_TEST(test_reversal_pauses_after_recent_opposite_drive);
  RUN_TEST(test_no_pause_same_direction_stop_or_settled);
  RUN_TEST(test_speed_clamped_to_approach_floor);
  RUN_TEST(test_backoff_start_kept_until_switch_releases);
  RUN_TEST(test_homing_travel_must_be_nearly_the_whole_lift);
  RUN_TEST(test_manual_down_homed_slows_to_seek_speed_before_soft_limit);
  RUN_TEST(test_manual_down_homed_runs_on_below_soft_limit);
  RUN_TEST(test_manual_down_unhomed_runs_at_seek_speed);
  RUN_TEST(test_manual_down_never_above_set_speed);
  RUN_TEST(test_manual_down_homed_never_stops_short_of_the_switch);
  RUN_TEST(test_lower_switch_missed_only_past_the_overrun);
  RUN_TEST(test_drift_tolerance_is_a_twentieth_of_the_travel);
  RUN_TEST(test_drift_tolerance_never_below_the_fixed_overrun);
  RUN_TEST(test_a_drifted_descent_is_not_a_missed_switch);
  RUN_TEST(test_a_dead_lower_switch_is_still_caught);
  RUN_TEST(test_landing_on_the_lower_switch_rezeroes);
  RUN_TEST(test_lower_switch_pressed_far_above_keeps_the_position);
  RUN_TEST(test_the_band_above_home_is_small_and_fixed);
  RUN_TEST(test_lower_switch_pressed_above_the_band_keeps_the_position_at_any_rise);
  RUN_TEST(test_a_down_that_starts_on_the_switch_keeps_the_position);
  RUN_TEST(test_rezero_keeps_the_drift_to_one_trip);
  RUN_TEST(test_clearing_a_missed_lower_switch_drops_homing);
  RUN_TEST(test_clearing_any_other_error_keeps_homing);
  RUN_TEST(test_after_the_clear_down_runs_onto_the_switch_and_up_homes_first);
  RUN_TEST(test_raise_onto_the_upper_switch_reanchors);
  RUN_TEST(test_upper_switch_pressed_far_below_keeps_the_position);
  RUN_TEST(test_an_up_that_starts_on_the_switch_keeps_the_position);
  RUN_TEST(test_reanchored_descent_lands_at_home);
  RUN_TEST(test_drift_allowance_starts_at_the_travel_tolerance);
  RUN_TEST(test_drift_allowance_grows_with_the_rise_since_the_reference);
  RUN_TEST(test_the_rise_counts_only_upward_counts);
  RUN_TEST(test_full_height_goto_sweeps_still_land);
  RUN_TEST(test_partial_goto_sweeps_still_land);
  RUN_TEST(test_a_stall_below_home_with_the_pin_open_is_a_missed_switch);
  RUN_TEST(test_other_stalls_stay_motor_stalled);
  RUN_TEST(test_relative_move_clamped_to_soft_limit_ahead);
  RUN_TEST(test_relative_move_never_goes_the_other_way);
  return UNITY_END();
}
