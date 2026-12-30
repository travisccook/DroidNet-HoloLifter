# CLAUDE.md

Guidance for Claude Code (claude.ai/code) and other coding assistants working
in this repository.

## Project overview

DroidNet-HoloLifter is the firmware for a motorized holofan lift in an
astromech droid's dome: a SparkFun ESP32 Thing Plus (ESP32, 240 MHz, 3.3 V
logic) on PlatformIO drives a geared motor with encoder feedback between two
limit switches and switches the holofan's power with a relay. It is node 15
("HoloLifter") on the WCB ESP-NOW mesh. The holofan's own firmware is the
sibling repository DroidNet-HoloFan.

## Build and test

Platform: pioarduino `55.03.312-1` (Arduino-ESP32 3.3.12 on ESP-IDF 5.5.5),
pinned by URL in platformio.ini; it is needed for ESP-NOW v2 (252-byte WCB
packets). Board: `esp32thing_plus`.

```bash
pio run                     # build
pio run -t upload           # flash over USB
pio device monitor          # USB console, 115200 baud
pio test -e native          # unit tests on the host (Unity)
pio test -e native -f "test_wcb_*"   # one family of suites
python3 -B -m unittest discover -s tools -p 'test_*.py'   # leak scanner, hlcon
```

Run `sh tools/install_hooks.sh` once per clone to install the pre-commit
leak scan.

`pio run` builds only the real firmware. The `esp32thing_plus_rollbacktest`
env is a bench image that never starts the mesh (it proves an OTA rollback);
never flash it by cable.

## Layout

    src/            main.cpp (setup/loop, USB console), HoloMesh (mesh node)
    include/        config.h: pins, speeds, limits, version
    lib/            CommandParser LimitSwitch MotionController MotionProfile
                    MotorControl WcbArduino (Arduino adapters)
                    LiftGuard (the guard: grammar, permission, gate; pure C++)
                    WcbCore NodeConfig MaintCore LiftCommands (shared, pure C++)
    test/           native Unity suites; test_lift_firmware runs the whole
                    firmware against a simulated lift (test/fakes: driver,
                    encoder, switches, WCB, updates); i2c_scanner is
                    on-hardware only
    tools/          check_private.py (pre-commit leak scan), hlcon.py (USB helper)
    release/        the built firmware of the last release and its manifest.json
    docs/           SERIAL_COMMANDS, MAINTENANCE_API, WCB_MESH_NOTES, ...

lib/WcbCore, lib/NodeConfig, lib/MaintCore and lib/LiftCommands are shared
with DroidNet-HoloFan: change both copies together and keep them identical
(`diff -r ../DroidNet-HoloFan/lib/WcbCore lib/WcbCore`). The same holds for
their test suites.

## Hardware constraints

Power:

- Input: the droid's 24 V LiFePO4 battery.
- One Pololu 2858 (24 V to 5 V, 1 A) feeds the motor driver's VIN (the motor
  runs at 5 V) and the Thing Plus's VIN (3.3 V from its AP2112K).
- GPIO logic is 3.3 V and not 5 V tolerant. Every peripheral must be 3.3 V.

Pins (fixed; see WIRING.md):

    GPIO 32 / 33    encoder A / B (PCNT, ESP32Encoder, INPUT_PULLUP)
    GPIO 14         upper limit switch (NC to GND, INPUT_PULLUP)
    GPIO 27         lower limit switch (NC to GND, INPUT_PULLUP)
    GPIO 4 (A5)     relay IN, holofan power
    GPIO 23 / 22    I2C SDA / SCL (Qwiic) to the motor driver at 0x5D
    Board labels:   A5 = GPIO 4, A4 = GPIO 36 (input only), A3 = 39, A2 = 34,
                    A1 = 25, A0 = 26
    Avoid:          GPIO 0, 2, 12, 15 (boot straps); 6-11 (flash);
                    34, 35, 36, 39 (input only, no pull-ups)
    Free:           GPIO 13, 16, 17, 18, 19, 21, 25, 26

Encoder cable (Pololu 4763, 6-pin JST-SH, pin 1 marked):

    1 RED    motor M1+  -> motor driver A1 (NOT the ESP32)
    2 BLACK  motor M2-  -> motor driver A2 (NOT the ESP32)
    3 BLUE   encoder Vcc -> 3V3
    4 YELLOW encoder A  -> GPIO 32
    5 WHITE  encoder B  -> GPIO 33
    6 GREEN  encoder GND -> GND

Red and black are motor power, not encoder power. Wrong wiring destroys parts.

## Safety rules that belong to the code

