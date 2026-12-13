#include "GuardPrefs.h"
#include "HoloMesh.h"

bool GuardPrefs::begin() { return prefs_.begin("hlguard", false); }

uint8_t GuardPrefs::loadGuard() { return prefs_.getUChar("guard", 0); }

uint32_t GuardPrefs::loadHw() { return prefs_.getULong("hw", 0); }

// putUChar / putULong return the bytes written: anything short of the value's
// size (0 on an NVS error, or with NVS not open) is a failed save.
static bool saved(size_t written, size_t size) {
  if (written == size) return true;
  Console.println(F("[guard] save failed"));
  return false;
}

bool GuardPrefs::saveGuard(uint8_t node) { return saved(prefs_.putUChar("guard", node), sizeof(node)); }

bool GuardPrefs::saveHw(uint32_t hw) { return saved(prefs_.putULong("hw", hw), sizeof(hw)); }
