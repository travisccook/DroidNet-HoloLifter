# Relay OTA bench checklist (HoloLifter)

Run every step below on the bench before Wi-Fi maintenance mode is retired.
Record the result of each step in the release notes; a step not run stays
"untested".

Status: 1.1.0-524e79c passed steps 0 to 6 on one lift in a droid on
2026-12-14; release/README.md, "Bench results", has each step's result. Not
run there, so still untested: step 1's limit-switch press (needs hands);
#HLU / #HLS and the USB console during a transfer (host-tested only); the USB
lines after the reboot (#HLI's version and slot stood in for them); and step
5's ESP32-S3 case on the board (the sender's refusal was checked offline).
Wi-Fi maintenance mode stays as the fallback until a later release retires it.

## Reading the lift without a USB cable

The lift's console lines reach the mesh as RTERM, sent to the node that last
sent the lift a command. Before each step, send any #HL command from the WCB
the Booster reads (for example `;w15,#HLI`); from then on the `[ota]` lines
below arrive there. The USB console (`pio device monitor`, 115200) shows the
same lines, for a bench lift that has a cable.

Over RTERM, no hands needed:

- Every `[ota]` line of the update task: BEGIN, `<n> B received` (every 64 KB),
  END, `session ended`, `no frame for 30 s: session reaped`, `aborted (current
  app intact)`, the esp_ota_* errors, `ACK add_peer/send failed`, and
  `relay_ota stack: <n> B never used`. That task runs on core 0 and prints to
  USB at once; the loop copies each line to the mesh from a mailbox of 8 lines.
  If the mailbox fills, the mesh gets `[ota] <n> log line(s) not mirrored ...`
  instead (USB still has them all).
- The loop's own lines: `update over the mesh started/refused/ended`, the
  driver read-back refusal (`the motor driver did not confirm it is off`), and
  the command refusals (`[ota] refused #HLU: updating ...`).
- `[timing] loop max_us` in a build with `-DHOLOFAN_LOOP_TIMING`.
- `#HLQ` (state, limits) and `#HLI` (version, slot) as #HL replies.

Not over RTERM:

