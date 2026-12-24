// Stands in for the Arduino core (esp32) in the host tests: see LiftWorld.h.
#ifndef FAKE_ARDUINO_H
#define FAKE_ARDUINO_H
#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <string>
#include "LiftWorld.h"
#include "freertos/FreeRTOS.h"

#define HIGH 1
#define LOW 0
#define OUTPUT 3
#define INPUT_PULLUP 5
#define DEC 10
#define HEX 16
#define F(text) (text)
#define constrain(x, lo, hi) ((x) < (lo) ? (lo) : ((x) > (hi) ? (hi) : (x)))
using std::abs;
using std::max;
using std::min;

inline uint32_t millis() { return world.ms; }   // 32 bits, as on the ESP32
inline void delay(uint32_t ms) { world.run(ms); }
inline void pinMode(uint8_t, uint8_t) {}
inline void digitalWrite(uint8_t pin, uint8_t v) { world.pin[pin] = v; }
inline int  digitalRead(uint8_t pin) { return world.read(pin); }

class String : public std::string {
 public:
  String(const char* s = "") : std::string(s) {}
};

class Print {
 public:
  virtual ~Print() = default;
  virtual size_t write(uint8_t c) = 0;
  virtual size_t write(const uint8_t* b, size_t n) { for (size_t i = 0; i < n; i++) write(b[i]); return n; }
  size_t print(const char* s) { return write((const uint8_t*)s, strlen(s)); }
  size_t print(char c) { return write((uint8_t)c); }
  size_t print(long long v, int base = DEC) { return printf(base == HEX ? "%llX" : "%lld", v); }
  size_t print(int v, int base = DEC) { return print((long long)v, base); }
  size_t print(long v, int base = DEC) { return print((long long)v, base); }
  size_t print(unsigned v, int base = DEC) { return print((long long)v, base); }
  size_t print(unsigned long v, int base = DEC) { return print((long long)v, base); }
  size_t print(unsigned char v, int base = DEC) { return print((long long)v, base); }
  size_t println() { return print("\r\n"); }
  template <class T> size_t println(T v) { size_t n = print(v); return n + println(); }
  size_t printf(const char* fmt, ...) {
    char out[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(out, sizeof(out), fmt, ap);
    va_end(ap);
    return print(out);
  }
};

class HardwareSerial : public Print {
 public:
  void begin(unsigned long) {}
  void flush() {}
  int  available() { return (int)world.typed.size(); }
  int  read() {
    if (world.typed.empty()) return -1;
    char c = world.typed[0];
    world.typed.erase(0, 1);
    return (uint8_t)c;
  }
  size_t write(uint8_t c) override { world.printed += (char)c; return 1; }
};
inline HardwareSerial Serial;

struct EspClass {
  [[noreturn]] void restart() { world.restarted = true; throw Restarted{}; }
};
inline EspClass ESP;

#endif
