// The lift guard (docs/SERIAL_COMMANDS.md): the grammar and texts of #HLAG<node>,
// the grant and close-ask #HLA<n>,<s>,<var>[,<c>] and the numbered fan-on #HLF1,<n>,
// the state they act on (the guard node, hw, the floors, the permission), and
// the gate on mesh lines that raise the lift or power the fan.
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

// What the caller does with a line. RUN_END_ONLY: a mesh #HLD while the lift is
// lowering, already ended here and not run again. DONE: a handled #HLAG (no
// run, no answer).
enum class GuardAction : uint8_t { RUN, RUN_END_ONLY, REFUSE, ANSWER, DONE };

struct GuardResult {
  GuardAction action = GuardAction::RUN;
  uint8_t     answer = 0;   // ANSWER: the <d> of "<c>V,<var>,<d>"
  DownQuery   reply;        // ANSWER: the asker's <var> and <c>
};

// Where the guard node and hw are kept: NVS on the lift, a fake in tests.
class GuardStore {
 public:
  virtual ~GuardStore() = default;
  virtual uint8_t  loadGuard() = 0;
  virtual uint32_t loadHw() = 0;
  virtual bool     saveGuard(uint8_t node) = 0;   // false: not saved
  virtual bool     saveHw(uint32_t hw) = 0;
};

// The guard's state. A save comes before the change it records. A full end
// ends the permission and sets each floor to the larger of itself and hw.
class LiftGuard {
 public:
  explicit LiftGuard(GuardStore& store) : store_(store) {}
  void begin();   // load; a stored guard above 20 reads as 0; floors = hw

  // One normalized line from `sender` (0 = the lift's own console or hl).
  // Does tick's work first. With the guard on, a mesh sender's line the gate
  // checks is refused unless it is an upward start from the guard node while
  // a permission is live, or #HLF1,<n> from the guard node with
  // fanFloor < n <= hw.
  GuardResult onLine(uint8_t sender, const char* line, const Status& s, uint32_t nowMs);
  void tick(uint32_t nowMs, const Status& s);     // a full end on expiry or ERROR; again, no change
  void end(uint32_t nowMs);                       // a full end from the lift itself
  void endFrom(uint8_t sender, uint32_t nowMs);   // a full end; a mesh sender other than the
                                                  // guard node, with the guard on, sets foreignStop

  // The guard is on and `line` is one the gate checks: #HLU, #HLH, an upward
  // #HLG, #HLF1, #HLF1,<n>. Whoever sends it, permission or not.
  bool wouldGate(const char* line, const Status& s) const;

  uint8_t  guardNode() const { return guard_; }
  uint32_t hw() const { return hw_; }
  uint32_t riseFloor() const { return riseFloor_; }
  uint32_t fanFloor() const { return fanFloor_; }
  uint32_t permN(uint32_t nowMs) const;   // 0 when none is live
  bool     foreignStop() const { return foreignStop_; }

  // "#HL:REFUSED <line> node=<n>" into out; false if it does not fit.
  static bool formatRefused(const char* line, uint8_t sender, char* out, size_t n);

 private:
  bool fromGuard(uint8_t sender) const { return guard_ != 0 && sender == guard_; }
  bool raiseHw(uint32_t n);   // false: the save failed and hw is unchanged
  void fullEnd();
  GuardResult setGuard(uint8_t node);
  GuardResult grant(const GuardLine& g, const Status& s, uint32_t nowMs);
  GuardResult closeAsk(const GuardLine& g, const Status& s);

  GuardStore& store_;
  uint8_t  guard_ = 0;
  uint32_t hw_ = 0;
  uint32_t riseFloor_ = 0;
  uint32_t fanFloor_ = 0;
  uint32_t permN_ = 0;   // the permission; 0: none
  uint32_t grantedAt_ = 0;
  uint32_t durationMs_ = 0;
  bool     foreignStop_ = false;
};

}  // namespace lift
#endif
