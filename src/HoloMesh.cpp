#include "HoloMesh.h"
#include <ESP32Encoder.h>
#include <WiFi.h>
#include <atomic>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include "ConfigStore.h"
#include "GuardPrefs.h"
#include "LiftCommands.h"
#include "LiftGuard.h"
#include "MaintFsm.h"
#include "MaintServer.h"
#include "MeshRadio.h"
#include "MotionController.h"
#include "MotionProfile.h"
#include "MotorControl.h"
#include "NodeConfig.h"
#include "OtaLiftPolicy.h"
#include "RelayOtaCore.h"
#include "RelayOtaTask.h"
#include "TermTee.h"
#include "UpdateTrial.h"
#include "ValidityGate.h"
#include "WcbNode.h"
#include "config.h"

// Owned by main.cpp.
extern MotionController motion;
extern MotorControl motor;
extern ESP32Encoder encoder;
void setHolofanPower(bool on);

static constexpr uint8_t DEFAULT_ID = 15;
static constexpr const char* DEFAULT_ALIAS = "HoloLifter";
static constexpr uint8_t LOCAL_SENDER = 0;      // "hl" bench commands: print, never send

static TermTee            s_console(Serial);
Print&                    Console = s_console;
static nodecfg::NodeConfig s_cfg;
// The mesh identity this boot runs on (id, octets, channel, password).
// #HLZ / "mesh" changes to s_cfg apply after a reboot, so a radio restart
// (return from maintenance) must use these, as s_node still does.
static nodecfg::NodeConfig s_radioCfg;
static wcb::WcbConfig     s_wcb;                // the same, as s_node.begin() takes it
static bool               s_meshWanted = false; // this boot belongs on the mesh (it has a password)
static bool               s_nodeBegun = false;
static uint32_t           s_radioRetryMs = 0;
static constexpr uint32_t RADIO_RETRY_MS = 5000;
static wcb::WcbNode       s_node;
static MeshRadio          s_radio;
static bool               s_radioUp = false;
static maint::MaintFsm    s_maint;
static maint::ValidityGate s_gate;
static relayota::UpdateTrial s_trial;
static bool               s_canUpdate = false;  // the next update can reach this version
static std::atomic<bool>  s_stop{false};
// The senders of the early #HLS lines behind s_stop, one bit each (bit 31 for
// any id above 30). Written on the radio task before s_stop.
static std::atomic<uint32_t> s_stopFrom{0};
static char               s_slot[17] = "?";
static GuardPrefs         s_guardStore;
static lift::LiftGuard    s_guard(s_guardStore);

// ---- helpers ----------------------------------------------------------------

// What the bootloader's own entry says about the running image
static bool imageIs(esp_ota_img_states_t state) {
  const esp_partition_t* run = esp_ota_get_running_partition();
  esp_ota_img_states_t st = ESP_OTA_IMG_UNDEFINED;
  return run && esp_ota_get_state_partition(run, &st) == ESP_OK && st == state;
}

static lift::State liftState(MotionState m) {
  switch (m) {
    case IDLE:             return lift::State::IDLE;
    case HOMING:           return lift::State::HOMING;
    case MOVING_TO_TARGET: return lift::State::MOVING;
    case MANUAL_UP:        return lift::State::MOVING_UP;
    case MANUAL_DOWN:      return lift::State::MOVING_DOWN;
    case STOPPED:          return lift::State::STOPPED;
    case ERROR:            return lift::State::ERROR;
  }
  return lift::State::ERROR;
}

static lift::Status snapshot() {
  lift::Status s;
  s.state = liftState(motion.getState());
  s.pos = motion.getPosition();
  s.target = motion.getTarget();
  s.homed = motion.isHomed();
  s.speed = motion.getSpeed();
  s.upper = motion.getUpperLimit();
  s.lower = motion.getLowerLimit();
  s.fan = digitalRead(RELAY_PIN) == HOLOFAN_ON;
  s.enc = encoder.getCount();
  s.error = motion.getErrorMessage();
  s.fw = HOLOLIFTER_VERSION;
  s.slot = s_slot;
  s.guard = s_guard.guardNode();
  s.hw = s_guard.hw();
  s.perm = s_guard.permN(millis());
  return s;
}

