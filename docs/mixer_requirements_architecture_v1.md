# FPGA DJ mixer: requirements and architecture

Nov 24, 2026 · @fritzke

## Overview

This is a two-deck, club-style DJ mixer. The Basys 3 FPGA processes all audio sample by sample at 48 kHz, and an STM32 Nucleo reads the controls and sends parameters to it over SPI. The project is built to portfolio standard: real-time audio HDL, bit-exact verification against a model, and a microcontroller-to-FPGA register interface, the same split used in commercial mixers.

### Goals (v1)

- Two stereo line inputs feeding a master output and a headphone cue output.
- Per-deck trim, 3-band isolator EQ with full kill, sweep filter and channel fader, plus a crossfader with selectable curves.
- Beat-synced echo with tap tempo, LED level meters and a master soft limiter.
- FPGA processing latency under 0.1 ms, and no clicks or zipper noise from any control.
- Every DSP block bit-exact against a Python fixed-point model.

### Out of scope (v1)

- A built-in phono (RIAA) preamp, microphone inputs, booth output, and S/PDIF or USB audio. Turntables connect through an external phono preamp.
- Automatic BPM detection, recording, and more than two decks.
- Custom PCB and enclosure. The control panel is built on a breadboard.

### Platform

| Component | Role | Key specs |
| --- | --- | --- |
| Digilent Basys 3 (AMD Artix-7 XC7A35T) | Entire audio path, meters, display | 90 DSP slices, 1,800 Kb block RAM, 100 MHz oscillator, 16 LEDs, 4 Pmod ports |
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
| FR-06 | Per-deck sweep filter on one knob: low-pass left of center, high-pass right of center, bypassed at center. | Should |
| FR-07 | Per-deck channel fader with a selectable curve (smooth, linear, sharp). | Must |
| FR-08 | Crossfader with a selectable curve: constant-power blend, or sharp cut for scratching. | Must |
| FR-09 | Per-deck cue button sends that deck to the headphone bus, taken after the EQ and before the fader. | Must |
| FR-10 | Headphone cue/master blend knob and headphone level knob. | Must |
| FR-11 | Split cue: cue in the left ear and master in the right, both mono. | Could |
| FR-12 | Master level knob. | Must |
| FR-13 | Master soft limiter that prevents digital clipping, with a clip indicator. | Must |
| FR-14 | Beat echo on the master: delay of 1/4, 1/2, 3/4 or 1 beat, a level knob and an on/off button. | Should |
| FR-15 | Tap-tempo button sets the echo BPM, from 70 to 180. | Should |
| FR-16 | Echo repeats fade out naturally when the echo is switched off. | Could |
| FR-17 | Two 8-LED peak meters with peak hold and a clip LED. A switch selects master L/R or Deck A/B. | Must |
| FR-18 | 7-segment display shows the BPM, or for 2 s the value of the last control moved. | Should |
| FR-19 | Pop-free power-up: outputs stay muted until the codecs and parameters are valid, then ramp up. | Must |
| FR-20 | If the control link drops, the mixer holds the last settings and flags the fault. | Should |
| FR-21 | Test mode, set by switches: an internal 1 kHz tone and bypass routing for bench measurements. | Should |
| FR-22 | MIDI out sends every control as a control change, so the mixer can drive DJ software. | Could |

## Audio performance requirements

The digital path must stay well below the converters' own noise and distortion, so that the codecs, not the HDL, set the audio quality.

| ID | Requirement | Target | Verified by |
| --- | --- | --- | --- |
| PR-01 | Sample rate | About 48 kHz from one FPGA-generated clock. Exactly 48.000 kHz is not required, because there are no external digital sources | Clock measurement |
| PR-02 | Converter word length | 24-bit in and out | Inspection |
| PR-03 | Internal precision | 32-bit audio words, digital-path noise at or below -120 dBFS | Model and simulation |
| PR-04 | Headroom | No internal overflow with 0 dBFS on both decks at maximum trim and EQ boost (+24 dB worst case) | Simulation, worst-case vectors |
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

