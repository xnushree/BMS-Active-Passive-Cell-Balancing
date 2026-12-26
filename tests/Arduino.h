// Minimal host stand-in for the Arduino API, only what the sketch uses.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <math.h>
#include <functional>
#define HIGH 1
#define LOW 0
#define OUTPUT 1
#define DEFAULT 1
#define F(x) x
enum { A4 = 58, A5 = 59 };
static uint32_t g_ms = 0;
static uint8_t g_pin[70];
static int g_analog = 60;                       // raw LM35 reading
static std::function<void()> g_onDelay;
inline uint32_t millis() { return g_ms; }
inline void delay(uint32_t d) { if (g_onDelay) g_onDelay(); g_ms += d; }
inline void delayMicroseconds(unsigned) {}
inline void pinMode(uint8_t, uint8_t) {}
inline void digitalWrite(uint8_t p, uint8_t v) { g_pin[p] = v; }
inline int digitalRead(uint8_t p) { return g_pin[p]; }
inline int analogRead(uint8_t) { return g_analog; }
inline void analogReference(int) {}
inline char* dtostrf(double x, int w, int d, char* b) { snprintf(b, 20, "%*.*f", w, d, x); return b; }
struct SerialStub {
  void begin(long) {} int available() { return 0; } int read() { return -1; }
  template <class... T> void print(T...) {} template <class... T> void println(T...) {}
};
static SerialStub Serial;