// What #HLQD and the guard's close-ask answer from. A panel closes over the fan on a 1, so a
// lower switch that reads pressed counts as open here while the lift has no reason to believe it
// (its plug or a wire is off, wherever the lift is). #HLQ and #HLL keep showing what it reads.
static lift::Status believed() {
  lift::Status s = snapshot();
  if (motion.lowerSwitchDoubtful()) s.lower = false;
  return s;
}

static nodecfg::NodeRuntime runtime() {
  nodecfg::NodeRuntime rt;
  wcb::WcbCounters c = s_node.counters();
  rt.fw = HOLOLIFTER_VERSION;
  rt.slot = s_slot;
  rt.v2 = s_radio.v2();
  rt.meshUp = s_node.started();
  rt.rx = c.rxOk;
  rt.rej = c.rejMac + c.rejSize + c.rejPassword + c.rejSpoof + c.rejTarget;
  rt.crc = c.crcFail;
  rt.dup = c.dupDrop;
  rt.retry = c.retries;
  rt.gaveUp = c.gaveUp;
  return rt;
}

// Query replies are broadcast on the mesh (docs/SERIAL_COMMANDS.md): every WCB writes the
// line to its broadcast-out serial ports (?BCAST,OUT, incl. USB for
// DroidNet). "hl" bench commands print locally instead.
static void reply(uint8_t sender, const char* text) {
  if (sender == LOCAL_SENDER) { Console.println(text); return; }
  if (!s_cfg.replies || !s_node.started()) return;
  s_node.broadcast(text);
}

const char* holoResetWords() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:  return "power on, or the reset button";
    case ESP_RST_SW:       return "a restart command or an update";
    case ESP_RST_PANIC:    return "the firmware crashed";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:      return "the firmware froze";
    case ESP_RST_BROWNOUT: return "the supply voltage dipped";
    default:               return "unknown";
  }
}

// A line of its own behind #HL:INFO, and behind #HL:STATUS for a lift at rest that is not homed
// (1.1.2). Never add to those two lines: DroidNet's show reads each to its end and takes one with
// anything more on it for no answer at all.
static void replyBoot(uint8_t sender) {
  char out[96];
  int n = snprintf(out, sizeof(out), "#HL:BOOT rst=%d up=%lu home=%s moved=%ld", (int)esp_reset_reason(),
                   (unsigned long)(millis() / 1000), motion.homingLost(), (long)motion.movedAtRest());
  if (n > 0 && (size_t)n < sizeof(out)) reply(sender, out);
}

// #HLQD<var>[,<c>]: the answer "<c>V,<var>,<0|1>" goes only to the WCB that
// asked, as an ensured (ETM-tracked) unicast. That WCB runs it as a command
// and sets its variable, which its stored commands test with IF. It is a
// requested variable write to one board, not broadcast chatter, so #HLZP0
// does not silence it. "hl" bench commands print it instead.
static void answerDownQuery(const lift::DownQuery& q, uint8_t sender) {
  char out[32];
  if (lift::formatDownAnswer(q, lift::isLiftDown(believed()), out, sizeof(out)) < 0) return;
  if (sender == LOCAL_SENDER) { Console.println(out); return; }
  if (!s_node.send(sender, out)) Console.printf("[mesh] #HLQD answer to node %u not sent\n", sender);
}

static bool radioStart() {
  if (!s_radioCfg.password[0]) return false;
  s_radioUp = s_radio.start(s_radioCfg, s_node);
  s_radioRetryMs = millis();
  return s_radioUp;
}

