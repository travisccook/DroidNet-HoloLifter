// Runs the lift's own firmware (src/ and lib/, compiled unchanged) against the simulated lift in
// test/fakes: boot() is a power-up, run() lets loop() go round, console() types a USB command, and
// a Wcb talks to it over the mesh with the WCBs' own packets.
#ifndef LIFT_HARNESS_H
#define LIFT_HARNESS_H
#include <Arduino.h>
#include <ESP32Encoder.h>
#include <Preferences.h>
#include <unity.h>
#include <functional>
#include <new>
#include <string>
#include <vector>
#include "LimitSwitch.h"
#include "MotionController.h"
#include "MotorControl.h"
#include "WcbNode.h"
#include "config.h"

void setup();                       // src/main.cpp
void loop();
extern MotionController motion;
extern MotorControl     motor;

constexpr uint8_t LIFT_ID = 15;

// ---- running it ---------------------------------------------------------------

inline void boot() {
  try { setup(); } catch (Restarted&) {}
}

// The board starts again by itself, the lift standing where it is: RAM is as at a power-up, RTC memory isn't.
// (The mesh part of it can't start twice in one process: ask over the console.)
extern LimitSwitch upperLimit, lowerLimit;
extern ESP32Encoder encoder;
inline void restartBoard(int reason) {
  world.resetReason = reason;
  new (&motion) MotionController(motor, encoder, upperLimit, lowerLimit);
  new (&upperLimit) LimitSwitch(UPPER_LIMIT_PIN, LIMIT_DEBOUNCE_MS);
  new (&lowerLimit) LimitSwitch(LOWER_LIMIT_PIN, LIMIT_DEBOUNCE_MS);
  boot();
}

// One pass of loop() (about 10 ms). False once the firmware has restarted.
inline bool pass() {
  if (world.restarted) return false;
  try { loop(); } catch (Restarted&) {}
  return !world.restarted;
}

inline void run(uint32_t ms) {
  for (uint32_t from = world.ms; world.ms - from < ms;) {
    if (!pass()) return;
  }
}

// Runs until `done`, at most `ms`. Whether it came true.
inline bool until(const std::function<bool()>& done, uint32_t ms) {
  for (uint32_t from = world.ms; !done();) {
    if (world.ms - from >= ms || !pass()) return done();
  }
  return true;
}

// One console line, carried out. What the firmware printed meanwhile.
inline std::string console(const std::string& line) {
  size_t from = world.printed.size();
  world.typed += line + "\n";
  pass();
  return world.printed.substr(from);
}

inline bool printed(const char* text) { return world.printed.find(text) != std::string::npos; }

// ---- where things stand ---------------------------------------------------------

inline MotionState state() { return motion.getState(); }
inline bool atRest() { return !motion.isMoving(); }
inline int  drive() { return world.driver.drive(); }      // what the motor really gets
inline int  height() { return (int)lround(world.height); }   // where the platform really is
inline int  lowest() { return (int)lround(world.lowest); }   // since world.watch()
inline int  highest() { return (int)lround(world.highest); }
inline int  travel() { return (int)lround(world.travel); }
inline bool onLowerSwitch() { return world.height <= 0; }
inline bool stillAndOff() { return drive() == 0 && fabs(world.speed) < 1; }

// How the lift itself may differ from the simulation's first guess: nobody has measured the way from the
// lower switch to the end stop, nor the least drive that moves the lift. 60 of 255 (30 of the driver's
// 127) is the least it is known to move at, down: every homing goes down at it.
struct Lift { const char* name; double endBelow; int startsAt, stopsAt; double springBack; };
constexpr Lift LIFTS[] = {{"as first guessed", 60, 0, 0, 0},
                          {"stiff", 60, 29, 27, 0},
                          {"deep and springy", 130, 0, 0, 15},
                          {"stiff, deep and springy", 95, 29, 27, 15}};
inline void useLift(const Lift& lift) {
  world.endBelow = lift.endBelow;
  world.startsAt = lift.startsAt;
  world.stopsAt = lift.stopsAt;
  world.springBack = lift.springBack;
}

// Before boot(): homing has proven this travel on an earlier evening, so it has something to compare with
// and doesn't feel for the bottom.
inline void knownTravel(int32_t counts) {
  ProvenTravel p = {EEPROM_TRAVEL_MAGIC, counts};
  memcpy(world.eeprom + EEPROM_TRAVEL_ADDR, &p, sizeof(p));
}
inline int32_t keptTravel() {
  ProvenTravel p;
  memcpy(&p, world.eeprom + EEPROM_TRAVEL_ADDR, sizeof(p));
  return p.magicByte == EEPROM_TRAVEL_MAGIC ? p.travel : 0;
}

// By hand to `to`, with the motor off; `counted` of every count of height reaches the encoder.
inline void byHand(double to, double counted = 0.47, double countsPerS = 800) {
  world.handTo = to;
  world.handCounted = counted;
  world.handSpeed = countsPerS;
  until([] { return world.handSpeed == 0; }, 600000);
  run(100);
}

