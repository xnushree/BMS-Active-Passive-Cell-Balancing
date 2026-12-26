// bms_combined_realcells.ino - 4S BMS: monitor, passive balancing or active balancing, chosen over serial.
// Same control logic as bms_combined.ino, ported to the real-cell wiring.
//
// Hardware:
//   Arduino Mega 2560, ADS1115 (I2C 0x48, ADDR = GND, SDA = 20, SCL = 21)
//   ADS1115 A0..A3 = cumulative nodes B1..B4 through 33k/10k dividers + 10k series (single-ended)
//   Passive: relays K1..K4 on D22..D25 (active-LOW), 120 ohm / 1 W bleed resistor per cell
//   Active : relays K5..K10 on D26..D31 (active-LOW), 3 x 470 uF flying caps + 10 ohm each
//            FC1 between cells 1-2 (K5 = FC+, K6 = FC-), FC2 between cells 2-3 (K7/K8),
//            FC3 between cells 3-4 (K9/K10)
//   Temperature: 2 x LM35 analog sensors, T1 = A4 and T2 = A5
//   Buzzer D8, fault LED D13
//
// Serial commands at 9600 baud (send with newline; upper or lower case):
//   p / passive   start passive balancing
//   a / active    start active balancing
//   o / off       monitor only, all balancing outputs off
//   s / stop      emergency stop (latched like a fault)
//   r / reset     clear a latched fault or stop once readings are back in range
//   c / cal       print ADS pin voltages and node voltages B1..B4 (for calibration)
//   h / ?         print help and current state
//
// One table row per second, with a header every 20 rows and after a mode change or fault.
// Lines starting with '#' are messages, not data.
// Columns:
//   t(s)     seconds since power-up
//   Mode     OFF, PASSIVE, ACTIVE
//   Phase    IDLE (nothing to do / off), RUN (balancing), REST (outputs off, letting voltages settle)
//   V1..V4   cell voltages (V)         Pack  sum of the four cells (V)       dV  max - min cell (mV)
//   T1..T4   temperatures (C), "--" when not measured
//   Bleed    B = that cell's bleed relay was on during the second before the row
//   Caps     F = that flying capacitor (cells 1-2, 2-3, 3-4) was shuttling during that second
//   Shuttles completed flying-capacitor cycles
//   Status   OK, WARN, FAULT           Fault  NONE, OV, UV, OT, TSENSOR, ADC, STOP
//
// Every row describes the second that just ended: the outputs shown were applied while it was measured.
//
// CALIBRATE FIRST: cell voltages are differences of node voltages, and divider tolerance gives
// several tenths of a percent of gain error per node (tens of mV at B4). With gain[] = 1.0 send 'c',
// measure B1..B4 against B0 with a multimeter, then set gain[i] = multimeter / node value shown.

#include <Arduino.h>
#include <Wire.h>

// DH11 temperature sensor connected to digital input 28.
const uint8_t TEMP_PINS[2] = {A4, A5};
const float ADC_REFERENCE_V = 5.0;  // Arduino Mega default analog reference

// ============================================================================ pins
const uint8_t BUZZER_PIN  = 8;
const uint8_t LED_FAULT   = 13;
const uint8_t BLEED_RELAYS[4] = {22, 23, 24, 25};   // K1..K4: bleed cell 1..4
const uint8_t FC_P[3] = {26, 28, 30};               // K5, K7, K9  (FC+ side)
const uint8_t FC_N[3] = {27, 29, 31};               // K6, K8, K10 (FC- side)
const uint8_t RELAY_FIRST = 22, RELAY_LAST = 31;
const uint8_t RELAY_ON  = LOW;    // relay boards are active-LOW
const uint8_t RELAY_OFF = HIGH;

// ============================================================================ measurement
const uint8_t  ADS_ADDR = 0x48;
const float    ADS_LSB  = 0.000125;                 // V per count at +/-4.096 V (GAIN_ONE)
const uint16_t ADS_CFG  = 0x8000 | 0x0200 | 0x0100 | 0x00A0 | 0x0003;  // OS, +/-4.096 V, single-shot, 250 SPS, comparator off
const float    DIV = (33.0 + 10.0) / 10.0;          // 4.3: node voltage / ADS pin voltage
float gain[4] = {1.0, 1.0, 1.0, 1.0};               // per-node calibration against a multimeter
float offs[4] = {0.0, 0.0, 0.0, 0.0};
const uint8_t N_AVG = 4;                            // ADS samples averaged per channel (~100 ms per reading)

