# HoloLifter Testing Plan

Three levels, from no hardware to the lift in the droid. Command details are
in docs/SERIAL_COMMANDS.md; where this page and that one differ, that one is
right.

## Still untried on a lift

One lift, in one droid, runs 1.1.2-7393e1a (since 2026-12-30). Of what 1.0.2 and the releases
after it changed, this is what nobody has tried on a lift: the one list of it,
so other pages need not say it again. Take a step off when it has passed. What
the droid could show has passed there (2026-12-08, -14 and -30, noted in each
section); most of the rest needs a USB cable, a switch wire or the driver's
plug, so a lift on the bench. The steps are in the sections below and in
docs/RELAY_OTA_BENCH.md.

    SINCE   WHAT                                                     STEPS
    ------  -------------------------------------------------------  --------------
    1.0.2   the USB console: line endings, strict numbers, `hl`      N1-N4
            the stall check with the lower switch pressed            N6
            speed 50 over the full travel inside 30 s                N7
            an ERROR that stays through a stop                       N8
            starting without the motor driver                        N9
            #HLU repeated while homing; #HLU right behind #HLS       N10, N11
            #HLOF kept through maintenance mode; the driver on       N12, N13
            again after it; the radio's 5 s retry on return          N16
    1.0.3   #HLQD over USB and with bad names                        D1-D7, D11
            down <n> below the soft limit                            D10
            the lower switch unplugged; its signal shorted           D12, D13
            the answer 0 while it lowers (a close-ask gave it)       D15
            the answer 0 into a WCB's variable; a WCB with its       D16, D19
            own command character
            the answer reaching only the asking WCB; #HLZP0          D17, D18
            a panel that stays open on the answer 0                  D20
    1.1.0   the guard's console commands                             U1-U6
            the counting drift on the bench                          P1-P10,
                                                                     P14-P16
            #HLX after "Lower switch did not trigger"                P13
            during a relay update: a limit switch pressed, #HLU      RELAY_OTA_
            and #HLS, the USB console; the USB lines after it; an    BENCH 1, 5
            ESP32-S3 image refused by the lift itself
            release/hololifter.factory.bin                           never flashed
    1.1.1   all of it                                                R1-R13
    1.1.2   all but F4, F10, F11 and the first homings of F18        F1-F3, F5-F9,
            (section 10, "Tried on 2026-12-30")                      F12-F27

## 1. Native unit tests (no hardware)

The pure C++ libraries, and since 1.1.1 the whole firmware against a simulated
lift, are tested on the computer with PlatformIO's native environment and
Unity:

    pio test -e native                 every suite
    pio test -e native -f "test_wcb_*"   one family (quote the pattern)
    pio test -e native -f test_lift_firmware   every move, fault and mesh line

    SUITE                 COVERS
    -------------------   ----------------------------------------------
    test_lift_commands    #HL parser and reply formatting; #HLQD's
                          parser, "down" decision and answer text
    test_lift_guard       the guard (1.1.0): grammar, answers, permission,
                          ends, gate, the two fixes, a lift no longer
                          homed after #HLX, and the replay of
                          test/fixtures/lift-guard-cases.json
    test_motion_profile   speed ramp before the stop point, margin load;
                          #HLD's run onto the lower switch, its overrun
                          check, relative-move targets; 1.1.0: the drift
                          allowance (from the travel and the rise since
                          the last reference), the re-zero at the lower
                          switch, the re-anchor at the upper one, slider
                          runs of gotos, a stall below home as the missed
                          switch, #HLX after a missed lower switch
    test_node_config      #HLZ commands, "mesh ..." console, validation
    test_maint_core       maintenance-mode state machine, OTA validity gate
    test_power_cycle      three short power cycles enter maintenance mode
                          (shared logic; only the HoloFan uses it)
    test_wcb_*            WCB mesh client: packets, CRC, peers, WDP,
                          retries, sequence window, send queue, RTERM
    test_lift_firmware    src/ and lib/ unchanged, through setup() and
                          loop(): homing, moves, stops, faults, switch and
                          I2C failures, mesh lines from a WCB, updates

test_lift_firmware runs against the headers in test/fakes, which stand in for
the Arduino and ESP-IDF ones: a motor driver with its registers and failsafe,
the platform with its end stops, the encoder, the two switches and their
wires, the relay, NVS, the radio and the update slots. Each test is a process
of its own, so it starts from a power-up (run on macOS so far; not on
Windows, because it uses fork()). Speeds and distances in the simulation come
from the lift; how the real driver, wires and radio behave still has to be
seen on the bench.

test/i2c_scanner is an on-hardware sketch and is never built natively.

