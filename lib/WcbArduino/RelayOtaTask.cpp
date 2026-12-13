#include "RelayOtaTask.h"
#include <atomic>
#include <stdarg.h>
#include <esp_now.h>
#include <esp_ota_ops.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include "LineMailbox.h"
#include "MeshRadio.h"
#include "OtaLock.h"
#include "RelayOtaCore.h"
#include "WcbPacket.h"

// Everything here except tap() runs on the core-0 task. Its log lines (say()) go to USB Serial at
// once and are also queued in a LineMailbox; the loop task drains that into the mesh console
// (drainLog()), because Console and WcbNode belong to the loop. The Booster can then read them
// as RTERM without a USB cable on the lift.

namespace relayotatask {
namespace {

constexpr uint8_t  CHIP_FAMILY_ESP32 = 0;   // classic ESP32 (the Thing Plus)
constexpr int      QUEUE_N = 12;
constexpr uint32_t TICK_MS = 200;           // idle reaper resolution
// The loop answers within a pass (~10 ms). No answer in 1 s refuses the BEGIN; the Booster's
// mesh_ota_send.py does not retry a refused BEGIN, so the owner reruns the send.
constexpr uint32_t ANSWER_MS = 1000;
constexpr uint32_t PROGRESS_EVERY = 65536;  // "[ota] <n> B received": USB and mesh alike

relayota::LineMailbox<8, 96> s_log;         // core-0 task -> loop task (mesh copy)

// One log line: printed on USB now (END prints just before the reboot), queued for the mesh.
// A full mailbox drops the mesh copy only; drainLog() reports how many.
void say(const char* fmt, ...) {
  char line[160];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(line, sizeof line, fmt, ap);
  va_end(ap);
  Serial.println(line);
  s_log.push(line);
}

// esp_ota_* behind the Flash interface RelayOtaCore.h expects. Writes only the inactive slot.
// OTA_WITH_SEQUENTIAL_WRITES: each 4 KB sector is erased just before it is written, so no single
// flash operation stalls the other core for long (an up-front erase of the whole image would).
class EspOtaFlash {
 public:
  uint32_t slotSize() {
    const esp_partition_t* p = esp_ota_get_next_update_partition(nullptr);
    return p ? p->size : 0;
  }
  bool begin(uint32_t) {
    part_ = esp_ota_get_next_update_partition(nullptr);
    if (!part_) return false;
    esp_err_t e = esp_ota_begin(part_, OTA_WITH_SEQUENTIAL_WRITES, &h_);
    if (e != ESP_OK) { say("[ota] esp_ota_begin: %s", esp_err_to_name(e)); h_ = 0; return false; }
    return true;
  }
  bool write(const uint8_t* d, uint16_t n) {
    esp_err_t e = esp_ota_write(h_, d, n);
    if (e != ESP_OK) say("[ota] esp_ota_write: %s", esp_err_to_name(e));
    return e == ESP_OK;
  }
  bool end() {
    esp_err_t e = esp_ota_end(h_);           // checks the image header and SHA-256; consumes the handle
    h_ = 0;
    if (e != ESP_OK) { say("[ota] verify failed: %s (current app intact)", esp_err_to_name(e)); return false; }
    e = esp_ota_set_boot_partition(part_);
    if (e != ESP_OK) { say("[ota] set boot partition: %s", esp_err_to_name(e)); return false; }
    return true;
  }
  void abort() {
    if (h_) esp_ota_abort(h_);
    h_ = 0;
    say("[ota] aborted (current app intact)");
  }

