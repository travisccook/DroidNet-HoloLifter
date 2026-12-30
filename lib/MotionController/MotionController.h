/**
 * MotionController Library
 *
 * High-level motion control with state machine, homing, and motion profiles.
 * Orchestrates motor, encoder, and limit switches.
 *
 * State Machine:
 *   - IDLE: No movement, waiting for commands
 *   - HOMING: Running homing sequence
 *   - MOVING_TO_TARGET: Closed-loop position control
 *   - MANUAL_UP: Manual upward movement
 *   - MANUAL_DOWN: Manual downward movement
 *   - STOPPED: Emergency stop engaged
 *   - ERROR: Fault condition
 *
 * Features:
 *   - Homing on request, or before the first up or goto; never on power-up
 *   - Position from the encoder; speed ramps, and deceleration before soft
 *     limits and goto targets (lib/MotionProfile)
 *   - Stall detection
 *   - Software and hardware limit enforcement
 */

#ifndef MOTION_CONTROLLER_H
#define MOTION_CONTROLLER_H

#include <Arduino.h>
#ifdef ESP32_THING_PLUS
  #include <ESP32Encoder.h>
  // ESP32Encoder uses different method names - create compatibility macros
  #define ENCODER_READ(enc) (enc).getCount()
  #define ENCODER_WRITE(enc, val) (enc).setCount(val)
#else
  #include <Encoder.h>
  #define ENCODER_READ(enc) (enc).read()
  #define ENCODER_WRITE(enc, val) (enc).write(val)
#endif
#include "MotorControl.h"
#include "LimitSwitch.h"
#include "config.h"

// Motion states
enum MotionState {
    IDLE,
    HOMING,
    MOVING_TO_TARGET,
    MANUAL_UP,
    MANUAL_DOWN,
    STOPPED,
    ERROR
};

/**
 * Register a hook invoked when the controller cuts holofan power as a fail-safe
 * (emergency stop / fault). The hook (setHolofanPower in main.cpp) is the single
 * place that drives the relay.
 * If no hook is registered, the controller falls back to a direct relay write.
 */
void setHolofanPowerHook(void (*hook)(bool on));

class MotionController {
public:
    /**
     * Constructor
     * @param motor Motor control object
     * @param encoder Encoder object (Paul Stoffregen's library)
     * @param upperLimit Upper limit switch object
     * @param lowerLimit Lower limit switch object
     */
    #ifdef ESP32_THING_PLUS
    MotionController(MotorControl& motor, ESP32Encoder& encoder,
                     LimitSwitch& upperLimit, LimitSwitch& lowerLimit);
    #else
    MotionController(MotorControl& motor, Encoder& encoder,
                     LimitSwitch& upperLimit, LimitSwitch& lowerLimit);
    #endif

    /**
     * Initialize motion controller
     */
    void begin();

    /**
     * After begin(): the lift was not down when the board restarted (main.cpp knows it from
     * the RTC memory), so a lower switch that reads pressed says nothing until a down has
     * felt the bottom (1.1.2)
     */
    void startNotDown();

    /**
     * Update motion controller (call in loop())
     * Executes state machine and safety checks
     */
    void update();

    // ===== Movement Commands =====

    /**
     * Move platform up (manual mode or relative move)
     * @param distance Optional distance to move (0 = continuous until stop/limit)
     * @return false if refused (ERROR state, or a relative move before homing
     *         or above the upper soft limit)
     */
    bool moveUp(int32_t distance = 0);

    /**
     * Move platform down (manual mode or relative move)
     * @param distance Optional distance to move (0 = continuous until the
     *        lower limit switch or a stop; homed, it slows before the lower
     *        soft limit and runs on onto the switch at the homing-down speed)
     *        With both switches pressed it is the one move that runs (1.1.2).
     * @return false if refused (ERROR state, or a relative move before homing
     *         or below the lower soft limit)
     */
    bool moveDown(int32_t distance = 0);

    /**
     * Move to absolute position (closed-loop). Not homed, it homes first
     * and then goes on to the target.
     * @param target Target position in encoder counts, inside the soft
     *        limits (checked after homing, if that has to come first)
     * @return false if refused (ERROR state, or outside the soft limits)
     */
    bool gotoPosition(int32_t target);

    /**
     * Stop all movement (emergency stop). Leaves an ERROR latched.
     */
    void stop();

    /**
     * Run homing sequence (manual trigger)
     * @return false if refused (ERROR state or a wiring fault; see getErrorMessage())
     */
    bool home();

    /**
     * Clear error state and return to IDLE. Keeps homing, except after
     * "Lower switch did not trigger" (1.1.0): then the lift is no longer
     * homed, so the next down runs onto the lower switch and zeroes there,
     * and the next up, home or goto homes first (a full rise). The next down
     * feels for the bottom even where the count says "down" (1.1.2)
     * @return false if the fault cannot be cleared (no motor driver)
     */
    bool clearError();

