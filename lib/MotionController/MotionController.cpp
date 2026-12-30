/**
 * MotionController Library Implementation
 */

#include "MotionController.h"
#include <EEPROM.h>
#include "MotionProfile.h"

// Optional hook for fail-safe holofan power cut (see MotionController.h).
static void (*s_holofanPowerHook)(bool) = nullptr;
void setHolofanPowerHook(void (*hook)(bool)) { s_holofanPowerHook = hook; }

// Cut holofan power on fault: use the hook (the relay helper) if set,
// otherwise fall back to a direct relay write.
static inline void failsafeHolofanOff() {
    if (s_holofanPowerHook) s_holofanPowerHook(false);
    else digitalWrite(RELAY_PIN, HOLOFAN_OFF);
}

/**
 * Constructor
 */
#ifdef ESP32_THING_PLUS
MotionController::MotionController(MotorControl& motor, ESP32Encoder& encoder,
                                   LimitSwitch& upperLimit, LimitSwitch& lowerLimit)
#else
MotionController::MotionController(MotorControl& motor, Encoder& encoder,
                                   LimitSwitch& upperLimit, LimitSwitch& lowerLimit)
#endif
    : motor(motor), encoder(encoder), upperLimit(upperLimit), lowerLimit(lowerLimit),
      state(IDLE), previousState(IDLE), stateStartTime(0), homingStage(0),
      homingNeedBackoff(false), homingBackedOff(false), homingBackoffStart(0), homingBackoffUnfinished(false),
      targetPosition(0), moveDir(0), lastDriveDir(0), lastDriveMs(0), upAfterHoming(false), gotoAfterHoming(false), pendingTarget(0), targetSpeed(MOTOR_DEFAULT_SPEED), currentSpeed(0),
      homed(false),
      upperLimitCalibrated(false), lowerLimitCalibrated(false),
      softLimitLower(0), softLimitUpper(10000), softLimitMargin(SOFT_LIMIT_MARGIN), homedTravel(0),
      switchSeenOpen(false), riseSinceRef(0), riseTrackPos(0), risePressed(0),
      aboveLowest(0), aboveByTop(0),
      motorMissing(false), lowerSwitchFault(false),
      press(Press::PLAIN), pressFrom(0), pressEdge(false), pressRefuted(false), felt(false), feltAt(0),
      lowerWasOpen(false), creep(false), moveFrom(0),
      restStopMs(0), restPos(0), restSince(0), restSettledPos(0), restSettled(false), restMoved(false),
      movedBy(0), lostWhy("boot"), restUpper(false), restLower(false),
      lastPositionTime(0), lastPosition(0) {

    errorMessage[0] = '\0';  // Initialize empty error message
}

/**
 * Initialize motion controller
 */
void MotionController::begin() {
    setState(IDLE);
    currentSpeed = 0;
    motor.stop();

    DEBUG_PRINTLN(F("MotionController initialized"));
}

/**
 * Update motion controller (call in loop())
 */
void MotionController::update() {
    trackRise();  // the counting drift: the rise since the position was last referenced

    if (checkFailsafe()) {
        return;
    }

    // Both switches triggered while moving: wiring fault, stop now
    if (isMoving() && checkWiring()) {
        return;
    }

    // Risen with the lower switch still reading pressed: its plug or wire is
    // off. Stop here, near the bottom: at the upper switch both would read
    // pressed, and then no move is safe. The same check refuses the next rise
    // until the switch reads open or the lift has gone down again; a down it
    // lets through, or the lift would stand here for good (1.1.1 did)
    if (headingUp() && risePressed > LOWER_SWITCH_RELEASE_COUNTS) {
        if (press == Press::PLAIN) {  // no sign of being down until a down has felt the bottom
            press = Press::FEELING;
            pressFrom = ENCODER_READ(encoder);
            pressEdge = false;
        }
        enterErrorState("Lower switch still pressed - check its plug");
        return;
    }

    // Execute state machine
    switch (state) {
        case IDLE:
            handleIdle();
            break;
        case HOMING:
            handleHoming();
            break;
        case MOVING_TO_TARGET:
            handleMovingToTarget();
            break;
        case MANUAL_UP:
            handleManualUp();
            break;
        case MANUAL_DOWN:
            handleManualDown();
            break;
        case STOPPED:
            handleStopped();
            break;
        case ERROR:
            handleError();
            break;
    }
}

// ===== Movement Commands =====

bool MotionController::moveUp(int32_t distance) {
    if (state == ERROR || checkWiring()) {
        return false;
    }

    // If distance specified, use gotoPosition for relative move
    if (distance > 0) {
        // Before homing the position means nothing: refuse, don't guess
        if (!homed) {
            snprintf(errorMessage, sizeof(errorMessage), "Not homed - relative move refused, home first");
            return false;
        }
        // Clamped to the upper soft limit, never below the lift (a goto
        // then refuses a lift already past that limit; it does not move down)
        int32_t pos = ENCODER_READ(encoder);
        int32_t target = SOFT_LIMIT_ENABLED
            ? motionprofile::relativeTarget(pos, distance, softLimitLower, softLimitUpper)
            : pos + distance;
        return gotoPosition(target);
    }

    // Not homed: run the homing sequence first, then continue up
    if (motionprofile::homeBeforeManual(1, homed)) {
        if (state == HOMING) {
            // Already homing (a repeated `up`): do not start over, just
            // make `up` the move that follows
            cancelPendingMoves();
            upAfterHoming = true;
            return true;
        }
        DEBUG_PRINTLN(F("UP before homing - homing first"));
        home();
        upAfterHoming = (state == HOMING);
        return true;
    }

    restartStallClock();
    setState(MANUAL_UP);
    stateStartTime = millis();  // movement timeout runs from this command
    return true;
}

bool MotionController::moveDown(int32_t distance) {
    if (state == ERROR || checkWiring()) {
        return false;
    }

    // If distance specified, use gotoPosition for relative move
    if (distance > 0) {
        // Before homing the position means nothing: refuse, don't guess
        if (!homed) {
            snprintf(errorMessage, sizeof(errorMessage), "Not homed - relative move refused, home first");
            return false;
        }
        // Clamped to the lower soft limit, never above the lift: a homed
        // #HLD rests on the lower switch, below that limit, and "down 500"
        // there must not move the lift up to it (the goto refuses instead)
        int32_t pos = ENCODER_READ(encoder);
        int32_t target = SOFT_LIMIT_ENABLED
            ? motionprofile::relativeTarget(pos, -distance, softLimitLower, softLimitUpper)
            : pos - distance;
        return gotoPosition(target);
    }

    // Not homed: no auto-home; handleManualDown runs at the homing-down
    // speed until the lower switch stops it (and zeroes the position there).
    // Homed: it slows to that speed before the lower soft limit and runs on
    // at it until the lower switch stops it (handleManualDown)
    if (!homed) {
        DEBUG_PRINTLN(F("DOWN before homing - slow speed to lower switch"));
    }

    restartStallClock();
    setState(MANUAL_DOWN);
    stateStartTime = millis();  // movement timeout runs from this command
    return true;
}