// The radio, and this node on it: at power-up, back from maintenance, and again every
// RADIO_RETRY_MS while the radio does not start (holoMeshLoop). True once on the mesh.
static bool meshStart() {
  if (!s_meshWanted || !radioStart()) return false;
  if (s_nodeBegun) {
    s_node.rejoin();
    holoGuardEnd();   // back on the mesh: nothing granted before counts
    return true;
  }
  if (!s_node.begin(s_wcb, s_radio)) return false;
  s_nodeBegun = true;
  s_console.setTarget(&s_node, 0);
  Console.printf("[mesh] node %u \"%s\" on channel %u, replies %s\n", s_radioCfg.id, s_radioCfg.alias,
                 s_radioCfg.channel, s_cfg.replies ? "broadcast" : "off");
  return true;
}

// ---- maintenance ------------------------------------------------------------

static void enterMaint(uint8_t profile, uint8_t sender) {
  if (relayotatask::active()) {                     // leaving the mesh would strand the transfer
    Console.println(F("[maint] refused: firmware update over the mesh in progress"));
    return;
  }
  bool set = profile >= 1 && profile <= 2 && s_cfg.profile[profile - 1].ssid[0];
  maint::Refusal r = s_maint.request(profile, set, !motion.isMoving(), millis());
  if (r != maint::Refusal::NONE) {
    Console.printf("[maint] refused: %s\n", r == maint::Refusal::NOT_SAFE ? "lift is moving"
                                           : r == maint::Refusal::BUSY ? "already in maintenance" : "profile not set");
    (void)sender;
  }
}

static void maintLoop() {
  switch (s_maint.poll(millis(), maintserver::hasIp())) {
    case maint::Action::LEAVE_MESH_AND_JOIN: {
      motor.maintDisable();                         // no motion while off the mesh
      holoGuardEnd();                               // leaving the mesh ends the permission
      Console.printf("[maint] leaving mesh, joining profile %u (%s)\n", s_maint.profile(),
                     s_cfg.profile[s_maint.profile() - 1].ssid);
      s_node.suspend();
      if (s_radioUp) { s_radio.stop(); s_radioUp = false; }
      maintserver::join(s_cfg.profile[s_maint.profile() - 1]);
      break;
    }
    case maint::Action::START_SERVER:
      if (!maintserver::startServer(s_cfg.alias, HOLOLIFTER_VERSION)) {
        Console.println(F("[maint] HTTP server failed to start; returning to mesh"));
        s_maint.done();                               // next poll returns to the mesh
        break;
      }
      Console.printf("[maint] serving http://%s/ (mDNS %s.local)\n", WiFi.localIP().toString().c_str(), s_cfg.alias);
      break;
    case maint::Action::RETURN_TO_MESH:
      Console.println(F("[maint] returning to mesh"));
      maintserver::stop();
      meshStart();
      holoGuardEnd();                         // and so does coming back, with or without the radio
      if (motion.isMoving()) motion.stop();   // a move commanded while away must not resume on its own
      motor.maintRestore();                   // stays off if #HLOF / "disable" turned it off
      break;
    case maint::Action::NONE:
      break;
  }
  if (maintserver::takeDone()) s_maint.done();
  if (maintserver::takeReboot()) {
    Console.println(F("[maint] OTA image staged; rebooting"));
    delay(300);                                       // let the HTTP 200 leave
    ESP.restart();
  }
}

// ---- dispatch -----------------------------------------------------------------

