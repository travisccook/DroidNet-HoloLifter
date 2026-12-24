// Stands in for Arduino's Update (what a maintenance-mode upload writes the other slot with). As the
// real one, it writes whether or not the running image is still on trial.
#ifndef FAKE_UPDATE_H
#define FAKE_UPDATE_H
#include "LiftWorld.h"

class UpdateClass {
 public:
  bool begin(size_t size) {
    if (left_ > 0 || size == 0) return false;
    left_ = size;
    error_ = "No Error";
    world.slot.clear();
    return true;
  }
  size_t write(uint8_t* d, size_t n) {
    if (n > left_) return 0;
    world.slot.append((const char*)d, n);
    left_ -= n;
    return n;
  }
  bool end(bool = false) {   // an ESP32 image starts with 0xE9
    if (left_ > 0 || world.slot.empty() || (uint8_t)world.slot[0] != 0xE9) { abort(); return false; }
    world.slotChosen = true;
    return true;
  }
  void abort() { left_ = 0; error_ = "Aborted"; }
  bool isRunning() const { return left_ > 0; }
  const char* errorString() const { return error_; }

 private:
  size_t left_ = 0;
  const char* error_ = "No Error";
};
inline UpdateClass Update;

#endif