- Lines printed after a reboot until the first command arrives (`new image on
  trial: ...`, `mesh not up within 30 s: rolling back`): the lift mirrors to
  nobody until then. The evidence is `#HLI` afterwards: the version and the slot
  (and the sender's confirm in step 1). To see `new image marked valid`, which
  1.1.1 prints 2 minutes after its start, send `#HLI` before that.
- RTERM is limited to 20 lines a second; a burst beyond that is dropped on the mesh.

Needs hands (a bench lift, never one in the droid):

- Step 1's limit check: pressing a limit switch while the transfer runs.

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

    mesh_ota_send.py ... <manifest.json written by tools/make_release.py>

(release/ holds 1.1.0-524e79c, the relay release that passed this bench. For a
new build, make_release.py writes tested_on_hardware false; commit it with
true only once this bench passes with that image.)

Expected:

- Over RTERM (and USB), `[ota] update over the mesh started: motor driver off, lift commands refused`,
  then `[ota] BEGIN session ... ok` and `[ota] <n> B received` every 64 KB.
- Then `[ota] END: verified, rebooting into the new image` and the stack line.
  The loop mirrors them within a pass; the reboot comes about 0.4 s later
  (three ACK resends), so both should arrive. If they do not, USB has them.
- After the reboot (USB only, see above), `[ota] new image on trial: ...`, and
  2 minutes later `[ota] new image marked valid` (up to 1.1.0: `[ota] new image:
  must reach the mesh within 30 s`, and marked valid seconds later).
- The sender exits 0, and its confirm sees `ver=` the manifest's version. A
  manifest written since 1.1.1 has it ask 135 s after END, once the trial is over.
- `#HLI` shows the other slot.

While the transfer runs, also check:

- `#HLU` and USB `up` are refused ("updating"); USB `status` and `#HLQ` still answer.
- `#HLS` and USB `stop` are accepted.
- Limits still read: press a limit switch by hand and see `#HLL` (or USB
  `limits`) change. Hands only: skip it on a lift in the droid and record it untested.
- Build once with `-DHOLOFAN_LOOP_TIMING` in build_flags and watch
  `[timing] loop max_us` during the transfer. On a classic ESP32 each sector
  erase or page write pauses both cores: limits are not polled and a #HLS waits
  during it. Each pause should stay around one 4 KB sector erase (about 45 ms
  typical; the W25Q128 datasheet allows up to about 400 ms). Note the worst value.
- After END, the console prints `[ota] relay_ota stack: <n> B never used`.
  Note n; under about 1024 B, raise the task's stack (6144 B, RelayOtaTask.cpp).
- No `[ota] ACK add_peer failed` or `[ota] ACK send failed` line. One of those
  means the sender's "no answer from board" was a radio-side fault on the lift.
- No `[ota] update over the mesh refused: the motor driver did not confirm it is off`.
  It would mean the read-back of the driver-enable register (SCMD 0x70) does not
  read 0 after a disable. If it appears every time, the read-back itself is
  wrong on this driver: report it, do not work around it.

## 2. Refused while moving

Start `#HLU` (or USB `up`), then send the update while the lift moves.

Expected:

- `[ota] update over the mesh refused: the lift is moving`.
- The sender fails at BEGIN (exit 1). mesh_ota_send.py does not retry a refused
  BEGIN: that attempt is over. It retries only a BEGIN with no answer. Its error
  text ("the board refused to start: wrong chip, an image too big for its slot,
  or it is busy ...") does not name "lift moving"; the lift's console says which it was.
- The lift finishes its move, and the firmware is unchanged.
- Send again once the lift is idle: it goes through (step 1).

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

## 6. Settled off the bench

The bootloader's rollback support (CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y,
CONFIG_APP_ROLLBACK_ENABLE=y) is on in the pioarduino 55.03.312-1 framework's
sdkconfig (framework-arduinoespressif32-libs/esp32/sdkconfig). Step 4 still
proves it on the board.

## Booster follow-ups

DroidNetSignalBooster tools/holofan_rollout.py (origin/main) updates the lift
through maintenance mode. When its lift step moves to the relay, it needs these
changes; they belong to the Booster, not this repo:

- lift_ota(): replace `;w15,#HLZX<p>`, GET /api/info and POST /api/ota on
  hololifter.local with `tools/mesh_ota_send.py --wcb <relay port> --target 15
  <release>/manifest.json`. The manifest carries the SHA-256 and the marker, so the
  separate sha256 argument can go, or be kept as a second check.
- NEW_VERSION = "1.1.0" and ROLLBACK_VERSION = "1.0.3" are compared exactly, in
  lift_ota (`new.get("ver") == expect_version`) and _info_problems
  (`info.get("ver") == NEW_VERSION`). A lift now announces `<base>-<commit>`
  (1.1.0-<commit> now that lift-guard and the relay are merged). Take the
  expected version from the manifest's "version" field, or compare only the base
  before the first "-".
- _carries_version(data, v) checks `v + "\0"`: pass it the full version with the
  commit; "1.1.0" alone no longer matches an image.
- The manifest's confirm (`;w{target},#HLI`, expect `ver={version}(?:\s|$)`,
  after 45 s for 1.1.0 and 135 s from 1.1.1) replaces the 45 s settle and the
  #HL:INFO poll.
- The rollback image needs its own relay manifest:
  `python3 tools/make_release.py --env esp32thing_plus_rollbacktest` writes
  release/rollbacktest/.
- BEGIN is refused while the lift moves, and mesh_ota_send.py does not retry a
  refused BEGIN: the step must run with the lift idle (after any check that
  moves it has stopped), and treat a refusal as "rerun when idle".

## After the bench

When steps 1-5 pass, set tested_on_hardware to true in the next release's
manifest, and plan the release that retires Wi-Fi maintenance mode on the lift
(plan docs/superpowers/plans/2026-12-12-mesh-relay-ota.md, "Decisions").

Done for 1.1.0-524e79c (2026-12-14): its manifest says tested_on_hardware true.
The release that retires Wi-Fi maintenance mode is still to come; until then
the lift keeps it as the fallback.
