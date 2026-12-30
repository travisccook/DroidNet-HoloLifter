# DroidNet-HoloLifter

A motorized lift that raises and lowers a holofan platform inside an astromech
droid's dome. It runs on a SparkFun ESP32 Thing Plus, drives a small geared
motor with encoder feedback between two limit switches, and switches the
holofan's power with a relay. It is a node (id 15, alias "HoloLifter") on Greg
Hulette's WCB ESP-NOW mesh, so any droid controller wired to a WCB can move it
with a line like `;wHoloLifter,#HLU` (with the guard on, below, only the guard node can send that).

Its companion is [DroidNet-HoloFan](https://github.com/travisccook/DroidNet-HoloFan),
replacement firmware that puts the holofan itself on the same mesh.

---

## Standing on shoulders

This project exists because other people built things and shared them.

- **Todd Word and Michael Bean: the BeanLifter.** They broke ground with the
  BeanLifter and took the holofan in a droid from a good idea to a working
  build.
- **Greg Hulette: the Wireless Communication Board (WCB)**
  <https://github.com/greghulette/Wireless_Communication_Board-WCB> (GPL-3.0)
  and **WCB_Client** <https://github.com/greghulette/WCBClient> (MIT).
  The mesh this lift lives on is Greg's: the WCB boards, their ESP-NOW
  protocol, the delivery acknowledgements and retries, the device discovery
  that lets a controller address a node by name. lib/WcbCore is a port of
  parts of WCB_Client (see THIRD_PARTY_NOTICES.md), and nothing here would
  talk to a droid without it. Thank you, Greg.
- **ReelTwo: R2UppitySpinner**
  <https://github.com/reeltwo/R2UppitySpinner> (LGPL-2.1). When this lift's
  platform sank under load, we studied the Uppity Spinner's motor control
  for ideas (docs/POSITION_HOLDING_RESEARCH.md). No code was copied.
- **Kevin Harrington (madhephaestus): ESP32Encoder**
  <https://github.com/madhephaestus/ESP32Encoder>, which reads the motor's
  quadrature encoder with the ESP32's hardware pulse counter.
- **SparkFun Electronics**: the ESP32 Thing Plus, the Qwiic Motor Driver and
  its Serial Controlled Motor Driver library
  <https://github.com/sparkfun/SparkFun_Serial_Controlled_Motor_Driver_Arduino_Library>.
- **Pololu Robotics and Electronics**: the 298:1 micro metal gearmotor with
  encoder and the 24 V to 5 V step-down regulator.
- The **pioarduino** community platform
  <https://github.com/pioarduino/platform-espressif32>, which brings
  Arduino-ESP32 3.x to PlatformIO.

---

## Use at your own risk

This is a hobby project, shared as is. Under the GPL-3.0 (sections 15 and 16) it comes with no warranty of any kind: if it breaks your droid, your
parts or your fingers, that is on the person who built it, not on the
authors.

- It is a motor inside your droid, with pinch points. Keep fingers, wires and
  dome parts clear of the platform whenever it has power.
- The two limit switches are the safety. They are wired normally closed, so a
  broken wire reads as "limit reached" and stops the motor. Test both by hand
  before every motion test.
- It never moves on power-up: homing runs only when you ask for it, or before
  the first up or goto. Even so, power it up the first few times with a hand on the
  power switch.
- At full speed the lift can coast onto the limit switches. Start slow.
- The droid's 24 V battery and the buck converter can destroy parts if wired
  wrongly. Check every voltage with a meter before connecting the board.
- The ESP32 is 3.3 V logic. Nothing connected to its pins may be 5 V.

Not affiliated with Lucasfilm, SparkFun, Pololu, Espressif or the WCB
project. Product names belong to their owners.

---

## What has been tested

One lift, in one droid, since October 2026: motion, homing, limit switches,
the fan relay, the mesh node, the lift guard, and over-the-air updates with
automatic rollback (over Wi-Fi, and since 2026-12-14 over the mesh relay:
release/README.md, "Bench results"), up to firmware 1.1.0-524e79c, and part of
1.1.2-7393e1a, the one in release/ (below). Nothing else has been tested. If you
build one, you are the second.
What has changed since 1.0.2 and not been tried on a lift is listed at the
start of [docs/TESTING_PLAN.md](docs/TESTING_PLAN.md).

Firmware 1.1.2 was tried on that lift on 2026-12-30: the update over the mesh,
homing (its first one with the owner watching it come all the way down),
heights, lowering, and one move by hand, which it noticed and recovered from.
What it does when a plug or a switch fails, when it restarts while it is up, and
on a lift of another length has been tested on a computer only. After the update
watch the first homing: release/README.md, "After the update". It fixes a lift
that could be left standing half way up: its lower switch read pressed there, and every
#HLD ended at once. Now a #HLD that finds the switch pressed where the count
says that the lift is up goes on down slowly, until the lift stops moving or
the switch opens. It corrects a count that was wrong, and says so when it is the
switch (docs/SERIAL_COMMANDS.md, "When the lower switch and the count
disagree"). With both switches reading pressed, #HLD now brings the lift down
too. Homing makes sure of the bottom the first time, and whenever its travel
comes out unlike the one before: a short push onto the end stop. It homes a lift
of any travel, where 1.1.1 refused every one shorter than ours, and a drive that
slips on its end stop is switched off after about a second. A lift moved by hand
is no longer taken for homed: its drive slips then, and the count is worth
nothing. The next raise homes it, the next #HLD finds its switch slowly. After a
restart by itself the lift remembers that it was up. It also says why it last
restarted (#HL:BOOT).

Firmware 1.1.1 has been tested on a computer only, the whole firmware against
a simulated lift included. It fixes what a code review found:

- A homing that measures much less than the lift's travel ends in an error,
  instead of taking a loose wire for the bottom.
- A lift that rises although its lower switch reads pressed (its plug is off)
  stops after about 200 counts (400 since 1.1.2), instead of rising to where
  no command can lower it.
- A lift that has counted itself well above its lowest place, or that has not
  come far enough down from the top that homing found, answers #HLQD with 0,
  whatever its lower switch reads.
- The motor driver stops the motor by itself when it hears nothing from the
  ESP32 for half a second. A move that this has stopped does not go on by
  itself: it ends in an error, which also cuts the fan.
- The motor driver is switched on again before a move if it has restarted on
  its own.
- Repeating a move no longer keeps the motor pushing into a jam.
- The mesh radio is tried again when it fails at power-up.
- An update is kept only after it has run for 2 minutes, and another board's
  image is refused over Wi-Fi too.

Firmware 1.1.0 adds the lift guard (below), which is off by default, and two
fixes: #HLQD answers 1 for a lift lowering onto its lower switch, and a mesh
#HLD while the lift is already lowering is not run again. #HLI and #HL? answer
with longer lines than in 1.0.3, which added #HLQD (below) and has a homed #HLD
end on the lower limit switch instead of at the soft limit just above it.

1.1.0 also deals with a counting drift seen on a lift running 1.0.3: up
moves counted fewer encoder counts than down moves, so the position read at
the lower switch fell on every trip, and 1.0.3's 40-count check stopped
normal descents in ERROR, once leaving the lift just short of its switch
with every later #HLD ending in the same ERROR at once. The drift is still
there, but a homed #HLD or goto that runs onto the lower switch now re-zeroes
the position there (only when the switch is pressed no more than 40 counts
above home: higher up it is taken for a broken wire and the position is
kept), a homed #HLU or goto that runs onto the upper switch
re-anchors it, the check allows a twentieth of the travel (more after long
runs of gotos that met neither switch), a stall below home with the switch
open counts as the missed switch, and #HLX after "Lower switch did not
trigger" drops homing so the next #HLD can land. On 2026-12-08 the lift ran
ten cycles over its whole travel and stopped on its lower switch within 5
counts of home each time, and again after ten sweeps with gotos
(docs/TESTING_PLAN.md, section 8; docs/SERIAL_COMMANDS.md, "The counting
drift").

---

## Hardware

Full parts list in [BOM.md](BOM.md), every connection in [WIRING.md](WIRING.md).

    PART                                        ROLE
    ------------------------------------------  ------------------------------------
    SparkFun ESP32 Thing Plus (WRL-15663)       controller, Wi-Fi / ESP-NOW radio
    SparkFun Qwiic Motor Driver (ROB-15451)     motor power over I2C, address 0x5D
    Pololu 5172 gearmotor, 298:1, with encoder  run at 5 V; encoder on GPIO 32 / 33
    Pololu 4763 encoder cable                   6-pin JST-SH; check pin 1 (WIRING.md)
    Two micro limit switches, wired NC          upper GPIO 14, lower GPIO 27
    3.3 V relay module                          holofan power, GPIO 4 (label A5)
    Pololu 2858 step-down, 24 V to 5 V          powers everything from the droid

---

## Build and flash

You need [PlatformIO](https://platformio.org/) (the VS Code extension or the
command line). The platform is pinned in platformio.ini to pioarduino
55.03.312-1 (Arduino-ESP32 3.3.12 on ESP-IDF 5.5), which the mesh needs for
ESP-NOW v2.

    pio run                  build
    pio run -t upload        flash over USB
    pio device monitor       USB console, 115200 baud

The first flash is over USB. After that, updates go over the mesh from the
SignalBooster (below), or over Wi-Fi as a fallback.

---

## First setup

1. Wire it as in WIRING.md, with the motor disconnected the first time.
   Power it and open the USB console. Type `help`.
2. Check the switches and the encoder: `limits` while pressing each switch,
   `encoder` while turning the motor by hand.
3. Join your mesh. The node stays off the mesh until it has a password. Use
   the values your WCBs are set up with:

       mesh pw <password>      the mesh password
       mesh oct <hh> <hh>      MAC octets 2 and 3, in hex
       mesh ch <1-11>          the Wi-Fi channel
       mesh restart            reboot to apply

   `mesh` on its own shows the settings (passwords hidden). Within a few
   seconds of the restart the node appears on the WCBs.

4. Connect the motor. Set a slow speed (`speed 60`), then `home`: the lift
   finds the upper switch, then the lower one, and measures its travel. If it
   ends in "Homing travel <n> too short", something stops the lift or presses
   its lower switch on the way (a cable, a loose plug): find it, then `clear`,
   `down` and `home`. It refuses such a travel every time. Only if you have
   changed the lift itself or moved a switch, send `resettravel` once (or
   `#HLTRVRST`), then `home`, and watch that it comes down all the way: it
   believes what it measures then. If the console says that its end
   stop was not within 150 counts of its lower switch, or `down` ends in "No end
   stop below the pressed lower switch", see "When the lower switch and the
   count disagree" in docs/SERIAL_COMMANDS.md. Try
   short moves (`up 500`, `down 500`) before full ones, and full ones before
   a higher speed.
5. From a droid controller or a WCB console: `;wHoloLifter,#HLQ` asks for the
   status, and the reply appears on the WCBs' broadcast-out ports.

docs/TESTING_PLAN.md has the full bench and mesh test sequence.

---

## Commands

Send them through any WCB as `;wHoloLifter,<command>` or `;w15,<command>`.
Commands are case-sensitive. Actions never reply, not even on an error;
queries reply as a mesh broadcast that every WCB writes to its
broadcast-out ports, except #HLQD, which answers only the WCB that asked.

Motion:

    #HLU            move up to the soft limit, slowing before it
    #HLD            move down onto the lower limit switch, slowing before
                    the soft limit just above it (1.0.3; before, it
                    stopped at that soft limit); homed, the position is
                    set back to 0 on the switch (1.1.0)
    #HLS            stop now (also cuts the holofan's power); an error
                    stays an error
    #HLH            run homing
    #HLG<pos>       go to a position, in encoder counts; not homed, it homes
                    first, which is a full rise to the upper switch
    #HLX            clear an error (e.g. after a stall); keeps homing, except
                    after "Lower switch did not trigger": then the next #HLD
                    runs to the lower switch and zeroes there, and #HLU, #HLH
                    and #HLG home first, rising to the upper switch (1.1.0).
                    The next #HLD makes sure of the bottom, with a short
                    push onto it (1.1.2)

The lift never homes by itself at power-up. The first #HLU or #HLG homes it
first; #HLD before homing runs at homing speed down to the lower switch.
A move ends in an error if the motor stalls or the move takes longer than
30 s; only #HLX clears an error.

Holofan power:

    #HLF1 / #HLF0   relay on / off (with the guard on, #HLF1 only from the
                    guard node, as #HLF1,<n> below)

Settings (saved):

    #HLV<0-255>     speed; below 50 counts as 50 (the lift stalls uphill)
    #HLM<n>         stop n counts short of each limit switch (default 40);
                    #HLD still runs on onto the lower switch
    #HLCFGRST       reset the saved settings to their defaults
    #HLTRVRST       forget the lift's travel, only after the lift itself or a
                    switch was changed: the next homing measures it anew

Queries:

    #HLQ  -> #HL:STATUS state=<s> pos=<n> target=<n> homed=<0|1> speed=<n> limits=<u>,<l> fan=<0|1>
    #HLP  -> #HL:POS <n>
    #HLL  -> #HL:LIMITS upper=<0|1> lower=<0|1>
    #HLI  -> #HL:INFO ver=<firmware> board=ESP32ThingPlus slot=<app0|app1> guard=<node> hw=<n> perm=<n|0>
    #HL?  -> #HL:HELP <one-line command list>

    #HLR            reboot (stops the lift first; homing is lost). Within 2
                    minutes of an update it brings the old version back

Is the lift down? (1.0.3):

    #HLQD<var>      answers the asking WCB with ;V,<var>,1 (lift on its
                    lower switch and not moving) or ;V,<var>,0, which sets
                    that WCB's variable <var> for an IF in a stored command
    #HLQD<var>,<c>  the same, for a WCB whose command character is <c>
                    (:V,<var>,1 ...)

`<var>` is a WCB variable name: 1-15 letters, digits or underscores. The
answer goes to that one WCB only, as an ensured unicast, even with replies
off (#HLZP0). #HLD leaves the lift on its lower switch, so #HLQD answers 1
after it; after #HLH the lift rests just above the switch and answers 0
(send #HLD). A lift that stops short of its lower switch answers 0.

The limit switches are normally closed, so a broken lower-switch wire reads
as pressed. A lift that has counted itself up still answers 0 (1.1.1), but one
that was switched on or restarted while raised, and has not been up to its
upper switch or sent down since, then answers 1.
Before relying on it, raise the lift and check that #HLL shows lower=0
(docs/SERIAL_COMMANDS.md, "#HLQD").

Permission to rise (1.1.0; off until #HLAG<node>):

    #HLAG<node>              node 1-20 is the only one that may start the lift
                             upward or power the fan; 0 turns the guard off
    #HLA<n>,<s>,<var>[,<c>]  grant permission n for s seconds (1-600);
                             answers ;V,<var>,1 given, 0 not, 2 guard off or
                             not the guard node
    #HLA<n>,0,<var>[,<c>]    close-ask: 1 if the lift is down and no
                             permission is left
    #HLF1,<n>                fan on, numbered, from the guard node

With the guard on, #HLU, #HLH, an upward #HLG and #HLF1 from any other node
are refused and answered `#HL:REFUSED <line> node=<n>`. #HLS, #HLD, #HLF0 and
the USB console are never refused. While the lift is in ERROR it grants
nothing and refuses every #HLF1,<n>, even after a close-ask it answered 1:
clear the ERROR with #HLX, then ask again with a new number.
docs/SERIAL_COMMANDS.md, "Permission to rise", has the rest. If a check
stops part-way, `;w15,#HLAG0` from any WCB turns the guard off.

Node settings (saved):

    #HLZN<alias>    name on the mesh (after a reboot)
    #HLZI<1-19>     node id (after a reboot)
    #HLZP<0|1>      query replies off / on
    #HLZKS<p>=name  Wi-Fi profile p (1 or 2): network name
    #HLZKP<p>=pass  Wi-Fi profile p: passphrase (empty = open network)
    #HLZX<p>        maintenance mode on Wi-Fi profile p ("Updates over Wi-Fi")
    #HLZQ  -> #HL:NODE id=.. name=.. reply=on|off ...

For example `;wHoloLifter,#HLZKS1=My Home`, then
`;wHoloLifter,#HLZKP1=secret123`. A name or passphrase that contains `^`, or
ends in a space, has to go in hex instead (docs/SERIAL_COMMANDS.md) or
through the USB console (`mesh ssid 1 My Home`, `mesh pass 1 <passphrase>`;
`help` lists them all). The console is also the only place to set the mesh
password, MAC octets and channel ("First setup").

The full reference, with every reply field and the USB console, is
[docs/SERIAL_COMMANDS.md](docs/SERIAL_COMMANDS.md).

---

## Updates over the mesh (relay OTA)

A lift that runs a build with relay OTA takes updates over the WCB mesh, the
same way as every DroidNet ESP32 board: a WCB relays the image by ESP-NOW with
the WCB firmware's own OTA packets. (A lift on an older build gets its first
relay-OTA build over Wi-Fi, below.) On the SignalBooster:

    python3 tools/mesh_ota_send.py --wcb <port> --target 15 release/manifest.json

release/ holds 1.1.2-7393e1a (release/README.md); 1.1.0-524e79c was the first
relay release.

(--target is the lift's WCB number, 15 by default.) The lift must be standing
still: an update that starts while it moves is refused, and the sender does
not retry it. That attempt ends; run it again once the lift is idle. During the update the
motor driver is off and commands that would move the lift, turn the driver on
or change its settings are refused ("updating"); #HLS, queries and the
holofan relay still work. The lift keeps its old firmware until the whole
image has arrived and verified; an image for another board is refused. The
new version is on trial at first, as below: keep a WCB in range, and leave the
lift switched on for 2 minutes after the update.

Checked on one lift in a droid on 2026-12-14 (docs/RELAY_OTA_BENCH.md steps 0
to 6; each step's result is in release/README.md, "Bench results"): normal
updates, the refusal while the lift moves, an abandoned transfer, a rollback
and an image without the HoloLifter marker. Wi-Fi maintenance mode stays as
the fallback until a later release retires it.

## Updates over Wi-Fi (fallback)

After the first USB flash the lift can be updated without opening the droid.
Store a Wi-Fi profile (`mesh ssid 1 <name>`, `mesh pass 1 <passphrase>` on the
USB console, or `#HLZKS` / `#HLZKP` over the mesh), then send `#HLZX1` (or
`mesh maint 1` on USB). The node leaves the mesh, joins that network and
answers at http://hololifter.local.

**Keep a WCB switched on and in range while you update, and leave the lift
switched on for 2 minutes after it.** The new image must hear the mesh within
30 s of booting, or the lift rolls back to the previous image.

    curl -X POST -H 'Content-Type: application/octet-stream' \
         --data-binary @release/hololifter.bin \
         http://hololifter.local/api/ota

release/hololifter.bin is the built image of the version in
release/manifest.json; your own build is .pio/build/esp32thing_plus/firmware.bin.
Since 1.1.1 an image for another board is refused here too ("not a HoloLifter
image").

The new image must reach the mesh within 30 s of booting, or it rolls back to
the previous one on its own. "Reach" means it received a frame from another
node of the mesh (a WCB sends a heartbeat about every 10 s), so update with
a WCB switched on. Since 1.1.1 it is kept only after it has run for 2 minutes:
if it crashes, or anything restarts the lift before that (#HLR, a power-off),
the previous version is back by itself.
Maintenance mode has no password: anyone on that network can upload firmware
while it is on. Details in [docs/MAINTENANCE_API.md](docs/MAINTENANCE_API.md).

---

## Tests

The mesh client, the command parser, the motion profile and the maintenance
logic are plain C++ and run on your computer. Since 1.1.1 the whole firmware
does too, against a simulated motor driver, platform, encoder, switches and
WCB (test/test_lift_firmware; run on macOS so far, and not on Windows, because
it uses fork()):

    pio test -e native

The tools (tools/hlcon.py, a USB console helper, and tools/check_private.py,
the private-data scan) have their own tests. Run tools/install_hooks.sh once
per clone to make git run the scan before every commit:

    python3 -B -m unittest discover -s tools -p 'test_*.py'
    sh tools/install_hooks.sh

---

## Companion project

[DroidNet-HoloFan](https://github.com/travisccook/DroidNet-HoloFan) is the
firmware for the holofan this lift carries; its clips are made and loaded
with [DroidNet Signal Booster](https://github.com/travisccook/DroidNetSignalBooster-releases). The mesh libraries lib/WcbCore,
lib/NodeConfig, lib/MaintCore and lib/LiftCommands are shared by both
repositories and kept identical; a change to one copy is made to both.

---

## Licence

GPL-3.0, see [LICENSE](LICENSE). lib/WcbCore contains code ported from
WCB_Client under the MIT licence; its notice is in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