## System architecture

The FPGA owns everything that runs at audio rate or needs sample-accurate timing. The STM32 owns everything that runs at human speed or needs floating-point math.

&#91;embedded content: system block diagram · audio and control paths\]

Audio passes only through the FPGA, from the input converters to the output converters. The STM32 touches only parameters, so a firmware fault cannot interrupt the audio.

| Function | Runs on | Why |
| --- | --- | --- |
| I2S clocks and serial audio | FPGA | Needs sample-accurate timing |
| All DSP: EQ, filter, gains, mix, echo, limiter | FPGA | Runs per sample at 48 kHz with fixed latency |
| Parameter smoothing | FPGA | Must ramp per sample to avoid zipper noise |
| Meters, LEDs, 7-segment display | FPGA | Wired directly to the board |
| Reading knobs and faders, calibration | STM32 | 12-bit ADC with many inputs |
| Tapers, crossfader curves, filter coefficients | STM32 | Floating-point math (dB, tan, cos) that is easy to retune in firmware |
| Tap tempo, BPM to delay length | STM32 | Timing at human speed |
| MIDI | STM32 | UART protocol handling |

### Key decisions

1. The STM32 sends final linear gains and filter coefficients, never raw knob readings. The FPGA computes no logs or trig, which keeps the HDL focused on DSP.
2. Firmware multiplies fader by crossfader into one gain per deck. This saves multipliers and keeps all curve math in one place.
3. The FPGA smooths every parameter per sample. The STM32 updates at 1 kHz, and gains that stepped at that rate would cause zipper noise.
4. The FPGA is the clock master for both Pmods, so all audio logic runs in one clock domain. SPI is the only asynchronous input.
5. Audio never passes through the STM32. A firmware crash or reset cannot interrupt the audio; the FPGA keeps its last settings.

## FPGA architecture

One system clock drives everything. Each 48 kHz frame gives 2,048 clock cycles, and time-shared engines finish all of the frame's DSP in a fraction of that budget.

### Clocking and timing

- An MMCM turns the 100 MHz oscillator into a system clock near 98.304 MHz (8 x 12.288 MHz). For example, D = 5, M = 49.125 and O = 10 give 98.25 MHz and Fs of about 47.97 kHz (-0.06%). Confirm the values in the Vivado Clocking Wizard.
- Counters derive every audio clock from that system clock: MCLK = sys/8 (256 Fs), SCLK = sys/32 (64 Fs), LRCK = sys/2048 (Fs). Drive them out through ODDR output registers.
- All audio logic runs in this one clock domain, with a frame strobe every 2,048 cycles. The small rate error is harmless, because the FPGA clocks every converter.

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
3. **Sweep filter**: a topology-preserving state-variable filter (TPT SVF) with low-pass or high-pass output. Coefficients come from the STM32 and are ramped per sample. Unlike a direct-form biquad, it stays stable and clean under fast sweeps.
4. **Cue tap** (before the fader) to the cue bus.
5. **Channel gain** (fader x crossfader) to the master bus.

Master: Deck A + Deck B, then echo (insert, wet/dry), master level and soft limiter, then I2S TX on Pmod #1.

Headphones: cue bus x cue gain + master x master gain, then soft clip, then I2S TX on Pmod #2.

### Echo

- A stereo delay line in block RAM, 32,768 samples deep, giving up to 682 ms. Samples are stored at 16 bits, reduced from 32 bits with TPDF dither. Each RAMB36 is set to 32K x 1, so the line uses 32 of the 50 blocks.
- A 1-beat echo is available at 88 BPM and above. At slower tempos the firmware limits the beat fraction.
- A gentle low-pass filter in the feedback path makes each repeat slightly darker.
- When the delay time changes, the output crossfades from the old read position to the new one over about 10 ms, so there is no click.

### Limiter and meters

- v1: a soft clipper (cubic curve) above -3 dBFS, with hard saturation at 0 dBFS and a clip flag. v2: a peak limiter that computes gain from a reciprocal lookup table.
- Meters: peak detectors with instant attack, a fall of about 20 dB per 1.5 s and a 1 s peak hold. They compare against fixed linear thresholds from -30 to 0 dBFS, so the hardware needs no log math. Peak values can be read over SPI.

