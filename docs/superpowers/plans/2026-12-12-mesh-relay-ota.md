# HoloLifter mesh relay OTA Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** HoloLifter takes firmware updates over the WCB mesh relay, the same way as every other DroidNet ESP32 fork, sent from the Booster by `tools/mesh_ota_send.py`. Today it uses Wi-Fi maintenance mode.

**Architecture:** port the FlthyHPs receiver (session core, image marker, 30 s keep-or-roll-back) into a host-tested library here. Then hook 55- and 243-byte relay frames off the ESP-NOW receive callback, before they reach `WcbNode::ingest`, and do the flash work on a core-0 task, the way `MaintServer` does. That keeps the loop task (limits, e-stop, motion) running through the slot erase and the writes. The existing `ValidityGate` stays as the rollback gate: it doesn't care how the image arrived.

**Tech Stack:** Arduino-ESP32 3.3.12 (pioarduino 55.03.312-1), ESP-IDF `esp_ota_*`, ESP-NOW v2, Unity (`pio test -e native`).

**Spec:** the owner's decision of 2026-12-12: every DroidNet ESP32 fork (FlthyHPs, PSI Pro, HoloLifter; HoloFan maybe the exception) updates by mesh relay OTA, never through the WCB Wizard. Design reference: DroidNet-FlthyHPs `docs/superpowers/specs/2026-12-12-esp32-wcb-port-design.md`, section "OTA updates through the SignalBooster". The sender is DroidNetSignalBooster `tools/mesh_ota_send.py`.

## Global Constraints

- Relay protocol, as in WCB firmware and NaviCore: packet types BEGIN 20, DATA 21, ACK 22, END 23, ABORT 24.
  - Control frame 55 B; data frame 243 B with 192 B of payload.
  - Every DATA frame is answered with the write cursor.
  - An END answer always carries offset 0.
- **Chip family 0 (classic ESP32).** The board refuses any other family at BEGIN.
- **Image marker `DROIDNET-IMAGE:HoloLifter:thingplus`.** END refuses an image without it.
- **The lift must be idle.**
  - BEGIN is refused while `motion.isMoving()`.
  - During a session, lift commands are refused and the motors stay disabled.
  - Limits and e-stop keep running throughout.
- **Rollback:** a new image that hears no WCB within 30 s rolls back. The existing `ValidityGate` and `verifyRollbackLater()` do this.
- **Partitions:** default_16MB, two app slots, no factory partition. Unchanged.
- **No credentials in images:** the mesh password lives in NVS (`ConfigStore`), so release images can stay committed in `release/`.
- **Credit:** the receiver is ported from Greg Hulette's NaviCore `navicore_ota.h` (MIT), by way of FlthyHPs `src/ota/ota_core.h`. Keep the credit.

## Review Focus

1. A relay frame that is also a valid WCB frame size: the hook must take only 55 and 243 B frames whose packetType is 20–24. Every other frame still reaches `ingest`.
2. A long erase on BEGIN must not stall the loop. Limits and e-stop are checked while the core-0 task erases.
3. A lift command arriving mid-transfer is refused with a console reason, never queued.
4. A transfer abandoned mid-way (sender killed) is reaped after 30 s idle, and the lift becomes usable again.
5. An image for another board (a FlthyHPs or PSI image) is refused: the chip family is wrong at BEGIN, and the marker is missing at END.

---

### Task 1: `lib/RelayOta`, the session core and marker scan (host-tested)

**Files:** Create `lib/RelayOta/RelayOtaCore.h`, and `test/test_relay_ota/test_relay_ota.cpp`.

**Interfaces:**
- Produces `relayota::Session<Flash>`, a port of FlthyHPs `flthyota::Session`:
  - `onPacket(const uint8_t*, uint16_t, uint32_t nowMs) -> Reply`
  - `tick(nowMs)`, `touch(nowMs)`, `active()`, `written()`
