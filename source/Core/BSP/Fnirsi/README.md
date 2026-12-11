# BSP section for N32L403 based Fnirsi products

This folder contains the hardware abstractions required for the HS-02A and HS-02B irons

Build targets:

- `HS02A`: C245 tips, op-amp gain 52.
- `HS02B`: C210 tips, effective op-amp gain 20. The gain comes from the stock firmware calibration table, not from the PCB.

Both targets also define `MODEL_HS02` for the shared code.