bool MotionController::gotoPosition(int32_t target) {
    if (state == ERROR || checkWiring()) {
        return false;
    }

    // Check if homed - auto-home if enabled
    if (!homed) {
        #if AUTO_HOME_ON_FIRST_MOVE
        if (state == HOMING) {
            cancelPendingMoves();  // already homing: replace the queued move, do not start over
        } else {
            home();  // Auto-home on first movement
        }
        // finishHoming() goes on to the target, checked against the new soft limits
        gotoAfterHoming = (state == HOMING);
        pendingTarget = target;
        return true;
        #else
        enterErrorState("Not homed - send 'home' command first");
        return false;
        #endif
    }

    // Validate target position against soft limits
    // Use static margin to ensure target is safely within limits
    if (SOFT_LIMIT_ENABLED && !motionprofile::targetInRange(target, softLimitLower, softLimitUpper)) {
        if (target < softLimitLower) {
            // Target below safe lower limit - return error without entering ERROR state
            DEBUG_PRINT(F("Invalid target position: "));
            DEBUG_PRINT(target);
            DEBUG_PRINT(F(" < lower limit ("));
            DEBUG_PRINT(softLimitLower);
            DEBUG_PRINTLN(F(")"));

            // Set error message but don't change state
            snprintf(errorMessage, sizeof(errorMessage),
                     "Target %ld below lower limit %ld",
                     (long)target, (long)softLimitLower);
            return false;
        }

        if (target > softLimitUpper) {
            // Target above safe upper limit - return error without entering ERROR state
            DEBUG_PRINT(F("Invalid target position: "));
            DEBUG_PRINT(target);
            DEBUG_PRINT(F(" > upper limit ("));
            DEBUG_PRINT(softLimitUpper);
            DEBUG_PRINTLN(F(")"));

            // Set error message but don't change state
            snprintf(errorMessage, sizeof(errorMessage),
                     "Target %ld above upper limit %ld",
                     (long)target, (long)softLimitUpper);
            return false;
        }
    }

    int8_t dir = (target >= ENCODER_READ(encoder)) ? 1 : -1;
    // A goto from rest or from another move, or one that turns round, has
    // not yet seen the switch ahead open (only a move that runs onto its
    // switch takes it as the position reference: referenceAtSwitch)
    if (state != MOVING_TO_TARGET || dir != moveDir) {
        beginMove();
    }
    targetPosition = target;
    moveDir = dir;

    restartStallClock();
    setState(MOVING_TO_TARGET);
    stateStartTime = millis();  // movement timeout runs from this command
    return true;
}

void MotionController::stop() {
    // Motor first: nothing (state change, console output) comes before it
    motor.stop();
    currentSpeed = 0;

    // FAIL-SAFE: Turn off relay (holofan) on emergency stop
    failsafeHolofanOff();

    cancelPendingMoves();  // a stop also cancels a move queued behind homing
    homingNeedBackoff = false;
    homingBackedOff = false;
    // A fault stays latched: only `clear` / #HLX leaves ERROR (a stop used to
    // turn ERROR into STOPPED, from which the next move was accepted)
    if (state != ERROR) {
        setState(STOPPED);
    }
}

void MotionController::motorFault() {
    motorMissing = true;
    enterErrorState("Motor driver not found - check I2C wiring, then restart");
}

bool MotionController::home() {
    if (state == ERROR || checkWiring()) {
        return false;
    }

    DEBUG_PRINTLN(F("Starting comprehensive homing sequence"));
    setState(HOMING);
    stateStartTime = millis();  // restart the homing timeout even if already HOMING
    cancelPendingMoves();  // moveUp/gotoPosition queue theirs after this
    // Decide the stage-0 back-off once, here: only if homing starts on the
    // upper switch. (Checking every loop also fired when stage 0 reached the
    // switch from below, so each homing hit it twice with a +80 -> -60 flip.)
    homingNeedBackoff = upperLimit.isTriggered();
    homingBackedOff = false;
    if (homingNeedBackoff) {
        // A repeated home (or stop + home) mid back-off keeps the first start,
        // so the HOMING_BACKOFF_MAX_COUNTS cap covers the whole back-off
        homingBackoffStart = motionprofile::backoffStart(homingBackoffUnfinished, homingBackoffStart,
                                                         ENCODER_READ(encoder));
        homingBackoffUnfinished = true;
    } else {
        homingBackoffUnfinished = false;  // the switch has released since
    }
    homingStage = 0;  // Start with stage 0: move UP to find upper limit
    dropHoming("homing");

    restartStallClock();
    return true;
}

void MotionController::restartStallClock() {
    // A move that starts from rest is not stalled yet. One that takes over a
    // running motor keeps its clock: the same line twice a second would
    // otherwise push a jammed lift on for ever (1.1.1). Turning round
    // restarts it in setMotorSpeed()
    if (isMoving() && currentSpeed != 0) {
        return;
    }
    lastPosition = ENCODER_READ(encoder);
    lastPositionTime = millis();
}

bool MotionController::clearError() {
    if (motorMissing) {
        return false;  // nothing to drive: the fault stays (errorMessage says why)
    }
    felt = false;  // somebody asks for another try: the next down feels for the bottom again
    if (state == ERROR || state == STOPPED) {
        motor.stop();  // Use stop() not brake() - allow platform to coast
        currentSpeed = 0;
        errorMessage[0] = '\0';  // Clear error message
        // A homed #HLD that missed its lower switch: drop homing, or a lift
        // stopped past the overrun line meets the check again on every #HLD
        // and can never be lowered onto its switch (1.0.3 kept homing here)
        bool keepHomed = motionprofile::homedAfterClear(homed, lowerSwitchFault);
        lowerSwitchFault = false;
        if (homed && !keepHomed) {
            dropHoming("lower");
            Console.println(F("Not homed: down runs onto the lower switch and zeroes there; up, home and goto home first, rising to the upper switch"));
        }
        setState(IDLE);
        DEBUG_PRINTLN(F("Error cleared, returning to IDLE"));
    }
    return true;
}

void MotionController::dropHoming(const char* why) {
    // The soft limits stay as they are; nothing uses them until homing sets them again
    lostWhy = why;
    homed = false;
    homedTravel = 0;
    upperLimitCalibrated = false;
    lowerLimitCalibrated = false;
}

void MotionController::lowerSwitchError(bool stalled) {
    lowerSwitchErrorState(stalled ? "Lower switch did not trigger (stalled) - check lower switch"
                                  : "Lower switch did not trigger - check lower switch");
}

void MotionController::lowerSwitchErrorState(const char* message) {
    lowerSwitchFault = true;  // #HLX then drops homing (clearError)
    enterErrorState(message);
}

// ===== The counting drift (1.1.0) =====

void MotionController::trackRise() {
    int32_t pos = ENCODER_READ(encoder);
    bool pressed = lowerLimit.isTriggered();
    if (!pressed) {
        press = Press::PLAIN;  // whatever was held against that press, it is over
        pressRefuted = felt = false;
        risePressed = 0;
    } else {
        // Only what a move does: a count that jumps at rest is no rise, and
        // would refuse the next one with the lift standing on its switch
        if (isMoving()) {
            risePressed = max((int32_t)0, risePressed + (pos - riseTrackPos));
        }
        // Closed with no down that ran onto it, and not where the count has the
        // switch: a cable or the wire, or a coast. The next down finds out
        if (lowerWasOpen && !headingDown() && !(homed && pos <= HOME_OFFSET_COUNTS + LOWER_SWITCH_REZERO_ABOVE_COUNTS)) {
            press = Press::FEELING;
            pressFrom = pos;
            pressEdge = true;
        } else if (upperLimit.isTriggered() && press == Press::PLAIN) {
            // Both can't be: once the upper one opens, this one alone is still
            // no sign that the lift is down
            press = Press::FEELING;
            pressFrom = pos;
            pressEdge = false;
        }
    }
    lowerWasOpen = !pressed;
    // The lift stands at least this far above its lower switch: at its lowest
    // place it was on it or higher, and homing's top is that far above it.
    // The drift can only make these too small
    aboveLowest = max((int32_t)0, aboveLowest + (pos - riseTrackPos));
    aboveByTop += pos - riseTrackPos;  // below 0 it says nothing
    // Only moving passes count: at rest an encoder resting on an edge can
    // flicker, and each flicker would count as a rise
    if (isMoving()) {
        riseSinceRef = motionprofile::addRise(riseSinceRef, pos - riseTrackPos);
    }
    riseTrackPos = pos;
}

