# HoloLifter firmware release

Version 1.0.2-cbeb4bb, built from commit cbeb4bb with pio run (pioarduino 55.03.312-1, Arduino-ESP32 3.3.12).
The first build with updates over the mesh relay.

**This image has never run on hardware.** It is built and host-tested only
(manifest.json: tested_on_hardware false). Run docs/RELAY_OTA_BENCH.md on a
bench lift before putting it on a droid.

    manifest.json            version, commit, chip family, image marker, and each file's
                             name, size and SHA-256 (the shared DroidNet relay format)
    hololifter.bin           the application image: the one to send over the mesh or Wi-Fi
    hololifter.factory.bin   whole flash image for offset 0x0 over USB (bootloader, partitions, app)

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

The lift has to run a relay-OTA build already (this one or later). An older
lift gets this build once over Wi-Fi, below.

## Updating over Wi-Fi (fallback)

Put the node in maintenance mode, then:

    curl -X POST -H 'Content-Type: application/octet-stream' \
         --data-binary @release/hololifter.bin http://hololifter.local/api/ota

docs/MAINTENANCE_API.md has the whole procedure and the rollback rule.

## Making a release

On a clean checkout, in a directory whose path says nothing private (the
binaries hold the build machine's paths as text):

    pio run
    python3 tools/make_release.py
    python3 tools/check_private.py

make_release.py refuses an image that lacks the marker, or the version
(HOLOLIFTER_VERSION_BASE "-" commit) of the commit it runs on. Commit the three
files and this README together. The bench rollback image:

    pio run -e esp32thing_plus_rollbacktest
    python3 tools/make_release.py --env esp32thing_plus_rollbacktest

writes release/rollbacktest/, which git ignores.
