// Stands in for the ESP32Encoder library (the pulse counter).
#ifndef FAKE_ESP32_ENCODER_H
#define FAKE_ESP32_ENCODER_H
#include "LiftWorld.h"

enum class puType { up, down, none };

class ESP32Encoder {
 public:
  static inline puType useInternalWeakPullResistors = puType::down;
  void attachHalfQuad(int, int) {}
  int64_t getCount() {
    int64_t count = world.encoder();
    world.reached(World::At::ENCODER);
    return count;
  }
  int64_t setCount(int64_t v) { world.setEncoder(v); return v; }
};

#endif