int32_t MotionController::driftAllowance() const {
    return motionprofile::driftAllowance(homedTravel, riseSinceRef);
}

void MotionController::positionReferenced() {
    // Any encoder re-zero must also clear homingBackoffUnfinished (its start
    // is in the old frame); homed, it is already false
    homingBackoffUnfinished = false;
    riseSinceRef = 0;
    riseTrackPos = ENCODER_READ(encoder);  // the write is not a rise
    aboveLowest = aboveByTop = riseTrackPos - HOME_OFFSET_COUNTS;  // at home, or at the top
}

void MotionController::referenceAtSwitch(int8_t dir) {
    // Called with the motor stopped on the switch ahead, before going IDLE
    // (the rest supervision then reads its baseline in the new frame).
    // Homing finds the switches itself; not homed, there is no reference.
    if (!homed) {
        return;
    }
    int32_t pos = ENCODER_READ(encoder);
    if (dir > 0) {
        int32_t allowed = driftAllowance();
        int32_t top = HOME_OFFSET_COUNTS + homedTravel;  // where homing found the upper switch
        if (motionprofile::reanchorAtUpperSwitch(switchSeenOpen, pos, top, allowed)) {
            ENCODER_WRITE(encoder, top);
            positionReferenced();
            Console.printf("Upper switch: position %ld re-anchored to %ld\n", (long)pos, (long)top);
        }  // pressed far below that: watchCountAtRest() drops homing, once the lift rests there
    } else {
        // Not the drift allowance: the drift carries the lower switch below
        // home, and an allowance grown by a long rise would take a press at
        // half height (a broken or flickering wire) for home. Above home only
        // a small fixed band re-zeroes (LOWER_SWITCH_REZERO_ABOVE_COUNTS)
        if (motionprofile::rezeroAtLowerSwitch(switchSeenOpen, pos, HOME_OFFSET_COUNTS)) {
            ENCODER_WRITE(encoder, HOME_OFFSET_COUNTS);
            positionReferenced();
            Console.printf("Lower switch: position %ld re-zeroed\n", (long)pos);
        } else if (switchSeenOpen) {
            // Pressed above that band: a broken lower wire reads pressed, so
            // this is no reference
            Console.printf("Lower switch pressed at %ld, over %ld above home: position kept - check lower switch\n",
                           (long)pos, (long)LOWER_SWITCH_REZERO_ABOVE_COUNTS);
        }
    }
}

void MotionController::checkUpperSwitchAtRest(int32_t pos) {
    int32_t top = HOME_OFFSET_COUNTS + homedTravel;
    if (!homed || !upperLimit.isTriggered() || pos >= top - driftAllowance()) {
        return;
    }
    // Pressed far below where homing found it. Either the count is too low (on
    // 2026-12-29 a lift moved by hand met its switch 839 early), or the
    // switch's wire is off, which reads pressed too. Up to 1.1.1 the count was
    // kept, and the next #HLD missed its switch by as much. Setting it to the
    // top instead would send a lift with a broken wire down at full speed onto
    // a bottom that comes too early. Not homed, a #HLD goes down slowly and
    // zeroes on its switch, and a raise homes: that finds a broken wire, too
    Console.printf("Upper switch pressed at %ld, over %ld below %ld: one of the two is wrong, so not homed any more. "
                   "The next up, home or goto homes first\n",
                   (long)pos, (long)driftAllowance(), (long)top);
    dropHoming("upper");
}

// ===== A press of the lower switch that the count doesn't bear out (1.1.2) =====

// Either of the two can be wrong. On 2026-12-29 a lift stood on its switch with
// a count 146 too high, and a switch whose plug or wire is off, or that a cable
// holds, reads pressed at any height. Before 1.1.2 a down ended at every press,
// so the second left the lift standing half way up, with no command that brought
// it down. The bottom tells the two apart: on it the lift can't move on.

bool MotionController::headingUp() const {
    return state == MANUAL_UP || (state == MOVING_TO_TARGET && moveDir > 0) ||
           (state == HOMING && homingStage != 1);
}

bool MotionController::headingDown() const {
    return state == MANUAL_DOWN || (state == MOVING_TO_TARGET && moveDir < 0) ||
           (state == HOMING && homingStage == 1);
}

void MotionController::beginMove() {
    switchSeenOpen = false;  // not yet seen the switch ahead open in this move
    creep = false;
    moveFrom = ENCODER_READ(encoder);
}

uint8_t MotionController::feelForBottom() {
    int32_t pos = ENCODER_READ(encoder);

    if (felt && abs(pos - feltAt) <= POSITION_DEADBAND) {
        // Felt out here already, and nothing has changed: a show that repeats
        // its #HLD twice a second must not push the lift onto its end stop
        // each time
        motor.stop();
        currentSpeed = 0;
        setState(IDLE);
        return 0;
    }
    felt = false;

    if (press == Press::PLAIN) {
        if (homed && pos <= HOME_OFFSET_COUNTS + LOWER_SWITCH_REZERO_ABOVE_COUNTS) {
            // Pressed where the count has the switch: down, as always
            motor.stop();  // Stop motor (298:1 gearing provides natural holding resistance)
            currentSpeed = 0;
            referenceAtSwitch(-1);
            setState(IDLE);
            DEBUG_PRINTLN(F("Lower limit reached"));
            return 0;
        }
        press = Press::FEELING;
        pressFrom = pos;
        pressEdge = switchSeenOpen;
    }
    creep = true;

    if (press == Press::FEELING) {
        if (pos > pressFrom) {  // raised since, under the same press
            pressFrom = pos;
            pressEdge = false;
        }
        if (pressFrom - pos > LOWER_SWITCH_FEEL_COUNTS) {
            press = Press::STUCK;
            Console.printf("Lower switch stays pressed %ld counts further down than %ld: not the bottom, going on slowly - check its plug\n",
                           (long)(pressFrom - pos), (long)pressFrom);
        }
    }

    if (press == Press::STUCK && homed && pos <= HOME_OFFSET_COUNTS) {
        // Down by its count, which is all there is to go by. No push onto the
        // end stop to make sure of it; and as a count can be wrong, the lift
        // doesn't call itself down (lowerSwitchDoubtful). Somebody who clears
        // this and sends it down again gets that push: #HLX drops homing
        lowerSwitchErrorState("Lower switch stuck pressed - check its plug");
        return 0;
    }

    // The least push that tells: a lift that has come down some way in this
    // move keeps moving at the slowest speed, so when it stops there it is on
    // something. One that starts here may only be slow to start: if it doesn't
    // move at that speed, it gets the homing-down speed before that counts
    bool ran = state == HOMING || moveFrom - pos >= POSITION_DEADBAND;
    if (checkStall(ran ? LOWER_SWITCH_FEEL_STALL_MS : STALL_THRESHOLD_MS)) {
        feltTheBottom();
        return 0;
    }
    if (state != HOMING && checkMoveTimeout()) {  // homing has its own
        return 0;
    }
    bool faster = ran ? press == Press::STUCK && !(homed && pos <= HOME_OFFSET_COUNTS + LOWER_SWITCH_FEEL_COUNTS)
                      : millis() - lastPositionTime > LOWER_SWITCH_FEEL_STALL_MS;
    return min(targetSpeed, (uint8_t)(faster ? MOTOR_HOMING_DOWN_SPEED : MOTOR_APPROACH_SPEED_DOWN));
}