// ============================================================================ protection
const float V_FAULT_HIGH = 4.50;  // per cell: set to your cell's rated maximum charge voltage
const float V_FAULT_LOW  = 2.80;
const float T_WARN       = 55.0;  // balancing pauses above this
const float T_FAULT      = 60.0;
const float V_BAL_MIN    = 3.30;  // no balancing when any cell is below this
const uint8_t T_FAIL_LIMIT  = 2;  // consecutive failed temperature reads before a fault
const uint8_t FAULT_CONFIRM = 3;  // consecutive bad rows (seconds) before a fault latches
const uint16_t UV_GRACE_MS  = 2000; // ignore undervoltage right after power-up

// ============================================================================ balancing
const float DV_ON_MV       = 15.0;   // start when the difference is above this
const float DV_OFF_MV      = 10.0;   // stop when it is at or below this
const float DV_PAIR_MAX_MV = 700.0;  // active: refuse to shuttle a pair this far apart
const float JUMP_WARN_MV   = 30.0;   // rested reading moved this much in one step -> WARN (loose wire?)

const uint8_t PASSIVE_RUN_S  = 10;   // 10 s bleed, 5 s rest
const uint8_t PASSIVE_REST_S = 5;
const uint8_t ACTIVE_RUN_S   = 30;
const uint8_t ACTIVE_REST_S  = 5;
const uint8_t SETTLE_S       = 3;    // outputs off this long before a reading counts as rested
const uint16_t FC_DWELL_MS   = 100;  // flying-cap dwell per position (tau = 10 ohm * 470 uF = 4.7 ms)
const uint8_t  SWITCH_GAP_MS = 10;   // skew between the two relays of one flying cap
const uint32_t LOG_PERIOD_MS = 1000;

// ============================================================================ state
enum Mode  : uint8_t { M_OFF, M_PASSIVE, M_ACTIVE };
enum Phase : uint8_t { P_IDLE, P_RUN, P_REST };
const char* const MODE_STR[]  = {"OFF", "PASSIVE", "ACTIVE"};
const char* const PHASE_STR[] = {"IDLE", "RUN", "REST"};

uint8_t tCount = 2;
uint8_t tFailCount = 0;

Mode  mode  = M_OFF;
Phase phase = P_IDLE;
uint8_t phaseSec = 0;
uint8_t quietSec = 0;

float v[4] = {0, 0, 0, 0};          // latest valid cell voltages
float pinV[4], nodeV[4];            // latest ADS pin voltages and calibrated node voltages
bool  adcOk = true;

bool sel[4]      = {false, false, false, false};  // passive: cells chosen at the last rested decision
bool bleedOut[4] = {false, false, false, false};  // passive: relays actually on
bool pairSel[3]  = {false, false, false};         // active: flying caps chosen at the last rested decision
bool scRunning   = false;                         // active: relays actually shuttling
bool fcUp        = false;                         // flying caps on cell k+1 (true) or cell k (false)
uint32_t lastFlip = 0;
uint32_t shuttles = 0;

bool faultLatched = false;
const char* faultCode = "NONE";
bool conditionsOk = true;
uint8_t badCount = 0;

bool  havePrev = false;
float vPrev[4];

uint32_t startMs = 0;
uint8_t  rowCount = 0;              // rows printed since the table header
uint32_t nextTick = 0;

char cmdBuf[24];
uint8_t cmdLen = 0;

// ============================================================================ ADS1115
bool adsReadRaw(uint8_t ch, int16_t &raw) {
  uint16_t cfg = ADS_CFG | ((uint16_t)(0x04 | ch) << 12);   // MUX 100..111 = AINch vs GND
  Wire.beginTransmission(ADS_ADDR);
  Wire.write((uint8_t)0x01);                                // config register
  Wire.write((uint8_t)(cfg >> 8));
  Wire.write((uint8_t)(cfg & 0xFF));
  if (Wire.endTransmission() != 0) return false;

  delayMicroseconds(4200);                                  // 250 SPS = 4 ms per conversion
  bool done = false;
  for (uint8_t t = 0; t < 20 && !done; t++) {               // poll the OS bit
    Wire.beginTransmission(ADS_ADDR);
    Wire.write((uint8_t)0x01);
    if (Wire.endTransmission() != 0) return false;
    if (Wire.requestFrom(ADS_ADDR, (uint8_t)2) != 2) return false;
    uint8_t hi = Wire.read();
    uint8_t lo = Wire.read();
    (void)lo;
    if (hi & 0x80) done = true; else delayMicroseconds(300);
  }
  if (!done) return false;

  Wire.beginTransmission(ADS_ADDR);
  Wire.write((uint8_t)0x00);                                // conversion register
  if (Wire.endTransmission() != 0) return false;
  if (Wire.requestFrom(ADS_ADDR, (uint8_t)2) != 2) return false;
  uint8_t hi = Wire.read();
  uint8_t lo = Wire.read();
  raw = (int16_t)(((uint16_t)hi << 8) | lo);
  return true;
}

