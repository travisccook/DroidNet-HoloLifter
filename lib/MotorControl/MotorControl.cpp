/**
 * MotorControl Library Implementation
 */

#include "MotorControl.h"
#include <Wire.h>
#include "config.h"
#include "MotionProfile.h"

/**
 * Constructor
 */
MotorControl::MotorControl(uint8_t address)
    : i2cAddress(address), currentSpeed(0), lastWriteMs(0), lastTakenMs(0), answers(false),
      initialized(false), wantEnabled(true), heldOff(false) {
}

/**
 * Initialize motor driver
 */
bool MotorControl::begin() {
    // Configure motor driver settings
    motorDriver.settings.commInterface = I2C_MODE;
    motorDriver.settings.I2CAddress = i2cAddress;

    // Initialize motor driver
    // begin() returns ID_WORD (0xA9) if successful. Asked up to three times:
    // the driver's failsafe (switchOn) restarts its I2C port while an ESP32
    // boots, and one missed answer would leave the lift without a motor
    uint8_t result = motorDriver.begin();
    for (uint8_t i = 0; i < 2 && result != 0xA9; i++) {
        delay(20);
        result = motorDriver.begin();
    }
    if (result != 0xA9) {
        DEBUG_PRINTLN(F("ERROR: Motor driver init failed!"));
        initialized = false;
        return false;
    }

    // Wait for enumeration (required by SCMD library)
    delay(50);

    // Check if motor driver is ready (bounded: a driver that answered its ID
    // but never reports ready must not hang setup())
    uint32_t readyStart = millis();
    while (motorDriver.ready() == false) {
        if (millis() - readyStart > MOTOR_READY_TIMEOUT_MS) {
            DEBUG_PRINTLN(F("ERROR: Motor driver not ready!"));
            initialized = false;
            return false;
        }
        delay(10);
    }

    // Drive 0 before enabling: the SCMD may still hold a drive level from
    // before an ESP32 reset (stop() below would be a no-op: not initialized yet)
    motorDriver.setDrive(0, 0, 0);

    switchOn();

    initialized = true;
    currentSpeed = 0;
    stop();  // initialized now, so this really writes 0 (and starts the refresh clock)

    DEBUG_PRINTLN(F("Motor driver initialized successfully"));

    return true;
}

/**
 * The driver's outputs on, its failsafe first
 */
void MotorControl::switchOn() {
    // The SCMD keeps driving what it was last told, so a stop that does not
    // reach it stops nothing. FSAFE_TIME makes it stop the motor by itself
    // (drive 0x80) after that long without a byte from us: a broken I2C wire,
    // or a firmware that hangs. In 10 ms steps, 0 = off, which is what every
    // power-up of the driver leaves; what happens on a timeout is FSAFE_CTRL's
    // power-up value (drive kill, I2C ports restarted). The outputs stay
    // enabled, and the next drive we send is taken as usual, so
    // MotionController::checkFailsafe() ends the move before that. From
    // SparkFun's driver firmware and its library's Run-timeDiagnostics
    // example, not yet tried on the lift.
    // The drive or the stop is sent at least every MOTOR_REFRESH_MS, moving
    // or not; the longest pass of loop() measured on the lift was 49 ms.
    static_assert(MOTOR_FAILSAFE_MS >= 3 * MOTOR_REFRESH_MS, "two lost refreshes must not stop a move");
    static_assert(MOTOR_FAILSAFE_MS % 10 == 0 && MOTOR_FAILSAFE_MS / 10 <= 255, "one byte, in 10 ms steps");
    motorDriver.writeRegister(SCMD_FSAFE_TIME, MOTOR_FAILSAFE_MS / 10);
    motorDriver.enable();
}

/**
 * Before a move: the driver as begin() left it, in case it restarted alone
 */
void MotorControl::ensureEnabled() {
    if (!initialized || !wantEnabled || heldOff) {
        return;
    }

    stop();
    switchOn();
}

/**
 * Early drive-0 write (see header)
 */
void MotorControl::earlyStop() {
    motorDriver.settings.commInterface = I2C_MODE;
    motorDriver.settings.I2CAddress = i2cAddress;
    Wire.begin();                    // begin() calls it again; a second call is harmless
    motorDriver.setDrive(0, 0, 0);   // level 0 -> MA_DRIVE 0x80 (centre = no drive)
}

/**
 * Set motor speed and direction
 */
