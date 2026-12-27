// Host tests: compile the unmodified sketch against the stubs and check its behaviour.
// Tests named KNOWN_ISSUE_* pass while a documented defect (docs/KNOWN_ISSUES.md) is still present.
#include "Arduino.h"
#include "Wire.h"
#include "../firmware/bms_combined_realcells/bms_combined_realcells.ino"
#include <cassert>

static void reset() { faultLatched = false; faultCode = "NONE"; badCount = 0; clearSelection(); setMode(M_OFF); g_analog = 60; }
static bool dec(float a, float b, float c, float d) {
  float x[4] = {a, b, c, d}; bool warn = false;
  float mn = fminf(fminf(a, b), fminf(c, d));
  return decide(x, mn, 0, 25, warn);
}

void passive_hysteresis() {
  reset(); mode = M_PASSIVE;
  dec(3.800f, 3.812f, 3.800f, 3.820f); assert(!sel[1] && sel[3]);
  dec(3.800f, 3.812f, 3.800f, 3.812f); assert(!sel[1] && sel[3]);   // 12 mV: hold state
  dec(3.800f, 3.800f, 3.800f, 3.809f); assert(!sel[3]);
}
void low_cell_blocks_balancing() { reset(); mode = M_PASSIVE; assert(!dec(3.29f, 4.0f, 4.0f, 4.0f)); }
void overvoltage_latches_after_three_rows() {
  reset(); g_node[3] = 16.6f;                                        // cell 4 = 4.6 V
  tick(); tick(); assert(!faultLatched); tick(); assert(faultLatched && !strcmp(faultCode, "OV"));
  g_node[3] = 16.0f;
}
void relay_sequence_never_spans_two_cells() {
  reset(); for (int k = 0; k < 3; k++) pairSel[k] = true; scStart();
  g_onDelay = [] { for (int k = 0; k < 3; k++) assert(!(g_pin[FC_P[k]] == RELAY_ON && g_pin[FC_N[k]] == RELAY_OFF)); };
  for (int i = 0; i < 10; i++) fcStep();
  g_onDelay = nullptr;
}
void KNOWN_ISSUE_gap_state_shorts_flying_cap() {
  reset(); pairSel[0] = true; scStart();
  int shorted = 0;
  g_onDelay = [&] { shorted += (g_pin[FC_N[0]] == RELAY_ON) != (g_pin[FC_P[0]] == RELAY_ON); };
  fcStep(); fcStep();
  g_onDelay = nullptr;
  assert(shorted == 2 && SWITCH_GAP_MS == 10);
}
void KNOWN_ISSUE_no_overtemperature_or_sensor_fault() {
  reset(); g_analog = 200;                                           // about 98 C
  for (int i = 0; i < 10; i++) tick();
  assert(!faultLatched);
  reset(); g_analog = 0;                                             // open / shorted sensor
  for (int i = 0; i < 10; i++) tick();
  assert(!faultLatched);
}

int main() {
  g_ms = 5000;
#define RUN(t) t(); puts("PASS " #t)
  RUN(passive_hysteresis);
  RUN(low_cell_blocks_balancing);
  RUN(overvoltage_latches_after_three_rows);
  RUN(relay_sequence_never_spans_two_cells);
  RUN(KNOWN_ISSUE_gap_state_shorts_flying_cap);
  RUN(KNOWN_ISSUE_no_overtemperature_or_sensor_fault);
}
