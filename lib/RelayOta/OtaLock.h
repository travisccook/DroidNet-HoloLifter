// OtaLock.h — the handshake that hands the lift to a firmware update over the mesh relay.
//
// Two tasks share it. The core-0 OTA task asks for the lift when a BEGIN arrives and waits for
// the answer before it touches the flash. The loop task, which owns the motor, answers on its
// next pass: it refuses while the lift moves, otherwise it disables the motor and then grants.
// When the session ends without a reboot, the OTA task releases, and the loop restores the motor.
// Lift commands are refused while locked(): from the ask until the loop has restored the motor.
//
//   FREE --ask--> PENDING --service(safe, driver confirmed off)--> HELD --release--> RELEASING
//                    |  \--service(!safe, or driver not confirmed off)--> REFUSED --answer--> FREE
//   RELEASING --service--> FREE
//                    \--withdraw (no answer in time)--> FREE
//
// Pure C++ (std::atomic, lock-free on the ESP32); host-tested in test/test_relay_ota.
// Copyright (c) 2026 Travis Cook. SPDX-License-Identifier: MIT
#pragma once
#include <atomic>
#include <cstdint>

namespace relayota {

class OtaLock {
 public:
  enum class Ask : uint8_t { ASKED, HELD, BUSY };
  enum class Answer : uint8_t { WAITING, GRANTED, REFUSED };
  enum class Event : uint8_t { NONE, GRANTED, REFUSED, MOTOR_NOT_OFF, RELEASED };

  // ---- OTA task ----

  // ASKED: wait for answer(). HELD: the lift is already this transfer's (a superseding BEGIN).
  // BUSY: a release is still being served; try again shortly.
  Ask ask() {
    uint8_t s = FREE;
    if (state_.compare_exchange_strong(s, PENDING)) return Ask::ASKED;
    return s == HELD ? Ask::HELD : Ask::BUSY;
  }

  // GRANTED: the motor is off, go ahead. REFUSED: the lift is busy (consumes the refusal).
  Answer answer() {
    uint8_t s = state_.load();
    if (s == HELD) return Answer::GRANTED;
    if (s == REFUSED) {
      state_.compare_exchange_strong(s, FREE);
      return Answer::REFUSED;
    }
    return Answer::WAITING;
  }

  // No answer in time: take the question back. False if the loop answered first; then use answer().
  bool withdraw() {
    uint8_t s = PENDING;
    return state_.compare_exchange_strong(s, FREE);
  }

  // The session ended without a reboot: hand the lift back to the loop.
  void release() {
    uint8_t s = HELD;
    state_.compare_exchange_strong(s, RELEASING);
  }

  bool held() const { return state_.load() == HELD; }

  // ---- loop task ----

  // Call every pass. `safe`: the lift is not moving and the node is on the mesh.
  // motorOff() turns the driver off and returns true only if the driver confirms it is off.
  template <class Off, class Restore>
  Event service(bool safe, Off motorOff, Restore motorRestore) {
    uint8_t s = state_.load();
    if (s == PENDING) {
      if (!safe) {
        return state_.compare_exchange_strong(s, REFUSED) ? Event::REFUSED : Event::NONE;
      }
      if (!motorOff()) {                                 // before the grant: the flash work waits for it
        motorRestore();                                  // back to what the user last asked for
        return state_.compare_exchange_strong(s, REFUSED) ? Event::MOTOR_NOT_OFF : Event::NONE;
      }
      if (state_.compare_exchange_strong(s, HELD)) return Event::GRANTED;
      motorRestore();                                    // the task withdrew meanwhile
      return Event::NONE;
    }
    if (s == RELEASING) {
      motorRestore();
      state_.store(FREE);
      return Event::RELEASED;
    }
    return Event::NONE;
  }

  // Lift commands are refused while this holds.
  bool locked() const {
    uint8_t s = state_.load();
    return s == PENDING || s == HELD || s == RELEASING;
  }

 private:
  enum : uint8_t { FREE, PENDING, HELD, REFUSED, RELEASING };
  std::atomic<uint8_t> state_{FREE};
};

// The loop's motorRestore for OtaLock::service: stop any motion before the driver comes back on,
// as the return from maintenance mode does. (No move can start while locked; this is the backstop.)
template <class Stop, class Restore>
void releaseLift(bool moving, Stop stopMotion, Restore motorRestore) {
  if (moving) stopMotion();
  motorRestore();
}

}  // namespace relayota
