// Where the lift guard keeps the guard node and hw: NVS, namespace "hlguard",
// through Arduino Preferences (lib/WcbArduino's "hlmesh" is separate). Opened
// once, read-write, and kept open. A save that does not write the whole value
// prints "[guard] save failed" and reports false, and the guard keeps its old
// value (lib/LiftGuard). Not opened: the guard reads off and hw 0, and every
// save fails.
#ifndef GUARD_PREFS_H
#define GUARD_PREFS_H
#include <Preferences.h>
#include "LiftGuard.h"

class GuardPrefs : public lift::GuardStore {
 public:
  bool begin();   // false: NVS could not be opened

  uint8_t  loadGuard() override;
  uint32_t loadHw() override;
  bool     saveGuard(uint8_t node) override;
  bool     saveHw(uint32_t hw) override;

 private:
  Preferences prefs_;
};

#endif