void MotionController::feltTheBottom() {
    int32_t pos = ENCODER_READ(encoder);
    motor.stop();
    currentSpeed = 0;
    risePressed = 0;  // it stands on something: what it rose before, or seemed to, is over

    if (press == Press::STUCK) {
        // On the bottom, or jammed half way: nothing here can tell. It stays
        // STUCK until the switch reads open, so no later down can take it for
        // the bottom either. A homed count is wrong then: #HLX drops homing
        lowerSwitchErrorState("Motor stalled and lower switch stuck pressed - check its plug");
        return;
    }

    // It came to rest within the switch's own way: the bottom, unless it jammed
    // just where a cable holds the switch as well. A count that is far off can't
    // rule that out, and homing's whole travel can
    bool far = pressRefuted ||
               (homed ? pressFrom - HOME_OFFSET_COUNTS : max(aboveLowest, aboveByTop)) > LOWER_SWITCH_RELEASE_COUNTS;
    press = Press::PLAIN;
    felt = true;
    feltAt = pos;

    pressRefuted = far;
    if (state == HOMING) {
        char msg[64];
        snprintf(msg, sizeof(msg), "Homing travel %ld too short - check both limit switches",
                 (long)abs(homingUpperLimitPos - pressFrom));
        enterErrorState(msg);
        return;
    }
    if (far) {
        if (homed) {
            dropHoming("lower");  // the count is wrong, or the switch is: the next raise finds out
        }
        Console.printf("Lower switch pressed at %ld, but by its counts the lift is not down: check both limit switches, then home it\n",
                       (long)pressFrom);
        setState(IDLE);
        return;
    }

    // The position reference is where the switch closed. Without that, all
    // that is known is that the lift stands on its switch: a count above home
    // is wrong
    int32_t to = pressEdge ? HOME_OFFSET_COUNTS + pos - pressFrom
                           : (homed ? min(pos, (int32_t)HOME_OFFSET_COUNTS) : (int32_t)HOME_OFFSET_COUNTS);
    ENCODER_WRITE(encoder, to);
    feltAt = to;
    if (homed) {
        positionReferenced();
        Console.printf("Lower switch: position %ld corrected to %ld\n", (long)pos, (long)to);
    } else {
        // Not homed: zero the position at the switch (homing's reference) but
        // stay un-homed; only the full homing sequence measures the travel and
        // sets the upper soft limit
        // Any encoder re-zero must also clear homingBackoffUnfinished (its
        // start is in the old frame); here an unfinished back-off means the
        // upper switch still reads triggered, so checkWiring() stops us first
        riseTrackPos = to;  // the write is not a rise
        softLimitLower = HOME_OFFSET_COUNTS + softLimitMargin;
        lowerLimitCalibrated = true;
        DEBUG_PRINTLN(F("Lower limit: position zeroed, not homed"));
    }
    setState(IDLE);
    DEBUG_PRINTLN(F("Lower limit reached"));
}

// ===== Status Queries =====

MotionState MotionController::getState() const {
    return state;
}

int32_t MotionController::getPosition() const {
    return ENCODER_READ(encoder);
}

int32_t MotionController::getTarget() const {
    return targetPosition;
}

bool MotionController::isHomed() const {
    return homed;
}

const char* MotionController::homingLost() const {
    return homed ? "ok" : lostWhy;
}

int32_t MotionController::movedAtRest() const {
    return movedBy;
}

bool MotionController::isMoving() const {
    return (state == MOVING_TO_TARGET || state == MANUAL_UP ||
            state == MANUAL_DOWN || state == HOMING);
}

bool MotionController::getUpperLimit() const {
    return upperLimit.isTriggered();
}

bool MotionController::getLowerLimit() const {
    return lowerLimit.isTriggered();
}

bool MotionController::lowerSwitchDoubtful() const {
    return lowerLimit.isTriggered() &&
           (press != Press::PLAIN || pressRefuted ||
            max(aboveLowest, aboveByTop) > LOWER_SWITCH_RELEASE_COUNTS);
}

uint8_t MotionController::getSpeed() const {
    return targetSpeed;
}

const char* MotionController::getErrorMessage() const {
    return errorMessage;
}

// ===== Configuration =====

void MotionController::setSpeed(uint8_t speed) {
    targetSpeed = motionprofile::clampSpeed(speed);
    saveConfig();  // Auto-save to EEPROM
}

bool MotionController::setSoftLimitMargin(int32_t margin) {
    int32_t travel = homed ? homedTravel : 0;
    if (!motionprofile::marginInRange(margin, travel)) {
        if (travel > 0) {
            snprintf(errorMessage, sizeof(errorMessage), "Margin %ld out of range %d-%ld",
                     (long)margin, SOFT_LIMIT_MARGIN_MIN, (long)(travel / 2));
        } else {
            snprintf(errorMessage, sizeof(errorMessage), "Margin %ld out of range %d-%d (not homed)",
                     (long)margin, SOFT_LIMIT_MARGIN_MIN, SOFT_LIMIT_MARGIN_MAX_UNHOMED);
        }
        return false;
    }
    applyMargin(margin);
    saveConfig();  // Auto-save to EEPROM
    return true;
}

void MotionController::applyMargin(int32_t margin) {
    // Never at or past the switches: [SOFT_LIMIT_MARGIN_MIN, travel/2]
    // (flash values too: an old, corrupt or v1-doubled margin is clamped;
    // before homing only to the minimum, homing then clamps to travel/2)
    margin = motionprofile::clampMargin(margin, homed ? homedTravel : 0);

    // Soft limits are switch position -/+ margin; move them with the margin
    // so a new margin takes effect without re-homing
    if (homed) {
        softLimitLower += margin - softLimitMargin;
        softLimitUpper -= margin - softLimitMargin;
    }
    softLimitMargin = margin;
}

int32_t MotionController::getSoftLimitMargin() const {
    return softLimitMargin;
}

// ===== EEPROM Configuration =====

void MotionController::saveConfig() {
    #ifdef ESP32_THING_PLUS
    EEPROM.begin(512);  // ESP32 requires EEPROM.begin() with size
    #endif

    // Write magic byte
    EEPROM.write(EEPROM_MAGIC_ADDR, EEPROM_MAGIC_VALUE);

    // Write system config
    SystemConfig config;
    config.magicByte = EEPROM_MAGIC_VALUE;
    config.version = CONFIG_VERSION;
    config.defaultSpeed = targetSpeed;
    config.homingSpeed = MOTOR_HOMING_SPEED;
    config.softLimitLower = softLimitLower;
    config.softLimitUpper = softLimitUpper;
    config.softLimitMargin = softLimitMargin;
    config.autoHome = AUTO_HOME_ON_FIRST_MOVE;

    EEPROM.put(EEPROM_CONFIG_ADDR, config);

    #ifdef ESP32_THING_PLUS
    EEPROM.commit();  // ESP32 requires commit() to write to flash
    #endif

    DEBUG_PRINTLN(F("Configuration saved to EEPROM"));
}

