// Stands in for the ESP32's Wire (I2C): the motor driver at 0x5D is all there is on the bus.
#ifndef FAKE_WIRE_H
#define FAKE_WIRE_H
#include <stdint.h>
#include <vector>
#include "LiftWorld.h"

class TwoWire {
 public:
  bool begin() { return true; }
  void beginTransmission(uint8_t address) { address_ = address; tx_.clear(); }
  size_t write(uint8_t b) { tx_.push_back(b); return 1; }
  // 0 = the driver took it, 2 = no answer, 5 = timeout (50 ms, Wire's default)
  uint8_t endTransmission(bool = true) {
    world.reached(World::At::BUS);
    uint8_t err = transfer(address_);
    if (err == 0 && tx_.size() > 1 && world.loseWrites > 0) { world.loseWrites--; err = 2; }
    if (err != 0) return err;
    world.driver.quietMs = 0;
    if (!tx_.empty()) pointer_ = tx_[0];
    if (tx_.size() > 1) world.driver.write(tx_[0], tx_[1]);
    return world.mute ? 4 : 0;
  }
  // The bytes that came: 1, or 0 with nobody answering
  size_t requestFrom(uint8_t address, size_t) {
    waiting_ = transfer(address) == 0;
    return waiting_ ? 1 : 0;
  }
  int available() { return waiting_ ? 1 : 0; }
  int read() {
    if (!waiting_) return -1;
    waiting_ = false;
    return pointer_ < sizeof(world.driver.reg) ? world.driver.reg[pointer_] : 0xFF;
  }

 private:
  uint8_t transfer(uint8_t address) {
    if (world.bus == World::Bus::STUCK) { world.run(50); return 5; }
    return world.bus == World::Bus::GOOD && address == 0x5D ? 0 : 2;
  }
  uint8_t address_ = 0, pointer_ = 0;
  bool    waiting_ = false;
  std::vector<uint8_t> tx_;
};
inline TwoWire Wire;

#endif
