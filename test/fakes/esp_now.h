// Stands in for ESP-NOW: frames go out to world.onAir and come in through world.toLift.
#ifndef FAKE_ESP_NOW_H
#define FAKE_ESP_NOW_H
#include "LiftWorld.h"
#include "esp_err.h"

#define ESP_ERR_ESPNOW_EXIST 0x306A
struct esp_now_recv_info_t { uint8_t* src_addr; };
struct esp_now_peer_info_t { uint8_t peer_addr[6]; uint8_t channel; int ifidx; bool encrypt; };
typedef void (*esp_now_recv_cb_t)(const esp_now_recv_info_t* info, const uint8_t* data, int len);

inline esp_err_t esp_now_init() {
  world.espNowStarts++;
  if (world.espNowFailures > 0) { world.espNowFailures--; return ESP_FAIL; }
  return ESP_OK;
}
inline esp_err_t esp_now_deinit() { return ESP_OK; }
inline esp_err_t esp_now_get_version(uint32_t* v) { *v = 2; return ESP_OK; }
inline esp_err_t esp_now_register_recv_cb(esp_now_recv_cb_t cb) {
  world.toLift = [cb](const uint8_t* mac, const uint8_t* data, size_t len) {
    esp_now_recv_info_t info = {const_cast<uint8_t*>(mac)};
    cb(&info, data, (int)len);
  };
  return ESP_OK;
}
inline esp_err_t esp_now_unregister_recv_cb() { world.toLift = nullptr; return ESP_OK; }
inline esp_err_t esp_now_send(const uint8_t*, const uint8_t* data, size_t len) {
  for (auto& hear : world.onAir) hear(data, len);
  return ESP_OK;
}
inline bool esp_now_is_peer_exist(const uint8_t*) { return true; }
inline esp_err_t esp_now_add_peer(const esp_now_peer_info_t*) { return ESP_OK; }

#endif
