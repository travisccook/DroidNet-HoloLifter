# HoloLifter firmware release

Version 1.1.2-7393e1a, built from commit 7393e1a with pio run (pioarduino 55.03.312-1, Arduino-ESP32 3.3.12)
and packaged by tools/make_release.py. It brings down a lift whose lower switch and count disagree, notices
a lift that was moved by hand, and makes sure of the bottom when it homes (README.md, "What has been
tested"; docs/SERIAL_COMMANDS.md). It holds the changes of 1.1.1 too, which had no release of its own.

Tried on one lift in a droid on 2026-12-30: the update over the mesh, homing, heights, lowering, and one
move by hand ("Bench results" below). What it does when a plug or a switch fails, when it restarts while
the lift is up, and on a lift of another length than ours has been tested on a computer only
(docs/TESTING_PLAN.md, sections 9 and 10), and docs/RELAY_OTA_BENCH.md has not been run again with it, so
manifest.json says tested_on_hardware false. hololifter.bin is byte for byte the image that lift runs.
hololifter.factory.bin has not been flashed on a board: untested.

    manifest.json            version, commit, chip family, image marker, and each file's
                             name, size and SHA-256 (the shared DroidNet relay format)
    hololifter.bin           the application image: the one to send over the mesh or Wi-Fi
    hololifter.factory.bin   whole flash image for offset 0x0 over USB (bootloader, partitions, app)

    FILE                     BYTES    SHA-256
    hololifter.bin           1121056  048f53ee02f47ab53b1a06a5c31b2faece09ba26c433f173cf67219b050720c0
    hololifter.factory.bin   1186592  7e131434add0380235730cc14a39852c4fa429c212306d205802ca4cf8f1ac44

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

The lift has to run a relay-OTA build already (1.1.0-524e79c or later). A lift on
a build without relay OTA (1.1.0, for one) gets this build once over Wi-Fi,
below; the bench of 1.1.0-524e79c did that, from 1.1.0.

Leave the lift switched on for 3 minutes after the update: a restart before that
brings the old version back.

## After the update: watch the first homing

This version remembers how far the lift travels, and refuses any later homing that
comes out a tenth shorter. The first homing teaches it, and it has nothing to
compare that one with. So, with nothing over the lift that it could hit or that
could close onto it, and a hand on its power switch:

- Home it (#HLH) and watch the platform come all the way down onto its lower
  switch before it rises a little. It pushes at the bottom for about half a
  second, this once. If the motor still runs two seconds after that, switch it off.
- If it stopped higher up, something holds the platform or the switch. Free it,
  then #HLX, #HLD, #HLTRVRST and #HLH, and watch again.
- After you rebuild the lift or move a switch: #HLTRVRST, #HLH, and watch again.

Known limits, found on a computer only:

- A lift whose drive slips on its end stop from the start, or whose end stop is
  more than about 300 counts below its lower switch, homes and rises, but never
  answers "down" (#HLQD stays 0). A panel gated on that answer then stays open.
- Something that holds the lower switch pressed less than a tenth of the travel
  above the bottom, and stops the platform there, is still taken for the bottom.
- Switched on half way up with the lower switch's wire off, the lift answers
  "down" until its first #HLD.

With DroidNet's HoloFan show: on the lift it was tried with a build later than the
public 3.5.0. With 3.5.0's own show it was run against a simulated lift only (3120
cases of a button pressed under a fault): the panel never closed onto a raised
HoloFan (7 cases with 1.1.0). Later builds also send #HLTRVRST for a person who
holds Clear; with 3.5.0 send it by hand.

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

### 1.1.2-7393e1a, 2026-12-30

One lift in a droid, the dome off, the owner beside it, from 1.1.0-524e79c:

    WHAT                                    RESULT
    --------------------------------------  ------------------------------------------
    update over the mesh                    passed: sent in 431 s; the sender saw the
                                            new version, 570 s in all; still running
                                            it an hour later, no power-up in between
    the first homing                        passed: travel 2989, seen to come all the
                                            way down; two later ones 2988 and 2987
    goto 930 to 2470, the fan off, and      passed: each stood within 4 of its height
    one at 1450 with the fan then on
    #HLD from there                         passed each time: on its switch, re-zeroed
    lifted by hand from down, motor off     passed: it said so and was not homed any
                                            more; the next #HLD landed on its switch
    a restart or a power cut while up,      not run: untested
    pulled plugs, the fan on for long

### 1.1.0-524e79c, 2026-12-14 (the release before this one)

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
