#include "LiftGuard.h"
#include <stdio.h>
#include <string.h>

namespace lift {

// Plain digits from minVal to maxVal.
// No sign, no space, no leading zero except the single digit "0".
// Advances `p` past the digits.
static bool readNumber(const char*& p, uint32_t maxVal, uint32_t minVal, uint32_t& out) {
  const char* s = p;
  if (*s < '0' || *s > '9') return false;
  if (*s == '0' && s[1] >= '0' && s[1] <= '9') return false;
  uint64_t v = 0;
  while (*s >= '0' && *s <= '9') {
    v = v * 10 + (uint32_t)(*s - '0');
    if (v > maxVal) return false;
    s++;
  }
  if (v < minVal) return false;
  out = (uint32_t)v;
  p = s;
  return true;
}

// "<var>[,<c>]" to the end of the text.
static bool readAsk(const char* p, DownQuery& q) {
  const char* comma = strchr(p, ',');
  size_t n = comma ? (size_t)(comma - p) : strlen(p);
  if (n == 0 || n > WCB_VAR_MAX) return false;
  char var[WCB_VAR_MAX + 1];
  memcpy(var, p, n);
  var[n] = '\0';
  if (!isWcbVarName(var)) return false;
  char c = ';';
  if (comma) {
    if (comma[1] == '\0' || comma[2] != '\0' || !isWcbCmdChar(comma[1])) return false;
    c = comma[1];
  }
  memcpy(q.var, var, n + 1);
  q.cmdChar = c;
  return true;
}

bool parseGuardLine(const char* line, GuardLine& out) {
  GuardLine g;
  uint32_t v = 0;
  if (strncmp(line, "#HLAG", 5) == 0) {
    const char* p = line + 5;
    if (!readNumber(p, GUARD_NODE_MAX, 0, v) || *p != '\0') return false;
    g.kind = GuardLine::Kind::SET_GUARD;
    g.node = (uint8_t)v;
  } else if (strncmp(line, "#HLA", 4) == 0) {
    const char* p = line + 4;
    if (!readNumber(p, 4294967295UL, 1, g.n) || *p != ',') return false;
    p++;
    if (!readNumber(p, GRANT_S_MAX, 0, v) || *p != ',') return false;
    p++;
    g.s = (uint16_t)v;
    g.kind = v == 0 ? GuardLine::Kind::CLOSE_ASK : GuardLine::Kind::GRANT;
    if (!readAsk(p, g.q)) return false;
  } else if (strncmp(line, "#HLF1,", 6) == 0) {
    const char* p = line + 6;
    if (!readNumber(p, 4294967295UL, 1, g.n) || *p != '\0') return false;
    g.kind = GuardLine::Kind::FAN_ON;
  } else {
    return false;
  }
  out = g;
  return true;
}

int formatGuardAnswer(const DownQuery& q, uint8_t d, char* out, size_t outSize) {
  if (d > 2 || !isWcbCmdChar(q.cmdChar) || !isWcbVarName(q.var)) return -1;
  int n = snprintf(out, outSize, "%cV,%s,%u", q.cmdChar, q.var, (unsigned)d);
  if (n < 0 || (size_t)n >= outSize) return -1;
  return n;
}

bool LiftGuard::formatRefused(const char* line, uint8_t sender, char* out, size_t n) {
  int w = snprintf(out, n, "#HL:REFUSED %s node=%u", line, (unsigned)sender);
  return w >= 0 && (size_t)w < n;
}

void LiftGuard::begin() {
  guard_ = store_.loadGuard();
  if (guard_ > GUARD_NODE_MAX) guard_ = 0;   // a damaged entry, or a later firmware's value
  hw_ = store_.loadHw();
  riseFloor_ = fanFloor_ = hw_;   // nothing accepted before a reboot counts after it
  permN_ = 0;
  foreignStop_ = false;
}

uint32_t LiftGuard::permN(uint32_t nowMs) const {
  // Elapsed time, so the millis() wrap is harmless
  return permN_ != 0 && (uint32_t)(nowMs - grantedAt_) < durationMs_ ? permN_ : 0;
}

void LiftGuard::fullEnd() {
  permN_ = 0;
  // Never lower a floor: one above hw is a close-ask whose save failed
  if (riseFloor_ < hw_) riseFloor_ = hw_;
  if (fanFloor_ < hw_) fanFloor_ = hw_;
}

void LiftGuard::tick(uint32_t nowMs, const Status& s) {
  // ERROR ends on every pass while it lasts, not once: a lift in ERROR on its
  // lower switch is down, so a close-ask answers 1, and its fan-on number is
  // retired here before the fan-on can count. The fault has already cut the
  // relay. A full end again ends nothing new and writes nothing.
  if (s.state == State::ERROR || (permN_ != 0 && permN(nowMs) == 0)) fullEnd();
}

void LiftGuard::end(uint32_t nowMs) { endFrom(0, nowMs); }

void LiftGuard::endFrom(uint8_t sender, uint32_t /*nowMs*/) {
  fullEnd();
  if (guard_ != 0 && sender != 0 && sender != guard_) foreignStop_ = true;
}

bool LiftGuard::raiseHw(uint32_t n) {
  if (n <= hw_) return true;   // nothing to write
  if (!store_.saveHw(n)) return false;
  hw_ = n;
  return true;
}

GuardResult LiftGuard::setGuard(uint8_t node) {
  GuardResult r;
  r.action = GuardAction::DONE;
  if (node == guard_ || !store_.saveGuard(node)) return r;
  guard_ = node;
  fullEnd();   // foreignStop stays: only the guard node's #HLQD clears it
  return r;
}

// Judged in the answer's order: floor, live number, foreign stop, ERROR, save.
GuardResult LiftGuard::grant(const GuardLine& g, const Status& s, uint32_t nowMs) {
  GuardResult r;
  r.action = GuardAction::ANSWER;
  r.reply = g.q;
  if (g.n <= riseFloor_ || g.n < permN_ || foreignStop_ || s.state == State::ERROR || !raiseHw(g.n)) return r;
  permN_ = g.n;
  grantedAt_ = nowMs;
  durationMs_ = (uint32_t)g.s * 1000;
  r.answer = 1;
  return r;
}

// Raises hw (if it can), then riseFloor, then ends a permission numbered at or
// below n, then answers. A failed save answers 0 with the rest applied in RAM.
GuardResult LiftGuard::closeAsk(const GuardLine& g, const Status& s) {
  GuardResult r;
  r.action = GuardAction::ANSWER;
  r.reply = g.q;
  bool saved = raiseHw(g.n);
  if (riseFloor_ < g.n) riseFloor_ = g.n;
  if (permN_ <= g.n) permN_ = 0;
  r.answer = saved && permN_ == 0 && isLiftDown(s) ? 1 : 0;
  return r;
}

// An upward start: #HLU, #HLH, or an #HLG on a lift not homed (it homes going
// up first) or to a target above where the lift is.
static bool isUpward(const LiftCmd& c, const Status& s) {
  return c.cmd == Cmd::UP || c.cmd == Cmd::HOME || (c.cmd == Cmd::GOTO && (!s.homed || c.value > s.pos));
}

bool LiftGuard::wouldGate(const char* line, const Status& s) const {
  if (guard_ == 0) return false;
  GuardLine g;
  if (parseGuardLine(line, g)) return g.kind == GuardLine::Kind::FAN_ON;
  LiftCmd c;
  return parseLift(line, c) && (c.cmd == Cmd::FAN_ON || isUpward(c, s));
}

GuardResult LiftGuard::onLine(uint8_t sender, const char* line, const Status& s, uint32_t nowMs) {
  tick(nowMs, s);   // expiry and ERROR end first, so this line meets the ended permission
  GuardResult r;
  GuardLine g;
  if (parseGuardLine(line, g)) {
    if (g.kind == GuardLine::Kind::SET_GUARD) return setGuard(g.node);
    if (g.kind == GuardLine::Kind::FAN_ON) {
      bool counts = sender == guard_ && fanFloor_ < g.n && g.n <= hw_;
      if (guard_ != 0 && sender != 0 && !counts) r.action = GuardAction::REFUSE;
      return r;
    }
    if (!fromGuard(sender)) {   // the guard is off, or another node asks
      r.action = GuardAction::ANSWER;
      r.answer = 2;
      r.reply = g.q;
      return r;
    }
    return g.kind == GuardLine::Kind::GRANT ? grant(g, s, nowMs) : closeAsk(g, s);
  }
  DownQuery q;
  if (parseDownQuery(line, q)) {
    if (fromGuard(sender)) foreignStop_ = false;
    return r;
  }
  LiftCmd c;
  if (!parseLift(line, c)) return r;
  if (c.cmd == Cmd::STOP || c.cmd == Cmd::DOWN || c.cmd == Cmd::FAN_OFF) {
    endFrom(sender, nowMs);
    // Fix 2, guard on or off: a mesh #HLD while lowering is not run again, since
    // moveDown would reset the stall baseline and the move timeout
    if (c.cmd == Cmd::DOWN && sender != 0 && s.state == State::MOVING_DOWN) r.action = GuardAction::RUN_END_ONLY;
    return r;
  }
  // The gate: from the mesh, a bare #HLF1 never runs, and an upward start runs
  // only from the guard node while a permission is live. A refusal changes nothing.
  if (guard_ != 0 && sender != 0) {
    bool mayRise = fromGuard(sender) && permN(nowMs) != 0;
    if (c.cmd == Cmd::FAN_ON || (isUpward(c, s) && !mayRise)) r.action = GuardAction::REFUSE;
  }
  return r;
}

}  // namespace lift
