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

}  // namespace lift
