# FPGA DJ mixer: requirements and architecture

Nov 24, 2026 · @fritzke · Document revision 1.3

### Revision history

| Revision | Date | Changes |
| --- | --- | --- |
| 1.0 | Nov 24, 2026 | First release |
| 1.1 | Nov 24, 2026 | Repository layout; system block diagram; FPGA revision and build registers (FR-23); standalone mode (FR-24); verification and regression requirements (VR-01 to VR-11); golden model moved to v2 in favor of a floating-point reference; SVF a1 computed in the FPGA; integer MMCM settings; SPI at 5.625 MHz on SPI2 with CRC on reads; saturating arithmetic (PR-16); echo storage scaling; filter mode crossfade; switch functions moved into the FPGA; status indicators on the 7-segment decimal points; safe STM32 restart; multiplexer timing and filtering |
| 1.2 | Nov 24, 2026 | Register bit fields and fixed-point alignment defined; send step sends one frame per contiguous run of changed registers; full resend every second and after a dropped frame; STATUS.READY check on replies; CLEAR_OVERFLOW needs a COMMIT; firmware UI state survives a restart; STM32 firmware delivered in `mcu/` |
| 1.3 | Nov 24, 2026 | Aligned with the delivered firmware: COMMIT updates the active bank on receipt and the DSP samples it at the frame strobe; write data is staged until its CRC passes; SCRATCH bypasses the shadow bank; reply to a read with a bad header CRC; malformed-frame rules; CLEAR_OVERFLOW self-clears; register reset defaults and standalone-mode values; ECHO_DELAY clamped to the echo depth; vendor-free `audio_timebase` split from `clk_gen`; SPI split into `spi_slave`, `spi_frame_ctrl` and `reg_file`; shared `sync_2ff`, `crc8` and `mac_32x25` modules |

## Overview

This is a two-deck, club-style DJ mixer. The Basys 3 FPGA processes all audio sample by sample at 48 kHz, and an STM32 Nucleo reads the controls and sends parameters to it over SPI. The project is built to portfolio standard: real-time audio HDL, self-checking regression tests against a reference model, and a microcontroller-to-FPGA register interface, the same split used in commercial mixers.

### Goals (v1)

- Two stereo line inputs feeding a master output and a headphone cue output.
- Per-deck trim, 3-band isolator EQ with full kill, sweep filter and channel fader, plus a crossfader with selectable curves.
- Beat-synced echo with tap tempo, LED level meters and a master soft limiter.
- FPGA processing latency under 0.1 ms, and no clicks or zipper noise from any control.
- Every RTL module covered by a self-checking testbench in an automated regression. DSP blocks are checked against a Python floating-point reference.
- Every bitstream traceable to its source through read-only revision and build registers.

### Out of scope (v1)

- A built-in phono (RIAA) preamp, microphone inputs, booth output, and S/PDIF or USB audio. Turntables connect through an external phono preamp.
- Automatic BPM detection, recording, and more than two decks.
- Custom PCB and enclosure. The control panel is built on a breadboard.
- A bit-exact Python fixed-point golden model (v2). v1 verifies DSP blocks against a floating-point reference within a stated error limit (VR-05).
- A peak limiter with gain computation (v2). v1 uses a soft clipper.

### Platform

| Component | Role | Key specs |
| --- | --- | --- |
| Digilent Basys 3 (AMD Artix-7 XC7A35T, speed grade -1) | Entire audio path, meters, display | 90 DSP slices, 1,800 Kb block RAM, 100 MHz oscillator, 16 LEDs, 16 switches, 4 Pmod ports |
| Digilent Pmod I2S2 (x2) | Converters. #1: Deck A in and master out. #2: Deck B in and cue out | 24-bit stereo ADC (CS5343) and DAC (CS4344), 3.5 mm jacks |
| STM32 NUCLEO-F446RE (board MB1136) | Control surface, tap tempo, MIDI | Cortex-M4F at 180 MHz with FPU, 12-bit ADC (13 free inputs), SPI master |
| Control panel | Knobs, faders and buttons | Breadboard build, 10 kOhm linear pots, center-detent knobs for EQ and filter |

## Functional requirements

v1 is complete when every Must requirement passes. Should and Could items follow, in that order.

| ID | Requirement | Priority |
| --- | --- | --- |
| FR-01 | Two stereo inputs (Deck A, Deck B) on 3.5 mm jacks. A per-deck level switch takes phones and laptops (CONSUMER) or line sources up to 2 Vrms such as CD and media players (LINE) without clipping. Turntables connect through an external phono preamp. | Must |
| FR-02 | Stereo master output at line level. | Must |
| FR-03 | Stereo headphone cue output. | Must |
| FR-04 | Per-deck trim from -12 dB to +12 dB. | Must |
| FR-05 | Per-deck 3-band isolator EQ (low, mid, high). Each band runs from +6 dB boost to full kill. Crossovers at 300 Hz and 3 kHz. | Must |
| FR-06 | Per-deck sweep filter on one knob: low-pass left of center, high-pass right of center, bypassed at center. Changing between bypass, low-pass and high-pass is click-free. | Should |
| FR-07 | Per-deck channel fader with a selectable curve (smooth, linear, sharp). | Must |
| FR-08 | Crossfader with a selectable curve: constant-power blend, or sharp cut for scratching. | Must |
| FR-09 | Per-deck cue button sends that deck to the headphone bus, taken after the EQ and filter and before the fader. | Must |
| FR-10 | Headphone cue/master blend knob and headphone level knob. The headphone master feed is the master output after the master chain. | Must |
| FR-11 | Split cue: cue in the left ear and master in the right, both mono. | Could |
| FR-12 | Master level knob, from mute to 0 dB. | Must |
| FR-13 | Master soft limiter that prevents digital clipping, with a clip indicator on the master meter and a 7-segment decimal point. | Must |
| FR-14 | Beat echo on the master: delay of 1/4, 1/2, 3/4 or 1 beat, a level knob and an on/off button. | Should |
| FR-15 | Tap-tempo button sets the echo BPM, from 70 to 180. | Should |
| FR-16 | Echo repeats fade out naturally when the echo is switched off. | Could |
| FR-17 | Two 8-LED peak meters, each with 7 level LEDs with peak hold and 1 clip LED. A switch selects master L/R or Deck A/B. | Must |
| FR-18 | 7-segment display shows the BPM, or for 2 s the value of the last control moved. At power-up it shows the FPGA revision for 2 s. | Should |
| FR-19 | Pop-free power-up: outputs stay muted until the codecs and parameters are valid, then ramp up. Registers reset to safe defaults (unity trim, flat EQ, filter off, all output gains zero). | Must |
| FR-20 | If the control link drops, the mixer holds the last settings and flags the fault in STATUS and on a 7-segment decimal point. A restart of the STM32 does not interrupt the audio. | Should |
| FR-21 | Test mode, set by Basys 3 switches and handled entirely in the FPGA: an internal 1 kHz tone and bypass routing for bench measurements. Works without the STM32. | Should |
| FR-22 | MIDI out sends every control as a control change, so the mixer can drive DJ software. | Could |
| FR-23 | A read-only FPGA_REV register holds the FPGA revision code (major, minor, patch). The revision is rolled for every change to the RTL, constraints or IP that produces a bitstream, under the versioning rules in Repository and build. Read-only GIT_HASH and BUILD_TIME registers identify the exact source commit and build time of every bitstream. | Must |
| FR-24 | Standalone mode, set by a Basys 3 switch: the FPGA unmutes with its power-up defaults and passes both decks to master and cue with no STM32 connected. Used for bring-up (milestones 1 and 2) and as a fallback. | Should |