- Never home on power-up. Homing runs on `home` / `#HLH`, or automatically
  before the first `up` or `goto`. `down` never homes: before homing it runs
  slowly onto the lower switch. Homing state is not saved, only the last proven
  travel (1.1.2).
- `down` / `#HLD` always ends on the lower switch (so `#HLQD` can report the
  lift down): homed, it slows before the lower soft limit and runs on at the
  homing-down speed until the switch stops it, and stops in ERROR if the
  switch has not triggered `driftAllowance()` below where homing found it
  (travel/20, or 40 + the rise since the last reference/20 when larger), or
  stalls below home with the switch's pin open. Gotos, `up` and homing still
  stop at the soft limits.
- `#HLQD` answers 1 only when the lift has reason to believe its lower switch
  (1.1.1): one that has counted itself well above its lowest place, or has not
  come far enough down from the top that homing found, answers 0 whatever the
  switch reads, and so does one whose press is not felt out yet (below), from
  the very pass that sees it: the mesh is served before `motion.update()`. A
  panel closes over the lift on that answer.
- The count and the lower switch can each be wrong, so neither ends a down on
  its own where they disagree (1.1.2, `feelForBottom()`; not tried on a lift):
  the lift goes on down slowly. It stops within `LOWER_SWITCH_FEEL_COUNTS`
  (`LOWER_SWITCH_DEEP_COUNTS` where nothing speaks against the press): it
  is on the bottom, and the count is corrected, or homing dropped if it was
  over 200 off. It gets further: the switch is stuck, a homed lift stops at
  home by its count, and the move ends in ERROR. A drive that slips on its end
  stop never stops counting, so every such way down has an end by its count
  (`wentTooFar()`): the known travel and 300 more, or 300 below its lowest
  place where no travel is proven, then ERROR "No end stop below ..." and
  `PUSH_REST_MS` of rest. "It doesn't move" proves the bottom only at a speed
  that is known to move the lift: 250 ms at `LOWER_SWITCH_FEEL_SPEED`, then
  250 ms at homing's own. Keep the push small:
  never again at a repeated `#HLD`, and whatever is sent and whatever the
  switch does, `pushedEnough()` allows no new one for `PUSH_REST_MS` after
  `PUSH_MAX_MS` in all, until the lift has moved.
- Homing takes a lower switch for the bottom only with the travel that it has
  proven before (`provenTravel`, kept in the flash). The first travel of all,
  and another one, are felt out; and homing is not done before that switch has
  opened again on the way up (1.1.2). `provenTravel` only ever grows by itself.
  A travel a tenth shorter is refused every time, for a cable that stops the
  platform and presses the switch measures the same one again and again, and
  believed, the lift would say "down" up there. Only a person makes it forget
  (`resettravel`, `#HLTRVRST`: `forgetTravel()`): nothing in the firmware may
  call that, and DroidNet's show sends it only for a person who holds Clear with
  the HoloFan seen all the way down. Lowering works all the while. Else
  never refuse a lift for good: one without its end
  stop within `LOWER_SWITCH_FEEL_COUNTS` homes unproven (`homedSure`): it
  rises, but each of its landings has to find the end stop.
- `#HLQD` after a restart: the last answer outlives it in the RTC memory
  (`lastAnswer`, src/main.cpp), so a lift that was up stays "not down" until a
  `#HLD` has felt the bottom. A power-up keeps nothing: 1 until the first
  `#HLD` (decided; 1.1.2; not tried on a lift).
- With both switches pressed only `#HLD` runs, slowly, and it ends in ERROR
  (1.1.2). Never refuse it: it is the one way down that needs neither switch.
- Nothing counts reliably while a hand moves the platform: the drive slips
  (1.1.2, `watchCountAtRest()`; tried once on a lift). At rest, more than
  `REST_MOVED_COUNTS` away from where the lift settled drops homing, and so
  does an upper switch that reads pressed further below its place than
  `driftAllowance()`, at rest or at the end of a rise: the next raise homes,
  the next `#HLD` goes down slowly and zeroes. Measure from where the lift
  settled, never from the last pass: a slow hand would never be noticed.
- `#HL:STATUS` and `#HL:INFO` never get another field: DroidNet's show
  (3.5.0) takes a line with anything more on it for no answer at all. New
  facts go in a line of their own (`#HL:BOOT`, 1.1.2).
- A loose limit-switch wire must never raise the lift out of reach (1.1.1):
  homing compares its travel (above; under `HOMING_TRAVEL_MIN_COUNTS` it
  refuses any), and a rise whose lower switch never lets go stops after about
  400 counts (`LOWER_SWITCH_RISE_COUNTS`). Only rises are refused then: `#HLD`
  must always be able to bring the lift down (1.1.2).
