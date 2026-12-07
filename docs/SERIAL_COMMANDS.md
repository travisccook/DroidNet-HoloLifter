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
                    a repeated #HLU during it does not start homing over)
    #HLD            move down onto the lower limit switch, or until a stop.
                    Homed: slows down to the homing-down speed before the
                    lower soft limit and runs on at it until the lower
                    switch stops it (1.0.3; before, it stopped at the soft
                    limit, short of the switch). If not homed yet, no
                    homing: it runs at the homing-down speed until the lower
                    switch stops it, zeroes the position there and stays
                    un-homed. A homed #HLD whose lower switch has still not
                    triggered 40 counts below where homing found it stops in
                    ERROR (error=Lower_switch_did_not_trigger_-_check_lower_switch)
    #HLS            STOP now; also cuts holofan power (fail-safe). Handled
                    ahead of any queued command; moves (U, D, H, G) still
                    queued when it is handled are discarded. A WCB's retry
                    of a #HLS already acted on is ignored. An ERROR stays
                    an ERROR after #HLS (only #HLX clears it).
    #HLH            run homing
    #HLG<pos>       go to absolute position (encoder counts, may be negative);
                    if not homed yet, runs homing first and then goes to
                    <pos>, checked against the soft limits homing just set
                    (out of range: refused with an ERROR line, the lift stays
                    put); #HLS during that homing cancels both
    #HLX            clear an ERROR (e.g. after a stall); keeps homing.
                    Every move ends in ERROR if the motor stalls (no encoder
                    movement for 0.5 s) or runs longer than 30 s. "Motor
                    driver not found" cannot be cleared: fix the wiring and
                    restart.

New in 1.0.2, and not yet tried on a lift (docs/TESTING_PLAN.md, section 5):
a repeated #HLU during homing, the ignored #HLS retry, #HLS leaving an ERROR
in place, the 30 s limit on every move (counted from the move command;
homing has its own 15 s), the stall check on #HLU while the lower switch is
still pressed, and the boot without a motor driver: the console and the mesh
still start, #HLQ shows state=ERROR with
error=Motor_driver_not_found_-_check_I2C_wiring,_then_restart, and every
move is refused (before 1.0.2 the firmware halted at boot).

New in 1.0.3, and not yet tried on a lift (docs/TESTING_PLAN.md, section 6):
a homed #HLD ends on the lower switch instead of at the lower soft limit, so
#HLQD (below) can report the lift down after a retract; the 40-count check
below where homing found the switch; and the USB console's `down <n>` on a
lift already below the lower soft limit (resting on the switch) is refused
instead of moving the lift up to that limit (likewise `up <n>` above the
upper soft limit).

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
    #HLON / #HLOF   motor driver enable / disable
    #HLSAVE         save config to flash
    #HLLOAD         reload config from flash
    #HLCFGRST       reset config to defaults
    #HLR            reboot (stops the lift first; homing is lost)

Holofan power (silent):

    #HLF1 / #HLF0   holofan relay on / off

Queries (reply):

    #HLQ  -> #HL:STATUS state=<s> pos=<n> target=<n> homed=<0|1> speed=<n> limits=<u>,<l> fan=<0|1>
             states: IDLE HOMING MOVING MOVING_UP MOVING_DOWN STOPPED ERROR
             in ERROR an extra field error=<message_with_underscores> follows
    #HLP  -> #HL:POS <n>
    #HLL  -> #HL:LIMITS upper=<0|1> lower=<0|1>
    #HLE  -> #HL:ENC <raw encoder count>
    #HLI  -> #HL:INFO ver=<firmware> board=ESP32ThingPlus slot=<app0|app1>
    #HL?  -> #HL:HELP <one-line command list>
    #HLQD<var>[,<c>] -> <c>V,<var>,<0|1> to the asking WCB only (below)

### #HLQD: "is the lift down?" in a WCB variable

New in 1.0.3. Tested only in the native tests: not yet run on a lift or
with a WCB (docs/TESTING_PLAN.md, section 6).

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
                      not HOMING, MOVING, MOVING_UP or MOVING_DOWN)
    d = 0             anything else, including while the lift is lowering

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
                has stopped, #HLQD answers 1
    #HLH        at the lower soft limit, #HLM counts above the point where
                homing found the switch, which is open there: 0. Send #HLD
                after #HLH to settle the lift onto the switch
    #HLU, #HLG  above the lower soft limit: 0
    #HLS        wherever it stopped: 1 only if that is on the switch

A lift that stops short of its lower switch (a stop while lowering, a
stall) answers 0. That fails safe: a panel that closes only on 1 stays
open.

The limit switches are normally closed, so a broken or unplugged
lower-switch wire reads as pressed: #HLQD then answers 1 wherever the lift
is, even raised, and a panel gated on the answer would close onto the
holofan (no worse than closing on a timer, but not safe either). Before
relying on #HLQD, raise the lift and check that #HLL shows lower=0
(docs/TESTING_PLAN.md, B2 and B8). Both switches reading pressed is the
reading the firmware treats as a wiring fault ("Both limit switches
triggered"); #HLQD answers 0 then.

A malformed #HLQD (no name, a name over 15 characters or with any other
character, a bad `<c>`) is not a command: like any malformed action it gets
no answer on the mesh, and `hl` on the USB console prints
#HL:ERROR badcmd (...). The answer never starts with { and never contains
^ (both are special to WCBs).

From a WCB stored command (from the WCB's own ?HELP,VAR text; not yet
tried with the lift): a WCB evaluates IF when its sequence starts, so an
IF does not see a variable set later in the same sequence. Ask in one
stored command and test in another that runs after the answer has
arrived. Set the variable to 0 before asking, so that a missing answer
(lift switched off, off the mesh or in maintenance mode) leaves 0, not an
old 1:

    first:                 ;V,liftdown,0 then ;wHoloLifter,#HLQDliftdown
    later, separately:     IF,liftdown=1^<the command that closes the panel>

Not implemented: #HLC (calibrate). Fan playback commands (#HLFG, #HLFP, ...)
go to the HoloFan node; the HoloLifter ignores them.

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

A console line ends with CR, LF or CRLF. Lines are handled one per loop
pass (about 10 ms), in the order received. `stop` leaves an ERROR in place,
as #HLS does; `home` and `reset` / `clear` answer "ERROR <reason>" when they
are refused. (1.0.2, not yet tried on a lift: this paragraph, the strict
numbers and the `hl` pass-through above. Before 1.0.2 a CRLF line lost its
arguments.)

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