## Audio performance requirements

The digital path must stay well below the converters' own noise and distortion, so that the codecs, not the HDL, set the audio quality.

| ID | Requirement | Target | Verified by |
| --- | --- | --- | --- |
| PR-01 | Sample rate | About 48 kHz from one FPGA-generated clock (48.014 kHz with the chosen MMCM settings). Exactly 48.000 kHz is not required, because there are no external digital sources | Clock measurement |
| PR-02 | Converter word length | 24-bit in and out | Inspection |
| PR-03 | Internal precision | 32-bit audio words, digital-path noise at or below -120 dBFS | Simulation against the reference |
| PR-04 | Headroom | No internal saturation in the dry path with 0 dBFS on both decks at maximum trim and EQ boost (+24 dB worst case on the master bus) and master level at its 0 dB maximum. Q5.26 leaves 6 dB above that for filter overshoot | Simulation, worst-case vectors |
| PR-05 | FPGA latency | At most 4 samples (83 us) from input to output, echo excluded | Simulation |
| PR-06 | End-to-end latency | Under 1 ms from analog in to analog out | Loopback impulse |
| PR-07 | Frequency response | 20 Hz to 20 kHz within +/-0.5 dB with EQ flat and filter off | Audio analyzer sweep |
| PR-08 | Bypass transparency | Bit-exact from input to output in bypass mode | Simulation |
| PR-09 | Distortion and noise | End-to-end THD+N and noise set by the converters; measured values reported | Audio analyzer |
| PR-10 | Control smoothing | No audible zipper noise. Parameter ramps of about 5 ms, about 1 ms for the crossfader in cut mode | Knob sweeps and spectrogram |
| PR-11 | Control latency | Crossfader at most 2 ms from movement to audio, other controls at most 10 ms | Logic analyzer |
| PR-12 | Control resolution | At least 10 effective bits per control, with no jitter at rest | STM32 log |
| PR-13 | EQ kill depth | A killed band at least 40 dB down two octaves past its crossover | Audio analyzer |
| PR-14 | Timing and resources | Timing met with positive slack; at most 70% of LUTs, 70% of block RAM and 50% of DSP slices | Vivado reports |
| PR-15 | Input range | No clipping up to 0.66 Vrms in CONSUMER and 2 Vrms in LINE; digital trim makes up level for quieter sources | Signal generator and analyzer |
| PR-16 | Saturation | All internal arithmetic saturates instead of wrapping. Any saturation in the dry path sets a sticky OVERFLOW flag in STATUS | Simulation, worst-case vectors |

## Verification requirements

| ID | Requirement | Priority |
| --- | --- | --- |
| VR-01 | Every RTL module has a self-checking VUnit testbench that reports pass or fail with no waveform inspection. | Must |
| VR-02 | One command (`python fpga/sim/run.py`) runs the full regression: every unit testbench plus the DSP-core system test. | Must |
| VR-03 | The full regression passes before every merge to the main branch and before every bitstream release. The regression log is kept with the release. | Must |
| VR-04 | Every bug found after a module's testbench passes gets a test that reproduces it. The test joins the regression with the fix. | Must |
| VR-05 | DSP blocks (biquad, SVF, echo, limiter) match the Python floating-point reference, which uses the same quantized coefficients, with RMS error at or below -120 dBFS. The echo limit follows its 16-bit storage, checked with dither disabled. Blocks with exact expected results (I2S, SPI, registers, gains, mixing, bypass) match bit for bit. | Must |
| VR-06 | Randomized tests use fixed, logged seeds, so every failure can be reproduced. | Must |
| VR-07 | The Vivado build runs from a script and fails on negative timing slack, critical warnings that are not waived, or clock-domain crossings other than the documented synchronizers. | Must |
| VR-08 | The regression runs automatically on every push, in GitHub Actions with GHDL. | Should |
| VR-09 | Firmware logic that has no hardware dependence (tapers, curves, CRC, framing, tap tempo) has unit tests that run on the host, included in the regression. | Should |
| VR-10 | Every Must requirement maps to at least one test or measurement in a traceability table, published with the bench report. | Should |
| VR-11 | Code coverage (GHDL) and functional coverage (OSVVM) reports for the RTL. | Could |

## System architecture

The FPGA owns everything that runs at audio rate or needs sample-accurate timing. The STM32 owns everything that runs at human speed or needs floating-point math.

**The FPGA runs every audio sample; the STM32 only sends parameters.** Solid arrows carry 48 kHz audio; dashed arrows carry control data.

```mermaid
flowchart TB
    deckA_in["Deck A in<br/>Pmod I2S2 #1 ADC"]
    deckB_in["Deck B in<br/>Pmod I2S2 #2 ADC"]
    controls["Controls<br/>Pots, buttons"]
    stm32["STM32 Nucleo<br/>Tapers, MIDI"]

    subgraph fpga["Basys 3 FPGA (Artix-7)"]
        stripA["Deck A strip<br/>I2S RX, trim, EQ, filter"]
        stripB["Deck B strip<br/>I2S RX, trim, EQ, filter"]
        regs["SPI slave + registers<br/>Shadow, commit, CRC-8"]
        mix["Mix engine<br/>Fader × crossfader gains, cue tap, master and cue buses"]
        smooth["Parameter smoothers<br/>Ramps to every DSP block"]
        master["Master chain<br/>Echo, level, soft limiter"]
        hp["Headphone mix<br/>Cue/master blend, clip"]
        meters["Meters<br/>Peak hold on 16 LEDs"]
    end

    master_out["Master out<br/>Pmod I2S2 #1 DAC"]
    hp_out["Headphone cue out<br/>Pmod I2S2 #2 DAC"]

    deckA_in --> stripA
    deckB_in --> stripB
    controls -.-> stm32
    stm32 -.->|SPI, 5.625 MHz| regs
    regs -.-> smooth
    smooth -.-> mix
    stripA --> mix
    stripB --> mix
    mix --> master
    mix --> hp
    master --> hp
    mix -.-> meters
    master -.-> meters
    master --> master_out
    hp --> hp_out
```

Audio passes only through the FPGA, from the input converters to the output converters. The STM32 touches only parameters, so a firmware fault cannot interrupt the audio.

