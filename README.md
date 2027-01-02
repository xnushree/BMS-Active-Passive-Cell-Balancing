# Four-Cell Battery Monitor and Balancer

[![CI](https://github.com/xnushree/BMS-Active-Passive-Cell-Balancing/actions/workflows/ci.yml/badge.svg)](https://github.com/xnushree/BMS-Active-Passive-Cell-Balancing/actions/workflows/ci.yml)
![Platform](https://img.shields.io/badge/platform-Arduino%20Mega%202560-00979D)
![Topic](https://img.shields.io/badge/topic-cell%20balancing-1f5fd0)

**We built a four-cell battery monitor on an Arduino and used it to compare two ways of balancing cells: burning off the extra charge, and moving it between neighbouring cells.**

[The problem](#the-problem) · [What we built](#what-we-built) · [Hardware](#hardware) · [Results](#results) · [Limitations](#current-limitations) · [Run it](#run-it) · [Explore](#explore-the-repository)

## The problem

Cells in series carry the same current, but no two cells are identical. Over time their voltages drift apart, and the odd one out limits what the whole pack can safely do. Balancing brings them back together.

## What we built

The system reads all four cell voltages and two temperatures, decides which cells need attention, switches relays to balance them, and logs everything once a second.

| | Passive balancing | Active balancing |
|---|---|---|
| Idea | Drain the higher cells through resistors | Carry charge between neighbours on a capacitor |
| Hardware | 4 relays, 4 bleed resistors | 6 relays, 3 × 470 µF capacitors |
| Extra energy | Lost as heat | Meant to be reused (see [limitations](#current-limitations)) |

```mermaid
flowchart LR
  P[4-cell pack] -->|voltage dividers| ADC[ADS1115] -->|I²C| MCU[Arduino Mega 2560]
  T[2 × LM35] -->|temperature| MCU
  MCU -->|K1-K4| B[Bleed resistors]
  MCU -->|K5-K10| C[Flying capacitors]
  B --> P
  C --> P
  MCU --> L[Serial log, LED, buzzer]
```

Balancing runs in short bursts with a rest in between. Decisions are made from the rested voltages, because readings taken while balancing are distorted by the load.

## Hardware
<p align="center">
  <img src="docs/media/hardware_setup_1.png" width="100%" alt="Bench prototype: Arduino Mega 2560, relay modules and two breadboards">
</p>
<p align="center"><em>Bench prototype: Initial assembly with the 4-cell battery pack and temperature sensors.</em></p>

<p align="center">
  <img src="docs/media/hardware_setup.jpg" width="100%" alt="Bench prototype: Arduino Mega 2560, relay modules and two breadboards">
</p>
<p align="center"><em>Bench prototype: Arduino Mega 2560, relay modules and breadboards.</em></p>

Full parts list and pin map: [Hardware guide](docs/HARDWARE.md).

## Results

In these tests, passive balancing closed the voltage gap faster than active balancing.

![Voltage spread over time](docs/media/animations/results_spread.gif)

| | Passive | Active |
|---|---|---|
| Voltage spread, start → end | 510.4 → 491.5 mV | 488.0 → 486.4 mV |
| Change | −18.9 mV in 195 s | −1.6 mV in 94 s |
| Average rate | 0.097 mV/s | 0.017 mV/s |
| Temperature rise (T1 / T2) | 9.9 / 8.9 °C | 5.8 / 5.1 °C |

These are rested readings as reported in the project paper. The raw log in this repository covers only part of each run.

### Passive run, cell by cell

![Change in each cell during the passive run](docs/media/animations/passive_run.gif)

Most of the improvement came from cell 4, the highest one, slowly coming down.

### Inside one active balancing cycle

![Flying-capacitor switching model](docs/media/animations/switching_cycle.gif)

This is a calculated model of the switching order in our code, slowed down so it can be followed. It is not a measurement.

## Current limitations

This is a lab prototype, **not a production BMS**. Never leave lithium cells unattended.

- **Active switching:** the capacitor is briefly shorted between positions. By our calculation this wastes much of its charge.
- **Temperature protection:** high temperature pauses balancing, but there is no over-temperature or sensor-failure fault.
- **Measurement:** the voltage dividers draw unequal current from the cells, and calibration values are not stored in the sketch.

Details and proposed fixes: [Known issues](docs/KNOWN_ISSUES.md).

## Run it

1. Read the [known issues](docs/KNOWN_ISSUES.md) and [hardware guide](docs/HARDWARE.md) before connecting cells.
2. Install the Arduino IDE with the **Arduino AVR Boards** package.
3. Open `firmware/bms_combined_realcells/bms_combined_realcells.ino`, choose **Mega 2560** and upload.
4. Open the Serial Monitor at **9600 baud**. Send `p` for passive, `a` for active, `o` for off, `s` to stop.

## Explore the repository

| Where | What you will find |
|---|---|
| [Firmware guide](docs/FIRMWARE.md) | Modes, commands, settings, calibration and tests |
| [Hardware guide](docs/HARDWARE.md) | Components and wiring |
| [Simulink model](docs/SIMULATION.md) | Model screenshots, stage by stage |
| [Known issues](docs/KNOWN_ISSUES.md) | What to fix next |
| [`firmware/`](firmware) | Arduino sketch |
| [`analysis/`](analysis) | Scripts that check the results and draw the animations |
| [`data/`](data) | Logged readings and result tables |
| [`tests/`](tests) | Firmware tests that run on a computer |

## Author

Anushree Verma

## Acknowledgement

This is a collaborative academic project involving five members, each with distinct contributions. The documentation is currently incomplete and is being actively updated, and I am also working on addressing the model's existing limitations.

## AI Disclosure

AI-based tools, including ChatGPT and Claude, were also used as supplementary aids during certain stages of development. Accordingly, this work does not claim complete independent authorship or full autonomy in its creation, and all contributions should be understood within the context of a collaborative, AI-assisted academic project.
