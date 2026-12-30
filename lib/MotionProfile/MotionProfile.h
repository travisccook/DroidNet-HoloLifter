// Speed profile for lift moves: decelerate before a stop point. Pure C++,
// tested in the native env; MotionController applies it to the motor.
#ifndef MOTION_PROFILE_H
#define MOTION_PROFILE_H
#include <stdint.h>

namespace motionprofile {

// Speed (0-255) with `remaining` counts left before a stop point: 0 at or
// past it; otherwise floor + (255 - floor) * remaining / rampCounts, never
// above cruise. floor must keep the lift moving (uphill) so the final
// approach never trips the stall detector. rampCounts <= 0: no ramp.
uint8_t approachSpeed(int32_t remaining, uint8_t cruise, uint8_t floor, int32_t rampCounts);
// Signed motor speed for a goto. error = target - position; dir = sign of
// the error when the move started. 0 once within deadband of the target or
// past it (the lift never reverses to hunt for it).
int16_t gotoSpeed(int32_t error, int8_t dir, uint8_t cruise, uint8_t floor,
                  int32_t rampCounts, int32_t deadband);

// Speed for a manual up move. Not homed (no soft limits yet): the
// safe speed, or cruise if lower. Homed: approachSpeed toward the soft limit.
uint8_t manualSpeed(bool homed, int32_t remaining, uint8_t cruise, uint8_t floor,
                    int32_t rampCounts, uint8_t unhomedSpeed);

// Speed for a manual down move (#HLD), which always ends on the lower limit
// switch (the caller stops on it before asking for a speed). remaining =
// position - lower soft limit. Homed and above the soft limit: approachSpeed
// with seekSpeed as its floor, so the lift slows to seekSpeed there. Not
// homed, or at or below the soft limit: seekSpeed, on until the switch.
// Never above cruise.
uint8_t manualDownSpeed(bool homed, int32_t remaining, uint8_t cruise, uint8_t seekSpeed,
                        int32_t rampCounts);

// A homed #HLD that is more than maxOverrun counts below switchPos (where
// homing found the lower switch) and still has not seen the switch trigger:
// the switch or its wire is faulty, so the move must stop.
bool lowerSwitchMissed(int32_t position, int32_t switchPos, int32_t maxOverrun);

// How far (counts) the counted position may have drifted from where homing
// found a limit switch by the time the lift meets that switch again: up moves
// count fewer counts than down moves over the same distance. travel /
// DRIFT_TOLERANCE_TRAVEL_DIV, never below LOWER_SWITCH_OVERRUN_COUNTS (also
// for travel <= 0, not homed). The least of driftAllowance().
int32_t driftTolerance(int32_t travel);

// The drift allowed for now: riseSinceRef is the counted rise since the
// position was last referenced (homing, or a switch a homed move ran onto).
// Gotos stop short of the switches, so a lift moved only by gotos (a slider)
// meets no reference however long it runs, and the drift grows with each
// rise: LOWER_SWITCH_OVERRUN_COUNTS + riseSinceRef / DRIFT_TOLERANCE_TRAVEL_DIV,
// never below driftTolerance(travel). A homed #HLD's maxOverrun
// (lowerSwitchMissed), and the tolerance of the re-anchor. Never the re-zero's:
// the drift carries the lower switch below home, not above it.
int32_t driftAllowance(int32_t travel, int32_t riseSinceRef);

// riseSinceRef after the position moved by delta counts: upward counts only,
// saturating at INT32_MAX.
int32_t addRise(int32_t riseSinceRef, int32_t delta);

// A homed #HLD or downward goto has just stopped on the lower switch: whether
// to set the position back to switchPos (where homing found the switch, the
// position reference), so the drift never outlives a trip. Only when the move
// ran onto the switch (ranOnto: it read open during this move; one that
// starts on the switch meets no new reference) and the switch is not pressed
// more than LOWER_SWITCH_REZERO_ABOVE_COUNTS above switchPos. That band is
// fixed, never the drift allowance: the drift makes the switch read below
// switchPos, and a press higher up is a broken or flickering lower wire (it
// reads pressed anywhere), so the position is kept and a lift stopped above
// the band never reads as home. Any landing below switchPos counts:
// lowerSwitchMissed has let it land.
bool rezeroAtLowerSwitch(bool ranOnto, int32_t position, int32_t switchPos);

// A homed #HLU or upward goto has just stopped on the upper switch: whether
// to set the position to switchPos (where homing found that switch:
// HOME_OFFSET_COUNTS + travel), so the moves after it count from a known
// point. Only when the move ran onto the switch, and the switch is not
// pressed more than tolerance below switchPos (a broken upper wire reads
// pressed anywhere).
bool reanchorAtUpperSwitch(bool ranOnto, int32_t position, int32_t switchPos, int32_t tolerance);

// A homed #HLD has stalled: whether that is its lower switch missed rather
// than a jam. Below switchPos (where homing found the switch) with the
// switch's pin still reading open, the lift has run onto its end stop under a
// switch that never read pressed before lowerSwitchMissed() caught it (the
// end stop can sit closer than the allowance). Not homed, the position means
// nothing: a plain stall.
bool stallMissedLowerSwitch(bool homed, int32_t position, int32_t switchPos, bool pinPressed);

// Whether the lift stays homed when #HLX clears an ERROR. Not after a homed
// #HLD missed its lower switch (lowerSwitchMissed, or stallMissedLowerSwitch):
// the position, or the switch, cannot be trusted, and a lift stopped past the
// overrun line would meet the check again on every #HLD. Un-homed, #HLD runs
// onto the switch at the homing-down speed and zeroes there; up, home and
// goto home first (a full rise to the upper switch). Any other ERROR keeps
// homing, as before 1.1.0.
bool homedAfterClear(bool homed, bool lowerSwitchMissedError);

// Target of a relative move by delta counts (> 0 up, < 0 down), clamped to
// the soft limit ahead, and never behind the lift: a lift already past that
// soft limit (a homed #HLD rests on the lower switch, below the lower soft
// limit) gets its own position, which a goto then refuses as out of range,
// instead of a move the other way.
int32_t relativeTarget(int32_t position, int32_t delta, int32_t lower, int32_t upper);

// Soft-limit margin as stored in config `version`. Version 1 applied the
// margin twice, so its clearance was 2x the stored value; keep that clearance.
int32_t marginFromStored(uint8_t version, int32_t margin);

// Whether a manual move (dir +1 up, -1 down) must run homing first. Up
// before homing homes first (something may block the way up); down does not
// (it runs at the homing-down speed onto the lower switch).
bool homeBeforeManual(int8_t dir, bool homed);

// Whether a goto target lies within the soft limits (inclusive).
bool targetInRange(int32_t target, int32_t lower, int32_t upper);

// Both limit switches triggered at once: the NC switches read triggered when
// a wire breaks or the common GND is lost, so this is a wiring fault.
bool wiringFault(bool upperTriggered, bool lowerTriggered);

// Homing stage 0 back-off (started on the upper switch, driving down to get
// off it). travelled = counts moved since the back-off started (either sign).
enum class Backoff : uint8_t { CONTINUE, DONE, FAULT_LOWER, FAULT_DISTANCE };
Backoff backoffStep(bool upperTriggered, bool lowerTriggered, int32_t travelled, int32_t maxCounts);

// Whether to write the motor drive: on any change, or to refresh an
// unchanged one after refreshMs (a lost I2C write is otherwise never fixed).
bool driveWriteDue(int16_t lastWritten, int16_t next, uint32_t sinceWriteMs, uint32_t refreshMs);

// At rest (IDLE/STOPPED/ERROR): whether to re-send stop. Every refreshMs,
// and at once if the encoder drifted more than driftCounts since the last
// stop or a limit switch just triggered.
bool restStopDue(uint32_t sinceStopMs, int32_t drift, bool limitRose, uint32_t refreshMs, int32_t driftCounts);

// Soft-limit margin range for #HLM: [SOFT_LIMIT_MARGIN_MIN, travel/2];
// travel <= 0 (not homed yet): [SOFT_LIMIT_MARGIN_MIN, SOFT_LIMIT_MARGIN_MAX_UNHOMED].
bool marginInRange(int32_t margin, int32_t travel);
// Clamp a stored/applied margin: to the minimum, and to travel/2 when the
// travel is known (> 0). No fixed cap before homing: a homed #HLM700 must
// survive a reboot; homing then clamps it to the measured travel.
int32_t clampMargin(int32_t margin, int32_t travel);

// Whether a limit switch blocks a move in commanded direction dir (+1 up,
// -1 down): the upper switch blocks up, the lower switch blocks down.
bool limitBlocks(int8_t dir, bool upperTriggered, bool lowerTriggered);

// Pause (ms) to hold the motor stopped before driving at `next` when the
// last non-zero drive was in the other direction (lastDir +1/-1, 0 = none)
// sinceLastDriveMs ago: what is left of pauseMs, or 0 (no reversal).
uint32_t reversalPauseMs(int8_t lastDir, uint32_t sinceLastDriveMs, int16_t next, uint32_t pauseMs);

// Set speed range: [MOTOR_APPROACH_SPEED, MOTOR_MAX_SPEED] (lower stalls uphill).
uint8_t clampSpeed(int32_t speed);

// Where a new back-off is measured from: the earlier start while a
// back-off since power-up has not yet seen the upper switch release
// (so repeated homing cannot restart the distance cap), else here.
int32_t backoffStart(bool unfinished, int32_t storedStart, int32_t position);

// Whether a travel measured by homing is believable: nearly as long as the one
// known before (HOMING_TRAVEL_SHORTER_DIV), or longer. Less means that one of
// the two switches read pressed part of the way. With none known (0) only one
// that no lift has is refused (HOMING_TRAVEL_MIN_COUNTS).
bool travelPlausible(int32_t travel, int32_t known);

}  // namespace motionprofile

#endif