| Function | Runs on | Why |
| --- | --- | --- |
| I2S clocks and serial audio | FPGA | Needs sample-accurate timing |
| All DSP: EQ, filter, gains, mix, echo, limiter | FPGA | Runs per sample at 48 kHz with fixed latency |
| Parameter smoothing | FPGA | Must ramp per sample to avoid zipper noise |
| Meters, LEDs, 7-segment display | FPGA | Wired directly to the board |
| Test tone, bypass, meter source, standalone mode | FPGA | Set by board switches; must work without the STM32 |
| Revision and build identification | FPGA | Identifies the running bitstream |
| Reading knobs and faders, calibration | STM32 | 12-bit ADC with many inputs |
| Tapers, crossfader curves, filter coefficients | STM32 | Floating-point math (dB, tan, cos) that is easy to retune in firmware |
| Tap tempo, BPM to delay length | STM32 | Timing at human speed |
| MIDI | STM32 | UART protocol handling |

### Key decisions

1. The STM32 sends final linear gains and filter parameters, never raw knob readings. The FPGA computes no logs or trig, which keeps the HDL focused on DSP. The one derived quantity it computes is the SVF's a1 coefficient (see Signal flow), because a1 must follow the per-sample ramp of g.
2. Firmware multiplies fader by crossfader into one gain per deck. This saves multipliers and keeps all curve math in one place.
3. The FPGA smooths every parameter per sample. The STM32 updates at 1 kHz, and gains that stepped at that rate would cause zipper noise.
4. The FPGA is the clock master for both Pmods, so all audio logic runs in one clock domain. The SPI lines and the board switches are the only asynchronous inputs, and each passes through a 2-flop synchronizer.
5. Audio never passes through the STM32. A firmware crash or reset cannot interrupt the audio; the FPGA keeps its last settings, and the restart sequence does not mute it.

## FPGA architecture

One system clock drives everything. Each 48 kHz frame gives 2,048 clock cycles, and time-shared engines finish all of the frame's DSP in a fraction of that budget.

### Clocking and timing

- An MMCM turns the 100 MHz oscillator into a system clock near 98.304 MHz (8 x 12.288 MHz). D = 5, M = 59 and O = 12 give a 1,180 MHz VCO and 98.333 MHz, so Fs is about 48.014 kHz (+0.03%). All three values are integers, which avoids the extra jitter of the MMCM's fractional mode. The VCO stays inside the 1,200 MHz limit of speed grade -1. Confirm the values and the reported jitter in the Vivado Clocking Wizard.
- Counters derive every audio clock from that system clock: MCLK = sys/8 (256 Fs), SCLK = sys/32 (64 Fs), LRCK = sys/2048 (Fs). Drive them out through ODDR output registers. The counters live in `audio_timebase`, a vendor-free block inside `mixer_core`, so the I2S logic and the frame strobe simulate without vendor libraries; `clk_gen` holds only the MMCM and the reset synchronizer.
- All audio logic runs in this one clock domain, with a frame strobe every 2,048 cycles. The small rate error is harmless, because the FPGA clocks every converter.
- Reset: a synchronous, active-high reset is released through a synchronizer once the MMCM reports lock.

### Audio interface

- Two I2S receivers and two transmitters, in standard I2S format: 24-bit data in 32-bit slots.
- The FPGA drives MCLK, SCLK and LRCK to both the ADC and the DAC on each Pmod. Set jumper JP1 to SLV so the ADC runs as a clock slave.
- ADC data is sampled mid-bit using a clock enable, so it needs no extra clock domain.

### Processing schedule

- New samples are latched at the start of each frame. A sequencer then runs every DSP operation for that frame within the 2,048 cycles, and the results are latched for transmission in the next frame. The FPGA adds about 2 to 3 samples of latency, including serialization.
- The design uses time-shared engines rather than one pipeline per channel. A single biquad engine runs all 36 EQ biquads per frame: about 180 multiply-adds, roughly 10% of the cycle budget.

### Signal flow

Each deck:

1. **Trim**: input gain.
2. **Isolator EQ**: two Linkwitz-Riley 24 dB/octave crossovers split the signal into low, mid and high bands. The low band also passes through an allpass matched to the 3 kHz crossover, so the three bands sum flat. Each band is multiplied by its gain. That is 9 fixed-coefficient biquads per audio channel, in Direct Form I, with coefficients in ROM.
3. **Sweep filter**: a topology-preserving state-variable filter (TPT SVF). Unlike a direct-form biquad, it stays stable and clean under fast sweeps.
   - The STM32 sends g = tan(pi fc / Fs) and k = 1/Q, and the FPGA ramps both per sample. The filter also needs a1 = 1 / (1 + g(g + k)), a2 = g a1 and a3 = g a2.
   - The FPGA keeps a1 per deck and refines it with two Newton-Raphson steps per sample, a1 <- a1 (2 - d a1) with d = 1 + g(g + k). Because g is ramped, d changes very little per sample, and the previous a1 is an accurate starting point. At reset a1 starts at 1/25, which converges for every legal d (1 to about 23). The cost is a few multiplies per deck per frame, with no divider or lookup table.
   - The SVF produces low-pass and high-pass outputs together. The deck output is w_dry x input + w_lp x low-pass + w_hp x high-pass. SVF_MODE sets the target weights (1, 0, 0), (0, 1, 0) or (0, 0, 1), and the smoothers ramp them over about 5 ms, so mode changes are click-free (FR-06).
4. **Cue tap** (before the fader) to the cue bus.
5. **Channel gain** (fader x crossfader) to the master bus.

Master: Deck A + Deck B, then echo (insert, wet/dry), master level and soft limiter, then I2S TX on Pmod #1.

Headphones: cue bus x cue gain + master x master gain, then soft clip, then I2S TX on Pmod #2. The master feed is taken after the master chain, so the headphones hear the echo and limiter. In split cue (FR-11), the left channel is mono cue and the right channel is mono master.

Bypass (FR-21, PR-08): Deck A in goes to master out and Deck B in goes to cue out, unchanged. Test tone (FR-21): a 1 kHz sine at -6 dBFS replaces both deck inputs.

### Echo

- A stereo delay line in block RAM, 32,768 samples deep, giving up to 682 ms. The depth is a generic, so it can be reduced to free block RAM for an ILA during bring-up.
- Samples are stored at 16 bits (Q0.15, full scale = 0 dBFS). The write path saturates at 0 dBFS, then reduces to 16 bits with TPDF dither. Each RAMB36 is set to 32K x 1, so the line uses 32 of the 50 blocks.
- A 1-beat echo is available at 88 BPM and above. At slower tempos the firmware limits the beat fraction.
- A gentle low-pass filter in the feedback path makes each repeat slightly darker. Firmware limits feedback to at most 0.9.
- ECHO_DELAY is clamped to the depth generic minus one, so a reduced depth never reads outside the line.
- When the delay time changes, the output crossfades from the old read position to the new one over about 10 ms, so there is no click.
- The dither generator is a fixed-seed LFSR, and a generic disables it, so testbenches get repeatable results.

### Limiter and meters

