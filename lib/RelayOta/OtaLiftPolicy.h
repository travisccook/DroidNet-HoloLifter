// OtaLiftPolicy.h — which lift commands a firmware update over the mesh relay refuses.
//
// While an update holds the lift (OtaLock::locked()), anything that moves it, turns the motor
// driver on, or changes or reloads the motion settings is refused with the reason "updating".
// The e-stop, queries, motor off, holofan power and reboot stay available.
// Kept out of lib/LiftCommands, which is shared with DroidNet-HoloFan and must stay identical.
// Pure C++; host-tested in test/test_ota_lift_policy.
// Copyright (c) 2026 Travis Cook. SPDX-License-Identifier: MIT
#pragma once
#include <string.h>
#include "LiftCommands.h"

namespace relayota {

constexpr const char* REFUSAL_UPDATING = "updating";

// A mesh (or "hl" bench) #HL command: the refusal reason, or nullptr if it may run.
// Fails closed: only the commands listed as safe run, and the switch has no default, so a
// command added to the shared lib/LiftCommands is refused here and flagged by -Wswitch.
inline const char* meshRefusal(lift::Cmd c, bool updating) {
  if (!updating) return nullptr;
  switch (c) {
    case lift::Cmd::STOP: case lift::Cmd::MOTOR_OFF: case lift::Cmd::FAN_ON: case lift::Cmd::FAN_OFF:
    case lift::Cmd::REBOOT:
    case lift::Cmd::Q_STATUS: case lift::Cmd::Q_POS: case lift::Cmd::Q_LIMITS: case lift::Cmd::Q_ENC:
    case lift::Cmd::Q_INFO: case lift::Cmd::Q_HELP:
      return nullptr;
    case lift::Cmd::NONE:
    case lift::Cmd::UP: case lift::Cmd::DOWN: case lift::Cmd::HOME: case lift::Cmd::GOTO:
    case lift::Cmd::CLEAR: case lift::Cmd::MOTOR_ON: case lift::Cmd::SPEED: case lift::Cmd::MARGIN:
    case lift::Cmd::SAVE: case lift::Cmd::LOAD: case lift::Cmd::CFG_RESET:
      return REFUSAL_UPDATING;
  }
  return REFUSAL_UPDATING;
}

// A USB console command word (src/main.cpp). `hasArg`: it has an argument, which turns
// pos/position into a goto and speed/margin from a read into a write.
inline const char* usbRefusal(const char* word, bool hasArg, bool updating) {
  if (!updating || !word) return nullptr;
  static const char* const always[] = {"up", "down", "home", "goto", "clear", "reset", "enable",
                                       "saveconfig", "loadconfig", "resetconfig", "resettravel"};
  for (const char* w : always) if (strcmp(word, w) == 0) return REFUSAL_UPDATING;
  static const char* const withArg[] = {"pos", "position", "speed", "margin"};
  if (hasArg) for (const char* w : withArg) if (strcmp(word, w) == 0) return REFUSAL_UPDATING;
  return nullptr;
}

}  // namespace relayota