void MotionController::loadConfig() {
    #ifdef ESP32_THING_PLUS
    EEPROM.begin(512);  // ESP32 requires EEPROM.begin() with size
    #endif

    // Check magic byte
    uint8_t magic = EEPROM.read(EEPROM_MAGIC_ADDR);
    if (magic != EEPROM_MAGIC_VALUE) {
        // No valid config found, use defaults (silent - main.cpp handles messaging)
        resetConfig();
        return;
    }

    // Load system config
    SystemConfig config;
    EEPROM.get(EEPROM_CONFIG_ADDR, config);

    if (config.magicByte == EEPROM_MAGIC_VALUE) {
        targetSpeed = motionprofile::clampSpeed(config.defaultSpeed);
        // Soft limits come from homing; stored ones only stand in until then
        if (!homed) {
            softLimitLower = config.softLimitLower;
            softLimitUpper = config.softLimitUpper;
        }
        applyMargin(motionprofile::marginFromStored(config.version, config.softLimitMargin));

        DEBUG_PRINTLN(F("Configuration loaded from EEPROM"));
    }
}

void MotionController::resetConfig() {
    // Reset to default values
    targetSpeed = MOTOR_DEFAULT_SPEED;
    // Keep the homed soft limits (resetting them to 0/10000 would let the
    // lift run onto the switches); they only move with the margin
    if (!homed) {
        softLimitLower = 0;
        softLimitUpper = 10000;
    }
    applyMargin(SOFT_LIMIT_MARGIN);

    DEBUG_PRINTLN(F("Configuration reset to defaults"));
}

// ===== State Machine Handlers =====

void MotionController::handleIdle() {
    // Idle state - waiting for commands; keep the motor stopped
    superviseRest();
}

void MotionController::superviseRest() {
    // A stop sent over I2C can be lost, so re-send it every MOTOR_REFRESH_MS,
    // and at once if the lift moves or a limit switch triggers while it should
    // be at rest
    int32_t pos = ENCODER_READ(encoder);
    bool upper = upperLimit.isTriggered();
    bool lower = lowerLimit.isTriggered();
    bool limitRose = (upper && !restUpper) || (lower && !restLower);
    restUpper = upper;
    restLower = lower;
    if (motionprofile::restStopDue(millis() - restStopMs, pos - restPos, limitRose,
                                   MOTOR_REFRESH_MS, REST_DRIFT_COUNTS)) {
        motor.stop();
        currentSpeed = 0;
        restStopMs = millis();
        restPos = pos;
    }
    watchCountAtRest(pos);
}

void MotionController::watchCountAtRest(int32_t pos) {
    checkUpperSwitchAtRest(pos);
    if (!restSettled) {
        restSettledPos = pos;
        restSettled = millis() - restSince >= REST_SETTLE_MS;
        return;
    }
    // From where it settled, not from the last pass: a slow hand moves the
    // lift no less
    int32_t moved = pos - restSettledPos;
    bool landed = lowerLimit.isTriggered() && press == Press::PLAIN;
    if (!restMoved) {
        // Pushed down on its switch, it is still down, as far as there is room under a switch
        if (abs(moved) <= REST_MOVED_COUNTS || (landed && moved < 0 && moved >= -LOWER_SWITCH_FEEL_COUNTS)) {
            return;
        }
        restMoved = true;
        if (homed) {
            Console.printf("The lift moved with the motor off (it stood at %ld): its count is worth nothing now, so not homed any more. "
                           "The next up, home or goto homes first\n", (long)restSettledPos);
            dropHoming("moved");
        }
    }
    movedBy = moved;
    // What the count said of the height is void as well: it may be down by now
    aboveLowest = aboveByTop = 0;
    pressRefuted = felt = false;
    if (landed) {  // pressed all the way: none to go by
        press = Press::FEELING;
        pressFrom = pos;
        pressEdge = false;
    }
}