// ============================================================================ outputs
inline void relay(uint8_t pin, bool on) { digitalWrite(pin, on ? RELAY_ON : RELAY_OFF); }

void applyBleed() {
  for (uint8_t i = 0; i < 4; i++)
    relay(BLEED_RELAYS[i], bleedOut[i] && !faultLatched);
}

// Flip all selected flying caps between cell k (relays off) and cell k+1 (relays on).
// The two relays of a cap cannot switch simultaneously, so one is moved first. The order makes
// the intermediate state short the cap on the shared node through its 10 ohm (never across two cells):
//   going up   (to cell k+1): FC- (K6/K8/K10) first, then FC+ (K5/K7/K9)
//   going down (to cell k)  : FC+ first, then FC-
void fcStep() {
  fcUp = !fcUp;
  const uint8_t *first  = fcUp ? FC_N : FC_P;
  const uint8_t *second = fcUp ? FC_P : FC_N;
  for (uint8_t k = 0; k < 3; k++) if (pairSel[k]) relay(first[k], fcUp);
  delay(SWITCH_GAP_MS);
  for (uint8_t k = 0; k < 3; k++) if (pairSel[k]) relay(second[k], fcUp);
  if (!fcUp) shuttles++;                                    // a full shuttle = down -> up -> down
}

void scStart() {
  fcUp = false;
  lastFlip = millis();
  scRunning = true;
}

// Return every flying cap to its own cell. A cap may be sitting on cell k+1, so release FC+ first:
// it is then shorted on the shared node through its 10 ohm, never across two cells.
void scStop() {
  for (uint8_t k = 0; k < 3; k++) relay(FC_P[k], false);
  delay(SWITCH_GAP_MS);
  for (uint8_t k = 0; k < 3; k++) relay(FC_N[k], false);
  fcUp = false;
  scRunning = false;
}

void outputsOff() {
  for (uint8_t i = 0; i < 4; i++) bleedOut[i] = false;
  applyBleed();
  scStop();
}

void clearSelection() {
  for (uint8_t i = 0; i < 4; i++) sel[i] = false;
  for (uint8_t k = 0; k < 3; k++) pairSel[k] = false;
}

// Called as often as possible from loop(): steps the flying caps every FC_DWELL_MS.
void serviceRelays() {
  if (!scRunning) return;
  uint32_t now = millis();
  if (now - lastFlip >= FC_DWELL_MS) {
    lastFlip = now;
    fcStep();
  }
}

// ============================================================================ measurement
// Reads nodes B1..B4 (single-ended) and turns them into cell voltages. Returns false on an I2C
// failure and leaves the previous values untouched.
bool readCells() {
  int32_t acc[4] = {0, 0, 0, 0};
  for (uint8_t n = 0; n < N_AVG; n++) {
    for (uint8_t ch = 0; ch < 4; ch++) {
      int16_t r;
      if (!adsReadRaw(ch, r)) return false;
      acc[ch] += r;
    }
    serviceRelays();             // keep relay timing while the ADC is busy
  }
  for (uint8_t i = 0; i < 4; i++) {
    pinV[i]  = (acc[i] / (float)N_AVG) * ADS_LSB;
    nodeV[i] = gain[i] * (pinV[i] * DIV) + offs[i];
  }
  v[0] = nodeV[0];
  for (uint8_t i = 1; i < 4; i++) v[i] = nodeV[i] - nodeV[i - 1];
  return true;
}

// Read two LM35 sensors. LM35 output is 10 mV per degree Celsius.
// T3 and T4 are unused and remain -- in the serial table.
// An ADC value very close to either rail is treated as a likely wiring/sensor fault.
bool readTemps(float t[4]) {
  bool fail = false;

  for (uint8_t i = 0; i < 4; i++) t[i] = -127.0;

  for (uint8_t i = 0; i < 2; i++) {
    uint16_t raw = analogRead(TEMP_PINS[i]);

    if (raw <= 2 || raw >= 1021) {
      fail = true;
    } else {
      float voltage = raw * (ADC_REFERENCE_V / 1023.0);
      t[i] = voltage * 100.0;
    }

    serviceRelays();
  }

  return fail;
}

