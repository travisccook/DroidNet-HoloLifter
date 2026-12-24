// Stands in for Arduino's mDNS responder.
#ifndef FAKE_ESP_MDNS_H
#define FAKE_ESP_MDNS_H
struct MDNSResponder {
  bool begin(const char*) { return true; }
  void addService(const char*, const char*, int) {}
  void end() {}
};
inline MDNSResponder MDNS;
#endif