- v1: a soft clipper (cubic curve) above -3 dBFS, with hard saturation at 0 dBFS and a clip flag. v2: a peak limiter that computes gain from a reciprocal lookup table.
- Meters: peak detectors with instant attack, a fall of about 20 dB per 1.5 s and a 1 s peak hold. Deck meters tap after the EQ and filter; master meters tap after master level, before the limiter. Peak values can be read over SPI.
- Each meter has 7 level LEDs at fixed linear thresholds of -30, -24, -18, -12, -6, -3 and -1 dBFS, so the hardware needs no log math. The eighth LED is the clip LED. It lights for 1 s when the signal reaches 0 dBFS, and on the master meter also when the limiter saturates.
- 7-segment decimal points are FPGA status flags, independent of the DISPLAY register: DP0 = LINK_LOST, DP1 = master clip (held 1 s), DP2 = test tone or bypass active, DP3 = standalone mode.

### Fixed-point formats

| Signal | Format | Notes |
| --- | --- | --- |
| Converter samples | 24-bit signed | I2S slots |
| Internal audio | 32-bit signed, Q5.26 | +30 dB of headroom, smallest step at -156 dBFS |
| Filter coefficients | 25-bit signed, Q2.22 | Biquad a1 approaches -2, so 2 integer bits are needed. SVF g stays below 4, so fc is limited to 20 kHz |
| Gains and mode weights | 25-bit signed, Q4.20 | Up to x16 (+24 dB) |
| Echo storage | 16-bit signed, Q0.15 | Saturated at 0 dBFS, TPDF dither |
| Multiply-accumulate | Two DSP48E1 slices in a 17-bit shifted cascade | 32 x 25 multiply, rounded once per filter output |

Rounding is round-half-up (add half an LSB, then truncate) at every rounding point. Every narrowing saturates (PR-16).

### Module hierarchy

The board-level top holds every Xilinx primitive. The core below it uses none, so the whole core simulates in GHDL without vendor libraries.

```
mixer_top            board level: pins, MMCM, ODDR, USR_ACCESSE2
├── clk_gen          MMCM and reset synchronizer
├── i2s_clk_out      ODDR outputs: MCLK/SCLK/LRCK to both Pmods
└── mixer_core       vendor-free; system simulation target
    ├── audio_timebase   clock-phase counters, frame strobe, I2S bit enables
    ├── i2s_rx x2, i2s_tx x2
    ├── spi_slave        synchronizers, byte shift in and out, CS framing
    ├── spi_frame_ctrl   command decode, crc8, 32-word staging buffer
    ├── reg_file         shadow and active banks, commit, read mux, ERR_COUNT, link watchdog
    ├── switch_sync      synchronizers and debounce for the board switches
    ├── param_smoother   one-pole ramp per parameter, SVF mode weights
    ├── dsp_sequencer    per-frame schedule
    │   ├── mac_32x25       shared 32 x 25 multiply-accumulate (two DSP48E1)
    │   ├── biquad_engine   isolator EQ, coefficient ROM
    │   ├── svf_engine      sweep filters, per-sample a1 refinement
    │   ├── mix_engine      gains, buses, headphone blend
    │   ├── echo            block-RAM delay line
    │   └── soft_limiter    master and headphones
    ├── meters -> led_driver
    ├── seg7_driver      DISPLAY digits, status decimal points, revision at power-up
    └── test_tone        NCO and sine table
```

`sync_2ff` (2-flop synchronizer) and `crc8` (CRC-8/SMBUS byte update) are shared building blocks used wherever they are needed.

Shared packages: `mixer_pkg` (types, Q formats, rounding and saturation functions), `mixer_regs_pkg` (register addresses and fields), `mixer_version_pkg` (FPGA_REV), and `eq_coeff_pkg` (generated EQ coefficients).

Written in VHDL-2008. Fixed-point math uses numeric\_std signed types with explicit widths, so every rounding point is visible in the code.

### Design rules

- All RTL and testbenches follow the coding standards in `fpga/docs/design_practices.md` (VSG): naming, casing, suffixes, reset policy and component declarations.
- One entity per file, with the file named after the entity. No latches, no gated clocks, and no clocks generated in logic other than the I2S outputs.
- Every asynchronous input passes through a 2-flop synchronizer whose flops carry the ASYNC_REG attribute. The constraints cover these paths, so report_cdc shows only the documented crossings.
- Xilinx primitives appear only in `mixer_top` and `clk_gen`.

### Resource estimate

| Block | DSP slices | RAMB36 |
| --- | --- | --- |
| Biquad engine | 2 | 1 |
| SVF engine | 4 | 0 |
| Mix engine | 2 | 0 |
| Echo | 2 | 32 |
| Limiter, smoothers, test tone | 4 | 1 |
| Total | About 14 of 90 (16%) | About 34 of 50 (68%) |

These are estimates. Block RAM is the limiting resource, and the echo sets it. An ILA also uses block RAM: before milestone 6 there is ample room, and after it the echo depth generic is reduced while an ILA is in the build.

## STM32 firmware architecture

The firmware is bare-metal and runs on a 1 kHz control tick. Each tick it reads the controls, cleans up the readings, converts them to gains and coefficients, and sends them to the FPGA.

### Control loop

1. **ADC scan**: DMA scans the ADC inputs continuously, and the firmware averages 16 conversions per reading, since the F446's ADC has no hardware oversampler. Direct controls are read about 2,000 times per second.
   - The 8 trims and EQ knobs share one input through a 74HC4051 multiplexer. The firmware advances the select lines at the end of each scan, so each multiplexed control is read about 250 times per second, well inside its 10 ms latency limit (PR-11).
   - The first conversion after a select change is discarded.
2. **Conditioning**: per-control end-stop calibration, a few LSB of hysteresis, and a dead zone around the center of detented knobs.
3. **Mapping**:
   - Channel faders: dB-linear taper, with the bottom of travel going to mute below -60 dB. Curve set by FR-07.
   - Crossfader: constant-power curve, gain A = cos(pi x / 2) and gain B = sin(pi x / 2). The cut curve reaches full level within about the first 3% of travel, and that cut-in point is adjustable.
   - EQ knobs: kill at full left, unity at the center detent, +6 dB at full right.
   - Filter knob: exponential cutoff sweep from 20 Hz to 20 kHz, with fc clamped to that range so g stays below 4. The STM32 computes g = tan(pi fc / Fs) and k = 1/Q, with a fixed resonance. In the center dead zone it sets SVF_MODE to off; low-pass starts at 20 kHz and high-pass at 20 Hz. When the knob leaves the center, the firmware sends the new g first and changes SVF_MODE 10 ms later, so the smoothed g has settled before the filter fades in.
   - Master level: mute to 0 dB maximum (PR-04).
   - Echo feedback: firmware constant, at most 0.9.
   - Deck gain = fader gain x crossfader gain.
4. **Tap tempo**: averages the last 4 tap intervals and resets after 2 s without a tap. Echo delay in samples = Fs x 60 / BPM x beat fraction, limited to the buffer length.
5. **Send**: every tick sends the changed registers, one write frame per contiguous run of addresses (up to 32 registers each), then COMMIT. COMMIT is sent even when nothing changed, which keeps the FPGA's link watchdog fed. The firmware then reads STATUS, ERR_COUNT and the meter peaks, and checks the CRC on each reply.
   - Every register is resent once per second, and on the next tick after ERR_COUNT shows a dropped frame.
   - A STATUS reply without READY set counts as a failed read. CRC-8 with a zero initial value accepts an all-zero reply, which is what a disconnected MISO line returns.
