// Fake ADS1115: returns counts that correspond to the node voltages in g_node[].
#pragma once
#include <stdint.h>
static float g_node[4] = {4.0f, 8.0f, 12.0f, 16.0f};
struct WireStub {
  uint8_t ch = 0, reg = 0, n = 0, buf[3], out[2], i = 0;
  void begin() {} void beginTransmission(uint8_t) { n = 0; }
  void write(uint8_t b) { if (n < 3) buf[n++] = b; }
  uint8_t endTransmission() {
    if (n) reg = buf[0];
    if (n == 3) ch = (buf[1] >> 4) & 3;
    return 0;
  }
  uint8_t requestFrom(uint8_t, uint8_t q) {
    i = 0;
    int raw = (int)(g_node[ch] / 4.3f / 0.000125f + 0.5f);
    if (reg == 1) { out[0] = 0x80; out[1] = 0; } else { out[0] = raw >> 8; out[1] = raw & 0xFF; }
    return q;
  }
  uint8_t read() { return out[i++]; }
};
static WireStub Wire;