    /**
     * The motor driver did not start: enter ERROR and keep it (clearError()
     * refuses) until the node is restarted with a working driver.
     */
    void motorFault();

    // ===== Status Queries =====

    /**
     * Get current motion state
     * @return Current state
     */
    MotionState getState() const;

    /**
     * Get current position
     * @return Position in encoder counts
     */
    int32_t getPosition() const;

    /**
     * Get target position
     * @return Target position in encoder counts
     */
    int32_t getTarget() const;

    /**
     * Check if system is homed
     * @return true if homed
     */
    bool isHomed() const;

    /**
     * Why the lift is not homed (1.1.2), one word for #HL:BOOT: "boot" (not
     * since it was switched on), "moved" (with the motor off, by hand),
     * "upper" or "lower" (that switch and the count disagreed), "homing" (a
     * homing under way, or one that did not finish); "ok" when it is
     */
    const char* homingLost() const;

    /**
     * How far the count moved with the motor off (up positive) in the last
     * rest in which that was more than settling; 0 once homed again. The lift
     * itself has moved further than that: its drive slips under a hand
     */
    int32_t movedAtRest() const;

    /**
     * Check if system is moving
     * @return true if moving
     */
    bool isMoving() const;

    /**
     * Get upper limit switch state
     * @return true if triggered
     */
    bool getUpperLimit() const;

    /**
     * Get lower limit switch state
     * @return true if triggered
     */
    bool getLowerLimit() const;

    /**
     * Whether the lower limit switch reads pressed and the lift still has no
     * reason to call itself down (1.1.1): by its counts it stands well above
     * the lowest place it has been, or has not come far enough down from the
     * top that homing found. The switch is normally closed, so it reads
     * pressed wherever the lift is when its plug or a wire is off. Nor does
     * a press count that a down has yet to feel out, or could not, nor in the
     * pass that has only just seen it: the mesh is served before update()
     * (1.1.2)
     */
    bool lowerSwitchDoubtful() const;

    /**
     * Get current speed setting
     * @return Speed (0-255)
     */
    uint8_t getSpeed() const;

    /**
     * Get error message (if in ERROR state)
     * @return Pointer to error message string
     */
    const char* getErrorMessage() const;

    // ===== Configuration =====

    /**
     * Set movement speed
     * @param speed Speed (0-255)
     */
    void setSpeed(uint8_t speed);

    /**
     * Set soft limit margin
     * @param margin Margin from hard limits in encoder counts
     */
    bool setSoftLimitMargin(int32_t margin);  // false (errorMessage set) if out of range

    /**
     * Get soft limit margin
     * @return Margin from hard limits in encoder counts
     */
    int32_t getSoftLimitMargin() const;

    // ===== EEPROM Configuration =====

    /**
     * Save configuration to EEPROM
     */
    void saveConfig();

    /**
     * Load configuration from EEPROM
     */
    void loadConfig();

    /**
     * Reset configuration to defaults
     */
    void resetConfig();

    /**
     * Forget the travel that homing has proven: the next one measures it anew
     * (1.1.2). For whoever has changed the lift or moved a switch, and for
     * nobody else: only `resettravel` and #HLTRVRST come here, never the
     * firmware itself
     * @return false while the lift moves
     */
    bool forgetTravel();

private:
    // Hardware references
    MotorControl& motor;
    #ifdef ESP32_THING_PLUS
    ESP32Encoder& encoder;
    #else
    Encoder& encoder;
    #endif
    LimitSwitch& upperLimit;
    LimitSwitch& lowerLimit;

    // State machine
    MotionState state;
    MotionState previousState;
    uint32_t stateStartTime;
    uint8_t homingStage;  // Track homing sub-states: 0=up to the upper switch, 1=down to the lower, 2=up to the soft limit
    bool homingNeedBackoff;  // Stage 0 started on the upper switch: back off first
    bool homingBackedOff;    // Stage 0 back-off done, now re-finding the switch
    int32_t homingBackoffStart;  // Encoder position where the back-off started
    bool homingBackoffUnfinished;  // A back-off has not yet seen the switch release (kept across stop/re-home)

    // Movement parameters
    int32_t targetPosition;
    int8_t moveDir;  // Goto direction at start (+1 up, -1 down)
    int8_t lastDriveDir;     // Direction of the last non-zero motor drive (0 = none yet)
    uint32_t lastDriveMs;    // millis() of that drive (for the reversal pause)
    bool upAfterHoming;  // `up` before homing: home first, then continue up
    bool gotoAfterHoming;   // goto before homing: home first, then go to pendingTarget
    int32_t pendingTarget;  // absolute target of that goto
    uint8_t targetSpeed;
    uint8_t currentSpeed;
    bool homed;
    bool upperLimitCalibrated;  // Track if upper limit has been found
    bool lowerLimitCalibrated;  // Track if lower limit has been found

