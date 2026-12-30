# HoloLifter command reference (#HL over the WCB mesh)

The HoloLifter and the HoloFan are both nodes on the droid's WCB ESP-NOW mesh,
and a droid controller reaches them through any WCB. This page covers the
HoloLifter (node 15) and the #HLZ node commands both nodes share; the fan's
own commands are documented in DroidNet-HoloFan.

## Overview

    Prefix          #HL (HashTag HoloLifter)
    Transport       WCB ESP-NOW mesh (ETM, CRC on), via any WCB serial port
    Terminator      \r on the controller's serial line (the WCB strips it)
    Encoding        ASCII, case-sensitive (#HLU, not #hlu)
    Nodes           HoloLifter  default id 15, alias "HoloLifter"
                    HoloFan     default id 16, alias "HoloFan"

## Addressing a node from a droid controller

Write a WCB command on any WCB serial port:

    ;wHoloLifter,#HLG5000\r     by alias (the node's WDP device name)
    ;w15,#HLG5000\r             by node id

The WCB unicasts the text after the comma to that node with ETM (ACK and
retry). Both forms work once the WCB has heard the node's WDP advert (a few
seconds after the node boots).

## Replies: only queries answer

Action commands (move, stop, set speed, relay, play, ...) never reply, not
even on error. Query replies are BROADCAST on the mesh as plain text, so any
reader can see them: every WCB writes the line to each of its serial ports
that has broadcast output on (?BCAST,OUT,S<n>,ON on the WCB; S0 is its USB,
which is how DroidNet reads them). Ports owned by an HCR, Maestro, MP3 or
DFPlayer are skipped by the WCB.

    controller -> WCB1:            ;wHoloLifter,#HLQ\r
    HoloLifter -> all WCBs:        #HL:STATUS state=IDLE pos=0 ...
    each WCB -> its BCAST-out ports: #HL:STATUS state=IDLE pos=0 ...\r

