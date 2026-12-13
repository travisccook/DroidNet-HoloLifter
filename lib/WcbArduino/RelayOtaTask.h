// Firmware updates over the WCB mesh relay (ESP32 glue for lib/RelayOta).
//
// A relay WCB, driven by its ?OTA,* serial commands (DroidNetSignalBooster tools/mesh_ota_send.py),
// streams the image to this node with the WCB's own ESP-NOW OTA packets. MeshRadio's frame tap
// copies them (Wi-Fi task) into a queue of 12; a FreeRTOS task on core 0 drains it into
// relayota::Session and does the esp_ota_* flash work there, so the loop task (limits, e-stop,
// motion) keeps running through the transfer, as MaintServer does for a Wi-Fi upload.
// Copyright (c) 2026 Travis Cook. SPDX-License-Identifier: MIT
#ifndef RELAY_OTA_TASK_H
#define RELAY_OTA_TASK_H
#include <Arduino.h>
#include "NodeConfig.h"

namespace relayotatask {

// Create the queue, the session for this node's mesh identity (id, octets, password) and the
// core-0 task, and install MeshRadio's frame tap. Call once, before MeshRadio::start().
bool start(const nodecfg::NodeConfig& cfg);

// True while a transfer holds the lift (loop task).
bool active();

}  // namespace relayotatask

#endif