void MotionController::handleHoming() {
    // Multi-stage homing sequence:
    // Stage 0: Move UP to find upper limit
    // Stage 1: Move DOWN to find lower limit (settles with gravity)

    // Check for timeout
    if (millis() - stateStartTime > HOMING_TIMEOUT_MS) {
        enterErrorState("Homing timeout");
        return;
    }

    // Check stall (under a press in doubt, feelForBottom() does)
    bool feeling = homingStage == 1 && press != Press::PLAIN && lowerLimit.isTriggered();
    if (!feeling && checkStall()) {
        enterErrorState("Motor stalled during homing");
        return;
    }

    // === Stage 0: Find Upper Limit ===
    if (homingStage == 0) {
        // Started on the upper switch (decided in home()): move down off it
        // first, then come back up to find its edge
        // (flags are reset by home(), stop() and enterErrorState())
        // If we need to move down, do so until we clear the limit, but never
        // onto the lower switch or further than HOMING_BACKOFF_MAX_COUNTS: a
        // broken upper wire reads "triggered" forever
        if (homingNeedBackoff && !homingBackedOff) {
            int32_t travelled = abs(homingBackoffStart - ENCODER_READ(encoder));
            switch (motionprofile::backoffStep(upperLimit.isTriggered(), lowerLimit.isTriggered(),
                                               travelled, HOMING_BACKOFF_MAX_COUNTS)) {
                case motionprofile::Backoff::FAULT_LOWER:
                    enterErrorState("Homing back-off reached lower switch - check upper switch wiring");
                    return;
                case motionprofile::Backoff::FAULT_DISTANCE:
                    enterErrorState("Homing back-off too long - check upper switch wiring");
                    return;
                case motionprofile::Backoff::DONE:
                    // We've cleared the upper limit, stop and mark that we moved down
                    motor.stop();
                    currentSpeed = 0;
                    homingBackedOff = true;
                    homingBackoffUnfinished = false;
                    delay(100);
                    DEBUG_PRINT(F("=== HOMING Stage 0: Cleared upper limit after "));
                    DEBUG_PRINT(travelled);
                    DEBUG_PRINTLN(F(" counts, now moving up to re-find it ==="));
                    lastPosition = ENCODER_READ(encoder);
                    lastPositionTime = millis();
                    return;
                case motionprofile::Backoff::CONTINUE:
                    // Still on upper limit, keep moving down
                    if (currentSpeed == 0) {
                        DEBUG_PRINTLN(F("=== HOMING Stage 0: Already at upper limit, moving down first ==="));
                    }
                    setMotorSpeed(-MOTOR_HOMING_DOWN_SPEED);
                    return;
            }
            return;
        }

        // Now do the normal upper limit finding
        if (upperLimit.isTriggered()) {
            motor.stop();  // Stop motor (298:1 gearing provides natural holding resistance)
            currentSpeed = 0;

            // Store encoder position at upper limit (needed to calculate travel distance in Stage 1)
            homingUpperLimitPos = ENCODER_READ(encoder);
            upperLimitCalibrated = true;
            // However high the lift was switched on: from here it is at least
            // this far down to the lower switch
            aboveByTop = HOMING_TRAVEL_MIN_COUNTS;

            DEBUG_PRINTLN(F("=== HOMING Stage 0 Complete ==="));
            DEBUG_PRINT(F("  Encoder at upper limit: "));
            DEBUG_PRINTLN(homingUpperLimitPos);

            // Small delay to ensure motor fully stops before reversing direction
            delay(100);

            // Advance to stage 1
            homingStage = 1;
            homingNeedBackoff = false;
            homingBackedOff = false;
            lastPosition = ENCODER_READ(encoder);
            lastPositionTime = millis();
            return;
        }

        // Move up at homing speed
        setMotorSpeed(MOTOR_HOMING_SPEED);
        return;
    }

    // === Stage 1: Find Lower Limit (Final Home Position) ===
    if (homingStage == 1) {
        // Read encoder position (before reset), and the travel distance from
        // the Stage 0 upper limit to it
        // NOTE: Motor direction may be inverted, so use absolute value
        int32_t lowerLimitEncoderPos = ENCODER_READ(encoder);
        int32_t travelDistance = abs(homingUpperLimitPos - lowerLimitEncoderPos);

        // A switch wire that opens reads "triggered" anywhere: neither end
        // counts unless nearly the whole travel lies between them, where the
        // switch closes. Short of that the lift goes on down (1.1.2), past a
        // press that ends again, or to where it can't go on: an ERROR
        if (lowerLimit.isTriggered() &&
            (press != Press::PLAIN || !motionprofile::travelPlausible(travelDistance))) {
            uint8_t slow = feelForBottom();
            if (slow > 0) {
                setMotorSpeed(-slow);
            }
            return;
        } else if (lowerLimit.isTriggered()) {
            motor.stop();  // Stop motor (298:1 gearing provides natural holding resistance)
            currentSpeed = 0;

            DEBUG_PRINTLN(F("=== HOMING Stage 1 Complete ==="));
            DEBUG_PRINT(F("  Encoder at lower limit (before reset): "));
            DEBUG_PRINTLN(lowerLimitEncoderPos);
            DEBUG_PRINT(F("  Upper limit was at: "));
            DEBUG_PRINTLN(homingUpperLimitPos);
            DEBUG_PRINT(F("  Travel distance: "));
            DEBUG_PRINTLN(travelDistance);

            // Reset encoder to home position. positionReferenced() clears
            // homingBackoffUnfinished, as any encoder re-zero must (its start
            // is in the old frame; here the back-off already completed), and
            // starts the counting drift's rise again
            ENCODER_WRITE(encoder, HOME_OFFSET_COUNTS);
            positionReferenced();

            // Verify encoder reset
            DEBUG_PRINT(F("  Encoder after reset: "));
            DEBUG_PRINTLN(ENCODER_READ(encoder));

            // Calculate soft limits based on travel distance
            // Lower limit = HOME_OFFSET_COUNTS + margin
            // Upper limit = HOME_OFFSET_COUNTS + travel distance - margin
            // (margin clamped to [SOFT_LIMIT_MARGIN_MIN, travel/2] for this travel)
            homedTravel = travelDistance;
            softLimitMargin = motionprofile::clampMargin(softLimitMargin, travelDistance);
            softLimitLower = HOME_OFFSET_COUNTS + softLimitMargin;
            softLimitUpper = HOME_OFFSET_COUNTS + travelDistance - softLimitMargin;
            lowerLimitCalibrated = true;
            homed = true;  // Fully homed!
            movedBy = 0;

            DEBUG_PRINT(F("  HOME_OFFSET_COUNTS: "));
            DEBUG_PRINTLN(HOME_OFFSET_COUNTS);
            DEBUG_PRINT(F("  softLimitMargin: "));
            DEBUG_PRINTLN(softLimitMargin);
            DEBUG_PRINT(F("  softLimitLower: "));
            DEBUG_PRINTLN(softLimitLower);
            DEBUG_PRINT(F("  softLimitUpper: "));
            DEBUG_PRINTLN(softLimitUpper);
            DEBUG_PRINT(F("  lowerLimitCalibrated: "));
            DEBUG_PRINTLN(lowerLimitCalibrated ? F("true") : F("false"));
            DEBUG_PRINT(F("  upperLimitCalibrated: "));
            DEBUG_PRINTLN(upperLimitCalibrated ? F("true") : F("false"));
            DEBUG_PRINT(F("  homed: "));
            DEBUG_PRINTLN(homed ? F("true") : F("false"));

            // Small delay to ensure motor fully stops before reversing direction
            delay(100);

            // Advance to stage 2: move up to display position (lower soft limit = just above bottom)
            homingStage = 2;
            targetPosition = softLimitLower;  // Move to lower soft limit (margin above bottom)
            lastPosition = ENCODER_READ(encoder);
            lastPositionTime = millis();

            DEBUG_PRINTLN(F("=== HOMING Stage 2: Moving to display position (lower margin) ==="));
            DEBUG_PRINT(F("  Target position: "));
            DEBUG_PRINTLN(targetPosition);
            return;
        }

        // Move down at slower homing speed (gravity-assisted, final approach)
        setMotorSpeed(-MOTOR_HOMING_DOWN_SPEED);
        return;
    }

    // === Stage 2: Move to Display Position (lower soft limit = margin above bottom) ===
    if (homingStage == 2) {
        int32_t currentPosition = ENCODER_READ(encoder);

        // Check if we've reached the target position
        if (currentPosition >= targetPosition) {
            motor.stop();
            currentSpeed = 0;

            DEBUG_PRINTLN(F("=== HOMING Stage 2 Complete ==="));
            DEBUG_PRINT(F("  Final position: "));
            DEBUG_PRINTLN(currentPosition);
            DEBUG_PRINTLN(F("=== HOMING COMPLETE ==="));

            finishHoming();
            return;
        }

        // Check for hardware upper limit (safety check)
        if (upperLimit.isTriggered()) {
            motor.stop();
            currentSpeed = 0;
            DEBUG_PRINTLN(F("Hardware upper limit reached during Stage 2"));
            finishHoming();
            return;
        }

        // Check stall
        if (checkStall()) {
            enterErrorState("Motor stalled during final positioning");
            return;
        }

        // Move up, slowing down to the approach speed near the target
        setMotorSpeed(motionprofile::approachSpeed(targetPosition - currentPosition, targetSpeed,
                                                   MOTOR_APPROACH_SPEED, DECEL_RAMP_COUNTS));
        return;
    }
}

void MotionController::cancelPendingMoves() {
    upAfterHoming = false;
    gotoAfterHoming = false;
}

void MotionController::finishHoming() {
    // Take the queued move before leaving HOMING (setState cancels it)
    bool continueUp = upAfterHoming;
    bool continueGoto = gotoAfterHoming;
    setState(IDLE);
    if (continueUp) {
        DEBUG_PRINTLN(F("Homed - continuing UP"));
        lastPosition = ENCODER_READ(encoder);
        lastPositionTime = millis();
        setState(MANUAL_UP);
    } else if (continueGoto) {
        DEBUG_PRINT(F("Homed - continuing GOTO "));
        DEBUG_PRINTLN(pendingTarget);
        if (!gotoPosition(pendingTarget)) {  // refused: stays IDLE, no move
            // Always printed (not a debug line): the goto's own reply said OK
            Console.print(F("ERROR "));
            Console.println(errorMessage);
        }
    }
}