static void runLift(const lift::LiftCmd& c, uint8_t sender) {
  using lift::Cmd;
  switch (c.cmd) {
    case Cmd::UP:        motion.moveUp(0); break;
    case Cmd::DOWN:      motion.moveDown(0); break;
    case Cmd::STOP:      motion.stop(); break;
    case Cmd::HOME:      motion.home(); break;
    case Cmd::CLEAR:     motion.clearError(); break;
    case Cmd::GOTO:      motion.gotoPosition(c.value); break;
    case Cmd::SPEED:     motion.setSpeed(motionprofile::clampSpeed(c.value)); break;
    case Cmd::MARGIN:    motion.setSoftLimitMargin(c.value); break;
    case Cmd::MOTOR_ON:  motor.enable(); break;
    case Cmd::MOTOR_OFF: motor.disable(); break;
    case Cmd::SAVE:      motion.saveConfig(); break;
    case Cmd::LOAD:      motion.loadConfig(); break;
    case Cmd::CFG_RESET: motion.resetConfig(); break;
    case Cmd::REBOOT:    motion.stop(); delay(50); ESP.restart(); break;
    case Cmd::FAN_ON:    setHolofanPower(true); break;
    case Cmd::FAN_OFF:   setHolofanPower(false); break;
    default: {
      char out[200];
      if (lift::formatReply(c.cmd, snapshot(), out, sizeof(out)) > 0) reply(sender, out);
      if (c.cmd == Cmd::Q_INFO || (c.cmd == Cmd::Q_STATUS && !motion.isHomed() && !motion.isMoving())) replyBoot(sender);
      break;
    }
  }
}

static void runZ(const nodecfg::ZCmd& z, uint8_t sender) {
  switch (nodecfg::applyZ(z, s_cfg)) {
    case nodecfg::ZResult::SAVED:        configstore::save(s_cfg); break;
    case nodecfg::ZResult::SAVED_REBOOT: configstore::save(s_cfg); Console.println(F("[mesh] saved; applies after reboot")); break;
    case nodecfg::ZResult::MAINT:        enterMaint((uint8_t)z.num, sender); break;
    case nodecfg::ZResult::QUERY: {
      char out[200];
      if (nodecfg::formatNodeReply(s_cfg, runtime(), out, sizeof(out)) > 0) reply(sender, out);
      break;
    }
  }
}

// Dispatch one mesh (or "hl" bench) line. Unknown commands are ignored
// silently on the mesh (actions never reply), reported on USB.

// "resettravel" from the mesh: for whoever has changed the lift (MotionController::forgetTravel).
// Here, not in lib/LiftCommands: that is shared with DroidNet-HoloFan and must stay identical.
static bool isTravelReset(const char* line) { return strcmp(line, "#HLTRVRST") == 0; }

// True if `line` (normalized) is a command for this node.
static bool isOurs(const char* line) {
  lift::LiftCmd lc;
  lift::GuardLine gl;
  lift::DownQuery dq;
  nodecfg::ZCmd zc;
  return lift::parseLift(line, lc) || lift::parseGuardLine(line, gl) || lift::parseDownQuery(line, dq) ||
         nodecfg::parseZ(line, zc) || isTravelReset(line);
}

