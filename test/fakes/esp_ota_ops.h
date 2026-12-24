// Stands in for ESP-IDF's update slots: the running one, and the other that updates are written to.
#ifndef FAKE_ESP_OTA_OPS_H
#define FAKE_ESP_OTA_OPS_H
#include "LiftWorld.h"
#include "esp_err.h"

struct esp_partition_t { char label[17]; uint32_t size; };
typedef uint32_t esp_ota_handle_t;
enum esp_ota_img_states_t { ESP_OTA_IMG_NEW, ESP_OTA_IMG_PENDING_VERIFY, ESP_OTA_IMG_VALID, ESP_OTA_IMG_UNDEFINED = 0x7FFFFFFF };
#define OTA_WITH_SEQUENTIAL_WRITES 0xFFFFFFFE

inline const esp_partition_t fakeRunningSlot = {"app0", 0x1E0000}, fakeOtherSlot = {"app1", 0x1E0000};
inline const esp_partition_t* esp_ota_get_running_partition() { return &fakeRunningSlot; }
inline const esp_partition_t* esp_ota_get_next_update_partition(const esp_partition_t*) { return &fakeOtherSlot; }
inline esp_err_t esp_ota_get_state_partition(const esp_partition_t* p, esp_ota_img_states_t* st) {
  *st = p == &fakeRunningSlot && world.onTrial ? ESP_OTA_IMG_PENDING_VERIFY : ESP_OTA_IMG_VALID;
  return ESP_OK;
}
inline esp_err_t esp_ota_mark_app_valid_cancel_rollback() {
  if (world.markFailures > 0) { world.markFailures--; return ESP_FAIL; }
  if (world.markLost > 0) { world.markLost--; return ESP_OK; }
  world.onTrial = false;
  return ESP_OK;
}
inline esp_err_t esp_ota_mark_app_invalid_rollback_and_reboot() {
  world.rolledBack = world.restarted = true;
  throw Restarted{};
}
inline esp_err_t esp_ota_begin(const esp_partition_t*, uint32_t, esp_ota_handle_t* h) {
  if (world.onTrial) return ESP_FAIL;   // ESP_ERR_OTA_ROLLBACK_INVALID_STATE
  world.slot.clear();
  *h = 1;
  return ESP_OK;
}
inline esp_err_t esp_ota_write(esp_ota_handle_t, const void* d, size_t n) { world.slot.append((const char*)d, n); return ESP_OK; }
inline esp_err_t esp_ota_end(esp_ota_handle_t) { return ESP_OK; }
inline esp_err_t esp_ota_abort(esp_ota_handle_t) { return ESP_OK; }
inline esp_err_t esp_ota_set_boot_partition(const esp_partition_t*) { world.slotChosen = true; return ESP_OK; }

#endif
