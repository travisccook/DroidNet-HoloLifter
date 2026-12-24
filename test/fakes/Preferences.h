// Stands in for the ESP32's Preferences (NVS); the values live in world.nvs.
#ifndef FAKE_PREFERENCES_H
#define FAKE_PREFERENCES_H
#include <Arduino.h>

class Preferences {
 public:
  bool begin(const char* ns, bool readOnly = false) {   // read-only: false for a namespace never written
    ns_ = std::string(ns) + "/";
    if (!readOnly) world.nvs[ns_] = "";
    return world.nvs.count(ns_) > 0;
  }
  void end() {}
  bool isKey(const char* key) { return world.nvs.count(ns_ + key) > 0; }
  size_t putString(const char* key, const char* v) { world.nvs[ns_ + key] = v; return strlen(v); }
  size_t getString(const char* key, char* out, size_t size) {
    if (!isKey(key)) return 0;
    snprintf(out, size, "%s", world.nvs[ns_ + key].c_str());
    return strlen(out) + 1;
  }
  String getString(const char* key, const char* otherwise) { return isKey(key) ? world.nvs[ns_ + key].c_str() : otherwise; }
  size_t   putUChar(const char* key, uint8_t v) { return put(key, v); }
  uint8_t  getUChar(const char* key, uint8_t otherwise) { return get(key, otherwise); }
  size_t   putBool(const char* key, bool v) { return put(key, v); }
  bool     getBool(const char* key, bool otherwise) { return get(key, otherwise); }
  size_t   putULong(const char* key, uint32_t v) { return put(key, v); }
  uint32_t getULong(const char* key, uint32_t otherwise) { return get(key, otherwise); }

 private:
  template <class T> size_t put(const char* key, T v) { world.nvs[ns_ + key] = std::string((const char*)&v, sizeof(v)); return sizeof(v); }
  template <class T> T get(const char* key, T v) {
    if (isKey(key) && world.nvs[ns_ + key].size() == sizeof(v)) memcpy(&v, world.nvs[ns_ + key].data(), sizeof(v));
    return v;
  }
  std::string ns_;
};

#endif
