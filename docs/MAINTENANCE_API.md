# Maintenance mode HTTP API of the HoloLifter

The way to update the lift over Wi-Fi, for DroidNet, curl and other uploaders.
The lift's normal way is the WCB mesh relay (README "Updates over the mesh",
docs/RELAY_OTA_BENCH.md); this one stays as the fallback until a later release
retires it. It is refused while a relay update holds the lift, because leaving
the mesh would strand the transfer.

The HoloFan's maintenance mode started as the same contract and has grown since
(clips, resumable uploads, its own trial after an update). It is described in
its own repository, the only place to read about it:
https://github.com/travisccook/DroidNet-HoloFan/blob/main/docs/MAINTENANCE_API.md

One part of it goes through this lift: the fan's way in without the mesh is
three short power cycles, switched on the lift's relay (#HLF0 / #HLF1). With
the guard on, a bare #HLF1 from a WCB is refused: clear the guard with #HLAG0
first, or use the console's `relay on`.

## Entering maintenance mode

1. Store a Wi-Fi profile on the lift (once): over the mesh with
   #HLZKS<p>=<ssid> and #HLZKP<p>=<passphrase> (p = 1 home, 2 DroidNet; or
   in hex, docs/SERIAL_COMMANDS.md), or on the USB console with "mesh ssid" /
   "mesh pass".
2. Send #HLZX<p> to the lift (e.g. ;wHoloLifter,#HLZX2\r on a WCB), or
   "mesh maint <p>" on the USB console.
3. The lift leaves the mesh, joins the network and, once it has an IP address,
   announces itself over mDNS as <alias lower-cased, with _ and . turned into
   ->.local (hololifter.local) with an _http._tcp service on port 80.

Refusals (the lift stays on the mesh): the profile has no SSID; it is already
in maintenance; it is moving; a relay update holds it.

In maintenance mode the motor driver is disabled; the limit switches, the
e-stop and the USB console keep running. The lift is off the mesh: commands
sent to it are lost, and WCBs mark it offline after about 55 s. Commands sent
after #HLZX in the same burst are not run, and are dropped when the lift leaves
the mesh.

## Leaving maintenance mode

The lift returns to the mesh (3 boot announces, heartbeat, WDP adverts) on:

- POST /api/done;
- no IP address within 20 s of starting to join;
- the Wi-Fi link down for 20 s while serving;
- a power cycle.

There is no idle timeout.

On return it switches its motor driver on again, unless #HLOF or the console's
"disable" had switched it off before (1.0.2; earlier versions always did). If a
move was commanded while it was away (for example a USB 'up'), the lift is
stopped first, which, like any stop, also cuts the holofan relay. Wi-Fi
auto-reconnect is switched off so the radio stays on the mesh channel. The lift
rejoins with the mesh settings it booted with (changed ones still wait for a
reboot).

If the mesh radio does not start on return, the lift tries again every 5 s
(1.0.2; before, it stayed off the mesh until a power cycle). Since 1.1.1 it does
the same when the radio does not start at power-up, and it never tries while
the lift moves.

What of this has not been tried on a lift is in docs/TESTING_PLAN.md, "Still
untried on a lift".

## Endpoints (port 80, no authentication)

    GET  /api/info
         200 {"node":"HoloLifter","fw":"1.1.0-524e79c","slot":"app0",
              "mode":"maint","spi":false}

    POST /api/ota
         body: the raw application image (the .bin PlatformIO builds, NOT the
               factory image with bootloader); Content-Length required;
               Content-Type must not be multipart (use application/octet-stream)
         200 {"ok":true}            image verified and staged; the lift reboots
         A WCB must be switched on and in range for the reboot that
         follows: the new image has to receive a mesh frame within 30 s, or
         the lift rolls back; and it must stay switched on for about 2
         minutes ("After an OTA" below). A program that sends an update
         should say both to its user first.
         400 {"ok":false,"err":"length"}
         500 {"ok":false,"err":"<reason>"}   nothing changed, still serving
             1.1.1: also "the last update is still on trial: wait 2 minutes"
             ("After an OTA" below), and "not a HoloLifter image": like the
             relay, it takes only an image that holds the marker
             DROIDNET-IMAGE:HoloLifter:thingplus, so no other board's
             firmware. Releases before relay OTA (1.1.0 without a commit in
             its version, and older) do not hold it: USB only

    POST /api/done
         200 {"ok":true}            the lift returns to the mesh

    Anything else: 404 {"ok":false}

Example with curl:

    curl http://hololifter.local/api/info
    curl -X POST -H 'Content-Type: application/octet-stream' \
         --data-binary @.pio/build/esp32thing_plus/firmware.bin \
         http://hololifter.local/api/ota
    curl -X POST http://hololifter.local/api/done

## After an OTA: automatic rollback

Keep a WCB switched on and in range for every update, and leave the lift
switched on for two minutes after it.

The new image boots on trial, in the bootloader's PENDING_VERIFY state: until
the image has marked itself valid, any restart makes the bootloader start the
old image again, by itself. Since 1.1.1:

- In the first 30 s it must reach the mesh: it must receive a frame from
  another node of the mesh (a WCB sends a heartbeat about every 10 s).
  Otherwise it goes back to the previous image on its own.
- It is kept once it has also run for 2 minutes and its relay update task is
  running (the way the next update comes in), at the first moment the lift
  stands still. The USB console then says "[ota] new image marked valid". If
  the mark cannot be written, it says so and tries again every 30 s.
- A crash, a restart (#HLR, "mesh restart") or a power-off before that brings
  the previous version back. Send the update again, or leave it at that if it
  crashed.
- While it is on trial, no other update is taken.
- A lift without a mesh password is not sent back for lacking the mesh if it
  has a Wi-Fi network stored: its updates come over Wi-Fi. A new image that
  finds neither cannot read its settings, and goes back after 30 s.

All of this is host-tested (test/test_lift_firmware/updates.cpp); what has not
been tried on a lift is in docs/TESTING_PLAN.md (R10 to R12). The rollback after
30 s without the mesh passed on one with 1.1.0 (release/README.md, "Bench
results", step 4). Versions 1.0.2 to 1.1.0
kept an image at its first mesh frame, seconds after the boot, so a version
that crashed a minute later stayed. Before 1.0.2 a radio that had merely
started counted, which kept an image that could not hear the mesh.

## Security

No authentication: anyone on the home or DroidNet network can upload firmware
while the lift is in maintenance mode. Mitigation: maintenance mode is entered
only on command and ends on done, link loss or power cycle.