The tools have Python tests (tools/test_hlcon.py with a fake serial port,
tools/test_check_private.py). tools/test_holomesh_hlqd.py reads
src/HoloMesh.cpp and
checks that the #HLQD answer goes to the asking WCB as an ensured unicast
(WcbNode::send(sender, text)), never as a broadcast and whatever #HLZP says.
tools/test_motion_down.py does the same for
lib/MotionController/MotionController.cpp: a #HLD ends on the lower switch
(no stop at the lower soft limit), with the overrun check, and relative moves
use the clamped target; 1.1.0: the check's allowance comes from the homed
travel and the rise since the last reference (counted on every moving pass),
a homed #HLD or goto re-zeroes and a homed #HLU or goto re-anchors where it
runs onto its switch, a stall below home with the pin open is the missed
switch, and #HLX drops homing after an error about the lower switch (only then); 1.1.2:
a down that feels for the bottom never runs faster than homing does.
test/test_lift_firmware/by_hand.cpp has the lift moved by hand (1.1.2).
test/test_lift_firmware/hard_lift.cpp runs what 1.1.2 does under a pressed switch
on four lifts: as first guessed, stiff (friction), deep under the switch with
gears that spring back, and all of that (harness.h, LIFTS). None is measured.
test/test_lift_firmware/other_lifts.cpp has lifts unlike ours (a shorter travel,
more way under the switch, a drive that slips on its end stop) and a board that
restarts by itself with the lift up.
tools/test_holomesh_guard.py reads src/HoloMesh.cpp the same way and checks
the guard's wiring: every line asks the guard first, a refusal is printed and
broadcast, the guard's answers go out as #HLQD's do, every end that is not a
line ends the permission, and NVS keeps the guard and hw.
tools/test_gen_guard_cases.py checks the shared fixture and that the native
suite's copy of it is what its generator writes:

    python3 -B -m unittest discover -s tools -p 'test_*.py'

## 2. Bench tests over USB (lift out of the droid)

USB console at 115200 baud (PlatformIO monitor, screen, or tools/hlcon.py).
tools/hlcon.py resets the board when it opens the port unless it is given
--noreset: homing is lost and the relay drops.
Console words: help, status, limits, encoder, pos, home, up, down, goto,
stop, reset, speed, margin, relay; `hl <#HL...>` runs a mesh command locally
and prints its reply.

Do these in order. Keep a hand near the power: the limit switches are the
safety, and at full speed the lift can coast onto them.

    STEP  WHAT                                          EXPECT
    ----  --------------------------------------------  ---------------------------------------
    B1    Power on                                      no movement (never homes on power-up)
    B2    limits, press each switch by hand             upper/lower change 0 -> 1 and back
    B3    encoder, turn the motor shaft by hand          count changes, sign matches direction
    B4    speed 60, then home                           up to the upper switch, down to the
                                                        lower one, then homed=1
    B5    up 500 / down 500 (relative moves)            moves about 500 counts each way
    B6    goto <mid-travel>, stop during the move        stops at once, state STOPPED
    B7    up, then down (full travel, slow speed)       up stops short of the upper switch
                                                        (margin); down slows before the lower
                                                        soft limit and runs on onto the lower
                                                        switch (1.0.3; before, it stopped
                                                        short of it too)
    B8    pull a limit-switch wire while moving         motor stops (open switch = triggered)
    B9    relay on / relay off                          relay clicks, fan power on / off
    B10   stop while the relay is on                    lift stops and fan power goes off
    B11   speed 255 only after B1-B10 pass              same results at full speed

## 3. Mesh tests (through a WCB)

With the node's mesh password, MAC octets and channel set to your mesh's
values (README, "First setup"), from a droid controller or the WCB's own
serial console:

    STEP  SEND                          EXPECT
    ----  ----------------------------  -------------------------------------------------
    M1    ?WDP,LIST on a WCB            the node is listed a few seconds after it boots
    M2    ;wHoloLifter,#HLQ             #HL:STATUS ... on every WCB broadcast-out port
    M3    ;w15,#HLQ                     the same reply (by node id)
    M4    ;wHoloLifter,#HLU / #HLS      moves / stops; actions never reply (with the
                                        guard on, #HLU is refused from any WCB but
                                        the guard node: send ;wHoloLifter,#HLAG0
                                        first)
    M5    ;wHoloLifter,#HLZP0, #HLQ     no reply; #HLZP1 turns replies back on
    M6    ;wHoloLifter,#HLF1 / #HLF0    fan power on / off (with the guard on, #HLF1
                                        is refused from any WCB but the guard node:
                                        send ;wHoloLifter,#HLAG0 first)
    M7    ;wHoloLifter,#HLZQ            #HL:NODE ... with the link counters

Replies are best-effort broadcasts: if one is missing, ask again before
assuming a fault.

## 4. Maintenance mode and over-the-air update

Follow docs/MAINTENANCE_API.md: store a Wi-Fi profile, enter maintenance
mode, check that the node answers on Wi-Fi, upload a new image and confirm
that it returns to the mesh. A new image that cannot reach the mesh within
30 s of booting rolls back to the previous one on its own; since 1.1.1 it is
kept only after 2 minutes (section 9, R10-R12).

## 5. Firmware 1.0.2: the code review's fixes

