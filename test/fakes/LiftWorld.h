// The lift's hardware on the host, for the firmware suite (test/test_lift_firmware): a clock that
// only delay() moves, the motor driver with its registers, the platform on its gearmotor, the
// encoder, both limit switches, the relay, the USB console, the stored settings, and the outer edge
// of the radio and of the update slots. The headers beside this one (Arduino.h, Wire.h, SCMD.h, ...)
// stand in for the real ones and act on the one `world`, so src/ and lib/ run here unchanged.
//
// The numbers come from the lift this firmware runs on: about 2,950 counts from switch to switch,
// about 570 counts/s homing up (speed 80) and 560 down (60), about 1,450 at full speed, and up to
// 71 counts fewer counted on the way up than on the way down.
#ifndef LIFT_WORLD_H
#define LIFT_WORLD_H
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <functional>
#include <map>
#include <string>
#include <vector>

struct Restarted {};   // thrown by ESP.restart() and by a rollback: the firmware runs no further

// SparkFun's serial motor driver (SCMD), as far as this firmware uses it. How it treats its
// registers and its failsafe is taken from its own firmware:
// https://github.com/sparkfun/Serial_Controlled_Motor_Driver (Firmware/SCMD_FW.cydsn).
struct Driver {
  enum Reg : uint8_t { ID = 0x01, FSAFE_FAULTS = 0x0E, FSAFE_CTRL = 0x1F, MA_DRIVE = 0x20, MB_DRIVE = 0x21,
                       ENABLE = 0x70, FSAFE_TIME = 0x76, STATUS_1 = 0x77 };
  uint8_t  reg[0x80];
  uint32_t quietMs;   // since the last write reached it: the failsafe's clock

  Driver() { powerOn(); }
  // What its power-up leaves: outputs off, both drives centred, failsafe off.
  void powerOn() {
    memset(reg, 0, sizeof(reg));
    reg[ID] = 0xA9;
    reg[STATUS_1] = 0x01;                       // enumerated
    reg[MA_DRIVE] = reg[MB_DRIVE] = 0x80;       // the centre: no drive
    reg[FSAFE_CTRL] = 0x19;                     // drive kill, restart both ports
    quietMs = 0;
  }
  void write(uint8_t r, uint8_t v) {
    if (r < sizeof(reg) && r != ID && r != STATUS_1) reg[r] = v;
  }
  void tick() {   // 1 ms; the failsafe time is in 10 ms steps, 0 = off
    quietMs++;
    if (reg[FSAFE_TIME] == 0 || quietMs < reg[FSAFE_TIME] * 10u) return;
    quietMs = 0;
    reg[FSAFE_FAULTS]++;
    if (reg[FSAFE_CTRL] & 0x01) reg[MA_DRIVE] = reg[MB_DRIVE] = 0x80;
  }
  // What the motor gets, -127 (down) to 127 (up). Below the centre is up: it is wired that way.
  int drive() const { return (reg[ENABLE] & 0x01) ? 0x80 - reg[MA_DRIVE] : 0; }
};

struct World {
  // ---- the clock ----
  uint32_t ms = 0;
  std::vector<std::function<void()>> eachMs;   // what else happens meanwhile (the radio)

  // ---- the platform on its gearmotor ----
  double height = 0;       // counts above the point where the lower switch presses
  double travel = 2950;    // the height at which the upper switch presses
  double endBelow = 60, endAbove = 70;   // how far beyond the switches the end stops sit
  double speed = 0;        // counts a second, up positive
  bool   jammed = false;   // the platform does not move, whatever the motor does
  int    startsAt = 0;     // friction: a drive below this does not start it from rest ...
  int    stopsAt = 0;      // ... and one below this lets it come to a stop
  double springBack = 0;   // pushed against something, the gears wind up by so many counts, and let go with the motor
  bool   slips = false;    // on its lower end stop the drive slips: the motor turns on, and the encoder counts
  double pushedDownMs = 0; // how long the motor has driven it down against its end stop or a jam
  double lowest = 0, highest = 0;   // since the last watch()
  void watch() { lowest = highest = height; }

  // A hand moves the platform to `handTo` with the motor off, at `handSpeed` counts a second. The drive
  // slips under it: on 2026-12-29 a lift lifted by about 1,571 counted 736 of them.
  double handTo = 0, handSpeed = 0, handCounted = 1;

  // ---- the encoder ----
  double  counted = 0;
  double  countsUp = 1.0;  // counted per count of height on the way up (the lift: 0.976 to 0.99)
  int64_t encoderZero = 0;
  double  wound = 0;       // what springBack has added
  int64_t encoder() const { return (int64_t)floor(counted + wound) + encoderZero; }
  void setEncoder(int64_t v) { encoderZero = v - (int64_t)floor(counted + wound); }
  void miscount(int64_t by) { encoderZero += by; }   // counts that no move made (up positive)