- The motor driver stops the motor by itself after half a second without a
  word from the ESP32. A move that it stopped ends in ERROR; it never goes on
  by itself (1.1.1).
- The encoder drifts a little on every rise, so the switches are the position
  reference: a homed `#HLD`, `#HLU` or goto that runs onto its switch
  re-zeroes (lower) or re-anchors (upper) there. The lower re-zero has a
  fixed band of 40 counts above home (`LOWER_SWITCH_REZERO_ABOVE_COUNTS`,
  include/motion_config.h): a press no more than 40 above where homing found
  the switch re-zeroes, however far the lift has risen; never widen the band
  to the growing allowance. The drift carries the lower switch below home,
  never above it, and a press higher up (a broken or flickering wire reads
  pressed) keeps the position, so a raised lift never reads as home and a
  100-count bottom check on the position still catches it. Below home the
  allowance decides. `#HLX` after "Lower switch did not trigger" (either
  form) or "lower switch stuck pressed" drops homing, so the next `#HLD` runs onto the switch and zeroes
  there; every other `#HLX` keeps homing.
- Limit switches are normally closed: LOW = not triggered, HIGH = triggered
  or wire broken. Check them every loop before driving the motor; a move
  toward a triggered switch stops, except a down that feels for the bottom.
- Emergency stop (`stop` / `#HLS`) halts the motor at once (no ramp), is
  handled ahead of any queued command, and also cuts the holofan's power.
  It never clears an ERROR: only `clear` / `#HLX` does.
- The guard (1.1.0, off until `#HLAG<node>`): with it on, only the guard node
  starts an upward move (`#HLU`, `#HLH`, an upward `#HLG`), while a permission
  is live, or powers the fan (`#HLF1,<n>`, n at or below `hw` and above the
  number the last stop, down or cut retired); a bare `#HLF1` from a WCB is
  refused. Stops, downs and cuts (`#HLS`, `#HLD`, `#HLF0`) always act, and the
  USB console is never checked. A permission ends on any stop, down, cut,
  ERROR, expiry, guard change, maintenance, rejoin or reboot. An ERROR ends
  it again on every pass while it lasts (a fault already cuts the relay), so
  nothing is granted and every `#HLF1,<n>` is refused until `#HLX` clears
  it, even right after a close-ask answered 1 on the lower switch. Keep that:
  the shared fixture's "ERROR every pass" case pins it.
- Every move is watched for a stall and ends in ERROR after
  MOVEMENT_TIMEOUT_MS at the latest.
- Maintenance mode disables the motor driver; limits, e-stop and the USB
  console keep running.
- A new version is kept only once it has heard the mesh within 30 s of booting
  and run for 2 minutes (1.1.1); any restart before that brings the old one
  back. An image for another board is refused, over Wi-Fi too.

## Command protocol

Commands are `#HL<COMMAND>[<PARAM>]` terminated by `\r`, sent through a WCB as
`;wHoloLifter,#HLU\r` or `;w15,#HLU\r`. Only queries reply, as a mesh
broadcast starting with `#HL:`; actions are silent even on error. The one
exception is `#HLQD<var>[,<c>]`: its answer `<c>V,<var>,<0|1>` goes only to
the asking WCB, as an ensured unicast (`WcbNode::send(sender, ...)`), to set
that WCB's variable, and `#HLZP0` does not silence it. The guard's lines
(1.1.0, off by default) answer the same way: `#HLA<n>,<s>,<var>[,<c>]` and the
close-ask `#HLA<n>,0,<var>[,<c>]` with `<c>V,<var>,<0|1|2>`, and `#HLAG<node>`
and `#HLF1,<n>` with no answer; a line the guard refuses is answered with a
broadcast `#HL:REFUSED <line> node=<n>`. The `#HL`
prefix avoids the prefixes of other droid systems (@ MarcDuino, ? and ; WCB,
<> Vocalizer, DT/S FlthyHPs, #LE JawaLite). The full reference is
docs/SERIAL_COMMANDS.md; keep it, and README.md's list of everyday and
setup commands, in step with lib/LiftCommands.

## Documentation rules

- No markdown tables. Use text tables inside code blocks so they read well in
  a plain text editor.
- Every fact is either tested on hardware or marked untested.
- Never assume a library API or command syntax; check its documentation.

## Private data

Never write home, droid or credential details into this repository: IP
addresses on a home network, host names, Wi-Fi or mesh passwords, MAC
addresses of real devices, personal paths. tools/check_private.py checks for
them and runs as the pre-commit hook:

    python3 tools/check_private.py            whole tree
    python3 tools/check_private.py --staged   what is staged