### Fixed-point formats

| Signal | Format | Notes |
| --- | --- | --- |
| Converter samples | 24-bit signed | I2S slots |
| Internal audio | 32-bit signed, Q5.26 | +30 dB of headroom, smallest step at -156 dBFS |
| Filter coefficients | 25-bit signed, Q2.22 | Biquad a1 approaches -2, so 2 integer bits are needed |
| Gains | 25-bit signed, Q4.20 | Up to x16 (+24 dB) |
| Multiply-accumulate | Two DSP48E1 slices in a 17-bit shifted cascade | 32 x 25 multiply, rounded once per filter output |

### Module hierarchy

```
mixer_top
├── clk_gen          MMCM, frame strobe, clock enables
├── i2s_clk_out      MCLK/SCLK/LRCK to both Pmods
├── i2s_rx x2, i2s_tx x2
├── spi_slave -> reg_file   shadow and active banks, CRC-8
├── param_smoother   one-pole ramp per parameter
├── dsp_sequencer    per-frame schedule
│   ├── biquad_engine   isolator EQ, coefficient ROM
│   ├── svf_engine      sweep filters
│   ├── mix_engine      gains, buses, headphone blend
│   ├── echo            block-RAM delay line
│   └── soft_limiter    master and headphones
├── meters -> led_driver
├── seg7_driver
└── test_tone        NCO and sine table
```

Written in VHDL-2008. Fixed-point math uses numeric\_std signed types with explicit widths, so every rounding point is visible in the code and matches the Python model.

### Resource estimate

| Block | DSP slices | RAMB36 |
| --- | --- | --- |
| Biquad engine | 2 | 1 |
| SVF engine | 4 | 0 |
| Mix engine | 2 | 0 |
| Echo | 2 | 32 |
| Limiter, smoothers, test tone | 4 | 1 |
| Total | About 14 of 90 (16%) | About 34 of 50 (68%) |

These are estimates. Block RAM is the limiting resource, and the echo sets it.

## STM32 firmware architecture

The firmware is bare-metal and runs on a 1 kHz control tick. Each tick it reads the controls, cleans up the readings, converts them to gains and coefficients, and sends them to the FPGA.

### Control loop

1. **ADC scan**: DMA scans the ADC inputs continuously, and the firmware averages 16 conversions per reading, since the F446's ADC has no hardware oversampler. Each control is read about 2,000 times per second. The 8 trims and EQ knobs share one input through a 74HC4051 multiplexer.
2. **Conditioning**: per-control end-stop calibration, a few LSB of hysteresis, and a dead zone around the center of detented knobs.
3. **Mapping**:
   - Channel faders: dB-linear taper, with the bottom of travel going to mute below -60 dB. Curve set by FR-07.
   - Crossfader: constant-power curve, gain A = cos(pi x / 2) and gain B = sin(pi x / 2). The cut curve reaches full level within about the first 3% of travel, and that cut-in point is adjustable.
   - EQ knobs: kill at full left, unity at the center detent, +6 dB at full right.
   - Filter knob: exponential cutoff sweep. The STM32 computes SVF coefficients g = tan(pi fc / Fs) and k = 1/Q, with a fixed resonance.
   - Deck gain = fader gain x crossfader gain.
4. **Tap tempo**: averages the last 4 tap intervals and resets after 2 s without a tap. Echo delay in samples = Fs x 60 / BPM x beat fraction, limited to the buffer length.
5. **Send**: writes the changed registers plus COMMIT over SPI, then reads back status and meter peaks.
6. **MIDI (Could)**: sends a control change when a control moves, over UART at 31,250 baud.

### Startup and fault handling

- Startup: wait for the FPGA's READY line, check the ID and version register, write the full register set, COMMIT, then clear MUTE. The FPGA ramps the outputs up.
- An independent watchdog resets the STM32 if it hangs. The FPGA keeps the last settings while it recovers (FR-20).

