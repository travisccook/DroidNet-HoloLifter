// Stands in for Arduino's WiFi: joined as soon as it is asked to, while world.wifiInRange.
#ifndef FAKE_WIFI_H
#define FAKE_WIFI_H
#include <Arduino.h>

#define WIFI_STA 1
#define WL_CONNECTED 3

struct IPAddress {
  uint32_t v;
  operator uint32_t() const { return v; }
  String toString() const { return "0.0.0.0"; }
};

class WiFiClass {
 public:
  void persistent(bool) {}
  bool mode(int) { return true; }
  void setAutoReconnect(bool) {}
  void begin(const char*, const char*) { world.wifiWanted = true; }
  bool disconnect(bool = false) { world.wifiWanted = false; return true; }
  int  status() { return world.wifiWanted && world.wifiInRange ? WL_CONNECTED : 0; }
  IPAddress localIP() { return {status() == WL_CONNECTED ? 1u : 0u}; }
};
inline WiFiClass WiFi;

#endif