void MotionController::handleMovingToTarget() {
    // Closed-loop position control

    // Get current position
    int32_t currentPosition = ENCODER_READ(encoder);
    int32_t error = targetPosition - currentPosition;

    // Check software limits based on movement direction
    int8_t direction = (error > 0) ? 1 : -1;
    if (homed && checkSoftLimits(direction)) {
        motor.stop();  // Stop motor (298:1 gearing provides natural holding resistance)
        currentSpeed = 0;
        setState(IDLE);
        return;
    }

    // Check limits. A homed goto that ran onto the switch ahead takes it as
    // the position reference, as #HLU and #HLD do (1.1.0): gotos stop at
    // their targets, short of the switches, so a lift moved by gotos (a
    // slider) meets a reference only when the drift has carried a rise onto
    // the upper switch
    uint8_t slow = MOTOR_HOMING_DOWN_SPEED;  // once it has met a press in doubt (creep)
    if (moveDir < 0 && lowerLimit.isTriggered()) {
        slow = feelForBottom();
        if (slow == 0) {
            return;
        }
    } else if (checkLimits(moveDir)) {
        referenceAtSwitch(moveDir);
        setState(IDLE);
        return;
    } else {
        switchSeenOpen = true;  // the switch ahead reads open on this pass
    }

    if (checkMoveTimeout()) {
        return;
    }

    // Check stall
    if (checkStall()) {
        enterErrorState("Motor stalled");
        return;
    }

    // Decelerate toward the target; 0 = within deadband of it, or past it
    uint8_t approach = (moveDir > 0) ? MOTOR_APPROACH_SPEED : MOTOR_APPROACH_SPEED_DOWN;
    int16_t motorSpeed = motionprofile::gotoSpeed(error, moveDir, targetSpeed, approach,
                                                  DECEL_RAMP_COUNTS, POSITION_DEADBAND);
    if (motorSpeed == 0) {
        motor.stop();  // Stop motor (298:1 gearing provides natural holding resistance)
        currentSpeed = 0;
        setState(IDLE);
        DEBUG_PRINTLN(F("Target reached"));
        return;
    }
    if (creep) {
        motorSpeed = max(motorSpeed, (int16_t)-slow);
    }
    setMotorSpeed(motorSpeed);
}

void MotionController::handleManualUp() {
    // Manual upward movement

    // Check upper limit
    if (upperLimit.isTriggered()) {
        motor.stop();  // Stop motor (298:1 gearing provides natural holding resistance)
        currentSpeed = 0;
        // homed is only ever set by the homing sequence. A homed lift that ran
        // onto the switch takes it as the position reference again (1.1.0): up
        // moves count fewer counts than down moves, so a raise meets the switch
        // below where homing found it, and the descent after it counts the
        // homed travel from there
        referenceAtSwitch(1);
        setState(IDLE);
        DEBUG_PRINTLN(F("Upper limit reached"));
        return;
    }
    switchSeenOpen = true;  // the upper switch reads open on this pass

    // Check software limits (direction = +1 for UP)
    if (checkSoftLimits(1)) {  // only once homed
        DEBUG_PRINT(F("[MANUAL_UP] Soft limit triggered. Pos="));
        DEBUG_PRINT(ENCODER_READ(encoder));
        DEBUG_PRINT(F(" softLimitUpper="));
        DEBUG_PRINT(softLimitUpper);
        DEBUG_PRINT(F(" margin="));
        DEBUG_PRINTLN(softLimitMargin);
        motor.stop();  // Stop motor (298:1 gearing provides natural holding resistance)
        currentSpeed = 0;
        setState(IDLE);
        return;
    }

    // Check stall. Also while the lower switch is still pressed (the lift
    // starts on or just above it): moveUp() and finishHoming() restart the
    // stall clock, and a jammed or disabled motor down there must be caught.
    if (checkStall()) {
        enterErrorState("Motor stalled");
        return;
    }

    if (checkMoveTimeout()) {
        return;
    }

    // Move up at target speed, slowing down before the upper soft limit;
    // homing speed until homed (no soft limits yet)
    int32_t remaining = softLimitUpper - ENCODER_READ(encoder);
    setMotorSpeed(motionprofile::manualSpeed(SOFT_LIMIT_ENABLED && homed, remaining, targetSpeed,
                                             MOTOR_APPROACH_SPEED, DECEL_RAMP_COUNTS, MOTOR_HOMING_SPEED));
}

void MotionController::handleManualDown() {
    // Manual downward movement: it always ends on the lower limit switch, so
    // a lift sent down rests on it and #HLQD can report it down. (Before
    // 1.0.3 a homed down stopped at the lower soft limit, a margin above the
    // point where homing found the switch: the switch was open there.)

    // Pressed: the bottom if the count says so, else the lift feels for it
    if (lowerLimit.isTriggered()) {
        uint8_t slow = feelForBottom();
        if (slow > 0) {
            setMotorSpeed(-slow);
        }
        return;
    }
    switchSeenOpen = true;  // the lower switch reads open on this pass

    // Homed: past the lower soft limit the lift runs on toward the switch.
    // Still not triggered well below where homing found it: the switch (or
    // its wire: a signal shorted to GND never reads triggered) is faulty.
    // "Well below" allows for the counting drift (driftAllowance(): a
    // twentieth of the travel, or more after a long rise that met no switch;
    // 1.0.3's fixed 40 was overrun by normal descents). The raw pin must
    // agree: a switch that is pressed but still debouncing (20 ms plus a loop
    // pass) is not missed; the next pass stops on it above
    if (homed && motionprofile::lowerSwitchMissed(ENCODER_READ(encoder), HOME_OFFSET_COUNTS, driftAllowance())
        && !lowerLimit.getRawState()) {
        lowerSwitchError(false);
        return;
    }

    // Check stall. Homed, below home and the switch's pin still open: the
    // lift has run onto its end stop under a switch that never read pressed,
    // before the check above caught it (the end stop can sit closer than the
    // allowance). The same fault, so #HLX drops homing after it too (1.1.0)
    if (checkStall()) {
        if (motionprofile::stallMissedLowerSwitch(homed, ENCODER_READ(encoder), HOME_OFFSET_COUNTS,
                                                  lowerLimit.getRawState())) {
            lowerSwitchError(true);
        } else {
            enterErrorState("Motor stalled");
        }
        return;
    }

    if (checkMoveTimeout()) {
        return;
    }

    // Move down at target speed, slowing to the homing-down speed before the
    // lower soft limit, then on at that speed onto the lower switch; homing
    // speed all the way until homed (no soft limits yet)
    int32_t remaining = ENCODER_READ(encoder) - softLimitLower;
    setMotorSpeed(-motionprofile::manualDownSpeed(SOFT_LIMIT_ENABLED && homed && !creep, remaining, targetSpeed,
                                                  MOTOR_HOMING_DOWN_SPEED, DECEL_RAMP_COUNTS));
}

void MotionController::handleStopped() {
    // Emergency stop state: stay stopped until the user resumes
    superviseRest();
}

void MotionController::handleError() {
    // Error state: stay stopped until reset
    superviseRest();
}

// ===== Safety Checks =====