On the lift since December 2026, as part of the later releases. Passed in a
droid, over the mesh: N5 as #HLD then #HLU (2026-12-08, nine times in P11),
N10 with a single #HLU (2026-12-08), N14 (2026-12-07 and 2026-12-14), N15 with
the rollback-test image instead of switched-off WCBs (2026-12-14), and N16
once (2026-12-08, LC8b), without the 5 s retry. Until each other step has been
done, treat its EXPECT column as what the code is meant to do, not as a result.

    STEP  WHAT                                          EXPECT
    ----  --------------------------------------------  ---------------------------------------
    N1    terminal sending CRLF (pio device monitor):   each runs once, with its argument
          speed 80, hl #HLQ                             (before 1.0.2 the argument was lost)
    N2    two lines sent in one write                   both run, in order
    N3    up 0, up -100, up abc, goto 12x, speed abc    "ERROR Usage: ..." each, no movement
    N4    hl #hlq; hl #HLZKS1=My Home, then mesh        a reply; the SSID keeps its case and
                                                        space
    N5    homed, resting on the lower switch: up        leaves the switch, no "Motor stalled"
    N6    the same after `disable`                      ERROR "Motor stalled" after about 0.5 s
    N7    speed 50, full travel up, then down           each ends inside 30 s; if it ends in
                                                        ERROR "Movement timeout", the 30 s
                                                        limit is too short for this lift
    N8    cause an ERROR (N6), then stop                state stays ERROR, up is refused;
                                                        clear, then up works
    N9    power up with the Qwiic cable unplugged       "Motor driver not found", then the
                                                        console and the mesh start; status
                                                        ERROR; home, up and clear refused;
                                                        relay off
    N10   not homed: #HLU, #HLU again while homing      homing is not started again; the lift
                                                        goes up once it is done
    N11   #HLS, then #HLU at once, in a line of its     every #HLU moves the lift (a WCB's
          own, several times                            retry of the #HLS must not stop it).
                                                        Only one that lands within about 10 ms
                                                        of the #HLS is dropped, on purpose (R9)
    N12   disable, mesh maint 1, POST /api/done         the motor driver stays disabled
    N13   enable, mesh maint 1, POST /api/done          the motor driver is enabled again
    N14   OTA with a WCB switched on                    "[ota] new image marked valid" once a
                                                        mesh frame has arrived (a WCB's
                                                        heartbeat: about every 10 s); since
                                                        1.1.1 after 2 minutes (R11)
    N15   OTA with every WCB switched off               "[ota] ... rolling back" after 30 s;
                                                        version shows the old firmware
    N16   maintenance and back, several times           on the mesh again each time; the line
                                                        "[mesh] radio is down; restarting it"
                                                        means the 5 s retry had to step in

## 6. Firmware 1.0.3: #HLQD and #HLD onto the switch

1.0.3 adds `#HLQD<var>[,<c>]` (docs/SERIAL_COMMANDS.md, "#HLQD"), and a
homed #HLD now runs on past the lower soft limit onto the lower switch, so
that #HLQD can answer 1 after a retract (before, it stopped at the soft
limit, where the switch is open). Passed on one lift in a droid, over the
mesh, on 2026-12-08: a homed #HLD ends on the switch (D8 and D9, as P11);
#HLQD there set liftdown = 1 on the asking WCB (D14, as P12), whose stored
command then closed the panel (half of D20); and asked with `,@`, as a droid
controller does to read the answer itself, it answered `@V,<var>,1` there and
`@V,<var>,0` on a raised lift (LC4 and LC6, section 7). While the lift lowers
(D15) only a close-ask was asked, which answered 0 (LC7). Until each other
step has been done, treat its EXPECT column as what the code is meant to do,
not as a result.

Over USB (`hl` prints the answer instead of sending it):

    STEP  WHAT                                          EXPECT
    ----  --------------------------------------------  ---------------------------------------
    D1    not homed: down (runs onto the lower          ;V,liftdown,1
          switch), then hl #HLQDliftdown
    D2    down again from mid-travel, and while it is   ;V,liftdown,0
          still lowering: hl #HLQDliftdown
    D3    lift up (up, or goto mid-travel), stopped:    ;V,liftdown,0
          hl #HLQDliftdown
    D4    on the lower switch: hl #HLQDliftdown,:       :V,liftdown,1
    D5    on the lower switch: hl #hlqdLiftDown         ;V,LiftDown,1 (the name keeps its case)
    D6    hl #HLQD, hl #HLQDlift-down,                  #HL:ERROR badcmd (...) each, no answer
          hl #HLQDliftdown,a, hl #HLQD1234567890123456
    D7    home; when it is done: limits, pos and        homing ends at the lower soft limit
          hl #HLQDliftdown                              (pos about 40, the margin): lower=0,
                                                        ;V,liftdown,0
    D8    then down; when it stops: status, limits,     it runs on at the homing-down speed
          hl #HLQDliftdown                              onto the lower switch and stops there:
                                                        IDLE, lower=1, pos near 0 (note it),
                                                        ;V,liftdown,1 (before 1.0.3 a homed
                                                        down stopped at the soft limit: 0)
    D9    homed, speed 128: up to the top, then down;   slows down before the lower soft
          when it stops: status, limits,                limit, then the same as D8; no
          hl #HLQDliftdown                              ERROR (note pos)
    D10   on the lower switch after D8: down 500        ERROR Target <pos> below lower limit
                                                        40; the lift does not move (before
                                                        1.0.3 it went up to the soft limit)
    D11   stop the lift a little above the lower        ;V,liftdown,0
          switch (stop while lowering), then
          hl #HLQDliftdown
    D12   homed, raised and still: unplug the lower     lower=1 and, since 1.1.1,
          switch, then limits and hl #HLQDliftdown;     ;V,liftdown,0 (before: 1); both
          unplug the upper one too, the same again;     unplugged: ;V,liftdown,0
          plug both back in
    D13   optional, lift out of the droid, hand on      stops in ERROR "Lower switch did not
          the power: homed, mid-travel, jumper the      trigger - check lower switch" just
          lower switch's signal (GPIO 27) to GND so     below pos -40. If the lift reaches its end
          it never reads triggered, then down;          stop first ("Motor stalled") or the
          remove the jumper, clear                      switch is pressed hard, 40 counts
                                                        (LOWER_SWITCH_OVERRUN_COUNTS) is too
                                                        many for this lift: note it. 1.1.0
                                                        allows a twentieth of the travel
                                                        or more, and calls a stall below
                                                        home the same fault: section 8, P5