6. **MIDI (Could)**: sends a control change when a control moves, over UART at 31,250 baud.

### Startup and fault handling

- Startup:
  1. Wait for the FPGA's READY line.
  2. Check that ID matches and that the FPGA_REV major number is the one the firmware was written for. On a mismatch, leave the FPGA muted and report the error on the debug UART.
  3. Write and read back SCRATCH to test the link.
  4. Read STATUS. If MUTED is set (cold start), write the full register set, COMMIT, then clear MUTE, and the FPGA ramps the outputs up.
  5. If MUTED is clear (the STM32 restarted while the FPGA kept running), write the full register set from the current control readings and COMMIT, without touching MUTE. The smoothers ramp any difference, so the audio continues uninterrupted.
- An independent watchdog (IWDG) resets the STM32 if it hangs. The FPGA keeps the last settings while it recovers (FR-20).
- The firmware version string is printed on the debug UART at boot.
- Cue, echo, split cue, beat fraction and tempo are kept in a RAM area that survives a watchdog or software reset (validated by CRC), so a firmware restart does not change them. A power cycle returns them to defaults.

### Code layout

| Layer | Contents |
| --- | --- |
| Drivers | ADC with DMA, SPI, UART, GPIO buttons (STM32 LL or HAL) |
| Controls | Calibration, hysteresis, tapers, curves |
| Protocol | Frame building, CRC-8, register map definitions |
| App | Tap tempo, settings state, startup sequence, MIDI |

The Controls and Protocol layers have no hardware dependence, so they build and run on the host for unit tests (VR-09). The firmware builds with CMake and arm-none-eabi-gcc, with warnings treated as errors. The register map header must match the table in this document and `mixer_regs_pkg`. The pin map, LED codes, console commands, calibration procedure and MIDI map are in `mcu/README.md`.

## FPGA-STM32 interface

The link is SPI mode 0 at 5.625 MHz, with the STM32 as master on SPI2. SPI2 runs from the 45 MHz APB1 clock, and 45 MHz / 8 = 5.625 MHz; the F446 cannot produce exactly 8 MHz at a 180 MHz system clock. Registers are 32 bits wide and double-buffered, and a commit applies them together; the DSP picks up the new values at the next audio frame.

### Protocol

- **Signals**: SCK, MOSI, MISO and CS on port JC, plus READY from the FPGA to the STM32. On the Nucleo, SPI2 uses PB13 (SCK), PB14 (MISO) and PB15 (MOSI), with PB12 as CS driven as a GPIO. This keeps the SPI off PA5 to PA7, so PA6 and PA7 stay free for the ADC. The boards share ground, but their 3.3 V rails stay separate.
- **Synchronization**: the FPGA samples the SPI lines with its system clock through 2-flop synchronizers. This needs SCK at or below sys/8, about 12 MHz. At 5.625 MHz, MISO has about 89 ns of setup margin per half-cycle, ample for synchronizer delay.
- **Framing**: CS falling starts a frame. CS rising before a frame is complete aborts it, nothing is written, and the framing error counter increments. An unknown CMD or a COUNT of 0 or above 32 also drops the frame and increments the framing error counter. Bytes clocked after a complete frame are ignored until CS rises. MISO drives 0 outside a read reply.
- **CRC**: CRC-8 with polynomial 0x07, initial value 0x00, no reflection and no final XOR (CRC-8/SMBUS). It detects every single-bit error, every error with an odd number of bits and every burst of up to 8 bits.
- **Write frame**: CMD (0x01) · ADDR · COUNT (1 to 32) · COUNT x 32-bit data, most significant byte first · CRC-8 over the whole frame. Addresses auto-increment. The data is held in a 32-word staging buffer and copied to the shadow registers only after the CRC passes, so a corrupt frame never reaches a COMMIT. A frame with a bad CRC is dropped, and the CRC error counter increments. Writes to read-only or undefined addresses are ignored.
- **Read frame**: CMD (0x02) · ADDR · COUNT · CRC-8 over those three bytes · one turnaround byte. The FPGA then shifts COUNT x 32-bit data out on MISO, followed by a CRC-8 over the returned data. If the header CRC is bad, the FPGA returns zero data followed by a CRC byte of 0xFF, which the STM32 always rejects (the CRC of zero data is 0x00), and the CRC error counter increments. Clear-on-read registers are not cleared by a rejected read.
- **Commit**: writes land in shadow registers. COMMIT copies them to the active bank as soon as its frame is accepted, and the DSP samples the active bank only at the frame strobe, so related values (SVF g and k, both deck gains) change on the same sample. Copying on receipt also means a write that follows a COMMIT within one audio frame cannot overtake it. Write 0x00000001 to COMMIT; other values are reserved.
- **Read-back**: writable registers read back their active value. SCRATCH is the exception: it is written directly, with no shadow or COMMIT, so the link test reads back what it just wrote.
- **Link watchdog**: if no valid write frame arrives for 100 ms, the FPGA sets LINK_LOST and holds the last values. The next valid write frame clears it.

### Register map

| Address | Name | Access | Format | Description |
| --- | --- | --- | --- | --- |
| 0x00 | ID | R | 32-bit | Magic number 0x4D495852 ("MIXR"); never changes |
| 0x01 | FPGA_REV | R | 8 + 8 + 16 bits | [31:24] major, [23:16] minor, [15:0] patch. See Revision and versioning |
| 0x02 | GIT_HASH | R | 32-bit | [31:4] 7-digit short commit hash, [3:1] reserved, [0] DIRTY (built from uncommitted changes) |
| 0x03 | BUILD_TIME | R | 32-bit | Bitstream timestamp from USR_ACCESSE2 (Vivado TIMESTAMP format) |
| 0x04 | STATUS | R | Bit fields | READY, MUTED, LINK_LOST, CLIP_MASTER, CLIP_HP, OVERFLOW (sticky), TEST_ACTIVE, STANDALONE, switch states SW0 to SW7 |
| 0x05 | ERR_COUNT | R | 2 x 16 bits | CRC errors, framing errors; saturating, cleared on read |
| 0x06 | CONTROL | R/W | Bit fields | MUTE (resets to 1), SPLIT_CUE, CLEAR_OVERFLOW (applied by COMMIT like every other bit, then cleared in both banks; reads 0) |
| 0x07 | COMMIT | W | 1 bit | Write 1: copy shadow registers to the active bank |
| 0x08 | SCRATCH | R/W | 32-bit | Link test; written directly, not through COMMIT; no effect |
| 0x10 | A\_TRIM | R/W | Q4.20 | Trim gain |
| 0x11-0x13 | A\_EQ\_LOW, A\_EQ\_MID, A\_EQ\_HIGH | R/W | Q4.20 | 0 = kill, 1.0 = flat, 2.0 = +6 dB |
| 0x14 | A\_SVF\_G | R/W | Q2.22 | tan(pi fc / Fs), below 4 |
| 0x15 | A\_SVF\_K | R/W | Q2.22 | Damping, 1/Q |
| 0x16 | A\_SVF\_MODE | R/W | 2 bits | Off, low-pass, high-pass; crossfaded |
| 0x17 | A\_GAIN | R/W | Q4.20 | Fader x crossfader |
| 0x18 | A\_CUE | R/W | 1 bit | Send to headphone bus |
| 0x20-0x28 | B\_\* | R/W | As Deck A | Same layout as 0x10-0x18 |
| 0x30 | MASTER\_GAIN | R/W | Q4.20 | Master level, at most 1.0 |
| 0x31 | LIMIT\_THRESH | R/W | Q5.26 | Soft-clip threshold |
| 0x38 | HP\_CUE\_GAIN | R/W | Q4.20 | Blend x headphone level |
| 0x39 | HP\_MASTER\_GAIN | R/W | Q4.20 | Blend x headphone level |
| 0x40 | ECHO\_DELAY | R/W | 15 bits | Delay in samples, up to 32,767 |
| 0x41 | ECHO\_FEEDBACK | R/W | Q4.20 | Repeat level, at most 0.9 |
| 0x42 | ECHO\_WET | R/W | Q4.20 | Echo level |
| 0x43 | ECHO\_ON | R/W | 1 bit | Echo input on/off; repeats keep fading (FR-16) |
| 0x48 | SMOOTH\_SHIFT | R/W | 2 x 4 bits | Ramp speed: normal controls, crossfader |
| 0x50-0x53 | PEAK\_A, PEAK\_B, PEAK\_ML, PEAK\_MR | R | Q5.26 | Peak since last read |
| 0x58 | DISPLAY | R/W | 4 x 7 bits | Segment patterns (a to g) for the four digits; decimal points belong to the FPGA |

