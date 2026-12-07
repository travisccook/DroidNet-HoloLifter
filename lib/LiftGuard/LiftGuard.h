// The lift guard's line grammar and texts (docs/SERIAL_COMMANDS.md): #HLAG<node>,
// the grant and close-ask #HLA<n>,<s>,<var>[,<c>], and the numbered fan-on #HLF1,<n>.
// Pure C++: no Arduino headers, tested in the native env.
#ifndef LIFT_GUARD_H
#define LIFT_GUARD_H
#include <stddef.h>
#include <stdint.h>
#include "LiftCommands.h"

namespace lift {

static constexpr uint8_t  GUARD_NODE_MAX = 20;
static constexpr uint16_t GRANT_S_MAX = 600;

struct GuardLine {
  enum class Kind : uint8_t { SET_GUARD, GRANT, CLOSE_ASK, FAN_ON };
  Kind     kind = Kind::SET_GUARD;
  uint8_t  node = 0;   // SET_GUARD: 0-20
  uint32_t n = 0;      // GRANT, CLOSE_ASK, FAN_ON: 1-4294967295
  uint16_t s = 0;      // GRANT: 1-600; CLOSE_ASK: 0
  DownQuery q;         // GRANT, CLOSE_ASK
};

// Parse one normalized line. False for anything else, with `out` unchanged.
bool parseGuardLine(const char* line, GuardLine& out);

// Format "<c>V,<var>,<d>" (d 0-2) into out, no trailing CR. Length, or -1.
int formatGuardAnswer(const DownQuery& q, uint8_t d, char* out, size_t outSize);

class LiftGuard {  // the rest comes in Tasks 4 and 5
 public:
  // "#HL:REFUSED <line> node=<n>" into out; false if it does not fit.
  static bool formatRefused(const char* line, uint8_t sender, char* out, size_t n);
};

}  // namespace lift
#endif