Through a WCB (its own serial console or a droid controller; ?VAR,GET and
;V are the WCB's, from its ?HELP,VAR text). Setting the variable to the
opposite value first shows that the answer arrived:

    STEP  SEND                                          EXPECT
    ----  --------------------------------------------  ---------------------------------------
    D14   lift down and still on its switch:            liftdown = 1 on this WCB; no line on
          ;V,liftdown,0, then                           any WCB's broadcast-out ports
          ;wHoloLifter,#HLQDliftdown, then
          ?VAR,GET,liftdown
    D15   lift up or mid-travel, still: ;V,liftdown,1,  liftdown = 0 while it is lowering
          then ;wHoloLifter,#HLD and at once            (it was 1: the answer arrived), then
          ;wHoloLifter,#HLQDliftdown, then              liftdown = 1
          ?VAR,GET,liftdown; once the lift has
          stopped on its switch, ask and get again
    D16   lift up and still: ;V,liftdown,1, then        liftdown = 0
          ;wHoloLifter,#HLQDliftdown,
          ?VAR,GET,liftdown
    D17   lift down: ?VAR,GET,liftdown on another WCB   not set there (only the asking WCB
                                                        gets the answer)
    D18   ;wHoloLifter,#HLZP0, then D14 again           liftdown = 1 (#HLQD still answers);
                                                        #HLQ gets no reply; #HLZP1 after
    D19   custom command character: ?CMDCHAR,:          liftdown = 1 (the WCB ran
          on the WCB, then, lift down:                  :V,liftdown,1); then ?CMDCHAR,; to
          :V,liftdown,0, :wHoloLifter,#HLQDliftdown,:   set it back
          and ?VAR,GET,liftdown
    D20   a stored command that closes a panel with     the panel closes only when the lift
          IF,liftdown=1, run after a separate one       is down on its switch; with the lift
          that set liftdown to 0, sent #HLD and asked   up or the lift switched off it stays
                                                        open

## 7. Firmware 1.1.0: the guard

1.1.0 adds the lift guard (docs/SERIAL_COMMANDS.md, "Permission to rise") and
two fixes that are always on: a lift lowering onto its lower switch counts as
down for #HLQD, and a mesh #HLD while the lift is already lowering is not run
again. Its changes for the counting drift have their own steps, section 8.
On 2026-12-08 the mesh steps LC1 to LC9 and LC8b below passed on one lift in
a droid, in order and each on its first try, from hw=0; the guard was off
again at the end (guard=0 hw=4). The USB steps U1 to U6 have not been run:
until they are, treat their EXPECT column as what the code is meant to do,
not as a result. Start with `pio run`, then B1-B7 again.

Over USB (`hl` prints what a WCB would be sent):

    STEP  WHAT                                          EXPECT
    ----  --------------------------------------------  ---------------------------------------
    U1    guard                                         guard=0 hw=0 perm=0
    U2    guard 2, then guard                           [guard] guard=2, then guard=2 hw=0 perm=0
    U3    hl #HLA1,10,v,@                               @V,v,2 (the console is never the guard
                                                        node)
    U4    hl #HLU                                       the lift runs, and the console prints
                                                        [guard] console move, not checked
    U5    hl #HLAG2 from the console                    the same as U2: guard=2
    U6    guard off, then guard                         guard=0 hw=0 perm=0

Over the mesh, on any droid: the guard node is WCB 2, another WCB is WCB 1,
and node 15 is the lift. Pie panels or anything else on the lift's path
are opened first and then locked open (Pie 3 on the dome), so nothing closed
meets the lift in LC4. LC8b needs Wi-Fi profile 1 stored on the lift
(docs/MAINTENANCE_API.md) and a laptop on that network. The grants last
120 s so the lines can be typed, and the numbers assume hw=0 at the start.
If a check stops part-way, send `;w15,#HLAG0` from any WCB before leaving
the droid:

    STEP  SEND                                          EXPECT
    ----  --------------------------------------------  ---------------------------------------
    LC1   from WCB 2: ;w15,#HLI                         ver=1.1.0 ... guard=0 hw=0 perm=0
    LC2   from WCB 2: ;w15,#HLAG2, then ;w15,#HLI       guard=2
    LC3   from WCB 1: ;w15,#HLU                         refused: #HL:REFUSED #HLU node=1
    LC4   from WCB 2: ;w15,#HLQDq1,@, then              @V,c1,1; WCB 1's #HLH is refused;
          ;w15,#HLA1,120,c1,@; from WCB 1: ;w15,#HLH;   WCB 2's line: the fan comes on, the
          from WCB 2: ;w15,#HLF1,1^;w15,#HLU            lift homes and rises
    LC5   once up, and at least 10 s after the fan      the fan goes dark and the lift
          came on, from WCB 1: ;w15,#HLS; from          stops; WCB 2's line is refused
          WCB 2: ;w15,#HLF1,1^;w15,#HLU
    LC6   from WCB 2: ;w15,#HLA2,120,c2,@               @V,c2,0 (WCB 1's stop)
          ;w15,#HLQDq2,@, ;w15,#HLA2,120,c3,@           @V,c3,1
          from WCB 1: ;w15,#HLF0; from WCB 2:           the fan is already off (LC5's stop
          ;w15,#HLF1,2                                  cut it); #HLF1,2 is refused
    LC7   from WCB 2: ;w15,#HLD^;w15,#HLA2,0,c4,@       @V,c4,0; at the bottom,
          then, at the bottom, ;w15,#HLA2,0,c5,@        @V,c5,1
    LC8   from WCB 2: ;w15,#HLA2,120,c6,@, then         @V,c6,0; after the reboot hw=2;
          ;w15,#HLR, ;w15,#HLI, ;w15,#HLA3,120,c7,@;   @V,c7,1; WCB 1's #HLD runs;
          from WCB 1: ;w15,#HLD; from WCB 2: ;w15,#HLU  WCB 2's #HLU is refused
    LC8b  with profile 1 stored: from WCB 2:            @V,c8,1; the lift leaves the mesh;
          ;w15,#HLQDq9,@, ;w15,#HLA4,120,c8,@,          once #HLI answers again, #HLF1,4 is
          ;w15,#HLZX1; then from a laptop on that       refused and the fan stays off
          network: curl -X POST
          http://hololifter.local/api/done; wait for
          ;w15,#HLI to answer; then from WCB 2:
          ;w15,#HLF1,4
    LC9   from WCB 2: ;w15,#HLAG0, then ;w15,#HLI;      guard=0; the panel is closed and
          then close and unlock the panel               unlocked again

