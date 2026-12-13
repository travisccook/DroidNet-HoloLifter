# Relay OTA bench checklist (HoloLifter)

Updates over the WCB mesh relay are host-tested only. Run every step below on
the bench, with the lift's USB console open (`pio device monitor`, 115200), before
Wi-Fi maintenance mode is retired. Record the result of each step in the release
notes; a step not run stays "untested".

Every send goes from the SignalBooster:

    python3 tools/mesh_ota_send.py --wcb <port> --target <lift's WCB number> <manifest>

<port> is the relay WCB's serial port on the Booster; the lift's WCB number is
15 unless it was changed (`#HLZI`). Copy release/ (and, for step 4,
release/rollbacktest/) to the Booster first.

## 0. Setup

- The lift runs a relay-OTA build. A lift on an older build gets its first one
  over Wi-Fi maintenance mode (README "Updates over Wi-Fi").
- Homed, standing still, motor driver enabled. A WCB is switched on and in range.
- Note `#HLI` (or USB `version`): `ver=<base>-<commit>` and the slot.

## 1. Normal update

    mesh_ota_send.py ... release/manifest.json

Expected:

- On the console, `[ota] update over the mesh started: motor driver off, lift commands refused`,
  then `[ota] BEGIN session ... ok` and `[ota] <n> B received` every 64 KB.
- Then `[ota] END: verified, rebooting into the new image`.
- After the reboot, `[ota] new image: must reach the mesh within 30 s` and then
  `[ota] new image marked valid`.
- The sender exits 0, and its confirm sees `ver=` the manifest's version.
- `#HLI` shows the other slot.

While the transfer runs, also check:

- `#HLU` and USB `up` are refused ("updating"); USB `status` and `#HLQ` still answer.
- `#HLS` and USB `stop` are accepted.
- Limits still read: press a limit switch by hand and see USB `limits` change.
- Build once with `-DHOLOFAN_LOOP_TIMING` in build_flags and watch
  `[timing] loop max_us` during the transfer. The flash erases stall both
  cores; each should stay around one 4 KB sector erase (tens of ms). Note the worst value.

## 2. Refused while moving

Start `#HLU` (or USB `up`), then send the update while the lift moves.

Expected:

- `[ota] update over the mesh refused: the lift is moving`.
- The sender fails at BEGIN (exit 1).
- The lift finishes its move, and the firmware is unchanged.

## 3. Abandoned transfer reaped

Start an update and kill the sender (Ctrl-C) about halfway through.

Expected:

- About 30 s after the last frame: `[ota] aborted (current app intact)` and
  `[ota] no frame for 30 s: session reaped`, then
  `[ota] update over the mesh ended without a new image: lift released`.
- `#HLU` then moves the lift. The motor driver is back on unless it was
  turned off (`#HLOF`) before the update.
- The firmware is unchanged.

## 4. Rollback over the relay

    pio run -e esp32thing_plus_rollbacktest
    python3 tools/make_release.py --env esp32thing_plus_rollbacktest
    mesh_ota_send.py ... release/rollbacktest/manifest.json

The rollback-test image never starts the mesh.

Expected:

- END verified and a reboot, then `[test] ROLLBACK TEST IMAGE: mesh deliberately not started`.
- About 30 s later, `[ota] mesh not up within 30 s: rolling back`.
- A reboot into the previous image, which reaches the mesh; `#HLI` shows the old slot and version.
- The sender has no confirm for this manifest; the board itself is the evidence.

## 5. Wrong-board image refused

Two cases, and neither may flash anything:

- An ESP32-S3 image: send a FlthyHPs or PSI Pro manifest with `--target` set to the lift.
  The sender itself refuses it, because the image header's chip id does not match.
  To test the board, use a copy of that manifest edited to say chip_family 0:
  the sender then refuses on the header too.
  The board's own check is that BEGIN carries family 0, and that check is host-tested only.
- A classic-ESP32 image of another project, or a HoloLifter build from before
  relay OTA: edit a copy of its manifest to drop `image_marker`. Expected: the
  transfer runs to the end, then `[ota] END: refused`, `[ota] aborted (current app intact)`
  and `... lift released`. The firmware is unchanged.

## After the bench

When steps 1-5 pass, set tested_on_hardware to true in the next release's
manifest, and plan the release that retires Wi-Fi maintenance mode on the lift
(plan docs/superpowers/plans/2026-12-12-mesh-relay-ota.md, "Decisions").
