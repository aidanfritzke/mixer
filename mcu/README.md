# Mixer control firmware (STM32 NUCLEO-F446RE)

Bare-metal C11 firmware for the control surface: it reads the 17 analog controls and 6 buttons, applies calibration and tapers, and sends gains and filter coefficients to the FPGA over SPI on a 1 kHz tick. Audio never passes through the STM32. The design is specified in [the architecture document](../docs/mixer_requirements_architecture_v1.md).

## Build

Requirements: CMake 3.21 or later, Ninja, the GNU Arm Embedded toolchain (`arm-none-eabi-gcc`) and a native `gcc` for the unit tests, all on `PATH`.

```
cmake --preset firmware
cmake --build --preset firmware
```

Output in `build/firmware/`: `mixer_mcu.elf`, `mixer_mcu.hex`, `mixer_mcu.bin` and the linker map. The build treats warnings as errors.

Unit tests run on the host against the hardware-independent code, including a simulated FPGA register file for the startup handshake:

```
cmake --preset host
cmake --build --preset host
ctest --preset host
```

## Flash

The Nucleo's ST-LINK appears as a USB drive: copy `mixer_mcu.bin` onto it. Or use STM32CubeProgrammer:

```
STM32_Programmer_CLI -c port=SWD -w build/firmware/mixer_mcu.hex -v -rst
```

## Pin map

| Function | STM32 pin | Nucleo header | Notes |
| --- | --- | --- | --- |
| Channel fader A | PA0 (ADC IN0) | CN8 A0 | |
| Channel fader B | PA1 (ADC IN1) | CN8 A1 | |
| Crossfader | PA4 (ADC IN4) | CN8 A2 | |
| Filter A | PB0 (ADC IN8) | CN8 A3 | Center detent |
| Filter B | PB1 (ADC IN9) | CN10 24 | Center detent |
| Master level | PC0 (ADC IN10) | CN8 A5 | |
| Headphone level | PC1 (ADC IN11) | CN8 A4 | |
| Headphone blend | PC2 (ADC IN12) | CN7 35 | |
| Echo level | PC3 (ADC IN13) | CN7 37 | |
| 74HC4051 COM (Z) | PC4 (ADC IN14) | CN10 34 | Trims and EQ |
| 74HC4051 S0, S1, S2 | PC6, PC8, PC9 | CN10 4, 2, 1 | |
| SPI2 CS to FPGA | PB12 | CN10 16 | JC pin 1 |
| SPI2 MOSI | PB15 | CN10 26 | JC pin 2 |
| SPI2 MISO | PB14 | CN10 28 | JC pin 3 |
| SPI2 SCK | PB13 | CN10 30 | JC pin 4 |
| FPGA READY | PC7 | CN10 19 | JC pin 7; internal pull-down |
| Ground | GND | CN10 20 | JC pin 11, the only ground joint |
| Cue A button | PC10 | CN7 1 | To ground; internal pull-up |
| Cue B button | PC11 | CN7 2 | To ground |
| Echo on button | PC12 | CN7 3 | To ground |
| Beat fraction button | PD2 | CN7 4 | To ground |
| Tap button | PB4 | CN10 27 | To ground |
| Split cue button | PB5 | CN10 29 | To ground |
| MIDI out | PA9 (USART1 TX) | CN10 21 | 3.3 V MIDI circuit |
| Debug console | PA2, PA3 (USART2) | ST-LINK USB | 115,200 baud, 8N1 |
| Status LED | PA5 | LD2 | |
| Spare ADC inputs | PA6, PA7, PC5 | | |

74HC4051 inputs: Y0 trim A, Y1 trim B, Y2 EQ low A, Y3 EQ mid A, Y4 EQ high A, Y5 EQ low B, Y6 EQ mid B, Y7 EQ high B. Tie its enable (E) and VEE to ground and power it from 3.3 V.

Put the 100 nF filter capacitors on each pot wiper: at the ADC pin for direct controls, and at the multiplexer inputs for the eight multiplexed controls. A capacitor on the shared COM pin would slow settling after each select change.

MIDI out at 3.3 V (MIDI 1.0 electrical specification for 3.3 V): connect 3.3 V through 33 Ohm to DIN pin 4, and PA9 through 10 Ohm to DIN pin 5. Leave pin 2 unconnected or ground it at the sending end.

Check the Nucleo header pins against the board's user manual (UM1724) before wiring; the STM32 pin names are the reference.

## Operation

### Control processing

| Stage | Behavior |
| --- | --- |
| Scan | TIM2 triggers a 10-channel ADC scan at 32 kHz; DMA collects 16 scans per block. Each direct control is read 2,000 times per second and each multiplexed control 250 times per second, both as 16-sample averages. The first multiplexed sample after a select change is discarded. |
| Conditioning | Hysteresis of 1.5 LSB (12-bit), calibrated end stops with a 1% end zone, and a +/-3% dead zone at the center detents. |
| Mapping | Tapers and curves per the architecture document. Fader curve and crossfader curve come from Basys 3 switches SW0-SW2, read from STATUS. |
| Send | Changed registers in contiguous runs, then COMMIT, every tick; a full resend every second and after the FPGA reports a dropped frame. |

### Buttons