The `@V` answers use the `@` command character. If no `@V` ever arrives,
send each ask without `,@` and read the variable from the WCB (?VAR,GET)
instead. On 2026-12-08 every `@V` answer in LC1 to LC9 came in the `@` form,
0.04 to 0.07 s after the ask.

## 8. Firmware 1.1.0: the counting drift

On a lift running 1.0.3 at speed 255, up moves counted 25-50 fewer encoder
counts than down moves over the same distance (docs/SERIAL_COMMANDS.md, "The
counting drift"). 1.1.0 re-zeroes the position where a homed #HLD (or goto)
runs onto the lower switch, re-anchors it where a homed #HLU (or goto) runs
onto the upper switch, allows a twentieth of the travel, or 40 counts plus a
twentieth of the rise since the position was last set when that is more,
before calling the lower switch missed, counts a stall below home with the
switch's pin open as the same fault, and drops homing when #HLX clears that
error. It has passed the native and Python tests, and was compiled for the
board as the 1.1.0 release (release/ at tag v1.1.0; release/ now holds
1.1.2-7393e1a, which keeps these changes). On 2026-12-08 the droid steps
P11, P12 and P17 passed on one lift in a droid: in P11's ten cycles the lift
stopped on its lower switch between -2 and -5, with no creep, and after P17's
ten sweeps at -2. Until each other step below has been done, treat its EXPECT
column as what the code is meant to do, not as a result.

On the bench over USB (status, limits and the console lines). Note the
numbers each step prints: they measure the drift.

    STEP  WHAT                                          EXPECT
    ----  --------------------------------------------  ---------------------------------------
    P1    speed 60, home; note "Travel distance" and    homing ends at the lower soft limit,
          pos                                           homed=1
    P2    down; status, limits                          "Lower switch: position <n> re-zeroed"
                                                        with n near 0; then IDLE, lower=1, pos
                                                        within a few counts of 0 (the coast)
    P3    down again on the switch                      no re-zero line; pos unchanged
    P4    speed 255; up, then down, ten times; status   no ERROR; on the way up "Soft limit
          after each down                               triggered" or "Upper limit reached",
                                                        the latter with "Upper switch: position
                                                        <n> re-anchored to <travel>"; on each
                                                        down "Lower switch: position <n>
                                                        re-zeroed" with n within about 50 of 0
                                                        (note them); pos never drifts away
    P5    optional, lift out of the droid, hand on      stops in ERROR "Lower switch did not
          the power: home, then D13 again (jumper the   trigger - check lower switch" just
          lower switch's signal to GND, down from       below pos -<travel/20> (about -150 on
          mid-travel)                                   a lift of about 3,000), or, if the end
                                                        stop comes first, "Lower switch did
                                                        not trigger (stalled) - check lower
                                                        switch" (note how far below 0 it
                                                        stalled); never plain "Motor stalled"
    P6    then: remove the jumper, clear; status        "Not homed: down runs onto the lower
                                                        switch ..."; IDLE, homed=0 (after
                                                        either form of P5's ERROR)
    P7    down; status                                  the lever is already pressed (P5 ran
                                                        past it), so the lift does not move:
                                                        "Lower limit: position zeroed, not
                                                        homed", pos 0, homed=0. If the switch
                                                        reads open (limits=0,0), the lift runs
                                                        at the homing-down speed onto it and
                                                        zeroes there
    P8    up; status                                    homes first (up to the upper switch,
                                                        down to the lower one, to the soft
                                                        limit), then rises: homed=1
    P9    B8 again, homed and lowering from             the lift stops (an open switch reads
          mid-travel: pull the lower switch's wire      pressed); "Lower switch pressed at <n>,
                                                        over 200 above the bottom: position
                                                        kept" (1.1.0: "over 40 above home"),
                                                        pos unchanged by it; plug it back in
    P10   the same while rising from mid-travel,        "Upper switch pressed at <n>, over <t>
          pulling the upper switch's wire               below <top>: position kept" (1.1.2: F15
                                                        instead); plug it back in
    P14   home; speed 255; then goto <travel - 45>      no ERROR; the gotos stop at their
          and goto 40 in turn, ten times (a slider      targets until the drift passes the
          over the whole travel), then down; status     margin, then the rise ends "Upper switch:
                                                        position <n> re-anchored to <travel>"
                                                        (note how often); the down ends "Lower
                                                        switch: position <n> re-zeroed" with n
                                                        between about -75 and 0
    P15   home; speed 255; then goto 2000 and goto      no ERROR, no re-anchor (no switch is
          1000 in turn, twenty times (a slider in       met); the down ends "Lower switch:
          mid-travel), then down; status                position <n> re-zeroed": n is the drift
                                                        of the twenty rises, about -200 to -500
                                                        if the drift is as on the lift (note
                                                        it); 1.1.0 allows 40 plus a twentieth
                                                        of the counted rise, about 1,090 here
    P16   P15's twenty sweeps again, then P9 (pull      P9's "position kept" line, pos still
          the lower switch's wire while lowering        about where the lift stopped: never
          from mid-travel)                              re-zeroed to 0, however large the
                                                        allowance has grown; plug it back in

