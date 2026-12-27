# Simulink model

![Full model](media/simulink/full_model.png)

The model from the project paper: the voltage dividers, a `passive_balance` function driving K1–K4, and the K5–K10 flying-capacitor network. No control signals are shown for K5–K10.

## Build-up stages

### Four-cell pack with load
![Pack](media/simulink/pack.jpg)

### Bleed switches added
![Bleed switches](media/simulink/bleed_switches.jpg)

### Balancing controller added
![Controller](media/simulink/passive_controller.jpg)

The `.slx` file and MATLAB function source are not part of this repository.