Test tone, bypass, meter source and standalone mode are set by the board switches in the FPGA (see Hardware and interconnect) and reported in STATUS. They are not in CONTROL.

Fixed-point values are right-aligned and sign-extended to 32 bits. Unused bits read 0 and are ignored on write.

### Register bit fields

| Register | Bits | Field |
| --- | --- | --- |
| FPGA_REV | [31:24], [23:16], [15:0] | Major, minor, patch |
| GIT_HASH | [31:4], [0] | Short commit hash (7 hex digits), DIRTY |
| BUILD_TIME | [31:27], [26:23], [22:17], [16:12], [11:6], [5:0] | Day, month, year - 2000, hour, minute, second |
| STATUS | 0 to 7 | READY, MUTED, LINK_LOST, CLIP_MASTER, CLIP_HP, OVERFLOW, TEST_ACTIVE, STANDALONE |
| STATUS | [23:16] | Switches SW7 (bit 23) to SW0 (bit 16) |
| ERR_COUNT | [31:16], [15:0] | CRC errors, framing errors |
| CONTROL | 0, 1, 2 | MUTE, SPLIT_CUE, CLEAR_OVERFLOW |
| COMMIT | 0 | Write 1 |
| x\_SVF\_MODE | [1:0] | 0 off, 1 low-pass, 2 high-pass |
| SMOOTH\_SHIFT | [3:0], [7:4] | Normal controls, crossfader (time constant about 2^n samples) |
| DISPLAY | [6:0], [13:7], [20:14], [27:21] | Digit 0 (rightmost) to digit 3 (leftmost); bit 0 = segment a to bit 6 = segment g |

The register map in this document is FPGA_REV major version 1.

### Reset defaults and standalone mode

Reset loads the same values into the shadow and active banks. Registers not listed reset to 0.

| Register | Reset value | Meaning |
| --- | --- | --- |
| CONTROL | 0x00000001 | MUTE set |
| x\_TRIM, x\_EQ\_LOW, x\_EQ\_MID, x\_EQ\_HIGH | 0x00100000 | 1.0: unity trim, flat EQ |
| x\_SVF\_G | 0 | g = 0 (d = 1, inside the a1 convergence range) |
| x\_SVF\_K | 0x00400000 | k = 1.0 (Q = 1, as the firmware uses) |
| x\_SVF\_MODE | 0 | Filter off |
| x\_GAIN, MASTER\_GAIN, HP\_CUE\_GAIN, HP\_MASTER\_GAIN | 0 | All output gains zero (FR-19) |
| LIMIT\_THRESH | 0x02D4F0D8 | -3 dBFS |
| ECHO\_DELAY | 24007 | One beat at 120 BPM |
| ECHO\_FEEDBACK, ECHO\_WET, ECHO\_ON | 0 | Echo off |
| SMOOTH\_SHIFT | 0x00000078 | Normal 8, crossfader 7 |
| DISPLAY | 0 | Blank |

Standalone mode (SW6, FR-24) overrides only the audio path. While it is on, the DSP uses the reset defaults above with these exceptions: MUTE clear, x\_GAIN = 1.0, MASTER\_GAIN = 1.0, both x\_CUE = 1 and HP\_CUE\_GAIN = 1.0, so both decks reach master and cue. The SPI link and the register banks keep working, and STATUS.MUTED reports the active CONTROL.MUTE bit, not the standalone override. When SW6 turns off, the active bank takes over and the smoothers ramp to it.

## Hardware and interconnect

The two Pmod I2S2 modules and the SPI link use three of the Basys 3's four Pmod ports. All knobs, faders and buttons wire to the STM32 only.

### Port assignments

| Port | Connects to | Signals |
| --- | --- | --- |
| JA | Pmod I2S2 #1 | Pins 1-4: DAC for master out (MCLK, LRCK, SCLK, SDIN). Pins 7-10: ADC for Deck A in (MCLK, LRCK, SCLK, SDOUT) |
| JB | Pmod I2S2 #2 | Same pins. DAC for headphone cue out, ADC for Deck B in |
| JC | STM32 Nucleo | Pins 1-4: CS, MOSI, MISO, SCK. Pin 7: READY. Pin 11: GND |
| JXADC | Unused | Spare |

Set jumper JP1 on both Pmod I2S2 modules to SLV before powering up.

### Basys 3 switches

| Switch | Function | Handled by |
| --- | --- | --- |
| SW0-SW1 | Channel fader curve: smooth, linear, sharp | STM32, read from STATUS |
| SW2 | Crossfader curve: constant power or cut | STM32, read from STATUS |
| SW3 | Meter source: master L/R or Deck A/B | FPGA |
| SW4 | Test tone | FPGA |
| SW5 | Bypass | FPGA |
| SW6 | Standalone mode (FR-24) | FPGA |
| SW7-SW15 | Spare | |

Switches pass through synchronizers and a debounce in the FPGA.

### Controls (all to the STM32)