void MotorControl::setSpeed(int16_t speed) {
    if (!initialized) {
        return;  // MotionController refuses moves in this case (see motorFault())
    }

    // Constrain speed to valid range
    speed = constrain(speed, -MOTOR_MAX_SPEED, MOTOR_MAX_SPEED);

    // Called every loop: write I2C when the speed/direction changes, and
    // re-send an unchanged one every MOTOR_REFRESH_MS (a lost write would
    // otherwise stick).
    // Every path that zeroes currentSpeed (stop/begin) writes 0 first.
    if (!motionprofile::driveWriteDue(currentSpeed, speed, millis() - lastWriteMs, MOTOR_REFRESH_MS)) {
        return;
    }

    // Store current speed
    currentSpeed = speed;

    // Convert to SCMD level and direction
    uint8_t level;
    uint8_t direction;
    speedToLevelAndDirection(speed, level, direction);

    // Set motor drive (Motor 0 = Channel A)
    writeDrive(direction, level);
}

/**
 * Motor 0's drive: the same bytes as SCMD::setDrive(0, direction, level), which
 * does not say whether the driver took them
 */
void MotorControl::writeDrive(uint8_t direction, uint8_t level) {
    // The time first: were this write to hang, the driver has heard nothing meanwhile
    lastWriteMs = millis();
    level /= 2;   // 0x80 = no drive, up to 127 steps either way
    Wire.beginTransmission(i2cAddress);
    Wire.write((uint8_t)SCMD_MA_DRIVE);
    Wire.write((uint8_t)(direction ? 0x80 + level : 0x80 - level));
    bool taken = (Wire.endTransmission() == 0);

    // An answer that has never been seen is no sign of a broken wire: then
    // only the time of our own writes counts
    answers = answers || taken;
    if (taken || !answers) {
        lastTakenMs = lastWriteMs;
    }
}

/**
 * Stop motor immediately
 */
void MotorControl::stop() {
    if (!initialized) {
        return;
    }

    bool wasMoving = (currentSpeed != 0);
    currentSpeed = 0;
    writeDrive(0, 0);

#if DEBUG_MOTOR
    // Quiet when re-sending a stop at rest (MotionController does it every MOTOR_REFRESH_MS)
    if (wasMoving) {
        DEBUG_PRINTLN(F("Motor stopped"));
    }
#endif
}

uint32_t MotorControl::sinceWriteMs() const {
    return millis() - lastWriteMs;
}

uint32_t MotorControl::sinceTakenMs() const {
    return millis() - lastTakenMs;
}

/**
 * Enable motor driver
 */
void MotorControl::enable() {
    if (!initialized) {
        return;
    }

    wantEnabled = true;
    switchOn();
    DEBUG_PRINTLN(F("Motor driver enabled"));
}

/**
 * Disable motor driver
 */
void MotorControl::disable() {
    if (!initialized) {
        return;
    }

    wantEnabled = false;
    stop();
    motorDriver.disable();
    DEBUG_PRINTLN(F("Motor driver disabled"));
}

/**
 * Maintenance mode: driver off, and back to what the user last asked for
 */
void MotorControl::maintDisable() {
    heldOff = true;
    if (!initialized) {
        return;
    }

    stop();
    motorDriver.disable();
    DEBUG_PRINTLN(F("Motor driver disabled (maintenance)"));
}

bool MotorControl::maintDisableConfirmed() {
    if (!initialized) {
        return true;
    }
    for (int i = 0; i < 3; i++) {
        maintDisable();
        if (readBack(SCMD_DRIVER_ENABLE) == 0x00) {
            return true;
        }
    }
    return false;
}

int MotorControl::readBack(uint8_t reg) {
    // Not SCMD::readRegister(): when no byte comes it returns a variable that
    // was never set, which may well read as the answer hoped for
    Wire.beginTransmission(i2cAddress);
    Wire.write(reg);
    if (Wire.endTransmission() != 0 || Wire.requestFrom(i2cAddress, (size_t)1) != 1) {
        return -1;
    }
    return Wire.read();
}

void MotorControl::maintRestore() {
    heldOff = false;
    if (!initialized || !wantEnabled) {
        return;
    }

    stop();
    switchOn();
    DEBUG_PRINTLN(F("Motor driver enabled"));
}

/**
 * Get motor driver ID (returns begin() result, should be 0xA9)
 */
uint8_t MotorControl::getDriverID() {
    if (!initialized) {
        return 0;
    }

    // SCMD doesn't have a separate getID() method
    // The ID (0xA9) is returned by begin() during initialization
    // Return 0xA9 if initialized and ready
    return (motorDriver.ready() ? 0xA9 : 0x00);
}

/**
 * Convert signed speed to SCMD level and direction
 */
void MotorControl::speedToLevelAndDirection(int16_t speed, uint8_t& level, uint8_t& direction) {
    if (speed >= 0) {
        // Positive = forward (up)
        direction = 0;  // Motor wired backwards - use dir 0 for UP
        level = (uint8_t)speed;
    } else {
        // Negative = reverse (down)
        direction = 1;  // Motor wired backwards - use dir 1 for DOWN
        level = (uint8_t)(-speed);
    }
}
