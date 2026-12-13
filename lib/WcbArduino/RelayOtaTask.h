// Firmware updates over the WCB mesh relay (ESP32 glue for lib/RelayOta).
//
// A relay WCB, driven by its ?OTA,* serial commands (DroidNetSignalBooster tools/mesh_ota_send.py),
// streams the image to this node with the WCB's own ESP-NOW OTA packets. MeshRadio's frame tap
// copies them (Wi-Fi task) into a queue of 12; a FreeRTOS task on core 0 drains it into
// relayota::Session and does the esp_ota_* flash work there, as MaintServer does for a Wi-Fi
// upload, so the loop task (limits, e-stop) runs between flash operations. It does not run
// during one: on a classic ESP32 each sector erase or page write pauses both cores (tens of ms),
// which is why the lift must be idle with its motor driver off for the whole transfer.
// Copyright (c) 2026 Travis Cook. SPDX-License-Identifier: MIT
#ifndef RELAY_OTA_TASK_H
#define RELAY_OTA_TASK_H
#include <Arduino.h>
#include "NodeConfig.h"
#include "OtaLock.h"

namespace relayotatask {

// Create the queue, the session for this node's mesh identity (id, octets, password) and the
// core-0 task, and install MeshRadio's frame tap. Call once, before MeshRadio::start().
bool start(const nodecfg::NodeConfig& cfg);

// True while a transfer holds the lift: lift commands are refused (loop task).
bool active();

// Loop task, every pass, before commands are dispatched. Answers a BEGIN waiting for the lift:
// refused unless `safe` (not moving, on the mesh) and motorOff() confirms the driver is off;
// then the grant. After a session that ends without a reboot, motorRestore() runs.
// A refused BEGIN is answered ERR, and the Booster's mesh_ota_send.py does not retry it: the
// attempt ends, and the owner runs it again once the lift is idle.
// Loop task, every pass: hand the OTA task's queued log lines (already printed on USB) to
// `toMesh`, at most 8 per call, then one line saying how many were dropped, if any.
void drainLog(void (*toMesh)(const char* line));

relayota::OtaLock::Event service(bool safe, bool (*motorOff)(), void (*motorRestore)());

}  // namespace relayotatask

#endif