### Code layout

| Layer | Contents |
| --- | --- |
| Drivers | ADC with DMA, SPI, UART, GPIO buttons (STM32 LL or HAL) |
| Controls | Calibration, hysteresis, tapers, curves |
| Protocol | Frame building, CRC-8, register map definitions |
| App | Tap tempo, settings state, startup sequence, MIDI |

## FPGA-STM32 interface

The link is SPI mode 0 at 8 MHz, with the STM32 as master. Registers are 32 bits wide and double-buffered, and a commit applies them together at the next audio frame.

### Protocol

- **Signals**: SCK, MOSI, MISO and CS on port JC, plus READY from the FPGA to the STM32. The boards share ground, but their 3.3 V rails stay separate.
- **Synchronization**: the FPGA samples the SPI lines with its system clock through 2-flop synchronizers. This needs SCK at or below sys/8, about 12 MHz.
- **Write frame**: CMD (0x01) · ADDR · COUNT · COUNT x 32-bit data, most significant byte first · CRC-8 over the whole frame. A frame with a bad CRC is dropped, and an error counter increments.
- **Read frame**: CMD (0x02) · ADDR · COUNT. The FPGA then shifts the data out on MISO.
- **Commit**: writes land in shadow registers. COMMIT copies them to the active bank at the next frame boundary, so related values (SVF g and k, both deck gains) change on the same sample.
- **Link watchdog**: if no valid frame arrives for 100 ms, the FPGA sets LINK\_LOST and holds the last values.

### Register map

| Address | Name | Access | Format | Description |
| --- | --- | --- | --- | --- |
| 0x00 | ID | R | 32-bit | Magic number and HDL version |
| 0x01 | STATUS | R | Bit fields | READY, LINK\_LOST, clip flags, CRC error count, Basys 3 switch states |
| 0x02 | CONTROL | W | Bit fields | MUTE, TEST\_TONE, BYPASS, METER\_SRC, SPLIT\_CUE |
| 0x03 | COMMIT | W | None | Apply shadow registers at the next frame |
| 0x10 | A\_TRIM | W | Q4.20 | Trim gain |
| 0x11-0x13 | A\_EQ\_LOW, A\_EQ\_MID, A\_EQ\_HIGH | W | Q4.20 | 0 = kill, 1.0 = flat, 2.0 = +6 dB |
| 0x14 | A\_SVF\_G | W | Q2.22 | tan(pi fc / Fs) |
| 0x15 | A\_SVF\_K | W | Q2.22 | Damping, 1/Q |
| 0x16 | A\_SVF\_MODE | W | 2 bits | Off, low-pass, high-pass |
| 0x17 | A\_GAIN | W | Q4.20 | Fader x crossfader |
| 0x18 | A\_CUE | W | 1 bit | Send to headphone bus |
| 0x20-0x28 | B\_\* | W | As Deck A | Same layout as 0x10-0x18 |
| 0x30 | MASTER\_GAIN | W | Q4.20 | Master level |
| 0x31 | LIMIT\_THRESH | W | Q5.26 | Soft-clip threshold |
| 0x38 | HP\_CUE\_GAIN | W | Q4.20 | Blend x headphone level |
| 0x39 | HP\_MASTER\_GAIN | W | Q4.20 | Blend x headphone level |
| 0x40 | ECHO\_DELAY | W | 15 bits | Delay in samples, up to 32,767 |
| 0x41 | ECHO\_FEEDBACK | W | Q4.20 | Repeat level |
| 0x42 | ECHO\_WET | W | Q4.20 | Echo level |
| 0x43 | ECHO\_ON | W | 1 bit | Echo input on/off; repeats keep fading (FR-16) |
| 0x48 | SMOOTH\_SHIFT | W | 2 x 4 bits | Ramp speed: normal controls, crossfader |
| 0x50-0x53 | PEAK\_A, PEAK\_B, PEAK\_ML, PEAK\_MR | R | Q5.26 | Peak since last read |
| 0x58 | DISPLAY | W | 16 bits | Four digits for the 7-segment display |