  // ---- the limit switches: normally closed to GND, pulled up, so open reads HIGH = pressed ----
  enum class Wire { GOOD, OFF, GROUNDED };   // OFF: unplugged, always HIGH. GROUNDED: always LOW
  Wire upperWire = Wire::GOOD, lowerWire = Wire::GOOD;
  double heldFrom = 0, heldTo = 0;   // something else (a cable) holds the lower switch pressed between these heights
  static bool level(Wire wire, bool pressed) { return wire == Wire::OFF || (wire == Wire::GOOD && pressed); }

  // ---- the motor driver on the I2C bus ----
  enum class Bus { GOOD, SILENT, STUCK };    // SILENT: nobody answers. STUCK: every transfer times out
  Driver  driver;
  Bus     bus = Bus::GOOD;
  int     loseWrites = 0;   // the next writes the driver never gets
  bool    mute = false;     // the driver takes every write, but Wire says that it did not
  uint8_t garbage = 0;      // what SCMD::readRegister() returns when no byte came: it is not set

  // ---- pins (config.h: switches 14 and 27, relay 4) ----
  int  pin[40] = {0};
  bool fan() const { return pin[4] == 1; }
  int  read(int p) const {
    if (p == 14) return level(upperWire, height >= travel);
    if (p == 27) return level(lowerWire, height <= 0 || (height > heldFrom && height <= heldTo));
    return pin[p];
  }

  // ---- the USB console, NVS and the settings block ----
  std::string typed, printed;
  std::map<std::string, std::string> nvs;    // "namespace/key"
  uint8_t eeprom[512] = {0};
  uint32_t commitMs = 30;
  int commits = 0;

  // ---- the radio, Wi-Fi and HTTP ----
  int     espNowFailures = 0;   // the next esp_now_init() calls that fail
  int     espNowStarts = 0;     // esp_now_init() calls so far
  uint8_t mac[6] = {0};
  std::vector<std::function<void(const uint8_t* data, size_t len)>> onAir;   // who hears the lift's frames
  std::function<void(const uint8_t* mac, const uint8_t* data, size_t len)> toLift;   // set while ESP-NOW is up
  bool    wifiWanted = false, wifiInRange = true;
  class WebServer* http = nullptr;

  // ---- the update slots ----
  bool        onTrial = false;      // the running image is ESP_OTA_IMG_PENDING_VERIFY
  int         markFailures = 0;     // the next "mark valid" calls that fail
  int         markLost = 0;         // the next that report success but keep nothing
  std::string slot;                 // what was written to the other slot
  bool        slotChosen = false;   // it starts at the next boot
  bool        restarted = false, rolledBack = false;
  int         resetReason = 1;      // esp_reset_reason(): 1 = power-up

  void run(uint32_t n) { while (n--) tick(); }

  // ---- a firmware that freezes in the middle of its work ----
  // Once, at the reading of the encoder or the write to the motor driver after the next `freezeSkip`
  // ones: for `freezeMs` nothing of loop() runs, while the motor, the driver and the radio go on.
  // (Between two passes run() does the same.)
  enum class At { NOWHERE, ENCODER, BUS };
  At       freezeAt = At::NOWHERE;
  int      freezeSkip = 0;
  uint32_t freezeMs = 0;
  void reached(At place) {
    if (place != freezeAt || freezeSkip-- > 0) return;
    freezeAt = At::NOWHERE;
    run(freezeMs);
  }

 private:
  void tick() {
    ms++;
    driver.tick();
    int    d = driver.drive();
    double want = d == 0 ? 0 : (d > 0 ? 1280 : -1540) * pow(fabs(d) / 127.0, 0.7);
    if (abs(d) < (fabs(speed) < 5 ? startsAt : stopsAt)) want = 0;
    if (want == 0 && fabs(speed) < 5) speed = 0;
    speed = jammed ? 0 : speed + (want - speed) * 0.05;   // follows the drive in about 20 ms
    double free = height + speed / 1000, to = fmin(fmax(free, -endBelow), travel + endAbove);
    if (slips && free < to) counted += free - to;
    counted += (to - height) * (to > height ? countsUp : 1.0);
    height = to;
    bool against = jammed || (d < 0 && height <= -endBelow) || (d > 0 && height >= travel + endAbove);
    if (against && d < 0) pushedDownMs++;
    wound += ((against && d != 0 ? (d < 0 ? -springBack : springBack) : 0) - wound) * 0.05;
    if (handSpeed > 0) {
      double by = fmin(handSpeed / 1000, fabs(handTo - height));
      if (by < handSpeed / 1000) handSpeed = 0;   // there
      by = handTo < height ? -by : by;
      height += by;
      counted += by * handCounted;
    }
    lowest = fmin(lowest, height);
    highest = fmax(highest, height);
    for (size_t i = 0; i < eachMs.size(); i++) eachMs[i]();
  }
};

inline World world;

#endif
