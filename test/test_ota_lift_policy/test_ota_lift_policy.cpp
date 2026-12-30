// Host tests for lib/RelayOta/OtaLiftPolicy.h: which lift commands a firmware update over the
// mesh relay refuses. HoloLifter-only (lib/LiftCommands and its suite are shared with
// DroidNet-HoloFan and stay identical).
// Copyright (c) 2026 Travis Cook. SPDX-License-Identifier: MIT
#include <unity.h>
#include "OtaLiftPolicy.h"

using lift::Cmd;
using relayota::meshRefusal;
using relayota::usbRefusal;

void setUp() {}
void tearDown() {}

void test_move_refused_with_reason_updating() {
  TEST_ASSERT_EQUAL_STRING("updating", meshRefusal(Cmd::UP, true));
  TEST_ASSERT_EQUAL_STRING("updating", meshRefusal(Cmd::DOWN, true));
  TEST_ASSERT_EQUAL_STRING("updating", meshRefusal(Cmd::HOME, true));
  TEST_ASSERT_EQUAL_STRING("updating", meshRefusal(Cmd::GOTO, true));
}

void test_motor_and_config_changes_refused() {
  const Cmd refused[] = {Cmd::MOTOR_ON, Cmd::CLEAR, Cmd::SPEED, Cmd::MARGIN,
                         Cmd::SAVE, Cmd::LOAD, Cmd::CFG_RESET};
  for (Cmd c : refused) TEST_ASSERT_EQUAL_STRING("updating", meshRefusal(c, true));
}

// E-stop, queries, motor off, holofan power and reboot stay available during an update.
void test_stop_queries_and_safe_commands_allowed() {
  const Cmd allowed[] = {Cmd::STOP, Cmd::MOTOR_OFF, Cmd::FAN_ON, Cmd::FAN_OFF, Cmd::REBOOT,
                         Cmd::Q_STATUS, Cmd::Q_POS, Cmd::Q_LIMITS, Cmd::Q_ENC, Cmd::Q_INFO, Cmd::Q_HELP};
  for (Cmd c : allowed) TEST_ASSERT_NULL(meshRefusal(c, true));
}

void test_nothing_refused_without_an_update() {
  TEST_ASSERT_NULL(meshRefusal(Cmd::UP, false));
  TEST_ASSERT_NULL(meshRefusal(Cmd::MOTOR_ON, false));
  TEST_ASSERT_NULL(usbRefusal("up", false, false));
}

// The USB console: the same rule, by command word. A word that only reads a value is allowed.
void test_usb_console() {
  const char* moves[] = {"up", "down", "home", "goto", "clear", "reset", "enable",
                         "saveconfig", "loadconfig", "resetconfig", "resettravel"};
  for (const char* w : moves) TEST_ASSERT_EQUAL_STRING_MESSAGE("updating", usbRefusal(w, false, true), w);
  TEST_ASSERT_EQUAL_STRING("updating", usbRefusal("pos", true, true));      // pos <n> is a goto
  TEST_ASSERT_EQUAL_STRING("updating", usbRefusal("position", true, true));
  TEST_ASSERT_EQUAL_STRING("updating", usbRefusal("speed", true, true));
  TEST_ASSERT_EQUAL_STRING("updating", usbRefusal("margin", true, true));
  const char* reads[] = {"pos", "position", "speed", "margin"};
  for (const char* w : reads) TEST_ASSERT_NULL_MESSAGE(usbRefusal(w, false, true), w);
  const char* fine[] = {"stop", "status", "limits", "encoder", "version", "disable", "relay",
                        "holofan", "hl", "mesh", "help", "motorid"};
  for (const char* w : fine) TEST_ASSERT_NULL_MESSAGE(usbRefusal(w, false, true), w);
  TEST_ASSERT_NULL(usbRefusal(nullptr, false, true));
}

// Fail closed: a command this policy does not know (one added to the shared lib/LiftCommands
// later) is refused during an update, never let through.
void test_unknown_command_refused() {
  TEST_ASSERT_EQUAL_STRING("updating", meshRefusal((Cmd)999, true));
  TEST_ASSERT_EQUAL_STRING("updating", meshRefusal(Cmd::NONE, true));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_move_refused_with_reason_updating);
  RUN_TEST(test_motor_and_config_changes_refused);
  RUN_TEST(test_stop_queries_and_safe_commands_allowed);
  RUN_TEST(test_nothing_refused_without_an_update);
  RUN_TEST(test_usb_console);
  RUN_TEST(test_unknown_command_refused);
  return UNITY_END();
}