## Hardware and interconnect

The two Pmod I2S2 modules and the SPI link use three of the Basys 3's four Pmod ports. All knobs, faders and buttons wire to the STM32 only.

### Port assignments

| Port | Connects to | Signals |
| --- | --- | --- |
| JA | Pmod I2S2 #1 | Pins 1-4: DAC for master out (MCLK, LRCK, SCLK, SDIN). Pins 7-10: ADC for Deck A in (MCLK, LRCK, SCLK, SDOUT) |
| JB | Pmod I2S2 #2 | Same pins. DAC for headphone cue out, ADC for Deck B in |
| JC | STM32 Nucleo | Pins 1-4: CS, MOSI, MISO, SCK. Pin 7: READY. Pin 11: GND |
| JXADC | Unused | Spare |
| Onboard switches | FPGA | Fader and crossfader curve, meter source, test mode. The STM32 reads them from STATUS |

Set jumper JP1 on both Pmod I2S2 modules to SLV before powering up.

### Controls (all to the STM32)

- **17 analog controls**: trim x2, EQ x6, filter x2, channel fader x2, crossfader, master, headphone level, headphone blend, echo level.
- **Free ADC inputs on the NUCLEO-F446RE**: 13 by default: PA0, PA1, PA4, PA6, PA7, PB0, PB1 and PC0-PC5. PA2 and PA3 carry the ST-LINK serial port (solder bridges SB13 and SB14), and PA5 drives the green user LED, LD2.
- **Allocation**: 9 direct inputs for the 2 faders, crossfader, 2 filters, master, headphone level, headphone blend and echo level. A 74HC4051 8:1 multiplexer on a 10th input carries the 2 trims and 6 EQ knobs, using 3 GPIO select lines. That leaves 3 inputs spare.
- **6 buttons**: cue A, cue B, echo on, echo beat fraction, tap, split cue. Debounced in firmware.
- **Parts**: 10 kOhm linear (B) pots everywhere, since tapers are applied in firmware. Use breadboard-mount slide pots for the faders, with the lightest, shortest-throw one as the crossfader.
- **Breadboard wiring**: power the pots from the Nucleo's 3.3 V and ground, add 100 nF from each ADC pin to ground, and keep analog wires short and away from the SPI and I2S lines. Breadboard contacts add some noise, which the firmware's averaging and hysteresis absorb.

### Audio, power and grounding

- **ADC full scale**: the CS5343 clips at about 0.567 x VA peak-to-peak, which is 1.87 Vpp (0.66 Vrms) on the Pmod's 3.3 V supply. Phones and laptops fit, but 2 Vrms line sources such as CD and media players would clip by about 10 dB.
- **Input level switch (per deck)**: a DPDT switch selects a stereo resistive pad in front of the ADC. CONSUMER = no pad. LINE = -12 dB, using 3.3 kOhm in series and 1.1 kOhm to ground, so 2 Vrms lands near -2.4 dBFS. The pad's 825 Ohm output impedance stays under the datasheet's 2.5 kOhm source limit.
- **Turntables**: use an external phono preamp (RIAA EQ and about 40 dB of gain) with a line-level output. A bare cartridge signal would sit about 40 dB below ADC full scale and waste most of its dynamic range.
- **Headphones**: add a small headphone amplifier on the cue output for a usable listening level.
- **Power**: power each board from USB. Join the grounds once, at JC, and never connect the two 3.3 V rails.
- **Hum**: usually a ground loop through a laptop source. The fix is battery-powered sources or a USB isolator.

## Verification and test plan

Every DSP block must match a Python fixed-point model bit for bit in simulation before it goes on hardware. Bench measurements then confirm the performance requirements; the Verified by column above maps each one to a method.

