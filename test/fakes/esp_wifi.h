// Stands in for ESP-IDF's Wi-Fi driver: the station always gets the channel and the MAC it asks for.
#ifndef FAKE_ESP_WIFI_H
#define FAKE_ESP_WIFI_H
#include <string.h>
#include "LiftWorld.h"
#include "esp_err.h"

#define WIFI_IF_STA 0
#define WIFI_PS_NONE 0
#define WIFI_SECOND_CHAN_NONE 0
typedef int wifi_second_chan_t;
inline uint8_t fakeWifiChannel = 0;
inline esp_err_t esp_wifi_set_ps(int) { return ESP_OK; }
inline esp_err_t esp_wifi_set_channel(uint8_t channel, int) { fakeWifiChannel = channel; return ESP_OK; }
inline esp_err_t esp_wifi_get_channel(uint8_t* channel, int*) { *channel = fakeWifiChannel; return ESP_OK; }
inline esp_err_t esp_wifi_set_mac(int, const uint8_t mac[6]) { memcpy(world.mac, mac, 6); return ESP_OK; }
inline esp_err_t esp_wifi_get_mac(int, uint8_t mac[6]) { memcpy(mac, world.mac, 6); return ESP_OK; }

#endif
