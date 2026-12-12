# 1.0 Mixer

This repo holds the FPGA HDL and MCU firmware for a two-deck, club-style DJ mixer. It will probably hold the hardware schematics as well when I get there. First build will be on a breadboard. 

An FPGA (Xilinx ARTIX-7 on the Digilent Basys 3 dev board) processes all audio sample by sample at 48 kHz, and an MCU (STM32 Nucleo) reads the controls and sends parameters to it over SPI. 

The project has real-time audio HDL, self-checking regression tests against a reference model, and a microcontroller-to-FPGA register interface, the same split used in commercial mixers.

FPGA implementation by Claude Opus 5.5 with comments-by-humans (github.com/aidanfritzke/comments-by-humans).

MCU implementation by Claude Opus 5.5 only (i dont know software).

## FPGA regression

Requires GHDL and VUnit (`pip install vunit_hdl`). Run every testbench with:

```
python fpga/sim/run.py
```

A pre-commit hook runs the same regression and blocks the commit if any test fails. Enable it once per clone:

```
git config core.hooksPath .githooks
```
