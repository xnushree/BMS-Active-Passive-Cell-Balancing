# Four-Cell Battery Monitor and Balancer

[![CI](https://github.com/xnushree/BMS-Active-Passive-Cell-Balancing/actions/workflows/ci.yml/badge.svg)](https://github.com/xnushree/BMS-Active-Passive-Cell-Balancing/actions/workflows/ci.yml)

Passive (resistive) versus active (switched-capacitor) balancing of a 4S battery pack on an Arduino Mega 2560.

![Measured voltage spread](docs/media/results_spread.gif)

> This is a laboratory prototype, **not a physical BMS**. The firmware has **no over-temperature or sensor-failure cutoff**, and the active-balancing switch sequence has a design defect. Read [docs/AUDIT.md](docs/AUDIT.md) before connecting cells. Never leave lithium cells unattended.

## Results

Rested readings only, as reported in the project paper.

| | Passive | Active |
|---|---|---|
| Spread, start → end | 510.4 → 491.5 mV | 488.0 → 486.4 mV |
| Change | −18.9 mV in 195 s | −1.6 mV in 94 s |
| Mean rate | 0.097 mV/s | 0.017 mV/s |
| Temperature rise T1 / T2 | 9.9 / 8.9 °C | 5.8 / 5.1 °C |

The supplied raw log covers only part of each run.

## System

```mermaid
flowchart LR
  P[4S pack] --> D[33k / 10k dividers] --> ADC[ADS1115] -->|I²C| MCU[Arduino Mega 2560]
  T[2 × LM35] --> MCU
  MCU --> K1[K1-K4: bleed resistors] --> P
  MCU --> K5[K5-K10: 3 flying capacitors] --> P
  MCU --> S[1 Hz serial log, LED, buzzer]
  PC[Serial commands] --> MCU
```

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

## Animations

| Passive run (measured) | Flying-capacitor sequence (model) |
|---|---|
| ![Passive run](docs/media/passive_run.gif) | ![Switching model](docs/media/switching_cycle.gif) |

## Hardware

![Bench setup](docs/media/hardware_bench.png)

<img src="docs/media/breadboard_mega.jpg" width="320" alt="Arduino Mega and breadboard">

Parts and wiring: [docs/HARDWARE.md](docs/HARDWARE.md).

## Simulink

![Full model](docs/media/simulink_full_model.png)

This figure comes from the paper. It shows the dividers, a `passive_balance` function driving K1–K4, and the K5–K10 capacitor network with no visible control signals. Screenshots of simpler stages: [pack](docs/media/simulink_pack.jpg), [bleed switches](docs/media/simulink_bleed_switches.jpg), [with controller](docs/media/simulink_passive_controller.jpg). The `.slx` model and MATLAB function source are not a part of this repository.

## Quick start

1. Install Arduino IDE or `arduino-cli`, and the **Arduino AVR Boards** package.
2. Open `firmware/bms_combined_realcells/bms_combined_realcells.ino`, select **Mega 2560**, upload.
3. Open the Serial Monitor at **9600 baud** with newline endings.
4. Send `c`, compare B1–B4 with a multimeter, set `gain[]`, and upload again.

| Command | Action |
|---|---|
| `p` / `a` / `o` | Passive / active / off |
| `s` / `r` | Stop (latched) / reset |
| `c` / `h` | Calibration readout / help |

## Checks

```bash
g++ -std=gnu++17 -Itests tests/test_firmware.cpp -o fw_test && ./fw_test
pip install -r requirements.txt
python analysis/extract_logs.py      # PDF log -> CSV
python analysis/verify_results.py    # paper tables vs raw log
python analysis/switching_model.py   # gap-state estimate
python analysis/make_animations.py
```

Tests named `KNOWN_ISSUE_*` pass while the documented defect is still present. When you fix one, change its assertion.

## Layout

```
firmware/     Arduino sketch, as submitted (unmodified)
tests/        Host tests with Arduino and ADS1115 stand-ins
analysis/     Log extraction, verification, model, animations
data/         Raw REST rows and paper tables as CSV
docs/         Audit, hardware, images, and raw log
```

## Author

Anushree Verma

## Acknowledgement

This is a collaborative academic project involving five members, each with distinct contributions. The documentation is currently incomplete and is being actively updated, and I am also working on addressing the model's existing limitations.

## AI Disclosure

AI-based tools, including ChatGPT and Claude, were also used as supplementary aids during certain stages of development. Accordingly, this work does not claim complete independent authorship or full autonomy in its creation, and all contributions should be understood within the context of a collaborative, AI-assisted academic project.
