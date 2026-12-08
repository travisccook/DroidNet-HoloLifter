# HoloLifter firmware release

Version 1.1.0, built from commit 6196856 with pio run (pioarduino 55.03.312-1, Arduino-ESP32 3.3.12).
Checked on one lift in a droid, over the mesh, on 2026-12-08: docs/TESTING_PLAN.md
section 7's LC1 to LC9 and LC8b passed, and section 8's droid steps P11, P12
and P17 (manifest.json: tested_on_hardware true). The USB steps U1 to U6 have
not been run.

    manifest.json    version, commit, and each file's name, size and SHA-256
    hololifter.bin   the application image: the one to send over Wi-Fi
    hololifter.factory.bin whole flash image for offset 0x0 over USB (bootloader, partitions, app)

    FILE                     BYTES    SHA-256
    hololifter.bin           1103344  558ae89c8c14c52318ca8f616861c4ab6566fcd38ab8a24a51284f462dd52222
    hololifter.factory.bin   1168880  63df3cc963f930604a911c71281b6cf02f1b7f795760b46cde463148a7abe24c

manifest.json is the file for a program to read: it names the OTA image
(files.ota.file) and gives its size and SHA-256 to check before sending.

## Updating over Wi-Fi

Keep a WCB switched on and in range while you update: the new image must receive a mesh frame within 30 s of booting, or the node rolls back to the previous image.

Put the node in maintenance mode, then:

    curl -X POST -H 'Content-Type: application/octet-stream' \
         --data-binary @release/hololifter.bin http://hololifter.local/api/ota

docs/MAINTENANCE_API.md has the whole procedure and the rollback rule.

## Making a release

Build on a clean checkout, copy the images here under the same names,
and update manifest.json (version, commit, sizes, SHA-256) in the same
commit. The binaries hold the build machine's paths as text, so build in a
directory whose path says nothing private, and run
`python3 tools/check_private.py` before committing. 1.1.0 was built in a
fresh worktree with the paths mapped, so the image names the framework's
files as /opt/pio/... and the project's own files by relative paths:

    PLATFORMIO_BUILD_FLAGS="-fmacro-prefix-map=$HOME/.platformio=/opt/pio -fmacro-prefix-map=$PWD=." pio run

Then `strings release/*.bin | grep -E '/Users/|/private/'` should print nothing.