bool MotionController::checkLimits(int8_t dir) {
    // Check hardware limits against the commanded direction, not the motor's
    // last speed (0 on a move's first tick, which would drive into the switch)
    if (motionprofile::limitBlocks(dir, upperLimit.isTriggered(), lowerLimit.isTriggered())) {
        DEBUG_PRINTLN(dir > 0 ? F("Upper limit triggered") : F("Lower limit triggered"));
        motor.stop();
        currentSpeed = 0;
        return true;
    }
    return false;
}

bool MotionController::checkMoveTimeout() {
    // No move may run longer than MOVEMENT_TIMEOUT_MS (homing has its own
    // HOMING_TIMEOUT_MS). stateStartTime is restarted by every move command.
    if (millis() - stateStartTime <= MOVEMENT_TIMEOUT_MS) {
        return false;
    }
    enterErrorState("Movement timeout");
    return true;
}

bool MotionController::checkFailsafe() {
    // In a move the driver hears from us every MOTOR_REFRESH_MS. After
    // MOTOR_FAILSAFE_MS of silence it has stopped the motor by itself, and our
    // next drive would start it again, perhaps long after, with a hand near a
    // lift that stood still: the move ends instead (1.1.1). In ERROR, not as a
    // stop: DroidNet's show repeats its #HLD twice a second, which a stopped
    // lift obeys, while ERROR waits for somebody to press Clear. 20 ms early,
    // as the driver counts steps of 10 ms by its own clock
    const uint32_t silence = MOTOR_FAILSAFE_MS - 20;
    if (!isMoving() || motor.sinceTakenMs() < silence) {
        return false;
    }
    enterErrorState(motor.sinceWriteMs() >= silence ? "Firmware froze for a moment - move ended"
                                                    : "Motor driver does not answer - check its I2C wiring");
    return true;
}

bool MotionController::checkStall(uint32_t ms) {
    // Detect stalled motor (no position change)
    int32_t currentPosition = ENCODER_READ(encoder);
    int32_t positionDelta = abs(currentPosition - lastPosition);
    uint32_t timeDelta = millis() - lastPositionTime;

    if (positionDelta < STALL_MIN_COUNTS) {
        if (timeDelta > ms) {
            DEBUG_PRINTLN(F("[STALL] Motor stalled!"));
            DEBUG_PRINT(F("  Current pos: "));
            DEBUG_PRINTLN(currentPosition);
            DEBUG_PRINT(F("  Last pos: "));
            DEBUG_PRINTLN(lastPosition);
            DEBUG_PRINT(F("  Position delta: "));
            DEBUG_PRINTLN(positionDelta);
            DEBUG_PRINT(F("  Time since last movement: "));
            DEBUG_PRINT(timeDelta);
            DEBUG_PRINTLN(F("ms"));
            DEBUG_PRINT(F("  STALL_MIN_COUNTS: "));
            DEBUG_PRINTLN(STALL_MIN_COUNTS);
            DEBUG_PRINT(F("  Stalled after ms: "));
            DEBUG_PRINTLN(ms);
            return true;
        }
    } else {
        lastPosition = currentPosition;
        lastPositionTime = millis();
    }

    return false;
}

bool MotionController::checkSoftLimits(int8_t direction) {
    if (!SOFT_LIMIT_ENABLED || !homed) {
        return false;
    }

    int32_t currentPosition = ENCODER_READ(encoder);

    // The soft limits already include the margin (set at homing)

    // Only check lower limit when moving down (direction < 0) or both (direction == 0)
    if (direction <= 0) {
        if (currentPosition <= softLimitLower) {
            DEBUG_PRINTLN(F("Software lower limit reached"));
            return true;
        }
    }

    // Only check upper limit when moving up (direction > 0) or both (direction == 0)
    if (direction >= 0) {
        if (currentPosition >= softLimitUpper) {
            DEBUG_PRINTLN(F("Software upper limit reached"));
            return true;
        }
    }

    return false;
}

bool MotionController::checkWiring() {
    if (!motionprofile::wiringFault(upperLimit.isTriggered(), lowerLimit.isTriggered())) {
        return false;
    }
    enterErrorState("Both limit switches triggered - check switch wiring/GND");
    return true;
}

void MotionController::enterErrorState(const char* message) {
    cancelPendingMoves();
    homingNeedBackoff = false;
    homingBackedOff = false;
    strncpy(errorMessage, message, sizeof(errorMessage) - 1);
    errorMessage[sizeof(errorMessage) - 1] = '\0';
    motor.stop();
    currentSpeed = 0;

    // FAIL-SAFE: Turn off relay (holofan) on error
    failsafeHolofanOff();

    setState(ERROR);

    DEBUG_PRINT(F("ERROR: "));
    DEBUG_PRINTLN(message);
}

// ===== Helper Functions =====

void MotionController::setState(MotionState newState) {
    if (state != newState) {
        // Leaving HOMING any way but finishHoming() (a new move, stop, error)
        // drops the move queued behind it
        if (state == HOMING) {
            cancelPendingMoves();
        }
        bool wasMoving = isMoving();
        previousState = state;
        state = newState;
        stateStartTime = millis();
        if (isMoving() && !wasMoving) {
            motor.ensureEnabled();  // the driver may have restarted alone since the last move
        }

        if (newState == MANUAL_UP || newState == MANUAL_DOWN) {
            beginMove();
        }

        if (newState == IDLE || newState == STOPPED || newState == ERROR) {
            // Rest supervision: first stop re-send on the next tick
            restStopMs = millis() - MOTOR_REFRESH_MS;
            restPos = ENCODER_READ(encoder);
            restUpper = upperLimit.isTriggered();
            restLower = lowerLimit.isTriggered();
            if (wasMoving) {  // a stop or a clear at rest hides no hand move
                restSince = millis();
                restSettled = restMoved = false;
            }
        }

        DEBUG_PRINT(F("State: "));
        DEBUG_PRINT(stateToString(previousState));
        DEBUG_PRINT(F(" -> "));
        DEBUG_PRINTLN(stateToString(state));
    }
}

void MotionController::setMotorSpeed(int16_t speed) {
    // Again here, in case it froze since update() began: no drive goes to a
    // driver that has stopped the motor by itself
    if (checkFailsafe()) {
        return;
    }

    // Reversing (a new opposite goto/down during a move, homing started while
    // moving down, ...): stop and let the motor settle first
    uint32_t pause = motionprofile::reversalPauseMs(lastDriveDir, millis() - lastDriveMs, speed,
                                                    REVERSAL_PAUSE_MS);
    if (pause > 0) {
        motor.stop();
        currentSpeed = 0;
        DEBUG_PRINTLN(F("Direction reversal - pausing"));
        delay(pause);
        lastPosition = ENCODER_READ(encoder);  // the pause is not a stall
        lastPositionTime = millis();
        // Don't drive yet: the next tick re-checks the stop flag (mesh #HLS),
        // the limits and the state before driving the other way
        return;
    }
    motor.setSpeed(speed);
    currentSpeed = abs(speed);
    if (speed != 0) {
        lastDriveDir = (speed > 0) ? 1 : -1;
        lastDriveMs = millis();
    }
}

const char* MotionController::stateToString(MotionState state) const {
    switch (state) {
        case IDLE: return "IDLE";
        case HOMING: return "HOMING";
        case MOVING_TO_TARGET: return "MOVING_TO_TARGET";
        case MANUAL_UP: return "MANUAL_UP";
        case MANUAL_DOWN: return "MANUAL_DOWN";
        case STOPPED: return "STOPPED";
        case ERROR: return "ERROR";
        default: return "UNKNOWN";
    }
}