- **17 analog controls**: trim x2, EQ x6, filter x2, channel fader x2, crossfader, master, headphone level, headphone blend, echo level.
- **Free ADC inputs on the NUCLEO-F446RE**: 13 by default: PA0, PA1, PA4, PA6, PA7, PB0, PB1 and PC0-PC5. PA2 and PA3 carry the ST-LINK serial port (solder bridges SB13 and SB14), and PA5 drives the green user LED, LD2. The SPI link uses SPI2 on PB12-PB15, so none of these inputs is lost.
- **Allocation**: 9 direct inputs for the 2 faders, crossfader, 2 filters, master, headphone level, headphone blend and echo level. A 74HC4051 8:1 multiplexer on a 10th input carries the 2 trims and 6 EQ knobs, using 3 GPIO select lines. That leaves 3 inputs spare.
- **6 buttons**: cue A, cue B, echo on, echo beat fraction, tap, split cue. Debounced in firmware.
- **Pin map**: every STM32 pin assignment (ADC, SPI2, READY, multiplexer selects, buttons, MIDI UART) is recorded in a pin map table in `mcu/` before wiring.
- **Parts**: 10 kOhm linear (B) pots everywhere, since tapers are applied in firmware. Use breadboard-mount slide pots for the faders, with the lightest, shortest-throw one as the crossfader.
- **Breadboard wiring**: power the pots from the Nucleo's 3.3 V and ground. Add 100 nF from each pot wiper to ground: for direct controls at the ADC pin, and for multiplexed controls at the multiplexer inputs, not on the shared ADC pin, where a capacitor would slow settling after each select change. Keep analog wires short and away from the SPI and I2S lines. Breadboard contacts add some noise, which the firmware's averaging and hysteresis absorb.

### Audio, power and grounding

- **ADC full scale**: the CS5343 clips at about 0.567 x VA peak-to-peak, which is 1.87 Vpp (0.66 Vrms) on the Pmod's 3.3 V supply. Phones and laptops fit, but 2 Vrms line sources such as CD and media players would clip by about 10 dB.
- **Input level switch (per deck)**: a DPDT switch selects a stereo resistive pad in front of the ADC. CONSUMER = no pad. LINE = -12 dB, using 3.3 kOhm in series and 1.1 kOhm to ground, so 2 Vrms lands near -2.4 dBFS. The pad's 825 Ohm output impedance stays under the datasheet's 2.5 kOhm source limit.
- **Turntables**: use an external phono preamp (RIAA EQ and about 40 dB of gain) with a line-level output. A bare cartridge signal would sit about 40 dB below ADC full scale and waste most of its dynamic range.
- **Headphones**: add a small headphone amplifier on the cue output for a usable listening level.
- **Power**: power each board from USB. Join the grounds once, at JC, and never connect the two 3.3 V rails.
- **Hum**: usually a ground loop through a laptop source. The fix is battery-powered sources or a USB isolator.

## Repository and build

### Layout

```
mixer/
├── docs/                     Requirements, architecture, bench reports
├── fpga/
│   ├── design/
│   │   ├── rtl/              VHDL-2008 sources and packages
│   │   ├── ip/               Xilinx IP configurations (.xci) only
│   │   └── constraints/      Pin, timing and bitstream constraints (.xdc)
│   ├── sim/                  Testbenches, VUnit run.py, Python reference
│   │   ├── tb/               Testbenches, one per module, plus the system test
│   │   └── model/            Python reference, coefficient generator, vector generation
│   ├── build/                Vivado build scripts (tracked)
│   │   └── out/              Generated: project files, IP output, reports, bitstreams (ignored)
│   └── docs/                 FPGA design notes
└── mcu/                      STM32 firmware, CMake project, pin map, host unit tests
```

- Everything Xilinx-generated goes under `fpga/build/out/`. The build script copies each `.xci` there before generating IP output, so `fpga/design/ip/` holds only tracked configuration files.
- `fpga/sim/model/` generates `eq_coeff_pkg.vhd` into `fpga/design/rtl/`. The generated package is committed, so synthesis needs no Python.
- Test vectors are generated by `run.py` at the start of each regression and are not committed.

### Build flow

- `vivado -mode batch -source fpga/build/build.tcl` runs a non-project build: it reads the RTL, IP and constraints, then runs synthesis, implementation and bitstream generation.
- The script passes the git short hash and dirty flag to `mixer_top` as generics, and sets `BITSTREAM.CONFIG.USR_ACCESS TIMESTAMP` so BUILD_TIME is filled automatically.
- It writes timing, utilization, CDC and DRC reports beside the bitstream in `fpga/build/out/`, and fails under the conditions in VR-07.

### Revision and versioning

FPGA_REV follows semantic versioning, kept in one place, `mixer_version_pkg`:

- **Major**: a change to the register map or SPI protocol that existing firmware cannot use. The STM32 refuses to unmute on a major mismatch.
- **Minor**: new features or registers that existing firmware can ignore.
- **Patch**: any other change to the RTL, constraints or IP, including fixes and tuning.

Rules:

- Every change that produces a released bitstream rolls FPGA_REV, and every release is tagged `fpga-vMAJOR.MINOR.PATCH` on the commit it was built from.
- The release build fails if the working tree is dirty, if the regression has not passed on that commit, or if a tag already exists for the FPGA_REV value.
- Development builds between releases keep the last FPGA_REV. GIT_HASH, DIRTY and BUILD_TIME still identify them exactly.
- Each release archives the bitstream, reports and regression log together.
- Firmware uses the same scheme with its own `mcu-vMAJOR.MINOR.PATCH` tags.

## Verification and test plan

Every RTL module passes its self-checking testbench in the regression (VR-01 to VR-07) before it goes on hardware. Bench measurements then confirm the performance requirements; the Verified by column above maps each one to a method.

1. **Reference model (v1)**: Python with NumPy and SciPy, in `fpga/sim/model/`.
   - It designs the crossover filters, quantizes the coefficients to Q2.22, and writes `eq_coeff_pkg.vhd`.
   - It generates stimulus, and computes expected outputs in 64-bit floating point using the same quantized coefficients, so the only difference from the HDL is arithmetic rounding.
   - It plots the EQ and crossfader curves for design review.
   - A bit-exact fixed-point model is v2.
2. **Unit testbenches**: self-checking, using VUnit with GHDL in VHDL-2008. OSVVM adds bus models, randomization and coverage. Exact blocks are checked bit for bit; DSP blocks are checked against the reference within the VR-05 limit. Key cases:
   - i2s\_rx and i2s\_tx: loopback, LRCK alignment, 24-bit sign extension.
   - spi\_slave and reg\_file: bursts, CRC errors on writes and reads, CS released mid-frame, commit timing, read-only registers, ID and revision values.
   - param\_smoother: time constant of the step response, no overshoot, SVF mode weight crossfade.
   - biquad and SVF engines: impulse and sine responses, coefficient sweeps at maximum rate, a1 convergence from reset, worst-case overflow vectors.
   - echo: pointer wraparound, crossfade on delay change, stability at maximum feedback, write-path saturation.
   - limiter and meters: thresholds, peak-hold timing, clip LED timing.
   - Saturation and the OVERFLOW flag in every block that narrows a word.