// Every line of ours asks the guard (lib/LiftGuard) before anything runs. A
// line that is not ours changes nothing (false).
static bool dispatch(uint8_t sender, char* raw) {
  char* line = lift::normalizeLine(raw);
  if (!isOurs(line)) return false;
  lift::Status st = believed();
  uint8_t guardWas = s_guard.guardNode();
  lift::GuardResult r = s_guard.onLine(sender, line, st, millis());
  if (r.action == lift::GuardAction::REFUSE) {
    Console.printf("[guard] refused %s from node %u\n", line, sender);
    char out[64];
    if (lift::LiftGuard::formatRefused(line, sender, out, sizeof(out))) reply(sender, out);
    return true;   // a refusal leaves the console mirror where it was
  }
  // The console mirror (RTERM) follows the node that last sent us a line the
  // guard did not refuse, not every sender (another node's broadcast reply is not one).
  if (sender != LOCAL_SENDER) {
    s_console.setTarget(&s_node, sender);
    static bool told = false;   // the boot's own lines reached nobody but USB
    if (!told) Console.printf("[lift] restarted %lu s ago (rst=%d): %s\n", (unsigned long)(millis() / 1000),
                              (int)esp_reset_reason(), holoResetWords());
    told = true;
  }
  if (r.action == lift::GuardAction::ANSWER) {
    // Sent as #HLQD's answer is (answerDownQuery): an ensured unicast to the
    // WCB that asked, never silenced by #HLZP0; printed for the console too.
    char out[32];
    if (lift::formatGuardAnswer(r.reply, r.answer, out, sizeof(out)) < 0) return true;
    Console.println(out);
    if (sender != LOCAL_SENDER && !s_node.send(sender, out)) Console.printf("[guard] answer to node %u not sent\n", sender);
    return true;
  }
  if (r.action == lift::GuardAction::DONE) {   // #HLAG
    if (s_guard.guardNode() != guardWas) Console.printf("[guard] guard=%u\n", s_guard.guardNode());
    return true;
  }
  if (r.action == lift::GuardAction::RUN_END_ONLY) return true;   // a mesh #HLD while lowering: ended, not run again
  if (sender == LOCAL_SENDER && s_guard.wouldGate(line, st)) holoGuardConsoleMove();
  lift::LiftCmd lc;
  lift::GuardLine gl;
  lift::DownQuery dq;
  nodecfg::ZCmd zc;
  if (lift::parseLift(line, lc)) {
    // A firmware update over the mesh holds the lift (lib/RelayOta/OtaLiftPolicy.h). The console
    // mirror already follows this sender, so the refusal reaches its RTERM.
    if (const char* why = relayota::meshRefusal(lc.cmd, relayotatask::active())) {
      Console.printf("[ota] refused %s: %s (firmware update over the mesh in progress)\n", line, why);
      return true;                                  // refused, never queued
    }
    runLift(lc, sender);
  }
  else if (lift::parseGuardLine(line, gl) && gl.kind == lift::GuardLine::Kind::FAN_ON) setHolofanPower(true);
  else if (lift::parseDownQuery(line, dq)) answerDownQuery(dq, sender);
  else if (nodecfg::parseZ(line, zc)) runZ(zc, sender);
  else if (relayotatask::active()) Console.printf("[ota] refused %s: %s (firmware update over the mesh in progress)\n", line, relayota::REFUSAL_UPDATING);
  else motion.forgetTravel();                       // isTravelReset()
  return true;
}

// One mesh line. Lines for other boards are dropped without a word.
static void dispatchMesh(uint8_t sender, char* raw) {
  char* line = lift::normalizeLine(raw);
  if (!isOurs(line)) return;
  dispatch(sender, line);
}

// The radio task's early #HLS. The sender's bit lands before the flag: in the
// other order the loop could take the flag and a mask without that sender.
static void onPeek(void*, uint8_t sender, const char* cmd) {
  if (!lift::isStopLine(cmd)) return;
  s_stopFrom.fetch_or(1u << (sender < 31 ? sender : 31), std::memory_order_relaxed);
  s_stop.store(true, std::memory_order_release);
}

// ---- public -------------------------------------------------------------------