- Produces `relayota::isOtaFrameLength(int)`, `relayota::IMAGE_MARKER`, and `relayota::MarkerScan`.

- [ ] Port FlthyHPs `test/host/test_ota_core.cpp` (58 checks) to Unity, with chip family 0 and the marker above. Run `pio test -e native -f test_relay_ota`. Expected: FAIL, header missing.
- [ ] Port `src/ota/ota_core.h` into `RelayOtaCore.h` (namespace `relayota`, the marker renamed). Run the same command. Expected: PASS.
- [ ] Commit.

### Task 2: the radio hook and the core-0 OTA task

**Files:**
- Modify `lib/WcbArduino/MeshRadio.cpp`: in `onRecv`, frames for which `isOtaFrameLength(len)` holds and whose type is 20–24 go to a FreeRTOS queue of 12; everything else goes to `ingest` as now.
- Create `lib/WcbArduino/RelayOtaTask.{h,cpp}`:
  - a core-0 task that drains the queue into `Session`, with an `esp_ota_*` flash adapter;
  - ACKs sent by `esp_now_send` to the relay's MAC, built from its WCB number the same way `WcbPeers` builds peer MACs;
  - the relay added as a peer if needed.
- Modify `src/HoloMesh.cpp` to start the task with the mesh, and expose `relayOtaActive()`.

- [ ] Add a native test for the frame filter: lengths 55 and 243 with types 20–24 are taken; type 7 at length 55 and anything at length 252 are not. Watch it fail, implement, watch it pass.
- [ ] Build `pio run -e esp32thing_plus`. Expected: links. The host suite stays green.
- [ ] Commit.

### Task 3: lift safety during a transfer

**Files:** Modify `src/HoloMesh.cpp`, `src/main.cpp`, and `lib/LiftCommands` (refusal path).

- [ ] Add a native test in `test_lift_commands`: with an OTA session active, a move command is refused with the reason `updating`. Watch it fail.
- [ ] Implement:
  - BEGIN is refused (status ERR) while the lift is moving; the glue checks before handing BEGIN to `Session`.
  - Motors are disabled at BEGIN and stay disabled until reboot or teardown.
  - Lift commands are refused while `relayOtaActive()`.
- [ ] Build, run the host suite, commit.

### Task 4: release, manifest and docs

**Files:**
- `release/README.md`, `release/manifest.json` and the script or steps that write them.
- `README.md` and `docs/MAINTENANCE_API.md`.
- A new `docs/RELAY_OTA_BENCH.md`.

- [ ] The manifest becomes the shared format:
  - `ota.method` is `"wcb-relay"` and `chip_family` is 0;
  - add `image_marker`;
  - `version` becomes `HOLOLIFTER_VERSION` plus the commit, the same scheme as FlthyHPs `MESH_FW_BASE "-" WDP_FW`; add the stamp script to the env.
  - The release step checks that the marker and the version are in the image.
- [ ] Bench checklist (`docs/RELAY_OTA_BENCH.md`), sent with `tools/mesh_ota_send.py --wcb <port> --target <lift's WCB number> release/manifest.json`. Steps: normal update; refused while moving; abandoned transfer reaped; rollback with the rollbacktest image sent over the relay; wrong-board image refused.
- [ ] Commit.

## Decisions

- **Wi-Fi maintenance mode** (`MaintServer`, `MaintFsm`, `#HLZX`). **Decided 2026-12-12: keep it** as a fallback until relay OTA has passed the bench on the lift, then retire it in the next release. This plan doesn't remove or change it. It serves only OTA (`/api/info`, `/api/ota`, `/api/done`), so retiring it later also removes the Wi-Fi profiles from the lift.
- **The Booster's `tools/holofan_rollout.py`** updates the lift through maintenance mode. Its lift step should move to `mesh_ota_send.py`. That file belongs to the Booster's HoloFan work, so coordinate with that session rather than editing it here.

## Not in this plan

HoloFan (it may keep its own path), any Wizard change, and the Booster's Droid-tab update feature.
