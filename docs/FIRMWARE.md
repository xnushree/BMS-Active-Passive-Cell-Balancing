# Firmware

Sketch: [`bms_combined_realcells.ino`](../firmware/bms_combined_realcells/bms_combined_realcells.ino)

## Operating modes

```mermaid
stateDiagram-v2
  [*] --> OFF
  OFF --> PASSIVE: p
  OFF --> ACTIVE: a
  PASSIVE --> OFF: o
  ACTIVE --> OFF: o
  PASSIVE --> ACTIVE: a
  ACTIVE --> PASSIVE: p
  OFF --> FAULT: s, OV, UV, ADC
  PASSIVE --> FAULT: s, OV, UV, ADC
  ACTIVE --> FAULT: s, OV, UV, ADC
  FAULT --> OFF: r (readings in range)
```

Within PASSIVE and ACTIVE the controller cycles REST → RUN → REST, and waits in IDLE when nothing needs balancing.

## Serial commands (9600 baud)

| Command | Action |
|---|---|
| `p` / `a` / `o` | Passive / active / off |
| `s` / `r` | Stop (latched) / reset |
| `c` / `h` | Calibration readout / help |

## Controller settings

| Setting | Value |
|---|---|
| Passive RUN / REST | 10 s / 5 s |
| Active RUN / REST | 30 s / 5 s in this sketch (see [known issues](KNOWN_ISSUES.md), #5) |
| Start / stop | above 15 mV / at or below 10 mV |
| Active pair refused above | 700 mV |
| OV / UV fault | 4.50 / 2.80 V, three consecutive rows |
| No balancing below | 3.30 V |
| Temperature warning | 55 °C (no temperature fault) |

## Calibration

Send `c`, compare B1–B4 with a multimeter, set `gain[]` in the sketch and upload again.

## Tests and analysis

```bash
g++ -std=gnu++17 -Itests tests/test_firmware.cpp -o fw_test && ./fw_test
pip install -r requirements.txt
python analysis/extract_logs.py      # PDF log to CSV
python analysis/verify_results.py    # paper tables against the raw log
python analysis/switching_model.py   # flying-capacitor estimate
python analysis/make_animations.py   # rebuild the GIFs
```

Tests named `KNOWN_ISSUE_*` pass while the defect they describe is still there. When you fix one, update its assertion.
