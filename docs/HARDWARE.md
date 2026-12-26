# Hardware

Taken from the paper and firmware. Verify against your build before powering it.

| Part | Role / value |
|---|---|
| Arduino Mega 2560 | Controller |
| ADS1115 at 0x48 | 16-bit ADC, ±4.096 V, 250 SPS |
| Dividers | 33 kΩ / 10 kΩ per node, 10 kΩ series, 0.1 µF |
| 2 × LM35 | Temperature |
| K1–K4 + 4 resistors | Bleed. **100 Ω (paper) or 120 Ω (firmware header)**, 1 W |
| K5–K10 | Two SPDT relays per flying capacitor |
| 3 × 470 µF 25 V + 10 Ω | Flying capacitors |
| SW1 | Isolates the pack from node B4 |
| 5 V supply | Regulated, at least 1.5 A |

| Mega pin | Connection |
|---|---|
| 20 SDA, 21 SCL | ADS1115 |
| A4, A5 | LM35 T1, T2 |
| D8 | Buzzer |
| D13 | Fault / warning LED |
| D22–D25 | K1–K4 (cells 1–4) |
| D26 / D27 | K5 / K6: capacitor 1–2, FC+ / FC− |
| D28 / D29 | K7 / K8: capacitor 2–3 |
| D30 / D31 | K9 / K10: capacitor 3–4 |

ADS1115 A0–A3 read cumulative nodes B1–B4 through the dividers. Relay modules are active-LOW. All grounds tie to B0, the negative terminal of cell 1.

## Controller settings

| Setting | Value |
|---|---|
| Passive RUN / REST | 10 s / 5 s |
| Active RUN / REST | 30 s / 5 s in this sketch (see audit #5) |
| Start / stop | above 15 mV / at or below 10 mV |
| Active pair refused above | 700 mV |
| OV / UV fault | 4.50 / 2.80 V, three consecutive rows |
| No balancing below | 3.30 V |
| Temperature warning | 55 °C (no temperature fault) |

## Before connecting cells
Check polarity and every node with a meter, test relay sequencing with the cells disconnected, fuse the pack, and do not charge during balancing trials.
