# Engineering audit

Comparison of the firmware, paper, slides and log. "Verified" means checked by code reading, host test or script. "Analysis" means derived from the circuit and still needs a measurement. The firmware has **not** been modified.

## Critical

### 1. Gap state discharges the flying capacitor (sequence verified, effect by analysis)
`fcStep()` moves one relay, waits `SWITCH_GAP_MS = 10`, then moves the other. In between, both capacitor terminals sit on the shared node, closing a loop through 10 Ω. With τ = 4.7 ms, only e^(−10/4.7) ≈ 12 % of the capacitor voltage survives.

For cells 4 and 3 at 4.272 V and 3.786 V and 4.86 shuttles/s:

| | Upper cell loses | Lower cell gains |
|---|---|---|
| No gap discharge | 1.11 mA | +1.11 mA |
| 10 ms gap | 8.73 mA | **−7.49 mA** (it is drained) |

The spread would still shrink, but by dissipating energy, not by moving it to the lower cell. This affects the paper's Req ≈ 440 Ω and 1.1 mA estimate and its statement that active balancing conserves charge. The rested data change too little to confirm or reject the model. Contact timing also differs from the commanded gap.

**Check:** scope one capacitor during switching. **Fix:** open both terminals before closing either, for example with one DPDT relay per capacitor or separate switches with dead time. Shortening the delay alone is not reliable with mechanical relays.

### 2. No over-temperature or sensor fault (verified by test)
`T_FAULT` and `T_FAIL_LIMIT` are declared but never used. Above 55 °C balancing is only blocked, with a WARN. A failed sensor reads −127 °C and triggers nothing. The paper's abstract lists over-temperature protection.

### 3. Divider current unbalances the pack (analysis)
Each 43 kΩ divider draws from all cells below its node. At the logged voltages cells 1 to 4 supply about 0.93, 0.84, 0.65 and 0.38 mA while SW1 is closed. This is comparable to the ideal active balancing current, and it continues in OFF and FAULT.

## Paper versus firmware or log

| # | Finding | Status |
|---|---|---|
| 4 | Bleed resistor: paper says 100 Ω, firmware header says 120 Ω / 1 W. At 120 Ω the current is about 34 mA (not 40) and the estimated energy about 53 J (not 63). Measure the fitted part. | Verified mismatch |
| 5 | Active RUN is stated as 30 s. Gaps in the log and the shuttle counter indicate roughly 2–7 s. A 30 s build would not produce this log. | Verified |
| 6 | "About 61 s of RUN time" matches 291 shuttles since power-up. Between t = 22 and 116 s there were 257, about 53 s. | Verified |
| 7 | The paper says 10 WARN rows fall at the end of RUN phases. This sketch cannot raise a jump warning on a RUN row. The RUN rows were not supplied. | Verified in code |
| 8 | Table III rows t = 12–87 and Table IV row t = 22 are not in the supplied log. The log has no temperature columns, so temperatures and RUN-phase ΔV ranges cannot be checked. | Unverifiable |
| 9 | Cells 1 and 2 changed by 2 mV or less while selected for bleeding, but cell 4 fell 19 mV. The paper notes this without explaining it. Measure each bleed current. | Unexplained |

All table rows that do overlap the log match it exactly.

## Firmware quality

- `gain[]` is 1.0 and `offs[]` 0, so no calibration is stored in this build. Cell values are differences of nodes and can be off by tens of mV.
- A comment mentions a DH11 on pin 28. The code uses LM35s on A4 and A5, and D28 drives a relay.
- The header refers to `bms_combined.ino`, which is not included.
- `decide()` has an unused `spread` argument (the only warning with `-Wall -Wextra`).
- The stop function is a serial command only, with no hardware emergency stop.
- UV, OV and jump checks use loaded readings during RUN, except the jump check, which is rested only.
- Active mode switches mechanical relays about five times per second per capacitor. Check the rated electrical life.

## Slides

- Some team identifiers on slide 1 do not match the paper.
- The slides plan a no-balancing baseline, repeat trials and calibration error analysis. None of these data were supplied.
- The ΔV-versus-time chart on slide 7 is an illustration of expected behaviour, not a measurement.
- An LCD appears in the slide 5 diagram. The firmware has no LCD support.

## A second sketch

A different "capacitor emulator" sketch (direct A0–A3 analog reads, 10 kΩ bleed, 12 mV threshold) was also seen in the material provided, but not as a separate file, so it is not included. It must **never** be used on a real 4S pack without dividers: node voltages near 16 V would exceed the Mega's input limit.

## Suggested order of work
1. Fix the switching topology and verify it on a scope.
2. Implement temperature and sensor faults, and add a hardware disconnect.
3. Switch the dividers off when idle, or raise their resistance with a buffer.
4. Calibrate, then repeat both runs from matched states with a baseline and full logs.