3. **System simulation**: `mixer_core` with I2S and SPI bus-functional models, feeding WAV files in and comparing WAV output with the reference. 1 s of audio is about 98 million clock cycles, and Verilator does not read VHDL. Long runs use GHDL's LLVM or GCC backend, plus a DSP-core testbench that feeds samples directly and skips the I2S serializers. The short form of each system test runs in the regression; long runs are done before each release.
4. **Regression**: `python fpga/sim/run.py` runs everything in steps 2 and 3, plus the firmware host tests. It runs on every push in GitHub Actions (VR-08) and must pass before merges and releases (VR-03). Every bug fix adds a test (VR-04).
5. **Static checks**: Vivado timing summary, report\_cdc (the SPI and switch synchronizers should be the only asynchronous crossings), lint and utilization reports. All are produced by the build script and gated by VR-07.
6. **Hardware bring-up**: an ILA (integrated logic analyzer) on the datapath, standalone and test-tone modes, the revision registers read over SPI, and an STM32 debug UART.
7. **Bench measurements**: a USB audio interface with Room EQ Wizard. Measure frequency response, THD+N at 1 kHz, noise floor, EQ kill depth, loopback latency, and zipper noise (spectrogram while sweeping knobs).

## Milestones, risks and decisions

The build goes in seven steps. Each one ends with something you can hear or measure, so problems show up early. The regression and build script exist from milestone 1 and grow with each step.

### Milestones

1. **Passthrough**: clocks, I2S RX and TX, Deck A in to master out in standalone mode, build script, regression in CI. Exit: clean audio, bit-exact in simulation, regression passing.
2. **Two decks, fixed mix**: second Pmod, buses, unity gains in standalone mode. Exit: both decks reach master and cue.
3. **Control link**: STM32 firmware, SPI slave, register file with ID and revision registers, smoothing. Exit: every fader moves with no zipper noise; FPGA_REV and GIT_HASH read correctly over SPI.
4. **EQ and filter**: biquad and SVF engines. Exit: within the VR-05 limit against the reference, kill depth measured.
5. **v1 mixing complete**: crossfader curves, cue, meters, limiter. Exit: every Must requirement passes.
6. **Echo and tap tempo**. Exit: beat-synced echo, click-free changes of delay time.
7. **Measure and publish**: bench report with traceability table, README, block diagram, demo video, tagged release.

### Risks

| Risk | Impact | Mitigation |
| --- | --- | --- |
| Clock jitter from the MMCM raises converter noise | Medium | Integer MMCM settings; measure in milestone 1. Fallback: an external 24.576 MHz audio oscillator module |
| Low-frequency biquads add noise | Medium | 32-bit data; measure the biquad engine's noise floor in simulation against the reference before integration |
| No bit-exact model in v1, so fixed-point errors could hide inside the tolerance | Low | Reference uses the same quantized coefficients, so any error larger than rounding noise fails the -120 dBFS limit; errors of a few LSB, such as a wrong rounding mode, are caught by v2's bit-exact model. Exact blocks are checked bit for bit |
| Pot noise causes jitter or zipper noise | Medium | Oversampling, hysteresis, FPGA smoothing |
| Ground-loop hum | Medium | Battery-powered sources or a USB isolator |
| Too few ADC inputs on the Nucleo | Low | 74HC4051 multiplexer or a rotary encoder |
| Long system simulations | Low | GHDL with its LLVM backend, a DSP-core testbench that skips I2S, short vectors in the regression |
| Block RAM too tight for an ILA after the echo is added | Low | Echo depth generic reduced during debug |

### Decisions

- [x] Which Nucleo-64 model? It sets the ADC input count, FPU and USB options.

  **Decision:** NUCLEO-F446RE (MB1136). 13 ADC inputs are free by default, so a 74HC4051 multiplexer carries the 8 slow controls. Its ADC has no hardware oversampler, so the firmware averages readings instead.
- [x] VHDL or SystemVerilog? UK audio employers lean toward VHDL, US roles toward SystemVerilog.

  **Decision:** VHDL-2008, verified with VUnit and GHDL.
- [x] Keep the crossovers at 300 Hz and 3 kHz, or tune them by ear after milestone 4?

  **Decision:** keep 300 Hz and 3 kHz with LR4 slopes. Both sit inside the usual isolator range of about 250-300 Hz and 2.5-4 kHz. Retuning later only means regenerating the ROM coefficients.
- [x] What is the Pmod I2S2 input full-scale level with your sources?

  **Decision:** a per-deck CONSUMER/LINE switch takes everything from phones to 2 Vrms line sources without clipping. Turntables go through an external phono preamp. See FR-01, PR-15 and Hardware.
- [x] Echo memory: stereo 16-bit (682 ms maximum) or mono 24-bit?

  **Decision:** stereo, as on DJ mixers, stored at 16 bits with dither for up to 682 ms. 16 bits (about 96 dB) already exceeds the ADC's 94 dB dynamic range at 3.3 V. Deeper words would need external memory, which the Basys 3 lacks.
- [x] Control panel build: breadboard, perfboard or a 3D-printed panel?

  **Decision:** breadboard. Wiring notes are under Hardware and interconnect.
- [x] Bit-exact fixed-point golden model in v1, or later?

  **Decision:** v2. v1 checks DSP blocks against a floating-point reference that uses the same quantized coefficients (VR-05), and checks exact blocks bit for bit. The Python reference is still needed in v1, because it designs the filters and generates the coefficient ROM.
- [x] How does the SVF get a1 = 1 / (1 + g(g + k)) when g is ramped per sample?

  **Decision:** the FPGA refines a1 with two Newton-Raphson steps per sample from its previous value. No divider or lookup table is needed, and the STM32 still sends only g and k.
- [x] SPI clock and peripheral?

  **Decision:** SPI2 at 5.625 MHz (APB1 / 8) on PB12-PB15. 8 MHz is not reachable at a 180 MHz system clock, and SPI1's default pins would take two ADC inputs.
- [x] Who handles test, bypass and meter-source switches?

  **Decision:** the FPGA, directly. Bench and bring-up modes then work without the STM32.

### Sources

- [Basys 3 reference manual](https://reference.digilentinc.com/basys3/refmanual) (Digilent)
- [Pmod I2S2 reference manual](https://reference.digilentinc.com/pmod/pmodi2s2/reference-manual) (Digilent)
- [CS5343 analog characteristics](https://www.omo-ic.com/pdf/389711/CS5343-DZZ/P4-P6.html) (Cirrus Logic datasheet excerpt)
- [NUCLEO-F446RE board notes](https://nuttx.apache.org/docs/latest/platforms/arm/stm32f4/boards/nucleo-f446re/index.html) (Apache NuttX)
- [Omnitronic ISO-23 isolator](https://steinigke.de/en/mpn10355900-omnitronic-iso-23-dj-isolator.html) (band ranges)
- [Mixxx mixing EQ preferences](https://manual.mixxx.org/2.4/it/chapters/preferences/equalizers) (default crossovers)
- AMD UG472, 7 Series FPGAs Clocking Resources, and DS181, Artix-7 data sheet (MMCM ranges and VCO limits)
- ST RM0390, STM32F446xx reference manual (SPI clocking, ADC)
- Andrew Simper (Cytomic), "Solving the continuous SVF equations using trapezoidal integration and equivalent currents" (TPT SVF)