    // Software limits
    int32_t softLimitLower;   // Lowest allowed position (lower switch + margin)
    int32_t softLimitUpper;   // Highest allowed position (upper switch - margin)
    int32_t softLimitMargin;  // Configurable margin from hard limits
    int32_t homedTravel;      // Switch-to-switch travel measured by homing (0 = not homed)
    bool switchSeenOpen;      // The switch this move runs toward has read open during the move
                              // (it ran onto the switch, not started on it); setState clears it
                              // when MANUAL_UP or MANUAL_DOWN starts, gotoPosition when a goto
                              // starts from rest or turns round
    int32_t riseSinceRef;     // Counted rise since the position was last referenced (homing, or a
                              // switch a homed move ran onto): sizes driftAllowance() (1.1.0)
    int32_t riseTrackPos;     // The position trackRise() last read
    int32_t risePressed;      // How far the lift has risen while the lower switch kept reading pressed (1.1.1)
    int32_t aboveLowest;      // How far the lift has risen above the lowest place it has been, so at least this
                              // far above its lower switch, wherever it was switched on (1.1.1)
    int32_t aboveByTop;       // The same by the last top that homing found: the known travel there (1.1.1)

    bool motorMissing;        // motorFault(): the driver never started
    bool lowerSwitchFault;    // The ERROR is "Lower switch did not trigger" or "... stuck pressed": clearError()
                              // drops homing

    // The lower switch's present press, from closing to opening (1.1.2; feelForBottom())
    enum class Press : uint8_t {
        PLAIN,     // open, or pressed with nothing against it
        FEELING,   // pressed where the count doesn't say "down", and not felt out yet
        STUCK      // the lift went on down under it, further than there is room under a switch: not the bottom
    };
    Press press;
    int32_t pressFrom;        // Where the lift stood when the feeling began
    int32_t downFrom;         // ... and from where it is counted that it has gone too far (wentTooFar())
    bool pressEdge;           // ... and whether the switch closed there (a down that starts pressed has no edge)
    bool pressRefuted;        // Felt out, and the count was too far off to call it the bottom: homing decides
    bool felt;                // Felt out at feltAt: further downs don't push there again (until #HLX,
                              // and then not before PUSH_REST_MS)
    int32_t feltAt;
    uint32_t feltMs;          // ... when
    bool landed;              // This press is the bottom's, as far as anything here can tell; until then it is in
                              // doubt, from the very pass that sees it. (Pressed since power-up counts: there is
                              // nothing against it)
    bool recheck;             // #HLX: the next down feels for the bottom even where the count says "down"
    bool lowerWasOpen;        // The lower switch read open on the last pass
    bool creep;               // This down met a press in doubt: slow until it ends
    bool stiff;               // This down stood still at LOWER_SWITCH_FEEL_SPEED, and went on at the homing speed
    bool trying;              // That speed is being tried just now

    bool noEnd;               // It went on down under this press for longer than there can be room: does the drive
                              // slip on its end stop? (noEndStop())
    uint32_t noEndMs;         // ... when

    int32_t provenTravel;     // The longest travel whose bottom was certain (kept in the flash); 0 = none yet
    bool travelDoubted;       // A way down found no end stop where that has it: not a limit for the next one until
                              // a homing has felt the bottom. A shorter travel is refused all the same
    bool homedSure;           // Homed on an end stop close under the switch, or on the proven travel. If not, a
                              // landing counts only once the lift stands on its end stop
    bool zeroAtRelease;       // Homed without that end stop: zero again where the switch lets go

    // Pushing down without moving (trackPush(), pushedEnough())
    int32_t pushMoved;        // Moved since the time below began to count, up positive
    uint32_t pushMs;          // Driven down for this long, and no further down for it
    uint32_t pushedAt;
    uint32_t pushPassMs;      // The last pass

    // Rest supervision (IDLE/STOPPED/ERROR): re-send stop, see superviseRest()
    uint32_t restStopMs;
    int32_t restPos;
    uint32_t restSince;       // When the motor stopped ...
    int32_t restSettledPos;   // ... and where the count stood REST_SETTLE_MS later (1.1.2)
    bool restSettled;
    bool restMoved;           // Moved away from there with the motor off: by hand
    int32_t movedBy;          // movedAtRest()
    const char* lostWhy;      // homingLost()
    bool restUpper;
    bool restLower;

    // Stall detection
    uint32_t lastPositionTime;
    int32_t lastPosition;

    // Homing calibration
    int32_t homingUpperLimitPos;  // Encoder position at upper limit during homing

    // Error tracking
    char errorMessage[64];