On the droid, through a WCB (the lift's console lines reach the WCB that sent
the last command as [TERM:15] lines), with anything on the lift's path opened
and locked open first, as in section 7, and the guard off (;w15,#HLI shows
guard=0; ;w15,#HLAG0 turns it off). Only P11, P12, P13 and P17 run on the
droid. The bench steps above (P1 to P10, P14 to P16) never do: P5 jumpers
the lower switch, and P9, P10 and P16 pull a switch's wire.

    STEP  SEND                                          EXPECT
    ----  --------------------------------------------  ---------------------------------------
    P11   ;w15,#HLH, then ;w15,#HLV255, then ;w15,#HLU  homes, then rises and lowers each time
          and ;w15,#HLD in turn, ten times, with        with no ERROR; every #HLQ after a
          ;w15,#HLQ after each                          #HLD shows limits=0,1 and pos near 0
                                                        (the coast past the switch: note it),
                                                        not falling from one #HLD to the next
    P12   after a #HLD: ;w15,#HLQDliftdown              ;V,liftdown,1 every time
    P13   only if an ERROR "Lower switch did not        homed=0 after #HLX; the #HLD runs onto
          trigger" ever appears: ;w15,#HLX, ;w15,#HLQ,  the switch (limits=0,1); note the
          ;w15,#HLD, ;w15,#HLQ. Send #HLD first: the    position the ERROR stopped at. Then
          lift is no longer homed, so a #HLU, #HLH or   ;w15,#HLH with the panel still open:
          #HLG (even #HLG40) raises it to the upper     homed=1 again
          switch to home before anything else
    P17   ;w15,#HLH, ;w15,#HLV255, then ten times       no ERROR; the #HLQ after the #HLD shows
          ;w15,#HLG2940 and ;w15,#HLG40 in turn (a      limits=0,1 and pos near 0
          lift-height slider at its ends; 2940 needs a
          travel of 2,980 or more), then ;w15,#HLD and
          ;w15,#HLQ

## 9. Firmware 1.1.1: safer moves and updates

1.1.1 fixes what a code review found on 2026-12-23. It has passed the native
tests, test_lift_firmware among them (section 1), and the Python tests: it
has not been run on a lift. Until each step below has been done, treat its
EXPECT column as what the code is meant to do, not as a result.

On the bench over USB, the lift out of the droid, a hand on the power switch
(R1 also on the droid, through a WCB, with anything on the lift's path opened
and locked open first):

    STEP  WHAT                                          EXPECT
    ----  --------------------------------------------  ---------------------------------------
    R1    home, three times; note "Travel distance"     homed=1 each time. With 1.1.1 the travel
                                                        must be well over 2,700; 1.1.2 compares
                                                        it with the last one instead
          (R2, R3 and R4 changed with 1.1.2: F5 to F7 replace them)
    R2    home; while it lowers from the top, pull      ERROR "Homing travel <n> too short -
          the lower switch's plug half way down;        check both limit switches", homed=0,
          hl #HLQDliftdown; clear, down, and ask        motor off; ;V,liftdown,0 each time; the
          again                                         down ends in ERROR "Lower switch still
                                                        pressed - check its plug" without
                                                        moving
    R2a   then plug it back in; clear, down, and ask    it lowers onto the switch, homed=0;
                                                        ;V,liftdown,1
    R2b   home; while it rises, half way up, pull       it turns round there and lands on the
          the upper switch's plug and put it back       lower switch in the same ERROR ("Both
          in; clear, down, and ask; up (it homes        limit switches triggered" if the plug is
          first: anything over the lift open),          still out); the down does not move it, no
          down, and ask                                 ERROR, ;V,liftdown,0; the up homes and
                                                        rises; after the last down ;V,liftdown,1
    R3    restart it down, lower switch unplugged;      it stops about 400 counts up in ERROR
          up                                            "Lower switch still pressed - check its
                                                        plug"; hl #HLQDliftdown answers 0
    R4    then clear, down; plug the switch in,         the first down ends in the same ERROR
          clear, down                                   without moving; the last one lands on
                                                        the switch
    R5    up, and half way hold the ESP32's RESET       the motor stops within about half a
          button down for 3 s                           second, while the button is still held
                                                        (the driver's own failsafe,
                                                        MOTOR_FAILSAFE_MS); before, it ran on
    R6    speed 50; home, up, down                      no stutter and no "Motor stalled": the
                                                        failsafe never cuts into a move
    R7    clear, down; then pull the Qwiic plug, put    the lift rises: a move switches a
          it back in, and up                            restarted driver on again (before:
                                                        "Motor stalled" until `enable`)
    R7a   up, and half way pull the Qwiic plug; put     the motor stops at once, and ERROR
          it back in; clear, down                       "Motor driver does not answer - check
                                                        its I2C wiring" within about 0.5 s;
                                                        nothing moves when the plug goes back
                                                        in; the last down lands on the switch
    R8    homed, resting on the lower switch: disable,  ERROR "Motor stalled" about 0.5 s after
          then goto 2000 typed again and again, twice   the first goto, however often it is
          a second or faster                            repeated; clear, enable

