// Motion constants shared by the firmware (via config.h) and the native
// tests of lib/MotionProfile. Plain #defines only: no Arduino headers.
#ifndef MOTION_CONFIG_H
#define MOTION_CONFIG_H

// Speeds (0-255)
#define MOTOR_MAX_SPEED      255         // Maximum motor speed
#define MOTOR_HOMING_SPEED   80          // Homing speed upward (Pololu 5172: slower for control)
#define MOTOR_HOMING_DOWN_SPEED 60       // Homing speed downward (gravity-assisted); every #HLD ends on the lower switch at it

// Deceleration profile (lib/MotionProfile) for gotos and for manual moves
// toward a soft limit. The motor cannot brake (SCMD has no brake mode), so
// the lift slows down before the stop point instead of coasting into it.
#define MOTOR_APPROACH_SPEED 50          // Final-approach speed up; uphill stalls below ~25 at 5V
#define MOTOR_APPROACH_SPEED_DOWN 30     // Final-approach speed down (gravity-assisted; 50 overshot by up to 16)
#define DECEL_RAMP_COUNTS    300         // Distance over which speed ramps from 255 down to MOTOR_APPROACH_SPEED
#define POSITION_DEADBAND    10          // Counts within target = "at position"

// Soft limits
#define SOFT_LIMIT_MARGIN    40          // Stop this many counts short of each limit switch (applied once since config v2);
                                         // not #HLD, which runs on from the lower soft limit onto the lower switch (1.0.3)
#define SOFT_LIMIT_MARGIN_MIN 40         // Smallest margin accepted (#HLM, flash); largest is travel/2
#define SOFT_LIMIT_MARGIN_MAX_UNHOMED 500  // Largest margin accepted before homing (travel unknown)

// Motor supervision: a write to the SCMD over I2C can be lost, so re-send them
#define MOTOR_REFRESH_MS     150         // Re-send the drive (moving) or the stop (at rest) this often
#define REST_DRIFT_COUNTS    5           // At rest, re-send stop at once if the encoder moves more than this
// Moved by hand (1.1.2). The drive slips under a hand on the platform: on 2026-12-29 a lift lifted by
// about 1,571 counted 736 of them, so after a hand move the count is worth nothing. At rest it has been
// seen to creep by up to 15, and the least of the hand moves counted 53
#define REST_SETTLE_MS       1000        // After a move the lift may run on for this long
#define REST_MOVED_COUNTS    30          // More than this from where it settled: moved with the motor off, homing is dropped
#define MOTOR_FAILSAFE_MS    500         // The driver stops the motor by itself after hearing nothing for this long (1.1.1);
                                         // a move that this has stopped ends in ERROR (checkFailsafe)

#define MOTOR_READY_TIMEOUT_MS 2000       // MotorControl::begin(): give up waiting for the SCMD to report ready

// Direction reversal: stop and wait this long after the last opposite drive
#define REVERSAL_PAUSE_MS    100

// Homing
#define HOMING_BACKOFF_MAX_COUNTS 150    // Max travel down to get off the upper switch before homing calls it a fault

// The least travel from switch to switch that homing accepts. The switches are
// normally closed, so a wire that opens for a moment reads pressed wherever the
// lift is; taken for the bottom, it would set the zero there, and the lift would
// report itself down while the fan is still up. Homing therefore compares its
// travel with the longest one that it has proven (kept in the flash): one that is
// a tenth or more shorter ends in ERROR, every time, for a cable that stops the
// platform and presses the switch measures it again and again. Only resettravel
// (#HLTRVRST) makes it forget the proven one (1.1.2). This number is only for a
// lift that has proven none yet: any lift is longer. (1.1.1 had a fixed 2,700 here and refused every shorter lift.
// Good homings on ours: 2,990 at first, 2,936 and about 2,876 a week later.)
// Nor does the lift call itself down (#HLQD) before it has come down from the
// top that homing found by its known travel, less LOWER_SWITCH_RELEASE_COUNTS.
#define HOMING_TRAVEL_MIN_COUNTS 500
#define HOMING_TRAVEL_SHORTER_DIV 10     // shorter by travel / this, or more: ERROR