// ============================================================================ faults and modes
void tripFault(const char* code) {
  faultLatched = true;
  faultCode = code;
  outputsOff();
  clearSelection();
  mode = M_OFF;
  phase = P_IDLE;
  phaseSec = 0;
  rowCount = 0;
  digitalWrite(LED_FAULT, HIGH);
  digitalWrite(BUZZER_PIN, HIGH);
  Serial.print(F("# FAULT "));
  Serial.print(code);
  Serial.println(F(": all balancing off. Fix the cause then send r"));
}

void setMode(Mode m) {
  if (faultLatched) {
    Serial.print(F("# refused: fault latched ("));
    Serial.print(faultCode);
    Serial.println(F("). Send r first"));
    return;
  }
  outputsOff();
  clearSelection();
  mode = m;
  phase = (m == M_OFF) ? P_IDLE : P_REST;   // always start with a rest so the first decision is clean
  phaseSec = 0;
  rowCount = 0;
  Serial.print(F("# mode -> "));
  Serial.println(MODE_STR[m]);
}

void printHelp() {
  Serial.println(F("# commands: p=passive  a=active  o=off  s=stop  r=reset  c=calibration  h=help"));
  Serial.print(F("# mode "));       Serial.print(MODE_STR[mode]);
  Serial.print(F("  phase "));      Serial.print(PHASE_STR[phase]);
  Serial.print(F("  fault "));      Serial.print(faultLatched ? faultCode : "NONE");
  Serial.print(F("  temp sensors ")); Serial.println(tCount);
}

void printCal() {
  Serial.println(F("# calibration: gain[i] = multimeter (Bi vs B0) / node value below"));
  for (uint8_t i = 0; i < 4; i++) {
    Serial.print(F("# B")); Serial.print(i + 1);
    Serial.print(F("  ads pin ")); Serial.print(pinV[i], 4);
    Serial.print(F(" V  node ")); Serial.print(nodeV[i], 4); Serial.println(F(" V"));
  }
}

void handleCommand(char* c) {
  for (char* p = c; *p; p++) *p = tolower(*p);
  if (!strcmp(c, "p") || !strcmp(c, "passive")) setMode(M_PASSIVE);
  else if (!strcmp(c, "a") || !strcmp(c, "active")) setMode(M_ACTIVE);
  else if (!strcmp(c, "o") || !strcmp(c, "off") || !strcmp(c, "m") || !strcmp(c, "monitor")) setMode(M_OFF);
  else if (!strcmp(c, "s") || !strcmp(c, "stop")) tripFault("STOP");
  else if (!strcmp(c, "r") || !strcmp(c, "reset")) {
    if (!faultLatched) Serial.println(F("# nothing to reset"));
    else if (!conditionsOk) Serial.println(F("# reset refused: readings still out of range"));
    else {
      faultLatched = false;
      faultCode = "NONE";
      badCount = 0;
      digitalWrite(BUZZER_PIN, LOW);
      digitalWrite(LED_FAULT, LOW);
      Serial.println(F("# fault cleared, mode OFF. Send p or a to start"));
    }
  }
  else if (!strcmp(c, "c") || !strcmp(c, "cal")) printCal();
  else if (!strcmp(c, "h") || !strcmp(c, "?") || !strcmp(c, "help")) printHelp();
  else if (c[0]) { Serial.print(F("# unknown command: ")); Serial.println(c); }
}

void handleSerial() {
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\n' || ch == '\r') {
      cmdBuf[cmdLen] = 0;
      if (cmdLen) handleCommand(cmdBuf);
      cmdLen = 0;
    } else if (cmdLen < sizeof(cmdBuf) - 1) {
      cmdBuf[cmdLen++] = ch;
    }
  }
}