Not in the table, because nothing on the bench provokes it: a firmware that
freezes for half a second or more in the middle of a move, and then goes on,
ends the move in ERROR "Firmware froze for a moment - move ended". Only the
simulated lift has shown it (test_lift_firmware). If the error ever appears on
a lift, clear it and move on, and report it: it is a fault of the firmware.

Through a WCB (on the droid: anything on the lift's path opened and locked
open first, and the guard node asked for permission if the guard is on):

    STEP  SEND                                          EXPECT
    ----  --------------------------------------------  ---------------------------------------
    R9    while it rises: ;w15,#HLS^;w15,#HLD,          it stops and stays stopped: a move that
          then #HLD on its own                          lands within about 10 ms of a #HLS is
                                                        dropped on purpose (one that lands
                                                        later runs); the last #HLD lowers it

Updates (docs/RELAY_OTA_BENCH.md or docs/MAINTENANCE_API.md for the way in;
nothing moves):

    STEP  WHAT                                          EXPECT
    ----  --------------------------------------------  ---------------------------------------
    R10   update to 1.1.1, then #HLR about a minute     #HLI shows the version before the
          after it came back                            update, and the other slot
    R11   the same update again, left alone for         "[ota] new image marked valid" on USB
          3 minutes, then #HLR                          at 2 minutes; #HLI still shows 1.1.1
    R12   within the first 2 minutes of an update,      refused, by the relay ("the board
          send another                                  refused to start") and over Wi-Fi ("the
                                                        last update is still on trial"); the
                                                        lift keeps running 1.1.1
    R13   in maintenance mode, POST another classic     500 "not a HoloLifter image"; still
          ESP32 board's .bin (a WCB's) to /api/ota      there: POST /api/done, then #HLI

## 10. Firmware 1.1.2: a lower switch and a count that disagree

A #HLD no longer ends where the lower switch reads pressed and the count says
that the lift is up: it feels for the bottom (docs/SERIAL_COMMANDS.md). It has
passed the native tests and the Python tests. Part of it has been run on a lift:

### Tried on 2026-12-30

1.1.2-7393e1a, on one lift in a droid, the dome off, the owner beside it, over
the mesh from DroidNet's HoloFan show (a build later than its public 3.5.0):

    F18   the first homing: "Travel distance" 2989, one push at the bottom, the motor
          off within two seconds, homed=1; the owner saw it come all the way down.
          Two later ones: 2988 and 2987. Not run: homing after a restart
    F4    down from 1500 twice, from about 1450, 930 and 1530 once each: "re-zeroed"
          with the count 1 off at most where it was logged, no push, no ERROR
    F10   lifted by hand from down, the motor off: "The lift moved with the motor off
          (it stood at -4)", once; homed=0; #HL:BOOT rst=3 home=moved moved=644, pos
          640. Not measured: the true height, and how far the shaft turned
    F11   the next #HLD: homing's speed, landed on its switch at a count of -47,
          "position zeroed, not homed", no ERROR. DroidNet's show homed it then, by
          itself. #HLQD's answer was not logged


The first steps measure what the rest assumes, so take them in this order: F1
(any version), F18, F5, F2. F5 comes before F2 since "it doesn't move, so it is
on the bottom" is only true at a speed that moves the lift, and F5 shows that
on a lift that still has its count to go by. On the bench over USB, the lift out
of the droid, nothing in its path, a hand on the power switch.

