// When a new version installed by an update is kept for good (HoloLifter 1.1.1). Header-only, pure
// C++. HoloLifter-only: the HoloFan's is lib/FanLogic/UpdateTrial.h in DroidNet-HoloFan.
//
// The bootloader starts a new image on trial (ESP-IDF's PENDING_VERIFY): until the image marks itself
// valid, any restart or power-off starts the old one again, by itself. Up to 1.1.0 the lift marked
// itself valid at its first mesh frame, seconds after its first start. That is too early to know that
// it stays up, and nobody can open the droid.
//
//   first 30 s   maint::ValidityGate (shared with the HoloFan): no mesh, and the old version is back
//   kept         once the mesh was heard, the image has run TRIAL_RUN_MS and the next update can reach
//                it; never while the lift moves, because the mark erases a flash sector, and that
//                stops the loop that watches the limit switches
// Copyright (c) 2026 Travis Cook. SPDX-License-Identifier: MIT
#ifndef UPDATE_TRIAL_H
#define UPDATE_TRIAL_H
#include <stdint.h>

namespace relayota {

constexpr uint32_t TRIAL_RUN_MS   = 120000;
constexpr uint32_t TRIAL_RETRY_MS = 30000;   // the mark failed: the next try

// Whether the first 30 s need the mesh. Not on a lift without a mesh password: its updates come over
// Wi-Fi. A version that finds neither a password nor a Wi-Fi network can't read the settings the
// update came in by, and nobody could reach it: it waits for a mesh it never gets, and goes back.
constexpr bool trialNeedsMesh(bool meshPassword, bool wifiNetwork) { return meshPassword || !wifiNetwork; }

class UpdateTrial {
 public:
  // onTrial: the running image is in PENDING_VERIFY.
  void begin(bool onTrial, uint32_t now) {
    onTrial_ = onTrial;
    mesh_ = false;
    wait(TRIAL_RUN_MS, now);
  }

  // The gate's VALID.
  void meshHeard() { mesh_ = true; }

  // Call every loop. True: mark the image valid now, then call marked().
  bool keep(bool canUpdate, bool standsStill, uint32_t now) {
    if ((uint32_t)(now - since_) >= waitMs_) waited_ = true;   // once and for all: millis() wraps
    return onTrial_ && mesh_ && waited_ && canUpdate && standsStill;
  }

  // ok: the image is kept, by its own entry in the flash. Else it stays on trial, and keep() says so
  // again after TRIAL_RETRY_MS, for as long as the lift runs.
  void marked(bool ok, uint32_t now) {
    if (ok) onTrial_ = false;
    else wait(TRIAL_RETRY_MS, now);
  }

 private:
  void wait(uint32_t ms, uint32_t now) {
    since_ = now;
    waitMs_ = ms;
    waited_ = false;
  }

  bool     onTrial_ = false;
  bool     mesh_ = false;
  bool     waited_ = false;
  uint32_t since_ = 0;
  uint32_t waitMs_ = 0;
};

}  // namespace relayota
#endif
