// Stands in for the ESP32's EEPROM library (a settings block kept in flash).
#ifndef FAKE_EEPROM_H
#define FAKE_EEPROM_H
#include <string.h>
#include "LiftWorld.h"

class EEPROMClass {
 public:
  bool begin(size_t) { return true; }
  bool commit() { world.commits++; world.run(world.commitMs); return true; }   // the flash is slow, and nothing else runs meanwhile
  uint8_t read(int at) { return world.eeprom[at]; }
  void write(int at, uint8_t v) { world.eeprom[at] = v; }
  template <class T> T& get(int at, T& t) { memcpy((void*)&t, world.eeprom + at, sizeof(T)); return t; }
  template <class T> const T& put(int at, const T& t) { memcpy(world.eeprom + at, (const void*)&t, sizeof(T)); return t; }
};
inline EEPROMClass EEPROM;

#endif
