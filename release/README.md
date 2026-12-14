# HoloLifter firmware release

Version 1.1.0-524e79c, built from commit 524e79c with pio run (pioarduino 55.03.312-1, Arduino-ESP32 3.3.12)
and packaged by tools/make_release.py. It is 1.1.0 (the lift guard and the counting-drift changes) with
updates over the WCB mesh relay: the first release that takes them.

Checked on one lift in a droid, over the mesh, on 2026-12-14: docs/RELAY_OTA_BENCH.md steps 0 to 6
passed, except the parts listed as not run under "Bench results" below (manifest.json:
tested_on_hardware true). hololifter.bin is byte for byte the image the lift runs at the end of that
bench. hololifter.factory.bin has not been flashed on a board: untested.

    manifest.json            version, commit, chip family, image marker, and each file's
                             name, size and SHA-256 (the shared DroidNet relay format)
    hololifter.bin           the application image: the one to send over the mesh or Wi-Fi
    hololifter.factory.bin   whole flash image for offset 0x0 over USB (bootloader, partitions, app)

    FILE                     BYTES    SHA-256
    hololifter.bin           1112960  98c658262b3854e1802be47c9be8afa481fbef8fb6f4d7bb39bf781147f89d53
    hololifter.factory.bin   1178496  c6815f5c982c487a2a2d735d6268597399bbb382f4adf48ce7117688b0b475c4

manifest.json is the file for a program to read. DroidNetSignalBooster
tools/mesh_ota_send.py checks it before it sends anything: ota.method
"wcb-relay", chip_family 0 (classic ESP32), the image marker
DROIDNET-IMAGE:HoloLifter:thingplus, size and SHA-256. Its confirm asks the
lift for #HLI afterwards and expects the manifest's version.

The images hold no credential: the mesh password and the Wi-Fi profiles live
in the lift's NVS, set over USB or the mesh.

## Updating over the mesh

Keep a WCB switched on and in range, and the lift standing still. On the
SignalBooster, with release/ copied there:

    python3 tools/mesh_ota_send.py --wcb <port> --target 15 release/manifest.json

The lift has to run a relay-OTA build already (this one or later). A lift on a
build without relay OTA (1.1.0, for one) gets this build once over Wi-Fi,
below; the bench's step 0 did that, from 1.1.0.

## Updating over Wi-Fi (fallback)

Wi-Fi maintenance mode stays in this release as the fallback. A later release
is planned to retire it on the lift; this one does not. Put the node in
maintenance mode, then:

    curl -X POST -H 'Content-Type: application/octet-stream' \
         --data-binary @release/hololifter.bin http://hololifter.local/api/ota

Check the image against the SHA-256 above first. Keep a WCB switched on and in
range: the new image must hear the mesh within 30 s of booting, or the node
rolls back to the previous image. docs/MAINTENANCE_API.md has the whole
procedure and the rollback rule.

## Bench results

On 2026-12-14, on one lift in a droid (not a bench lift, so nothing that needs
hands was done), sending from a SignalBooster with tools/mesh_ota_send.py
through a WCB, target 15. Each image, about 1.1 MB, took 298 to 331 s to send,
and the sender's confirm about 50 s more. Two bench-only images were sent as
well and are not in release/: a build of the same commit with
-DHOLOFAN_LOOP_TIMING (version 1.1.0-524e79c-dirty), and the rollback-test
image (env esp32thing_plus_rollbacktest).

    STEP  WHAT                                    RESULT
    ----  --------------------------------------  ------------------------------------------
    0     setup: this image over Wi-Fi            passed: from 1.1.0 to 1.1.0-524e79c, and
          maintenance mode                        #HLI showed the other slot
    1     normal update, twice: this image to     passed both times: started, BEGIN ok,
          the timing build, then the timing       progress every 64 KB and END verified
          build back to this image                arrived as RTERM; the sender exited 0,
                                                  its confirm saw the new version, and
                                                  #HLI showed the other slot
    1     loop stall during a transfer (the       313 one-second readings, 308 of them
          timing build receiving this image)      during the transfer: median 42 ms,
                                                  95th percentile 47 ms, worst 49 ms;
                                                  12 ms with the lift idle
    1     relay_ota stack                         3724 to 3824 B never used in every
                                                  session (of 6144 B): no change needed
    1     ACK add_peer/send failures, "not        none in any step
          mirrored" lines, the driver read-back
          refusal
    1     a limit switch pressed by hand during   not run (needs hands): untested
          a transfer
    1     #HLU refused and #HLS accepted during   not run: the lift's guard was on and
          a transfer; the USB console checks      they were not sent, and the lift has no
                                                  USB cable in the droid. Host-tested only
    1     the lines printed after the reboot      not seen (USB only, no cable); #HLI's
          ("new image ... marked valid")          version and slot were the evidence
    2     update sent while the lift moves        passed: BEGIN, sent 120 ms after a
                                                  #HLD, was refused ("the board refused
                                                  to start"), the sender exited 1, and
                                                  the lift finished lowering onto its
                                                  lower switch. The bench notes give the
                                                  lift's reason as "update over the mesh
                                                  refused: the lift is moving"; that lift
                                                  line was not kept in the saved logs.
                                                  Sent again with the lift idle: passed
                                                  as in step 1
    3     transfer abandoned (sender stopped by   passed: 30 s after the last frame,
          SIGTERM at about 20 %, no ABORT)        "lift released", "aborted (current app
                                                  intact)" and "session reaped"; the
                                                  firmware was unchanged, and the lift
                                                  then homed, rose and lowered normally
    4     rollback over the relay                 passed: END verified, then the
                                                  rollback-test image (it never starts
                                                  the mesh) rolled back on its own; #HLI
                                                  showed the previous version and slot
    5     classic-ESP32 image without the image   passed: the whole image sent, then "END:
          marker (the 1.1.0 Wi-Fi image)          refused", "aborted (current app
                                                  intact)", "lift released"; the sender
                                                  exited 1, the firmware was unchanged
    5     an ESP32-S3 image                       not run on the board (no ESP32-S3 relay
                                                  manifest exists). The sender's refusal
                                                  on the image header was checked
                                                  offline, nothing sent; the board's own
                                                  chip-family check is host-tested only
    6     bootloader rollback support             settled off the bench (the framework's
                                                  sdkconfig), and step 4 proved it on
                                                  the board
    -     last: the timing build back to this     passed: the confirm saw 1.1.0-524e79c
          image                                   and #HLI showed the other slot

## Making a release

On a clean checkout, in a directory whose path says nothing private (the
binaries hold the build machine's paths as text), with the paths mapped so the
image names the framework's files as /opt/pio/... and the project's own files
by relative paths:

    PLATFORMIO_BUILD_FLAGS="-fmacro-prefix-map=$HOME/.platformio=/opt/pio -fmacro-prefix-map=$PWD=." pio run
    python3 tools/make_release.py
    python3 tools/check_private.py

Then `strings release/*.bin | grep -E '/Users/|/private/'` should print
nothing. make_release.py refuses an image that lacks the marker, or the version
(HOLOLIFTER_VERSION_BASE "-" commit) of the commit it runs on, and writes
tested_on_hardware false: set it to true only after docs/RELAY_OTA_BENCH.md
passes with that image. Commit the three files and this README together. The
bench rollback image:

    pio run -e esp32thing_plus_rollbacktest
    python3 tools/make_release.py --env esp32thing_plus_rollbacktest

writes release/rollbacktest/, which git ignores. Never commit it, or a build
with -DHOLOFAN_LOOP_TIMING.