// Homed #HLD: ERROR if the lower switch has not triggered driftAllowance()
// counts below where homing found it (a switch whose signal is shorted to GND
// never reads triggered): travel / DRIFT_TOLERANCE_TRAVEL_DIV, or
// LOWER_SWITCH_OVERRUN_COUNTS + the counted rise since the position was last
// referenced / DRIFT_TOLERANCE_TRAVEL_DIV when that is more (lib/MotionProfile).
// On a lift, up moves counted 25-71 fewer counts than down moves over the
// same distance, so 1.0.3's fixed 40 stopped normal descents in ERROR with the
// switch pressed 45-50 counts below. 1.1.0: a twentieth of the travel, about
// 150 counts on a lift of about 3,000, growing with long runs of gotos that
// meet neither switch. On the lift (2026-12-08, speed 255) eleven #HLDs after
// up moves and gotos over the whole travel landed within 5 counts of home,
// without an ERROR.
#define LOWER_SWITCH_OVERRUN_COUNTS 40   // the smallest allowance (and 1.0.3's only one)
#define DRIFT_TOLERANCE_TRAVEL_DIV  20   // allowance = travel / 20, or 40 + rise / 20, when larger

// A lift that stands further than this above the lowest place it has been is not
// taken for down, whatever the switch reads (#HLQD, 1.1.1).
#define LOWER_SWITCH_RELEASE_COUNTS 200

// A lift that has risen this far while its lower switch kept reading pressed
// stops in ERROR: from its end stop it is through its way under the switch by
// then (LOWER_SWITCH_DEEP_COUNTS, and what it rolls on), and the switch lets go
// within a few counts, so its plug or a wire is off. 1.1.1 had 200, which a
// lift with more way than that under its switch could not leave.
#define LOWER_SWITCH_RISE_COUNTS 400

// A homed #HLD or goto that runs onto the lower switch re-zeroes the position
// there only when the switch reads pressed at most this many counts above
// home (any landing below home counts: the overrun check let it land). The
// drift makes the switch read below home, never above it, so a press higher
// up is a broken or flickering lower wire and the position is kept (homing's
// own bottom is checked by HOMING_TRAVEL_MIN_COUNTS). Fixed: it
// never grows with the rise, never exceeds LOWER_SWITCH_OVERRUN_COUNTS, and
// stays under the 100-count margin of a bottom check on the position, so a
// lift stopped above it is never reported at home.
#define LOWER_SWITCH_REZERO_ABOVE_COUNTS 40

// A lift that goes down with its lower switch pressed, where the count does
// not say that it is down, feels for the bottom (1.1.2). It goes on at
// LOWER_SWITCH_FEEL_SPEED, the slowest speed that the lift has been seen moving
// at: the last pass of a goto down, so not for long. (Its floor,
// MOTOR_APPROACH_SPEED_DOWN, has never been reached.) On the bottom it comes to
// rest within the way that the platform has left under the switch. As a stiff
// lift may stand still at that speed too, it then gets MOTOR_HOMING_DOWN_SPEED,
// which moves it at every homing: LOWER_SWITCH_FEEL_STALL_MS at each, and the
// motor is off. One that goes further than LOWER_SWITCH_FEEL_COUNTS has a
// switch that reads pressed for another reason (its plug, its wire, a cable
// that holds it).
// Where nothing speaks against the press (not homed, or pressed where the count
// has the switch) it may go on for LOWER_SWITCH_DEEP_COUNTS, as another lift may
// have more way there. But homing takes a travel for proven only within
// LOWER_SWITCH_FEEL_COUNTS; with one that is not, every #HLD goes on to the end
// stop before the lift calls itself down.
// NOT TRIED ON A LIFT, and the way from the switch to the end stop is NOT
// MEASURED. If the switch was right at 17:36 on 2026-12-29, it is more than
// about 55: the lift coasted 39 counts on after the press was read, 20 to 30 ms
// after the switch closed.
// Set too small, a lift with a wrong count ends its down in ERROR on the end
// stop, not called down. Set too large, a wire that comes off so close to the
// bottom is taken for the bottom's own press, and the count is that much off.
#define LOWER_SWITCH_FEEL_COUNTS   150
#define LOWER_SWITCH_DEEP_COUNTS   300
#define LOWER_SWITCH_FEEL_SPEED    38
#define LOWER_SWITCH_FEEL_STALL_MS 250   // more than MOTOR_REFRESH_MS, or one lost write to the driver would look like the bottom

// Pushing down on the spot, on the end stop or a jam: after PUSH_MAX_MS in all
// no down starts another push until the lift has moved, or nothing has pushed
// for PUSH_REST_MS (1.1.2). One push counts for up to 620 ms, the last slow way
// to the end stop included (up to 750 on a stiff lift), so that allows two
// whole ones. The same rest follows a way down under a press that has found no
// end stop where there must be one: the drive may be slipping on it.
#define PUSH_MAX_MS   800
#define PUSH_REST_MS  10000
#define SPRING_BACK_COUNTS 100   // the most that the gears let go after a push (not measured)

#endif
