// The HoloLifter as a WCB mesh node: radio
// bring-up from the stored NodeConfig, #HL / #HLZ dispatch through the lift
// guard, query replies, the #HLS fast path, maintenance mode and the OTA
// validity check.
// Everything here runs on the Arduino loop task, except the ESP-NOW receive
// callback (MeshRadio) and the maintenance HTTP task (MaintServer).
#ifndef HOLO_MESH_H
#define HOLO_MESH_H
#include <Arduino.h>

// Console = USB Serial, mirrored to the mesh as RTERM lines.
extern Print& Console;

void holoMeshSetup();
// Call once per loop, before motion.update().
void holoMeshLoop();
// True once if a mesh #HLS arrived since the last call (set on the radio task);
// then the permission has ended once for each STOP's sender.
bool holoMeshTakeStop();
// True while a firmware update over the mesh relay holds the lift
// (lib/WcbArduino/RelayOtaTask).
bool relayOtaActive();
// Why the ESP32 last restarted, in words: esp_reset_reason(), the rst= that the HoloFan reports too.
const char* holoResetWords();
// USB "mesh ..." console command; `rawLine` keeps its original case.
void holoMeshUsb(const char* rawLine);
// USB "hl <#HL...>" bench command: dispatch as if from the mesh, print the
// reply. `line` is the text after "hl " in its original case.
void holoMeshBench(const char* line);
// A full end of the lift guard's permission (lib/LiftGuard): both floors to
// hw. `sender` is the mesh node whose stop it is; one other than the guard
// node, with the guard on, also sets the foreign stop. 0 = the lift itself
// (console, maintenance, rejoin).
void holoGuardEnd(uint8_t sender = 0);
// Console "guard [<node>|off]": nullptr prints the state; off or 0-20 dispatches
// #HLAG<n> as the lift itself, then prints it; anything else is a usage error.
void holoGuardConsole(const char* arg);
// A console move while the guard is on is not checked: say so (the one text).
void holoGuardConsoleMove();

#endif