Replies are on by default; #HLZP0 silences them, #HLZP1 turns them back on.
A reply is sent once (best effort, never retried); if it is lost, ask again.
Each WCB still ACKs the broadcast frame, which the node simply ignores.
Replies never start with { and never contain ^ (both are special to WCBs).

One query answers differently: #HLQD (HoloLifter 1.0.3, below) sends its
answer only to the WCB that asked, as a WCB command that sets one of that
WCB's variables. It is an ensured unicast (ACK and retry), it is not
written to any broadcast-out port, and #HLZP0 does not silence it.

## HoloLifter commands (node 15)

Motion (silent):

    #HLU            move up to the upper soft limit (slowing down before it)
                    or until a stop; if not homed yet, runs homing first and
                    then continues up (#HLS during that homing cancels both;
                    a repeated #HLU during it does not start homing over).
                    Homed, a #HLU that runs onto the upper switch sets the
                    position to where homing found that switch (1.1.0,
                    "The counting drift" below)
    #HLD            move down onto the lower limit switch, or until a stop.
                    A mesh #HLD while the lift is already lowering is not
                    run again (1.1.0); it still ends the permission below.
                    Homed: slows down to the homing-down speed before the
                    lower soft limit and runs on at it until the lower
                    switch stops it (1.0.3; before, it stopped at the soft
                    limit, short of the switch). If not homed yet, no
                    homing: it runs at the homing-down speed until the lower
                    switch stops it, zeroes the position there and stays
                    un-homed. Homed, a #HLD that runs onto the lower switch
                    zeroes the position there too (1.1.0). A homed #HLD
                    whose lower switch has still not triggered the drift
                    allowance below where homing found it (a twentieth of
                    the travel, about 150 counts on a lift of about 3,000,
                    or more after long rises that met no switch) stops in
                    ERROR (error=Lower_switch_did_not_trigger_-_check_lower_switch);
                    so does one that stalls below home with the switch's pin
                    open (error=Lower_switch_did_not_trigger_(stalled)_-_check_lower_switch).
                    1.0.3 allowed 40 counts, which normal descents overran
                    ("The counting drift" below). Since 1.1.2 a lower switch
                    that reads pressed where the count does not say that the
                    lift is down does not end a #HLD: the lift goes on down
                    slowly until it is plain which of the two is wrong ("When
                    the lower switch and the count disagree", below)
    #HLS            STOP now; also cuts holofan power (fail-safe). Handled
                    ahead of any queued command; moves (U, D, H, G) still
                    queued when it is handled are discarded, whoever sent
                    them. That includes, on purpose, one that lands up to
                    about 10 ms behind it: a move that was on its way when
                    somebody pressed STOP must not start the lift again. So
                    don't chain a move behind a #HLS (#HLS^#HLD); send it a
                    moment later. A WCB's retry of a #HLS already acted on
                    is ignored. An ERROR stays an ERROR after #HLS (only
                    #HLX clears it).
    #HLH            run homing. A travel between the switches that is a
                    tenth or more shorter than the longest one that was
                    proven ends in ERROR, every time
                    (error=Homing_travel_<n>_too_short_-_jam?_plug?_If_rebuilt_#HLTRVRST):
                    something stops the platform or presses its lower switch
                    on the way, or a plug is loose. Find it, then #HLX, #HLD
                    and #HLH; #HLD works all the while. Only if the lift
                    itself was changed: #HLTRVRST, below. A lift that has
                    proven none yet is refused only under 500 counts
                    (HOMING_TRAVEL_MIN_COUNTS;
                    error=Homing_travel_<n>_too_short_-_check_both_limit_switches). (1.1.1
                    refused every travel under 2,700, so every shorter lift;
                    before, 80 were enough.) After this ERROR, with the
                    wire mended, #HLX and #HLD lower the lift; what #HLQD
                    answers then: "Is the lift down", below. Since 1.1.2
                    homing goes on down past such a press, slowly: if the
                    switch opens again, homing ends as always, and if not, it
                    ends in ERROR at the bottom instead of half way up. The
                    first homing of a lift feels for the bottom as well, and
                    so does one whose travel comes out more than 40 off the
                    proven one ("Is the lift down")
    #HLG<pos>       go to absolute position (encoder counts, may be negative);
                    if not homed yet, runs homing first and then goes to
                    <pos>, checked against the soft limits homing just set
                    (out of range: refused with an ERROR line, the lift stays
                    put); #HLS during that homing cancels both. Homing first
                    means a full rise to the upper switch, however low
                    <pos> is: on a lift that is not homed (after a restart,
                    or after #HLX has cleared "Lower switch did not
                    trigger"), even #HLG40 raises it to the top before it
                    comes down to 40, so anything over the lift must be open
                    first. Homed, a goto that runs onto a switch (the drift
                    can carry one meant for just below the top onto the
                    upper switch) sets the position there as #HLU and #HLD
                    do (1.1.0, "The counting drift" below)
    #HLX            clear an ERROR (e.g. after a stall); keeps homing,
                    except after "Lower switch did not trigger" (either
                    form, 1.1.0) and "lower switch stuck pressed" (either
                    form, 1.1.2): then the lift is no longer homed (#HLQ
                    homed=0), so the next #HLD runs at the homing-down speed
                    onto the lower switch and zeroes the position there, and
                    #HLU, #HLH and #HLG home first. Homing first is a full
                    rise to the upper switch, even for a low #HLG: after
                    this clear, send #HLD first, and send #HLU, #HLH or #HLG
                    only with anything over the lift open. (1.0.3 kept
                    homing: a lift that had stopped past the check's line,
                    short of its switch, stopped in the same ERROR on every
                    later #HLD without moving.)
                    Every move ends in ERROR if the motor stalls (no encoder
                    movement for 0.5 s, however often the line is repeated
                    meanwhile: 1.1.1) or runs longer than 30 s. "Motor
                    driver not found" cannot be cleared: fix the wiring and
                    restart. A move that has risen 400 counts with the lower
                    switch still reading pressed ends in ERROR too (1.1.1,
                    error=Lower_switch_still_pressed_-_check_its_plug_then_lower), and
                    so does every rise after #HLX until the switch reads open
                    or the lift has gone down again. #HLX and #HLD bring it
                    down (1.1.2; 1.1.1 refused that too). Before 1.1.1 such a
                    lift rose to the top, where no command could lower it.
                    The motor driver stops the motor by itself when it has
                    heard nothing from the ESP32 for 0.5 s (1.1.1: a firmware
                    that hangs, a broken I2C wire). If the firmware goes on,
                    or the wire holds again, the move does not go on: it has
                    ended in ERROR, with the fan off
                    (error=Firmware_froze_for_a_moment_-_move_ended, or
                    error=Motor_driver_does_not_answer_-_check_its_I2C_wiring).
                    Not as a stop, because a stopped lift obeys the #HLD that
                    DroidNet's show sends twice a second. The position is
                    kept, and homing too unless it was under way: then the
                    next #HLU, #HLH or #HLG homes first

With the guard on (1.1.0, "Permission to rise" below), #HLU, #HLH and an
upward #HLG from a WCB run only from the guard node while it holds a
permission; #HLD, #HLS and #HLX always run. On a lift that is not homed
(after a reboot, or after #HLX has cleared "Lower switch did not trigger")
every #HLG counts as upward, since it homes going up first.

New in 1.0.2 (docs/TESTING_PLAN.md starts with what has not been tried on a
lift): a repeated #HLU during homing, the ignored #HLS retry, #HLS leaving
an ERROR in place, the 30 s limit on every move (counted from the move
command; homing has its own 15 s), the stall check on #HLU while the lower
switch is still pressed, and the boot without a motor driver: the console
and the mesh still start, #HLQ shows state=ERROR with
error=Motor_driver_not_found_-_check_I2C_wiring_then_restart, and every
move is refused (before 1.0.2 the firmware halted at boot).

New in 1.0.3: a homed #HLD ends on the lower switch instead of at the lower
soft limit, so #HLQD (below) can report the lift down after a retract; the
40-count check below where homing found the switch; and the USB console's
`down <n>` on a lift already below the lower soft limit (resting on the
switch) is refused instead of moving the lift up to that limit (likewise `up
<n>` above the upper soft limit).

Configuration (silent; speed and margin auto-save):

    #HLV<0-255>     speed, clamped to 50-255 (below 50 the lift stalls uphill)
    #HLM<n>         soft-limit margin in counts (default 40): #HLU, gotos and
                    homing stop n counts short of each limit switch, and
                    gotos outside that range are refused (#HLD alone runs on
                    onto the lower switch, 1.0.3). Takes effect at once, no
                    re-home.
                    Range 40 to travel/2 (40-500 before homing); out of
                    range it is ignored (USB `margin n` prints an ERROR), and
                    a stored value out of range is clamped on load.
                    (Before config v2 the margin was applied twice; a stored
                    v1 margin is doubled on load to keep the same stops.)
    #HLON / #HLOF   motor driver enable / disable. A driver that restarted
                    alone is switched on again by the next move (1.1.1;
                    before, only #HLON or a reboot did that), but never
                    after #HLOF
    #HLSAVE         save config to flash
    #HLLOAD         reload config from flash
    #HLCFGRST       reset config to defaults (not the travel)
    #HLTRVRST       forget the travel that homing has proven (1.1.2; NOT TRIED
                    ON A LIFT; USB: `resettravel`). Only for whoever has
                    changed the lift or moved a switch: the next homing
                    believes what it measures, so if a cable stops the lift
                    half way, it takes that for the bottom and says "down"
                    there. Watch that homing: the lift must come down all the
                    way. Free cables first. Refused while the lift moves. The
                    console answers "OK the travel of <n> is forgotten ..."
                    (over the mesh too, as a remote-terminal line). DroidNet's
                    show sends it only when a person holds Clear, having seen
                    the HoloFan all the way down, where a homing just ended as
                    too short; nothing should send it by itself. No shorter
                    spelling works
    #HLR            reboot (stops the lift first; homing is lost). In the
                    first 2 minutes after an update it brings the old
                    version back (1.1.1: "After an OTA" in
                    docs/MAINTENANCE_API.md)

Holofan power (silent):

    #HLF1 / #HLF0   holofan relay on / off (with the guard on, 1.1.0, a bare
                    #HLF1 from a WCB is refused: the guard node turns the fan
                    on with #HLF1,<n>, "Permission to rise" below)

Queries (reply):

    #HLQ  -> #HL:STATUS state=<s> pos=<n> target=<n> homed=<0|1> speed=<n> limits=<u>,<l> fan=<0|1>
             states: IDLE HOMING MOVING MOVING_UP MOVING_DOWN STOPPED ERROR
             in ERROR an extra field error=<message_with_underscores> follows
    #HLP  -> #HL:POS <n>
    #HLL  -> #HL:LIMITS upper=<0|1> lower=<0|1>
    #HLE  -> #HL:ENC <raw encoder count>
    #HLI  -> #HL:INFO ver=<firmware> board=ESP32ThingPlus slot=<app0|app1> guard=<node> hw=<n> perm=<n|0>
             (1.1.0; 88 characters at most)
          -> #HL:BOOT rst=<n> up=<s> home=<why> moved=<n> (1.1.2, below)
    #HL?  -> #HL:HELP <one-line command list> (1.1.0: ends with A<n>,<s>,<var> AG<node> F1,<n> before Z)
    #HLQD<var>[,<c>] -> <c>V,<var>,<0|1> to the asking WCB only (below)

#### #HL:BOOT: why it restarted, and why it is not homed (1.1.2)

Tried on one lift on 2026-12-30: rst=3, home=ok and home=moved; nothing else of
it. A second line behind each #HL:INFO, and behind the
#HL:STATUS of a lift that is at rest and not homed. The two older lines keep
their form: DroidNet's show takes one with another field for no answer.

    rst    why the ESP32 last restarted, ESP-IDF's number, as the HoloFan's:
           1 power on or the reset button, 3 #HLR or an update, 4 the firmware
           crashed, 5 6 7 it froze (watchdogs), 9 the supply voltage dipped
    up     seconds since then
    home   ok       homed
           boot     not homed since the restart
           moved    it moved with the motor off (below)
           upper    the upper switch read pressed where the count doesn't have it
           lower    the same of the lower switch, or it did not trigger
           homing   a homing is under way, or one did not finish
    moved  how far the count moved with the motor off, up positive; 0 again once
           homed. The lift moved further than that

The first WCB that sends the lift a line after a restart also gets "[lift]
restarted <s> s ago (rst=<n>): <why>" as a remote-terminal line, so DroidNet's
log has it.

### #HLQD: "is the lift down?" in a WCB variable

New in 1.0.3. Tried on one lift in a droid on 2026-12-08: 1 with the lift
down, into a WCB's variable and in the `@` form, and 0 with it raised in the
`@` form (docs/TESTING_PLAN.md, section 6).

A WCB stored command decides with IF, and IF tests only that WCB's own
variables, so a broadcast #HL:STATUS line cannot gate it. #HLQD writes the
answer straight into a variable on the WCB that asked:

    #HLQD<var>        <var>: a WCB variable name, 1-15 of A-Z a-z 0-9 _,
                      case-sensitive (the WCB's rule)
    #HLQD<var>,<c>    <c>: the asking WCB's command character, when it is
                      not ; (?CMDCHAR on the WCB): one printable character,
                      not a letter or digit, and not ^ , { or space

    answer            <c>V,<var>,<d>, for example ;V,liftdown,1
    d = 1             the lower limit switch reads pressed, the upper one
                      does not, and the motor is not being driven (state is
                      not HOMING, MOVING, MOVING_UP or MOVING_DOWN); since
                      1.1.1 only where the lift can believe the switch (below)
    d = 0             anything else (1.1.0: a lift still lowering but
                      already on its lower switch, with the upper one
                      not pressed, answers 1)

    controller -> WCB1:   ;wHoloLifter,#HLQDliftdown\r
    HoloLifter -> WCB1:   ;V,liftdown,1       (unicast, ACK and retry)
    WCB1:                 runs it as a command: its variable liftdown = 1

The answer goes only to the WCB that sent the query, as an ensured unicast
(ACK, up to three retries), and that WCB runs it through its normal
command parser. Nothing is written to any broadcast-out port. #HLZP0 does
not silence it: it is a requested variable write to one board, not
broadcast chatter. On the USB console, `hl #HLQDliftdown` prints the
answer line instead.

Not homed, ERROR and STOPPED do not matter on their own: the switch
decides. Where each command leaves the lift:

    #HLD        on the lower switch, homed or not (since 1.0.3): once it
                has stopped, #HLQD answers 1 (0 where it has reason to doubt
                the switch, below)
    #HLH        at the lower soft limit, #HLM counts above the point where
                homing found the switch, which is open there: 0. Send #HLD
                after #HLH to settle the lift onto the switch
    #HLU, #HLG  above the lower soft limit: 0
    #HLS        wherever it stopped: 1 only if that is on the switch

A lift that stops short of its lower switch (a stop while lowering, a
stall) answers 0. That fails safe: a panel that closes only on 1 stays
open.

The limit switches are normally closed, so a broken or unplugged
lower-switch wire reads as pressed, wherever the lift is. Since 1.1.1 #HLQD
(and a close-ask, below) answers 1 only where the lift has reason to believe
the switch, homed or not. It answers 0

- where the lift stands more than 200 counts above the lowest place it has
  been, by what it has counted since it was switched on;
- where it has not come down from the top that its last homing found by the
  travel that is known, less 200 counts, however high the lift was when it was
  switched on. (With none known yet: by 300.)

and, since 1.1.2, where the switch closed with the lift at rest, or a down has
met it pressed and has not yet found out what that means, or found it stuck;
where both switches have read pressed at once, a rise was stopped since the
lower one stayed pressed, or a hand moved the lift with it pressed all the way.
It answers 0 from the first moment that the switch reads pressed, until the
lift has judged that press.

The second one can also hold for a lift that is down: homing took an upper
wire that opened for a moment for the top, and ended in "Homing travel <n> too
short". The lift can't tell which of the two ends was wrong, so it answers 0
until it has homed. #HLD leaves it on its switch without an ERROR then, so
that #HLU, with everything above the lift open, homes it again; after the
next #HLD it answers 1.

#HLQ and #HLL still show what the switch reads. Before 1.1.1 #HLQD answered 1
in all of these. Two cases are left in which a panel gated on the answer
could close onto the holofan:

- A lift that was switched on or restarted while it stood raised, and has not
  been up to its upper switch in a homing since, does not know how high it is.
  With the wire off it answers 1.
  Only until the first #HLD since 1.1.2: that finds the switch stuck, brings
  the lift down and leaves the answer at 0. And since 1.1.2 only when it was
  switched on: after a restart (a crash, the watchdog, #HLR, an update, a dip of
  the supply) the lift still knows that it was not down, and answers 0 until a
  #HLD has felt the bottom. NOT TRIED ON A LIFT; a dip may be deep enough to
  take that memory with it, and then it is a power-up.
- A homed lift whose count is too low by just as much as something holds the
  switch above the bottom lands there. #HLX, #HLD makes sure since 1.1.2: the
  lift feels for the bottom then (it may take two of them). Homing no longer
  sets such a zero: until 1.1.2 a wire that came off, or a cable that held the
  switch, in the last 280 counts or so of its way down was taken for the
  bottom. What is left of that: something that holds the switch from there all
  the way down, no more than 150 counts above the end stop.
- A lift that jams where something holds its switch as well (a cable can do
  both) stops as it would on the bottom. Homed, it answers 0 more than 200
  counts up, and homing refuses that place, every time, where it is a tenth of
  the travel or more above the bottom (about 295 counts on a lift of 2,950).
  Closer than that, homing takes it for the bottom, and the lift answers 1
  there. Switched on raised and not homed since, it answers 1 wherever it is.

So before relying on #HLQD, raise the lift and check that #HLL shows lower=0
(docs/TESTING_PLAN.md, B2 and B8). Both switches reading pressed is the
reading the firmware treats as a wiring fault ("Both limit switches
triggered"); #HLQD answers 0 then.

#### When the lower switch and the count disagree (1.1.2)

NOT TRIED ON A LIFT. On 2026-12-29 a lift stood on its switch with a count 146
too high (it may have been moved by hand, below); and a switch whose plug or wire is off,
or that a cable holds, reads pressed at any height. Until 1.1.2 a #HLD ended at
every press, so the second left the lift half way up, where no command lowered
it. Now a #HLD, a #HLG down and homing's way down go on slowly (at 38, the
slowest that the lift has been seen to move at; at 60, homing's own speed down,
once it has stood still at that), and the first of these ends it:

    the switch opens     it was held, or a contact was loose. The move goes on
                         as always, no faster than homing's way down
    the lift stops       within 150 counts of the press
    moving               (LOWER_SWITCH_FEEL_COUNTS), 250 ms at 38 and then
                         250 ms at 60 without movement: it is on the bottom,
                         the motor is off. Up to 200 counts
                         off, the count is corrected ("Lower switch: position
                         <n> corrected to <m>") and #HLQD answers 1. Further
                         off, a lift jammed under a held switch would look the
                         same: it is no longer homed, #HLQD answers 0 and the
                         console says so; #HLH (or any raise) settles it
                         A lift that is not homed, or that meets the switch
                         where its count has it, gets 300
                         (LOWER_SWITCH_DEEP_COUNTS): nothing speaks against the
                         press there, and another lift may have more way
    it gets further      the switch is stuck ("Lower switch stays pressed ...").
    down than that       Homed, the lift goes on to home by its count, without
                         a push onto its end stop, and ends in ERROR
                         (error=Lower_switch_stuck_pressed_-_check_its_plug).
                         Not homed, or with a wrong count, it goes on to where
                         it can't move (error=Motor_stalled_and_lower_switch_
                         stuck_pressed_-_check_its_plug). #HLQD answers 0

That is a push of half a second onto the end stop, at most as hard as homing
drives the lift down. Who gets one:

    #HLD, not homed      each time it meets the switch
    #HLD, homed          only where the switch and the count disagree. A lift
                         that lands where its count has the switch (40 above
                         home or less) stops on the switch as before
    #HLX, then #HLD      also there: somebody asks again
    #HLH                 the first homing of a lift, and one that measures more
                         than 40 off the proven travel. That is kept over a
                         power cut, so an ordinary homing never pushes. A
                         shorter one is never kept, however often it is
                         measured; a longer one is

It never goes on for long either. A drive that slips on its end stop turns on,
and the encoder counts on, so the lift would never seem to stand still. Such a
way down ends in ERROR

    error=No_end_stop_below_the_pressed_lower_switch_-_check_plug,_drive

- not homed, after the known travel and 300 counts more. Once: the travel is not
  relied on again until a homing has felt the bottom;
- not homed, with no travel known yet, 300 counts below the lowest place that it
  has been: about a second. A lift that was switched on high up with its lower
  switch stuck, before it has ever homed, comes down in steps of 300, each with
  its #HLX and #HLD, 10 s apart;
- homed, 300 counts below where its count has the switch.

If the lift stands on its bottom then, its drive slips there, or its end stop is
further under the switch than that. It is not called down.

Homing never ends in that ERROR on a lift with no proven travel. Where the end
stop doesn't come within 150 counts of the switch it goes by the switch alone,
as before 1.1.2, and the console says so. The lift rises as always then; but
each #HLD goes on to the end stop, and only that makes it answer 1. A travel is
kept only with the end stop within the 150.

And never again and again: a #HLD repeated on a bottom that was found so ends
at once, for 10 s even after a #HLX, and #HLQD keeps its answer. Whatever is
sent, and whatever the switch does, after 0.8 s of pushing without movement no
#HLD starts another push until the lift has moved or 10 s have passed: two whole
pushes, or about 1.3 s of ones that #HLS cut short. The console says "Down: it has just been pushed for <n> ms ..."; a lift
that was in ERROR goes back into it.

Homing is done only once the lower switch has opened again on the way up. If it
doesn't, homing ends in ERROR (error=Lower_switch_still_pressed_-_check_its_plug_then_lower)
and the lift is not homed.

#### Both switches read pressed

Their common ground is off, say, or the lift stands at the top and the lower
switch's wire is off. Every move ended in "Both limit switches triggered", and
nothing lowered the lift. Since 1.1.2 #HLD still does, after #HLX: slowly, as
under a lower switch that is stuck, by the count if the lift is homed and else
to where it can't go on. It ends in ERROR, and #HLQD answers 0. #HLU, #HLH, #HLG
and a relative "down <n>" are still refused.

The switch mended with the lift at the bottom: #HLX, then #HLU (it homes first,
a full rise), and the next #HLD ends in a 1.

#### A lift moved by hand (1.1.2)

Tried once on a lift, on 2026-12-30: lifted by hand from its lower switch to a
count of 640, it was no longer homed, and the next #HLD landed on its switch. The
rest of this section is NOT TRIED ON A LIFT. The drive slips when a hand moves the
platform. On 2026-12-29 a lift was lifted by hand from its lower switch, with the motor off,
to about 1,571, and counted 736 of them. It stayed homed, so its next #HLU met
the upper switch at 2,141 instead of 2,980, kept that count, and the next #HLD
would have missed the lower switch.

Now the lift is no longer homed once its count has moved more than 30
(REST_MOVED_COUNTS) from where it stood a second after its last move. The
console says "The lift moved with the motor off (it stood at <n>) ...",
#HL:STATUS shows homed=0 and #HL:BOOT home=moved. The next #HLU, #HLG or #HLH
homes first, so it needs the guard's permission, a #HLG downwards too. The
next #HLD goes down at homing's speed and zeroes on its switch.

    how it was moved          noticed?
    ------------------------  ------------------------------------------------
    up or down, fast or slow  yes, once the count has moved by more than 30
    onto the lower switch     yes; #HLQD answers 0 until a #HLD has felt the
                              bottom, then 1
    onto the upper switch     yes, even with nothing counted
    30 or less was counted    not by itself. The next switch that is met shows
                              it: the upper one ends the wrong count, a #HLD
                              that misses its switch ends in ERROR, and #HLX,
                              #HLD lands
    within a second of a      only what is counted after that second: until
    stop                      then the lift may be running on by itself
    a push down on a lift     no, and it need not be: it is still down
    that is down

A malformed #HLQD (no name, a name over 15 characters or with any other
character, a bad `<c>`) is not a command: like any malformed action it gets
no answer on the mesh, and `hl` on the USB console prints
#HL:ERROR badcmd (...). The answer never starts with { and never contains
^ (both are special to WCBs).

From a WCB stored command (from the WCB's own ?HELP,VAR text): a WCB
evaluates IF when its sequence starts, so an IF does not see a variable set
later in the same sequence. Ask in one stored command and test in another
that runs after the answer has arrived. Set the variable to 0 before asking,
so that a missing answer (lift switched off, off the mesh or in maintenance
mode) leaves 0, not an old 1:

    first:                 ;V,liftdown,0 then ;wHoloLifter,#HLQDliftdown
    later, separately:     IF,liftdown=1^<the command that closes the panel>

Not implemented: #HLC (calibrate). Fan playback commands (#HLFG, #HLFP, ...)
go to the HoloFan node; the HoloLifter ignores them.

### The counting drift (1.1.0)

New in 1.1.0. On 2026-12-08 the droid steps P11, P12 and P17 passed on one
lift; the bench steps have not been run (docs/TESTING_PLAN.md, section 8).

On a lift running 1.0.3 at speed 255, up moves counted 25-50 fewer encoder
counts than down moves over the same distance, so the position read at the
lower switch fell by about that much on every trip. Raises met the upper
switch below where homing had found it, and the 40-count check stopped most
fast descents in ERROR with the switch pressed 45-50 counts below home; one
stopped just short of its switch, and from there every #HLD stopped in the
same ERROR without moving until a reboot. The cause of the drift is not
known yet. 1.1.0 does not remove it: it sets the position again wherever a
homed move runs onto a switch, and lets the lower switch's check allow for
the drift built up since the last time, so that a #HLD still lands on its
switch:

    landing      a homed #HLD (or a homed goto down) that runs onto the
                 lower switch sets the position to home (0) there, as
                 homing does, and prints "Lower switch: position <n>
                 re-zeroed" (n: the position just before, so the drift
                 since the last reference). A move that starts on the
                 switch changes nothing
    top          a homed #HLU or upward #HLG that runs onto the upper switch
                 sets the position to home + the homed travel (where homing
                 found that switch) and prints "Upper switch: position <n>
                 re-anchored to <top>". A goto stops at its target, short of
                 the switch, until the drift is larger than the soft limit's
                 margin (#HLM, 40 by default): only then does a goto meant
                 for just below the top run onto the switch. Homing sets the
                 position itself
    the check    a homed #HLD stops in ERROR when the lower switch has not
                 triggered the drift allowance below home and the switch's
                 pin still reads open. The allowance is a twentieth of the
                 homed travel (about 150 counts on a lift of about 3,000), or
                 40 counts plus a twentieth of the counted rise since the
                 position was last set (homing, a re-zero or a re-anchor)
                 when that is more. Gotos between the switches (a slider)
                 meet neither switch, so the drift can build up over many of
                 them; the allowance grows with it. That assumes the drift
                 grows with the distance risen and stays under a twentieth
                 of it (on the lift: 25-71 counts per rise of about 2,950,
                 under a fortieth), which no lift has tested yet
    dead switch  a switch whose signal is shorted to GND never reads pressed
                 and is caught by the check, or, when the end stop comes
                 first, by the stall that follows: a homed #HLD that stalls
                 below home with the switch's pin open stops in ERROR "Lower
                 switch did not trigger (stalled) - check lower switch"
    #HLX         after either "Lower switch did not trigger", the lift is no
                 longer homed (#HLX, above)

A switch pressed far from where it should be is no reference: more than 40
counts above home at the lower switch, or more than the allowance below
where homing found it at the upper one, is what a broken switch wire looks
like (it reads pressed anywhere). The 40 at the lower switch is fixed: the
drift carries that switch below home, never above it, so it does not grow
with the rise as the allowance does, and a press at half height after a long
run of gotos is never taken for home. At the lower switch the lift then feels
for the bottom (1.1.2, "When the lower switch and the count disagree", above).
At the upper one either the wire is off or the count is wrong, and the lift
can't tell which. Up to 1.1.1 it kept the count ("position kept - check upper
switch"), and the next #HLD missed its switch by as much. Since 1.1.2 it is no
longer homed ("Upper switch pressed at <n>, over <allowance> below <top>: one
of the two is wrong ..."), at the end of a rise and at rest: the next #HLD goes
down slowly and zeroes, the next raise homes, and with the wire off that ends
in "Homing back-off too long - check upper switch wiring". All these lines are console lines: on the mesh they reach only
the WCB that last sent the lift a command, as remote-terminal lines (USB
console, below).

### Permission to rise (the guard, 1.1.0)

New in 1.1.0. On 2026-12-08 the mesh steps passed on one lift; the USB
steps have not been run (docs/TESTING_PLAN.md, section 7).
The 1.0.3 note stands as it was: the `;V` form of #HLQD has answered a WCB
on one lift; the `@` form has not been tried.

The guard is off by default, and with it off the lift behaves as 1.0.3 does
apart from the two fixes above (#HLQD and a repeated mesh #HLD) and the
counting-drift changes ("The counting drift" above). Turned on, the lift
refuses to rise unless one chosen WCB, the guard node, has asked for it with
a fresh, numbered, timed permission. The numbers only ever go up, so a late
or repeated grant cannot raise the lift after a stop.

    #HLAG<node>              node 0 to 20: the guard node; 0 turns the guard
                             off. No answer. Kept over a reboot.
    #HLA<n>,<s>,<var>[,<c>]  grant: permission number n (1 to 4294967295)
                             for s seconds (1 to 600)
    #HLA<n>,0,<var>[,<c>]    close-ask: is the lift down, and is no
                             permission left to use?
    #HLF1,<n>                fan on, numbered (n as above)

n is plain digits: no sign, no space, no leading zero. <var> and <c> follow
#HLQD's rules (<c> is ; when left out). A line outside these rules gets no
answer, as with every malformed action.

Each grant and close-ask answers the asking WCB, as #HLQD does: `<c>V,<var>,<d>`
as an ensured unicast, printed on the console, never silenced by #HLZP0.

    d = 1   grant: given (permission n is now live; the live number given
            again runs s seconds from then). Close-ask: the lift is
            down on its lower switch (as #HLQD answers it, above) and no
            permission is live after this
            close-ask has ended any numbered at or below its own n (in
            ERROR too: then the fan-on after it is refused, below)
    d = 0   grant: n is at or below the rise floor, or older than the live
            permission, or a stop from another WCB is waiting to be
            cleared, or the lift is in ERROR, or the lift could not save
            the number (the refusal itself ends nothing). Close-ask:
            anything else. The rise floor is the highest number the lift
            had seen at its last stop, down, cut or other end (below), or
            at boot, raised by a later close-ask to its n
    d = 2   the guard is off, or the sender is not the guard node;
            nothing changed

    controller -> WCB2:   ;w15,#HLA1,120,c1,@
    HoloLifter -> WCB2:   @V,c1,1       (unicast, ACK and retry)

What ends a permission (every one also raises the floor below which a late
grant cannot go live): #HLS, #HLD or #HLF0 from any sender; the console's
`stop`, `down`, `relay off` and `holofan off` (also through `hl`); an ERROR;
its time running out; a change of guard node; entering or leaving
maintenance mode, a rejoin of the mesh and a reboot. A close-ask ends only a
permission numbered at or below its own n. Landing on the switch does not
end one by itself.

An ERROR ends it again on every pass of the loop while the ERROR lasts, and
before every line (the fault has already cut the fan's power). So while the
lift is in ERROR no grant is given and every #HLF1,<n> is refused, even one
sent right after a close-ask the lift answered 1: a lift in ERROR resting on
its lower switch is down, so the close-ask answers 1, but the next pass
retires its number before the fan-on can use it. Clear the ERROR with #HLX
first, then close-ask again with a new number; a number retired during the
ERROR stays retired.

What the gate refuses, with the guard on, from a mesh sender (nodes 1 to 20):
#HLU, #HLH and an upward #HLG (the lift is not homed, or the target is above
the position) run only from the guard node while a permission is live; a
bare #HLF1 never runs; #HLF1,<n> runs only from the guard node, with n above
the fan's last number and at or below the highest number the lift has
seen. A refused line does nothing and is answered:

    #HL:REFUSED <line> node=<n>

as a broadcast reply (best effort; #HLZP0 silences it like any reply). The
console prints `[guard] refused <line> from node <n>`.

What the gate never touches: #HLD, #HLS, #HLF0, #HLX, a downward #HLG on a
homed lift, every query, #HLQD, the settings words, #HLZ, #HLR, and every
line typed on the lift's own USB console. The console is never checked: a
move there prints `[guard] console move, not checked` when the guard is on.

On the USB console:

    guard                 show: guard=<node> hw=<n> perm=<n|0>
    guard <1-20>          the same as #HLAG<node>, from the lift itself
    guard off             the same as #HLAG0

`hl #HLA1,10,v,@` prints `@V,v,2`: the console is never the guard node.

What the lift keeps in flash: the guard node and hw, the highest number it
has seen, which is written before a line that raises it takes effect or is
answered (`[guard] save failed` is printed when a save fails). The live
permission and the floors are not kept: after a reboot none is live, and
both floors start at hw.

### During a firmware update over the mesh

During a firmware update over the mesh relay (README "Updates over the
mesh"), the lift refuses U, D, H, G, X, ON, V, M, SAVE, LOAD, CFGRST and TRVRST,
and #HLZX. No #HL reply is sent (actions never reply), but the lift's console
prints the reason, e.g. `[ota] refused #HLU: updating (...)`, and that line
is mirrored as RTERM to the node that sent the command. Any command this
firmware does not know to be safe is refused too. S, OF, F1, F0, R and the
queries still run, and so do the guard's lines (#HLAG, #HLQD). The guard is asked first: a move it
permits and the update then refuses has used that permission, so ask again after the update. The
USB console refuses up, down, home, goto, clear/reset, enable, saveconfig,
loadconfig, resetconfig, resettravel, mesh maint, and pos, speed or margin with
a value.

## HoloFan commands (node 16)

The fan's own commands (#HLF..., except the relay #HLF1 / #HLF0 above) are documented in
DroidNet-HoloFan: https://github.com/travisccook/DroidNet-HoloFan/blob/main/docs/SERIAL_COMMANDS.md

## Node commands: #HLZ (both nodes)

    #HLZP<0|1>      query replies off / on (broadcast; default on)    saved, live
    #HLZI<1-19>     node id                                           saved, after reboot
    #HLZN<alias>    alias / WDP name: 1-24 of A-Z a-z 0-9 _ . -,
                    not starting with a digit                          saved, after reboot
    #HLZKS<p>=name  Wi-Fi profile p (1 = home, 2 = DroidNet) SSID       saved
    #HLZKP<p>=pass  profile p passphrase (empty = open network)         saved
    #HLZKS<p><hex>  the same SSID, in hex                               saved
    #HLZKP<p><hex>  the same passphrase, in hex (empty = open network)  saved
    #HLZX<p>        enter maintenance mode on profile p (see docs/MAINTENANCE_API.md)
    #HLZQ           query (reply):
                    #HL:NODE id=.. name=.. reply=on|off ch=.. q=.. v2=<0|1> up=<0|1>
                             rx=.. rej=.. crc=.. dup=.. rt=.. gu=..
                    (rx frames accepted, rej gate rejects, crc checksum
                     failures, dup duplicates dropped, rt retries, gu sends
                     given up)

Plain text (HoloLifter 1.0.1, HoloFan 0.9.14) is the rest of the line after
'=', case and spaces kept: #HLZKS1=My Home. It cannot carry a '^' (a WCB
splits lines there) or a trailing space (trimmed from every line); send
those in hex: SSID "My Home" is 4D7920486F6D65, so #HLZKS14D7920486F6D65.
Spaces passing through a WCB untouched is untested.

Security: WCB meshes are unencrypted, so these can be sniffed by anyone in
radio range. The mesh password, MAC octets, channel and peer floor can only be
changed over USB (HoloLifter) or the fan's UART header, so a mesh command can
never cut a node off the mesh.

## USB console (HoloLifter, 115200 baud)

The USB console keeps its word commands (help, status, up, down, goto, home,
stop, reset, speed, margin, relay, ...) and adds:

    up <n> / down <n>   relative move by n counts; homed only (before
                        homing: "ERROR Not homed - relative move refused,
                        home first"). Plain up/down behave like #HLU/#HLD.
                        Clamped to the soft limit ahead; a lift already
                        past it (resting on the lower switch after down)
                        stays put with "ERROR Target <pos> below lower
                        limit <n>" (1.0.3; before, it moved the other way,
                        up to that limit).
                        n must be a whole number above 0; anything else
                        ("up -100", "up abc") is refused, as is a number
                        that is not one for goto, pos, speed and margin.

    hl <#HL...>     run a mesh command locally and print any reply; the
                    rest of the line is passed on as typed (text after '='
                    keeps its case and spaces), and a command typed in
                    lower case is retried in upper case (the variable
                    name of #HLQD keeps its case, 1.0.3)

    guard [<1-20>|off]  the lift guard (1.1.0, above): show it, set its
                        node or turn it off

A console line ends with CR, LF or CRLF. Lines are handled one per loop
pass (about 10 ms), in the order received. `stop` leaves an ERROR in place,
as #HLS does; `home` and `reset` / `clear` answer "ERROR <reason>" when they
are refused. (1.0.2: this paragraph, the strict numbers and the `hl`
pass-through above. Before, a CRLF line lost its arguments.)

    mesh            show mesh config and counters (passwords hidden)
    mesh pw <pw>                 mesh password (mesh is OFF until set)
    mesh oct <hh> <hh>           mesh MAC octets 2 and 3 (from ?MAC on a WCB)
    mesh ch <1-11>               mesh channel
    mesh q <0-20>                peer floor (?WCBQ on the WCBs)
    mesh crc on|off              must match ?ETM,CHKSM
    mesh id <1-19>, mesh name <alias>, mesh reply on|off
    mesh ssid <1|2> <name>       rest of the line, spaces allowed
    mesh pass <1|2> [passphrase] rest of the line; empty = open network
    mesh maint <1|2>             enter maintenance mode
    mesh off                     clear the mesh password (mesh OFF after restart)
    mesh clear <1|2>             forget a Wi-Fi profile (ssid and passphrase)
    mesh restart                 reboot to apply mesh settings

Everything printed on the USB console is also mirrored to the mesh as WCB
remote-terminal lines ([TERM:15] in the WCB Wizard terminal) to the node that
last sent this node a command it understands (rate-limited to 20 lines/s).

## Design rationale

Why #HL: no overlap with the ~316 commands of the droid ecosystem (MarcDuino,
WCB, JawaLite, FlthyHPs, HCR Vocalizer, motor controllers). Prefixes deliberately avoided: @ (MarcDuino),
? (WCB config), ; (WCB routing), <> (Vocalizer), DT and S (FlthyHPs), #LE
(JawaLite), and bare single letters.