The first homing after flashing decides what the lift takes for its travel from
then on, and it has nothing to compare it with. On our lift "Travel distance"
must read about 2950 to 2980 (nine homings read 2979 to 2983), and the platform
must have come all the way down. If it reads less, or it stopped higher up:
don't put the dome on. Free the cables, check both plugs, `clear`, `down`,
`resettravel`, `home`, and read it again.

    STEP  WHAT                                          EXPECT
    ----  --------------------------------------------  ---------------------------------------
    F1    home; limits; then goto 41, 60, 80, 100,      the height at which lower turns 0: the
          limits after each                             switch lets go there
    F18   home, the first time with 1.1.2; note         "Travel distance" about 2950 to 2980 (if
          "Travel distance"; home again; restart the    not: above). It slows down on the switch,
          ESP32, home                                   pushes for about half a second, rises to
                                                        about 40; homed=1. The second and third
                                                        don't push: they stop on the switch.
                                                        "Homed, but its
                                                        end stop was not within 150 counts": the
                                                        way under the switch is longer than that
                                                        or the drive slips on the end stop. F2
                                                        and F23 tell which. It homes and rises
                                                        all the same. The motor must be off
                                                        about two seconds after the switch
                                                        closed, whatever happens: if not, switch
                                                        it off
    F5    home, goto 1500, down; at about 800 pull      it slows down and goes on; ERROR "Lower
          the lower switch's plug                       switch stuck pressed" at about 0, not
                                                        on the end stop; hl #HLQDliftdown is 0
                                                        all the way. Watch the slow part: smooth
                                                        is right. A stop of a quarter second,
                                                        then faster: 38 doesn't move it
                                                        (LOWER_SWITCH_FEEL_SPEED), and only 60
                                                        tells the bottom
    F2    goto 500, restart the ESP32, down;            no ERROR; the position, below 0, is how
          position at once and again after 5 s          far the platform went on after its switch
                                                        closed: well under 150
                                                        (LOWER_SWITCH_FEEL_COUNTS), or raise
                                                        that constant first. How far the second
                                                        one is above the first is what the gears
                                                        spring back: under 30 (REST_MOVED_COUNTS)
    F3    restart the ESP32 with the lift down; down    it pushes for about half a second, the
                                                        lift stays put, no ERROR, homed=0;
                                                        hl #HLQDliftdown answers 1; the next
                                                        down doesn't push
    F4    home, goto 1500, down, five times             as with 1.1.0: "re-zeroed", no push
    F6    F5, but put the plug back in at               it lands on the switch as always;
          about 400                                     hl #HLQDliftdown answers 1
    F7    home; while it lowers, pull the plug at       it goes on down and ends in ERROR at the
          about 800 and leave it out; clear, down;      bottom; the second ERROR comes after
          plug in, clear, up, down                      half a second of push; then it homes,
                                                        rises, lands, and answers 1
    F8    F5 again, and stop while it goes on slowly    it stops at once and answers 0; down
                                                        goes on
    F9    homed, at rest half way up: speed 50, then    it moves each time: a drive of about 40
          goto 15 below where it stands, five times;    starts it from rest. The slow part uses
          speed back to what it was                     38, and 60 after a quarter of a second
                                                        without movement
    F10   home, down, wait 5 s; motor off, lift the     "The lift moved with the motor off (it
          platform by hand to about half way;           stood at ...)", once. homed=0, and
          hl #HLQ                                       #HL:BOOT ... home=moved moved=<n>. Mark
                                                        the motor shaft and the platform first:
                                                        note <n>, the true height and whether
                                                        the shaft turned less than the platform
                                                        moved
    F11   down; hl #HLQDliftdown                        down at homing's speed, no ERROR, on
                                                        its switch; answers 1
    F12   home, goto 1500, wait 5 s, push it down by    the same line; 0; after down 1
          hand onto its switch; hl #HLQDliftdown;
          down; hl #HLQDliftdown
    F13   F10 again, as slowly as a hand can            as F10
    F14   up, holofan on, leave it for 20 minutes;      still homed=1, and pos moved by less
          status before and after. The same at 1500     than 30 (REST_MOVED_COUNTS), or raise
                                                        that constant
    F15   home; up, and pull the upper switch's plug    "one of the two is wrong, so not homed
          at about 1500; up; plug in, clear, down, up   any more"; then "Homing back-off too
                                                        long - check upper switch wiring"; then
                                                        it lands, homes and rises
    F16   hl #HLI after switching on, after hl #HLR     rst=1; rst=3; rst=1
          and after the reset button
    F17   on the droid, with the lift idle at the top   the lift's console line in the Booster's
          and the fan on: any restart that nobody       log says why: "[lift] restarted <s> s
          asked for                                     ago (rst=<n>)". 9 is the supply
    F19   down; then clear, down five times, a second   at most one push; hl #HLQDliftdown
          apart; hl #HLQDliftdown after each            answers 1 after each
    F20   F18's travel known: home, and while it        it goes on slowly and ends as always;
          lowers hold the lower switch's lever (or      "Travel distance" within 40 of F18's,
          pull its plug) from about 250 to about 100    not 150 to 250 less
          above the bottom
    F21   home, goto 1500, pull both switches' plugs;   ERROR "Both limit switches triggered";
          up; clear, down; hl #HLQDliftdown; both       then down slowly, to about 0, ERROR;
          plugs in, clear, up, down                     answers 0; then it homes, rises, lands
    F22   home, up, and at the top pull the lower       it comes down slowly to about 0, and
          switch's plug; clear, down                    ends in ERROR; 1.1.1 refused this
    F23   home, down, wait 12 s; clear, down;           about half a second of push, no ERROR,
          listen, and watch pos (hl #HLQ before and     pos the same or up to 150 lower; the
          after)                                        answer stays 1. ERROR "No end stop below
                                                        the pressed lower switch" with the lift
                                                        on its end stop, and the motor heard
                                                        turning for about a second: it slips
    F24   home, up; hl #HLR; when it is back,           rst=3; it answers 0 with the switch open.
          hl #HLI, hl #HLQDliftdown; then pull the      With the plug out still 0 (524e79c and
          lower switch's plug and ask again; plug it    1.1.1 answer 1 here). Down brings it to
          in; down, and ask                             its switch, and then it answers 1
    F25   F24 with the plug pulled before hl #HLR;      0 after hl #HLR. After the power has been
          then switch the power off and on instead,     off, and after the reset button (rst=1
          with the lift still up and the plug out       too), it answers 1 until the first down:
                                                        decided so
    F26   only on a lift other than ours, or after a    homes, whatever its travel. After a
          switch was moved: home; clear, home;          switch was moved by 300 or more both end
          resettravel; clear, home                      in "Homing travel <n> too short"; the
                                                        third homes
    F27   F18 done; a soft block (foam) under the       each home ends in "Homing travel <n> too
          raised platform, to stop it at about 700;     short - jam? plug? If rebuilt #HLTRVRST";
          home, and just above the block pull the       hl #HLQDliftdown is 0 each time. Block out,
          lower switch's plug; plug in, clear, down,    plug in: clear, down lands, up rises, and
          home; three times over                        "Travel distance" is F18's again