    // ===== State Machine Handlers =====

    void handleIdle();
    void handleHoming();
    void handleMovingToTarget();
    void handleManualUp();
    void handleManualDown();
    void handleStopped();
    void handleError();
    void superviseRest();  // At rest: keep the motor stopped (lost I2C writes)
    void watchCountAtRest(int32_t pos);  // At rest: a count that moves, or an upper switch that contradicts it,
                                         // can't be trusted: not homed any more (1.1.2)
    void checkUpperSwitchAtRest(int32_t pos);  // It reads pressed well below where homing found it: not homed any more
    void homingFoundBottom(int32_t pressedAt, bool sure);  // Homing's stage 1 done: zero, limits, homed
    void proveTravel(int32_t travel);  // Felt out: keep it as provenTravel, if it is longer
    void keepTravel(int32_t travel);  // ... in the flash too; 0 = none
    void refuseTravel(int32_t travel);  // Homing found a shorter one: ERROR, every time
    int32_t homingTravel() const { return abs(homingUpperLimitPos - pressFrom); }  // from its top to this press
    int32_t knownTravel() const;  // provenTravel, unless it is doubted; 0 = none
    void finishHoming();  // Homing done: IDLE, or continue a pending `up`

    // ===== Safety Checks =====

    bool checkLimits(int8_t dir);  // Stop if a limit switch blocks commanded direction dir
    bool checkStall(uint32_t ms = STALL_THRESHOLD_MS);  // Detect stalled motor: no movement for this long
    void restartStallClock();     // A move starts now; no change if the motor already runs
    bool checkMoveTimeout();      // A move ran longer than MOVEMENT_TIMEOUT_MS -> ERROR; true if faulted
    bool checkSoftLimits(int8_t direction);  // Check software position limits for given direction (+1=up, -1=down, 0=both)
    void enterErrorState(const char* message);
    bool checkWiring();  // Both switches triggered -> ERROR; true if faulted
    bool checkFailsafe();  // The driver's failsafe has stopped the motor in a move, since this firmware
                           // froze or the I2C bus is down -> ERROR; true if faulted (1.1.1)
    void cancelPendingMoves();  // Drop moves queued behind homing (stop/error/home)
    void applyMargin(int32_t margin);  // Set margin; if homed, move the soft limits with it
    void dropHoming(const char* why);  // Not homed any more (homingLost()): the travel and both switch positions are
                                       // forgotten
    void lowerSwitchError(bool stalled);  // "Lower switch did not trigger": ERROR; #HLX then drops homing
    void lowerSwitchErrorState(const char* message);  // ERROR about the lower switch; #HLX then drops homing

    // ===== The counting drift (1.1.0) =====
    // Up moves count fewer encoder counts than down moves over the same distance.
    // Where a homed move runs onto a switch, the position is set to where homing
    // found that switch; the checks allow for the drift since the last time.

    void trackRise();             // update(): add this pass's upward counts to riseSinceRef while moving,
                                  // and to risePressed while the lower switch reads pressed; aboveLowest
                                  // and aboveByTop follow every count, up and down
    int32_t driftAllowance() const;  // motionprofile::driftAllowance(homedTravel, riseSinceRef)
    void referenceAtSwitch(int8_t dir);  // A homed move stopped on the switch ahead (dir +1 upper,
                                         // -1 lower): re-anchor or re-zero there if it ran onto it
    void positionReferenced();    // The position was just set at a switch: the drift starts again

    // ===== A press of the lower switch that the count doesn't bear out (1.1.2) =====

    bool headingUp() const;       // The present move is driving, or about to drive, the lift up
    bool headingDown() const;     // ... down
    void doubtPress(bool edge);   // The press is in doubt from here on (edge: the switch closed right here)
    uint8_t feelForBottom();      // A down with the lower switch pressed: the speed to go on down at, or 0 if
                                  // the move has ended here
    void feltTheBottom();         // The lift has stopped moving under the pressed switch: what that means
    bool wentTooFar(int32_t pos) const;  // Not homed: further down under one press than any lift can be
    bool homedBySwitch();         // Homing's first travel, with no end stop close under the switch: homed, not surely
    void noEndStop();             // ... or homed, and below its bottom: ERROR, or a homing that is not sure
    void endDown();               // Down: IDLE, or ERROR if the upper switch reads pressed too
    void trackPush(int32_t moved);  // update(): how long the motor has driven the lift down on the spot
    bool pushedEnough();          // A down would only push again: ended; true if so
    void beginMove();             // A manual move or a goto starts, or turns round: nothing met on the way yet

    // ===== Helper Functions =====

    void setState(MotionState newState);
    void setMotorSpeed(int16_t speed);
    const char* stateToString(MotionState state) const;
};

#endif // MOTION_CONTROLLER_H