1. **Golden model**: a Python/NumPy fixed-point model of each block, using the same Q formats and rounding. It generates the test stimulus and expected outputs, and plots the EQ and crossfader curves for design review.
2. **Unit testbenches**: self-checking, bit-exact against the model, using VUnit with GHDL in VHDL-2008. OSVVM or UVVM can add ready-made bus models and coverage. Key cases:
   - i2s\_rx and i2s\_tx: loopback, LRCK alignment, 24-bit sign extension.
   - spi\_slave and reg\_file: bursts, CRC errors, CS released mid-frame, commit timing.
   - param\_smoother: time constant of the step response, no overshoot.
   - biquad and SVF engines: impulse and sine responses, coefficient sweeps, worst-case overflow vectors.
   - echo: pointer wraparound, crossfade on delay change, stability at maximum feedback.
   - limiter and meters: thresholds and peak-hold timing.
3. **System simulation**: the full top level with I2S and SPI bus-functional models, feeding WAV files in and comparing WAV output with the model. 1 s of audio is about 98 million clock cycles, and Verilator does not read VHDL. Long runs use GHDL's LLVM or GCC backend, plus a DSP-core testbench that feeds samples directly and skips the I2S serializers.
4. **Static checks**: Vivado timing summary, report\_cdc (SPI should be the only asynchronous crossing), lint and utilization reports.
5. **Hardware bring-up**: an ILA (integrated logic analyzer) on the datapath, test-tone mode, and an STM32 debug UART.
6. **Bench measurements**: a USB audio interface with Room EQ Wizard. Measure frequency response, THD+N at 1 kHz, noise floor, EQ kill depth, loopback latency, and zipper noise (spectrogram while sweeping knobs).

## Milestones, risks and decisions

The build goes in seven steps. Each one ends with something you can hear or measure, so problems show up early.

### Milestones

1. **Passthrough**: clocks, I2S RX and TX, Deck A in to master out. Exit: clean audio, bit-exact in simulation.
2. **Two decks, fixed mix**: second Pmod, buses, gains set from the switches. Exit: both decks reach master and cue.
3. **Control link**: STM32 firmware, SPI slave, register file, smoothing. Exit: every fader moves with no zipper noise.
4. **EQ and filter**: biquad and SVF engines. Exit: bit-exact against the model, kill depth measured.
5. **v1 mixing complete**: crossfader curves, cue, meters, limiter. Exit: every Must requirement passes.
6. **Echo and tap tempo**. Exit: beat-synced echo, click-free changes of delay time.
7. **Measure and publish**: bench report, README, block diagram, demo video.

### Risks

| Risk | Impact | Mitigation |
| --- | --- | --- |
| Clock jitter from the MMCM raises converter noise | Medium | Measure in milestone 1. Fallback: an external 24.576 MHz audio oscillator module |
| Low-frequency biquads add noise | Medium | 32-bit data; check noise in the model before writing HDL |
| Pot noise causes jitter or zipper noise | Medium | Oversampling, hysteresis, FPGA smoothing |
| Ground-loop hum | Medium | Battery-powered sources or a USB isolator |
| Too few ADC inputs on the Nucleo | Low | CD4051 multiplexer or a rotary encoder |
| Long system simulations | Low | GHDL with its LLVM backend, a DSP-core testbench that skips I2S, short vectors in unit tests |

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

### Sources

- [Basys 3 reference manual](https://reference.digilentinc.com/basys3/refmanual) (Digilent)
- [Pmod I2S2 reference manual](https://reference.digilentinc.com/pmod/pmodi2s2/reference-manual) (Digilent)
- [CS5343 analog characteristics](https://www.omo-ic.com/pdf/389711/CS5343-DZZ/P4-P6.html) (Cirrus Logic datasheet excerpt)
- [NUCLEO-F446RE board notes](https://nuttx.apache.org/docs/latest/platforms/arm/stm32f4/boards/nucleo-f446re/index.html) (Apache NuttX)
- [Omnitronic ISO-23 isolator](https://steinigke.de/en/mpn10355900-omnitronic-iso-23-dj-isolator.html) (band ranges)
- [Mixxx mixing EQ preferences](https://manual.mixxx.org/2.4/it/chapters/preferences/equalizers) (default crossovers)