void holoMeshSetup() {
  // The guard first: a lift with the mesh off still keeps its guard and hw.
  if (!s_guardStore.begin()) Console.println(F("[guard] NVS not open: the guard reads off, saves fail"));
  s_guard.begin();
  const esp_partition_t* run = esp_ota_get_running_partition();
  if (run) strncpy(s_slot, run->label, sizeof(s_slot) - 1);
  bool onTrial = imageIs(ESP_OTA_IMG_PENDING_VERIFY);

  // Every image, the rollback-test one included, must carry the marker: the relay refuses an
  // image without it at END. Printing it keeps it linked even where the OTA code is not.
  Console.printf("[ota] slot %s, image %s\n", s_slot, relayota::IMAGE_MARKER);

  configstore::load(s_cfg, DEFAULT_ID, DEFAULT_ALIAS);
  s_radioCfg = s_cfg;
  const bool wifi = s_cfg.profile[0].ssid[0] || s_cfg.profile[1].ssid[0];
  s_gate.begin(onTrial, relayota::trialNeedsMesh(s_cfg.password[0] != '\0', wifi), false, millis());
  s_trial.begin(onTrial, millis());
  s_canUpdate = !s_cfg.password[0];                   // over Wi-Fi then; with a mesh: the relay task, below
  if (onTrial) Console.println(F("[ota] new image on trial: must reach the mesh within 30 s and run for 2 minutes; "
                                 "a restart before that brings the old one back"));

  if (!s_cfg.password[0]) {
    Console.println(F("[mesh] OFF: no mesh password set (USB: mesh pw <password>, then mesh restart)"));
    return;
  }
#ifdef HOLOMESH_ROLLBACK_TEST
  // Bench-only image (env esp32thing_plus_rollbacktest): never reaches the
  // mesh, so after an OTA the validity gate must roll it back within 30 s.
  Console.println(F("[test] ROLLBACK TEST IMAGE: mesh deliberately not started"));
  return;
#endif
  s_wcb.oct2 = s_cfg.oct2;
  s_wcb.oct3 = s_cfg.oct3;
  s_wcb.id = s_cfg.id;
  s_wcb.floorQ = s_cfg.floorQ;
  strncpy(s_wcb.password, s_cfg.password, sizeof(s_wcb.password) - 1);
  s_wcb.checksum = s_cfg.checksum;
  strncpy(s_wcb.identity.devType, s_cfg.alias, sizeof(s_wcb.identity.devType) - 1);
  strncpy(s_wcb.identity.fw, HOLOLIFTER_VERSION, sizeof(s_wcb.identity.fw) - 1);
  strncpy(s_wcb.identity.hwRev, "ThingPlus", sizeof(s_wcb.identity.hwRev) - 1);
  strncpy(s_wcb.identity.caps, "lift.motor holo.power", sizeof(s_wcb.identity.caps) - 1);
  s_node.setPeekHook(onPeek, nullptr);                // before begin(): ingest reads it unlocked
  s_canUpdate = relayotatask::start(s_radioCfg);      // before the radio: it installs the frame tap
  s_meshWanted = true;
  if (!meshStart()) Console.println(F("[mesh] start FAILED (see messages above); tried again every 5 s"));
}

static bool s_purgeMoves = false;   // a mesh #HLS fired: drop every move in the queue
static uint32_t s_purgeFrom = 0;    // their senders, ended again after the purge (loop task only)

void holoGuardEnd(uint8_t sender) { s_guard.endFrom(sender, millis()); }

void holoGuardConsoleMove() {
  if (s_guard.guardNode() != 0) Console.println(F("[guard] console move, not checked"));
}

// "guard [<node>|off]": a node 0 to 20 or "off" is #HLAG from the lift itself;
// the state is printed after it, and alone without an argument.
void holoGuardConsole(const char* arg) {
  if (arg != nullptr) {
    char line[12];
    bool ok = false;
    if (strcmp(arg, "off") == 0 || strcmp(arg, "0") == 0) {
      strcpy(line, "#HLAG0");
      ok = true;
    } else if (arg[0] >= '1' && arg[0] <= '9' && strlen(arg) <= 2 && (arg[1] == '\0' || (arg[1] >= '0' && arg[1] <= '9')) &&
               atoi(arg) <= 20) {
      snprintf(line, sizeof(line), "#HLAG%s", arg);
      ok = true;
    }
    if (!ok) {
      Console.println(F("ERROR Usage: guard [<1-20>|off]"));
      return;
    }
    dispatch(LOCAL_SENDER, line);
  }
  Console.printf("guard=%u hw=%lu perm=%lu\n", (unsigned)s_guard.guardNode(), (unsigned long)s_guard.hw(),
                 (unsigned long)s_guard.permN(millis()));
}