// ============================================================================ control
// Uses a rested reading. Returns true when there is balancing work to do.
bool decide(const float vc[4], float vmin, float spread, float tmax, bool &warn) {
  
if (tmax > T_WARN || vmin < V_BAL_MIN) { warn = false; clearSelection(); return false; }

  if (mode == M_PASSIVE) {
    bool any = false;
    for (uint8_t i = 0; i < 4; i++) {
      float d = (vc[i] - vmin) * 1000.0;
      if (d > DV_ON_MV) sel[i] = true;
      else if (d <= DV_OFF_MV) sel[i] = false;
      any |= sel[i];
    }
    return any;
  }

  // Active: each flying cap works on its own pair of neighbouring cells.
  bool any = false;
  for (uint8_t k = 0; k < 3; k++) {
    float d = fabs(vc[k] - vc[k + 1]) * 1000.0;
    if (d > DV_PAIR_MAX_MV) { warn = true; pairSel[k] = false; continue; }
    if (d > DV_ON_MV) pairSel[k] = true;
    else if (d <= DV_OFF_MV) pairSel[k] = false;
    any |= pairSel[k];
  }
  return any;
}

void startRun() {
  phase = P_RUN;
  phaseSec = 0;
  if (mode == M_PASSIVE) {
    for (uint8_t i = 0; i < 4; i++) bleedOut[i] = sel[i];
    applyBleed();
  } else {
    scStart();
  }
}

bool control(const float vc[4], float vmin, float spread, float tmax, bool rested) {
  bool warn = false;
  if (mode == M_OFF) { phase = P_IDLE; return false; }

  uint8_t runLen  = (mode == M_PASSIVE) ? PASSIVE_RUN_S  : ACTIVE_RUN_S;
  uint8_t restLen = (mode == M_PASSIVE) ? PASSIVE_REST_S : ACTIVE_REST_S;

  switch (phase) {
    case P_RUN:
      if (tmax > T_WARN || vmin < V_BAL_MIN) {          // stop early, do not wait for the cycle
        warn = false;
        outputsOff();
        phase = P_REST; phaseSec = 0;
      } else if (++phaseSec >= runLen) {
        outputsOff();
        phase = P_REST; phaseSec = 0;
      }
      break;
    case P_REST:
      if (++phaseSec >= restLen) {
        phaseSec = 0;
        if (rested && decide(vc, vmin, spread, tmax, warn)) startRun();
        else phase = P_IDLE;
      }
      break;
    case P_IDLE:
      if (rested && decide(vc, vmin, spread, tmax, warn)) startRun();
      break;
  }
  return warn;
}

// ============================================================================ table output
void padStr(const char *str, uint8_t w) {
  Serial.print(str);
  for (uint8_t n = strlen(str); n < w; n++) Serial.print(' ');
}

void num(float x, uint8_t w, uint8_t d) {
  char b[20];
  dtostrf(x, w, d, b);
  Serial.print(b);
  Serial.print(' ');
}

void printHeader() {
  Serial.println();
  Serial.println(F(" t(s) Mode    Phase  V1(V)  V2(V)  V3(V)  V4(V) Pack(V)  dV(mV) T1(C) T2(C) T3(C) T4(C) Bleed Caps Shuttles Status Fault"));
  for (uint8_t i = 0; i < 120; i++) Serial.print('-');
  Serial.println();
}

void printRow(uint32_t sec, const char* modeS, const char* phaseS, float pack, float spread,
              const float t[4], const bool b[4], const bool p[3], const char* status) {
  if (rowCount == 0) printHeader();
  num((float)sec, 5, 0);
  padStr(modeS, 7);  Serial.print(' ');
  padStr(phaseS, 5); Serial.print(' ');
  for (uint8_t i = 0; i < 4; i++) num(v[i], 6, 3);
  num(pack, 7, 3);
  num(spread, 7, 1);
  for (uint8_t i = 0; i < 4; i++) {
    if (t[i] > -100.0) num(t[i], 5, 1);
    else Serial.print(F("   -- "));
  }
  for (uint8_t i = 0; i < 4; i++) Serial.print(b[i] ? 'B' : '.');
  Serial.print(F("  "));
  for (uint8_t k = 0; k < 3; k++) Serial.print(p[k] ? 'F' : '.');
  Serial.print(F("  "));
  num((float)shuttles, 8, 0);
  padStr(status, 6); Serial.print(' ');
  Serial.println(faultLatched ? faultCode : "NONE");
  if (++rowCount >= 20) rowCount = 0;                      // repeat the header every 20 rows
}