// What #HLQD answers. DroidNet's show shuts a panel over the lift on a "down".
inline bool saysDown() {
  std::string said = console("hl #HLQDd");
  TEST_ASSERT_NOT_EQUAL_MESSAGE(std::string::npos, said.find(";V,d,"), said.c_str());
  return said.find(";V,d,1") != std::string::npos;
}

// Homed from wherever it stands, at rest just above the lower switch.
inline void homeLift() {
  console("home");
  TEST_ASSERT_TRUE_MESSAGE(until([] { return atRest(); }, 30000), "homing did not end");
  TEST_ASSERT_TRUE_MESSAGE(motion.isHomed(), motion.getErrorMessage());
}

inline void assertError(const char* start) {
  TEST_ASSERT_EQUAL_MESSAGE(ERROR, state(), "not in ERROR");
  TEST_ASSERT_EQUAL_STRING(start, std::string(motion.getErrorMessage()).substr(0, strlen(start)).c_str());
  TEST_ASSERT_EQUAL_MESSAGE(0, drive(), "the motor is driven in ERROR");
  TEST_ASSERT_FALSE_MESSAGE(world.fan(), "the fan has power in ERROR");
}

// ---- the mesh -------------------------------------------------------------------

constexpr const char* MESH_PASSWORD = "bench";
constexpr uint8_t OCT2 = 0x11, OCT3 = 0x22;

// Before boot(): the lift has its mesh settings, as after "mesh pw" and "mesh oct".
inline void configureMesh() {
  Preferences p;
  p.begin("hlmesh", false);
  p.putString("pw", MESH_PASSWORD);
  p.putUChar("oct2", OCT2);
  p.putUChar("oct3", OCT3);
}

// A WCB on the lift's mesh. It sends as the WCBs do: every line acknowledged by the lift, and sent
// again until it is.
class Wcb : public wcb::WcbPlatform {
 public:
  std::vector<std::string> heard;   // lines from the lift: broadcasts and those to this WCB alone

  explicit Wcb(uint8_t id) : id_(id) {
    wcb::WcbConfig c;
    c.oct2 = OCT2;
    c.oct3 = OCT3;
    c.id = id;
    strcpy(c.password, MESH_PASSWORD);
    node.begin(c, *this);
    wcb::nodeMac(OCT2, OCT3, LIFT_ID, liftMac_);
    world.onAir.push_back([this](const uint8_t* data, size_t len) { node.ingest(liftMac_, data, len); });
    world.eachMs.push_back([this] { poll(); });
  }
  void say(const char* line) { TEST_ASSERT_TRUE(node.send(LIFT_ID, line)); }
  // The lift's last line that starts so, or ""
  std::string last(const char* start) const {
    for (size_t i = heard.size(); i-- > 0;) {
      if (heard[i].compare(0, strlen(start), start) == 0) return heard[i];
    }
    return "";
  }
  // Asks, and returns the answer that starts so
  std::string ask(const char* line, const char* start) {
    heard.clear();
    say(line);
    until([&] { return !last(start).empty(); }, 1000);
    return last(start);
  }

  wcb::WcbNode node;
  uint32_t nowMs() override { return world.ms; }
  bool addPeer(const uint8_t*) override { return true; }
  bool send(const uint8_t*, const uint8_t* data, size_t len) override {
    uint8_t mac[6];
    wcb::nodeMac(OCT2, OCT3, id_, mac);
    if (world.toLift) world.toLift(mac, data, len);
    return true;
  }

 private:
  void poll() {
    node.poll();
    uint8_t from;
    char line[wcb::COMMAND_FIELD + 1];
    while (node.popCommand(from, line, sizeof(line))) heard.push_back(line);
  }
  uint8_t id_;
  uint8_t liftMac_[6];
};

// Into maintenance mode, for an update over Wi-Fi: then world.http->post(...)
inline void enterMaintenance() {
  console("mesh ssid 1 bench");
  console("mesh maint 1");
  TEST_ASSERT_TRUE(until([] { return printed("[maint] serving"); }, 5000));
}

// ---- the tests --------------------------------------------------------------------

// Each test runs in its own process: the firmware keeps its state in globals, so a new process is
// the power switch between two tests.
void runFresh(void (*test)(), const char* name, const char* file, int line);
#define RUN_FRESH(test) runFresh(test, #test, __FILE__, __LINE__)

void runMotionTests();   // motion.cpp
void runLowerSwitchTests();   // lower_switch.cpp
void runByHandTests();   // by_hand.cpp
void runHardLiftTests(); // hard_lift.cpp
void runOtherLiftTests(); // other_lifts.cpp
void runMeshTests();     // mesh.cpp
void runUpdateTests();   // updates.cpp

#endif