 private:
  esp_ota_handle_t       h_ = 0;
  const esp_partition_t* part_ = nullptr;
};

struct Slot { uint8_t buf[244]; uint16_t len; };

EspOtaFlash                          s_flash;
relayota::Session<EspOtaFlash>*      s_session = nullptr;
QueueHandle_t                        s_queue = nullptr;
uint8_t                              s_oct2 = 0, s_oct3 = 0;
relayota::OtaLock                    s_lock;

// Wi-Fi task: copy and return. A full queue drops the frame; the relay resends from its cursor.
void tap(const uint8_t mac[6], const uint8_t* data, int len) {
  QueueHandle_t q = s_queue;
  if (!q || len > (int)sizeof(Slot::buf)) return;
  if (!wcb::isMeshMac(mac, s_oct2, s_oct3)) return;
  Slot s;
  memcpy(s.buf, data, (size_t)len);
  s.len = (uint16_t)len;
  xQueueSend(q, &s, 0);
}

// A failed add or send shows on USB (at most one line per kind per 5 s), so "no answer from
// board" on the Booster can be told apart from a full ESP-NOW peer table or a radio fault.
void logSendError(const char* what, esp_err_t e) {
  static uint32_t lastMs[2] = {0, 0};
  uint8_t k = what[0] == 'a' ? 0 : 1;
  if (lastMs[k] && millis() - lastMs[k] < 5000) return;
  lastMs[k] = millis() | 1;
  say("[ota] ACK %s failed: %s", what, esp_err_to_name(e));
}

void sendAck(const relayota::CtrlPkt& ack) {
  uint8_t mac[6];
  wcb::nodeMac(s_oct2, s_oct3, ack.targetWCB, mac);
  if (!esp_now_is_peer_exist(mac)) {
    esp_now_peer_info_t peer = {};
    memcpy(peer.peer_addr, mac, 6);
    peer.channel = 0;
    peer.ifidx = WIFI_IF_STA;
    peer.encrypt = false;
    esp_err_t e = esp_now_add_peer(&peer);
    if (e != ESP_OK && e != ESP_ERR_ESPNOW_EXIST) logSendError("add_peer", e);   // EXIST: a race with the loop
  }
  esp_err_t e = esp_now_send(mac, (const uint8_t*)&ack, sizeof ack);
  if (e != ESP_OK) logSendError("send", e);
}

// The task's stack headroom, for the bench (docs/RELAY_OTA_BENCH.md): printed when a session ends.
void logStack() {
  say("[ota] relay_ota stack: %u B never used", (unsigned)uxTaskGetStackHighWaterMark(nullptr));
}

// Ask the loop for the lift and wait for its answer. True: the motor is off and the lift is ours.
bool acquireLift() {
  uint32_t t0 = millis();
  for (;;) {
    relayota::OtaLock::Ask a = s_lock.ask();
    if (a == relayota::OtaLock::Ask::HELD) return true;
    if (a == relayota::OtaLock::Ask::ASKED) break;
    if (millis() - t0 >= ANSWER_MS) return false;            // a release is still being served
    vTaskDelay(pdMS_TO_TICKS(5));
  }
  for (;;) {
    relayota::OtaLock::Answer ans = s_lock.answer();
    if (ans == relayota::OtaLock::Answer::GRANTED) return true;
    if (ans == relayota::OtaLock::Answer::REFUSED) return false;
    if (millis() - t0 >= ANSWER_MS && s_lock.withdraw()) {
      say("[ota] BEGIN refused: the loop did not answer");
      return false;
    }
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

// The session is over and no reboot follows: give the lift back to the loop.
void releaseIfIdle() {
  if (s_lock.held() && !s_session->active()) s_lock.release();
}

void handle(const Slot& s) {
  static uint32_t lastPrint = 0;
  uint8_t type = s.buf[40];
  bool wasActive = s_session->active();
  bool mayBegin = s_session->wantsBegin(s.buf, s.len) ? acquireLift() : true;
  relayota::Reply r = s_session->onPacket(s.buf, s.len, millis(), mayBegin);
  if (type == relayota::PT_BEGIN) s_session->touch(millis());
  if (!r.reboot) releaseIfIdle();
  if (!r.send) return;
  sendAck(r.ack);
  if (type == relayota::PT_BEGIN) {
    if (r.ack.status == relayota::ST_OK) lastPrint = 0;
    say("[ota] BEGIN session %u from W%u: %s", (unsigned)r.ack.sessionId, (unsigned)r.ack.targetWCB,
                  r.ack.status == relayota::ST_OK ? "ok" : "refused");
  } else if (type == relayota::PT_DATA && s_session->active() && s_session->written() - lastPrint >= PROGRESS_EVERY) {
    lastPrint = s_session->written();
    say("[ota] %u B received", (unsigned)lastPrint);
  } else if (type == relayota::PT_END) {
    say("[ota] END: %s", r.reboot ? "verified, rebooting into the new image" : "refused");
    logStack();
  } else if (wasActive && !s_session->active()) {
    say("[ota] session ended");
    logStack();
  }
  if (r.reboot) {
    for (int i = 0; i < 3; i++) { vTaskDelay(pdMS_TO_TICKS(80)); sendAck(r.ack); }   // one lost ACK must not read as a failure
    vTaskDelay(pdMS_TO_TICKS(150));                                                  // let the last ACK leave the radio
    ESP.restart();
  }
}

void taskMain(void*) {
  for (;;) {
    Slot s;
    if (xQueueReceive(s_queue, &s, pdMS_TO_TICKS(TICK_MS)) == pdTRUE) handle(s);
    bool was = s_session->active();
    s_session->tick(millis());
    if (was && !s_session->active()) { say("[ota] no frame for 30 s: session reaped"); logStack(); }
    releaseIfIdle();
  }
}

}  // namespace

bool start(const nodecfg::NodeConfig& cfg) {
  if (s_queue) return true;
  s_oct2 = cfg.oct2;
  s_oct3 = cfg.oct3;
  s_session = new relayota::Session<EspOtaFlash>(s_flash, CHIP_FAMILY_ESP32, cfg.id, cfg.password);
  s_queue = xQueueCreate(QUEUE_N, sizeof(Slot));
  if (!s_session || !s_queue ||
      xTaskCreatePinnedToCore(taskMain, "relay_ota", 6144, nullptr, 1, nullptr, 0) != pdPASS) {
    say("[ota] relay OTA DISABLED: out of memory");
    s_queue = nullptr;
    return false;
  }
  MeshRadio::setFrameTap(tap);
  return true;
}

bool active() { return s_lock.locked(); }

void drainLog(void (*toMesh)(const char* line)) {
  char line[96];
  for (int i = 0; i < 8 && s_log.pop(line, sizeof line); i++) toMesh(line);
  if (uint32_t lost = s_log.takeDropped()) {
    snprintf(line, sizeof line, "[ota] %lu log line(s) not mirrored to the mesh (mailbox full; all on USB)",
             (unsigned long)lost);
    toMesh(line);
  }
}

relayota::OtaLock::Event service(bool safe, bool (*motorOff)(), void (*motorRestore)()) {
  return s_lock.service(safe, motorOff, motorRestore);
}

}  // namespace relayotatask