| Button | Action |
| --- | --- |
| Cue A, Cue B | Toggle the deck's headphone cue |
| Echo on | Toggle the echo input; repeats fade out |
| Beat fraction | Cycle 1/4, 1/2, 3/4, 1 beat. A fraction too long for the delay line at the current tempo falls back to the longest that fits |
| Tap | Tap tempo: averages the last 4 intervals; 2 s without a tap starts over |
| Split cue | Toggle split cue |

Cue, echo, split cue, beat fraction and tempo survive a firmware restart (watchdog, reset button or `reset` command). They return to defaults after a power cycle.

### Display

The FPGA's 7-segment display shows the tempo in BPM. After any control moves, it shows that control's value for 2 s: trims and EQ in dB (`OFF` for an EQ kill), the filter as `LP` or `HP` with depth 0 to 99, and other controls as 0 to 100. Buttons show `On`, `OFF` or the beat fraction.

### Status LED (LD2)

| Pattern | Meaning |
| --- | --- |
| Short flash once per second | Running; the FPGA link is up |
| 4 Hz blink | Waiting for the FPGA (READY low, bad ID, or handshake retrying) |
| Steady on | FPGA revision incompatible with this firmware; outputs stay muted |
| 10 Hz blink | Calibration mode |

### Calibration

Hold Cue A and Cue B while powering up (or type `cal` on the console). The display shows `CAL`.

1. Move every knob and fader from one end stop to the other.
2. Leave the EQ and filter knobs at their center detents.
3. Press Tap (or type `save`).

The display shows `donE` when the calibration is saved, or `Err` if the save failed. Controls that were not swept across at least half their travel keep their previous calibration. Calibration and the crossfader cut-in point are stored in flash sector 7. Saving takes a second or two, during which the FPGA holds its settings and may briefly set LINK_LOST.

### Debug console

Connect a terminal to the ST-LINK virtual COM port at 115,200 baud, 8N1.

| Command | Action |
| --- | --- |
| `help` | List the commands |
| `status` | Firmware version, FPGA identity and revision, STATUS bits, link counters, peak levels, UI state |
| `ctl` | Raw, conditioned and normalized reading and calibration for every control |
| `regs` | Register image sent to the FPGA |
| `cal` | Start calibration |
| `cutin <n>` | Crossfader cut-in point, 5 to 100 permille of travel (default 30) |
| `save` | Save settings to flash; ends calibration if active |
| `clrovf` | Clear the FPGA's sticky OVERFLOW flag |
| `reset` | Restart the firmware; the audio continues |

### MIDI map

Control changes on MIDI out, 7-bit values. Deck A uses channel 1, Deck B channel 2 and the master section channel 3.

| CC | Channel 1 (Deck A) and 2 (Deck B) | Channel 3 (master) |
| --- | --- | --- |
| 20 | Trim | Crossfader |
| 21 | EQ high | Master level |
| 22 | EQ mid | Headphone level |
| 23 | EQ low | Headphone blend |
| 24 | Filter | Echo level |
| 25 | Channel fader | Echo on (127 on, 0 off) |
| 26 | Cue (127 on, 0 off) | Beat fraction (0 to 3) |
| 27 | | Tap (127 on each tap) |
| 28 | | Split cue (127 on, 0 off) |

## FPGA link

The firmware implements the protocol in the architecture document: SPI mode 0 at 5.625 MHz on SPI2, CRC-8 (polynomial 0x07) on every frame, and double-buffered registers applied by COMMIT.

At startup it waits for READY, checks ID and that the FPGA_REV major number is `MIXER_FPGA_MAJOR_REQUIRED` (1), tests the link through SCRATCH, and reads STATUS.

- **Cold start** (MUTED set): it writes every register, commits, then clears MUTE.
- **Warm start** (MUTED clear, after a firmware restart): it writes every register without touching MUTE, so the audio continues.

While running it repeats the startup if:

- READY drops,
- STATUS shows MUTED (the FPGA restarted), or
- 10 consecutive reads fail.

A STATUS reply without its READY bit counts as a failed read. This catches a disconnected MISO line, whose all-zero reply would otherwise pass CRC-8 with a zero initial value.

## Source layout

| Folder | Contents | Hardware-dependent |
| --- | --- | --- |
| `src/device` | Register definitions (CMSIS names, checked against ST's SVD), vector table, reset handler | Yes |
| `src/drivers` | Clock, SysTick, watchdog, GPIO, ADC with DMA, SPI, UARTs, flash; ring buffer | Yes, except `ring.c` |
| `src/controls` | Calibration, hysteresis, tapers and curves, debounce | No |
| `src/protocol` | CRC, frames, register map, fixed-point conversion; `link.c` binds frames to SPI | No, except `link.c` |
| `src/app` | Mixer mapping, FPGA session, tap tempo, display, MIDI, settings, console, main loop | No, except `main.c` and `console.c` |
| `linker` | Linker script; flash sector 7 is reserved for settings | |
| `tests` | Host unit tests and the simulated FPGA | |

`src/device/stm32f446.h` defines only the peripherals the firmware uses, with ST's CMSIS names, so ST's official `stm32f446xx.h` can replace it without driver changes.

## Versions

The firmware version is set in `CMakeLists.txt` (`project(... VERSION ...)`). The git commit and a dirty flag are captured when CMake configures, and all three are printed on the console at boot. Re-run the configure step after committing to refresh the captured commit. Releases are tagged `mcu-vMAJOR.MINOR.PATCH`.