// ============================================================================ one row per second
void tick() {
  // what was applied during the second that just ended
  Mode  modeLog  = mode;
  Phase phaseLog = phase;
  bool  bLog[4];
  bool  anyOut = scRunning;
  for (uint8_t i = 0; i < 4; i++) { bLog[i] = bleedOut[i]; anyOut |= bleedOut[i]; }
  bool scLog = scRunning;
  bool pLog[3];
  for (uint8_t k = 0; k < 3; k++) pLog[k] = scLog && pairSel[k];
  if (anyOut) quietSec = 0; else if (quietSec < 255) quietSec++;
  bool rested = quietSec >= SETTLE_S;

  adcOk = readCells();
  float pack = 0, vmin = 99.0, vmax = -99.0;
  for (uint8_t i = 0; i < 4; i++) {
    pack += v[i];
    if (v[i] < vmin) vmin = v[i];
    if (v[i] > vmax) vmax = v[i];
  }
  float spread = (vmax - vmin) * 1000.0;

  float t[4];
  bool tFail = readTemps(t);
  tFailCount = tFail ? (tFailCount < 255 ? tFailCount + 1 : 255) : 0;
  float tmax = -100.0;
  for (uint8_t i = 0; i < 4; i++) if (t[i] > tmax) tmax = t[i];

  bool warn = false;
  if (adcOk && rested) {
    if (havePrev)
      for (uint8_t i = 0; i < 4; i++)
        if (fabs(v[i] - vPrev[i]) * 1000.0 > JUMP_WARN_MV) warn = true;
    for (uint8_t i = 0; i < 4; i++) vPrev[i] = v[i];
    havePrev = true;
  }
  if (tmax > T_WARN) warn = true;

  const char* f = NULL;
  if (!adcOk)                                              f = "ADC";
  else if (vmax > V_FAULT_HIGH)                            f = "OV";
  else if (vmin < V_FAULT_LOW && millis() > UV_GRACE_MS)   f = "UV";
  conditionsOk = (f == NULL);
  if (f) { if (badCount < 255) badCount++; } else badCount = 0;
  if (f && badCount >= FAULT_CONFIRM && !faultLatched) tripFault(f);

  if (!faultLatched) {
    if (!adcOk) {                                          // no valid reading: do not balance blindly
      outputsOff();
      clearSelection();
      if (mode != M_OFF) { phase = P_REST; phaseSec = 0; }
      warn = true;
    } else {
      warn |= control(v, vmin, spread, tmax, rested);
    }
  }

  if (faultLatched) {
    digitalWrite(LED_FAULT, HIGH);
    digitalWrite(BUZZER_PIN, HIGH);
  } else {
    digitalWrite(LED_FAULT, warn ? HIGH : LOW);
    digitalWrite(BUZZER_PIN, LOW);
  }
  const char* status = faultLatched ? "FAULT" : (warn ? "WARN" : "OK");

  uint32_t now = millis();
  printRow((now - startMs) / 1000, MODE_STR[modeLog], PHASE_STR[phaseLog], pack, spread, t, bLog, pLog, status);
}

// ============================================================================ setup / loop
void setup() {
  for (uint8_t p = RELAY_FIRST; p <= RELAY_LAST; p++) {     // inactive level first: no relay glitch at reset
    digitalWrite(p, RELAY_OFF);
    pinMode(p, OUTPUT);
  }
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(LED_FAULT, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);
  digitalWrite(LED_FAULT, LOW);

  Serial.begin(9600);

  Wire.begin();
#ifdef WIRE_HAS_TIMEOUT
  Wire.setWireTimeout(3000, true);                          // never hang on a stuck I2C bus
#endif
  Wire.beginTransmission(ADS_ADDR);
  if (Wire.endTransmission() != 0) {
    Serial.println(F("# ERROR: ADS1115 not found at 0x48 (check SDA 20, SCL 21, VDD, ADDR = GND)"));
    while (1) { digitalWrite(LED_FAULT, !digitalRead(LED_FAULT)); delay(200); }
  }

  analogReference(DEFAULT);
  Serial.println(F("# LM35 temperature sensors enabled: T1=A4, T2=A5; T3/T4 unused"));

  Serial.println(F("# BMS combined firmware (real cells). Starts in OFF (monitor only)."));
  printHelp();

  startMs = millis();
  nextTick = startMs + LOG_PERIOD_MS;
}

void loop() {
  handleSerial();
  serviceRelays();
  uint32_t now = millis();
  if ((int32_t)(now - nextTick) >= 0) {
    nextTick += LOG_PERIOD_MS;
    if ((int32_t)(now - nextTick) >= 0) nextTick = now + LOG_PERIOD_MS;  // fell behind: resync
    tick();
  }
}