// The early #HLS lines' ends: one per sender in `mask` (a node other than the
// guard node sets the foreign stop), then one from the lift (an empty mask still ends).
static void endStops(uint32_t mask) {
  for (uint8_t n = 0; n < 32; n++) {
    if (mask & (1u << n)) holoGuardEnd(n);
  }
  holoGuardEnd();
}

bool relayOtaActive() { return relayotatask::active(); }

bool holoMeshTakeStop() {
  bool stop = s_stop.exchange(false, std::memory_order_acq_rel);
  if (stop) {
    uint32_t mask = s_stopFrom.exchange(0);   // after the flag: every bit behind it has landed
    s_purgeMoves = true;
    s_purgeFrom |= mask;
    endStops(mask);
  }
  return stop;
}

// A firmware update over the mesh relay asks for the lift (RelayOtaTask): grant it only while
// the lift is idle and on the mesh, with the motor driver off for the whole transfer.
static void relayOtaService() {
  bool safe = !motion.isMoving() && s_maint.state() == maint::State::MESH;
  switch (relayotatask::service(safe, [] { return motor.maintDisableConfirmed(); }, [] {
    relayota::releaseLift(motion.isMoving(), [] { motion.stop(); }, [] { motor.maintRestore(); });
  })) {
    case relayota::OtaLock::Event::GRANTED:
      Console.println(F("[ota] update over the mesh started: motor driver off, lift commands refused"));
      break;
    case relayota::OtaLock::Event::REFUSED:
      Console.println(F("[ota] update over the mesh refused: the lift is moving"));
      break;
    case relayota::OtaLock::Event::MOTOR_NOT_OFF:
      Console.println(F("[ota] update over the mesh refused: the motor driver did not confirm it is off"));
      break;
    case relayota::OtaLock::Event::RELEASED:
      Console.println(F("[ota] update over the mesh ended without a new image: lift released"));
      break;
    case relayota::OtaLock::Event::NONE:
      break;
  }
}

void holoMeshLoop() {
  s_node.poll();
  relayOtaService();
  // The OTA task's log lines, already on USB: to the mesh only, so the Booster reads them as RTERM.
  relayotatask::drainLog([](const char* line) { s_console.mirror(line); });
  // "Reached the mesh" = a frame from another node of this mesh was received
  // on the right MAC with ESP-NOW v2 (WCBs send a heartbeat every ~10 s).
  // A radio that merely initialised proves nothing about the new image.
  if (s_node.started() && s_radio.macOk() && s_radio.v2() && s_node.counters().rxOk > 0) s_gate.meshUp();
  switch (s_gate.poll(millis())) {
    case maint::Verdict::VALID:
      s_trial.meshHeard();
      break;
    case maint::Verdict::INVALID:
      Console.println(F("[ota] mesh not up within 30 s: rolling back"));
      motion.stop();
      delay(50);
      delay(100);
      esp_ota_mark_app_invalid_rollback_and_reboot();
      break;
    case maint::Verdict::NONE:
      break;
  }
  if (s_trial.keep(s_canUpdate, !motion.isMoving(), millis())) {
    // The call erases this image's entry, then writes it. If only the erase worked, every later call
    // finds the old image's entry alone, already valid, and reports success: so ask this image's own.
    const bool kept = esp_ota_mark_app_valid_cancel_rollback() == ESP_OK && imageIs(ESP_OTA_IMG_VALID);
    if (kept) Console.println(F("[ota] new image marked valid"));
    else Console.println(F("[ota] ERROR: the new image could not be marked valid; tried again in 30 s"));
    s_trial.marked(kept, millis());
  }
  s_guard.tick(millis(), snapshot());   // expiry and ERROR end before any queued line is taken
  uint8_t sender;
  char line[wcb::COMMAND_FIELD + 1];
  if (s_purgeMoves) {
    s_purgeMoves = false;
    // Every move in the queue is dropped, and on purpose that includes one that came behind the #HLS
    // in this pass (about 10 ms): it was on its way when somebody pressed STOP, and must not start the
    // lift again. They can press again.
    for (size_t i = 0; i < wcb::WcbNode::CMD_QUEUE_N && s_maint.state() == maint::State::MESH &&
                       s_node.popCommand(sender, line, sizeof(line)); i++) {
      char* norm = lift::normalizeLine(line);
      lift::LiftCmd lc;
      if (lift::parseLift(norm, lc) && lift::isMotionStart(lc.cmd)) {
        Console.printf("[mesh] dropped %s queued before #HLS\n", norm);
        if (lc.cmd == lift::Cmd::DOWN) holoGuardEnd(sender);   // not run, still a down from its sender
        continue;
      }
      dispatchMesh(sender, line);
    }
    // Each STOP's end once more, with its sender: a guard-node #HLQD queued
    // before the STOP and drained above clears the foreign stop, and the
    // queued #HLS copy that would set it again may have been lost to a full queue.
    endStops(s_purgeFrom);
    s_purgeFrom = 0;
  }
  for (int i = 0; i < 4 && s_maint.state() == maint::State::MESH && s_node.popCommand(sender, line, sizeof(line)); i++) {
    dispatchMesh(sender, line);
  }
  maintLoop();
  // The radio did not start, at power-up or after maintenance: keep trying, or the
  // node stays off the mesh until someone power-cycles it. Not while the lift moves:
  // starting it holds up the loop, which watches the limit switches.
  if (s_meshWanted && !s_radioUp && s_maint.state() == maint::State::MESH && !motion.isMoving() &&
      (uint32_t)(millis() - s_radioRetryMs) >= RADIO_RETRY_MS) {
    Console.println(F("[mesh] radio is down; restarting it"));
    meshStart();
  }
}

void holoMeshUsb(const char* rawLine) {
  nodecfg::UsbCmd u;
  char err[96];
  if (!nodecfg::parseUsb(rawLine, u, err, sizeof(err))) { Console.printf("ERROR %s\n", err); return; }
  switch (u.type) {
    case nodecfg::UsbType::SHOW: {
      char out[640];
      if (nodecfg::formatShow(s_cfg, runtime(), out, sizeof(out)) > 0) Console.println(out);
      return;
    }
    case nodecfg::UsbType::MAINT:   enterMaint((uint8_t)u.a, LOCAL_SENDER); return;
    case nodecfg::UsbType::RESTART: Console.println(F("restarting...")); motion.stop(); delay(50); delay(100); ESP.restart(); return;
    default:
      if (nodecfg::applyUsb(u, s_cfg) && configstore::save(s_cfg)) Console.println(F("OK saved (mesh restart to apply mesh settings)"));
      else Console.println(F("ERROR save failed"));
      return;
  }
}

void holoMeshBench(const char* line) {
  char buf[wcb::COMMAND_FIELD + 1];
  strncpy(buf, line, sizeof(buf) - 1);
  buf[sizeof(buf) - 1] = '\0';
  if (dispatch(LOCAL_SENDER, buf)) return;
  // Typed in lower case ("hl #hlq"): the command letters are upper case.
  // Text after '=' (#HLZKS1=..., #HLZKP1=...) and the variable name after
  // #HLQD (WCB names are case-sensitive) keep their case.
  strncpy(buf, line, sizeof(buf) - 1);
  buf[sizeof(buf) - 1] = '\0';
  for (char* p = buf; *p && *p != '='; ++p) {
    *p = (char)toupper((unsigned char)*p);
    if (p - buf == 4 && strncmp(buf, "#HLQD", 5) == 0) break;
  }
  if (!dispatch(LOCAL_SENDER, buf)) Console.printf("#HL:ERROR badcmd (%s)\n", lift::normalizeLine(buf));
}
