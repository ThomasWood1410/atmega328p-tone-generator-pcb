# Sounder and LED Control with ATmega328P

Embedded systems final project for **EE.ELE.250 (Microcontrollers)** at Tampere University, featuring bare-metal C firmware (`main.c`) alongside a Proteus 8 schematic and manually routed PCB layout.

## Overview

This project implements an interactive embedded system on an **ATmega328P** microcontroller that controls a piezoelectric sounder and an LED using hardware timers, PWM, ADC, UART serial communication, external interrupts, and low-power sleep modes.

### Key Features
* **Variable-Frequency Sounder:** Generates audio frequencies between **50 Hz and 1000 Hz** via Timer 1, adjustable using both an analog potentiometer and UART commands.
* **Breathing LED Effect:** Continuously fades LED brightness up and down using hardware PWM.
* **UART Command & Telemetry Interface:** Receives `+` and `-` commands over serial to fine-tune frequency in **10 Hz** steps and reports the active frequency every **2 seconds**.
* **Power-Down Sleep Control:** Uses a hardware push-button interrupt to toggle the system between active operation and **power-down sleep mode**.
* **Hardware Design:** Includes both a schematic capture and a manually routed, DRC-verified PCB layout designed in Proteus 8.

---

## Hardware Architecture & Pinout

The circuit centers around the **ATmega328P (`U2`)** with external clock crystal, analog input, user button, UART interface, and decoupling capacitors:

| Component | Reference | ATmega328P Pin | Function |
| :--- | :--- | :--- | :--- |
| Sounder | `LS1` | `PB1` (OC1A) | Variable-frequency square-wave output (50–1000 Hz) |
| LED | `D1` | `PB3` / `PD3` (OC2B) | PWM brightness modulation (breathing effect) |
| Crystal Oscillator | `X1` | `PB6`, `PB7` | External system clock source |
| Potentiometer | `RV1` | `PC1` (ADC1) | Analog voltage input mapped to sound frequency |
| Virtual Terminal / UART | `J5` | `PD0` (RXD), `PD1` (TXD) | Serial command input (`+`/`-`) and frequency logging |
| Push Button | `SW2` | `PD2` (INT0) | Toggles ON state and Power-Down sleep mode |
| Decoupling Capacitors | `C8`, `C9` | `AREF`, `AVCC` | Analog reference and supply filtering |

*(Note: Firmware simulation was validated against the reference course schematic in Proteus 8 to ensure accurate peripheral timing.)*

---

## Firmware Architecture (`main.c`)

Written in register-level C for the ATmega328P without external framework abstractions:

* **Timer 0:** Configured as a **1 ms** system tick counter for non-blocking task scheduling (such as 2-second UART telemetry reporting).
* **Timer 1:** Drives the sounder on `PB1` at the target frequency (50–1000 Hz).
* **Timer 2:** Generates PWM output to smoothly ramp LED brightness up and down.
* **ADC (`PC1`):** Samples the potentiometer and maps the reading to the 50–1000 Hz frequency range.
* **UART (`PD0`/`PD1`):** Listens for `+` and `-` inputs to adjust frequency by ±10 Hz and transmits current frequency readings every 2 seconds.
* **External Interrupt & Sleep (`PD2`):** Pressing the button shuts down outputs and places the MCU into **power-down sleep mode**; pressing it again wakes the MCU and resumes normal operation.

---

## Operation Flow

1. **Startup:** System powers on in the active (`ON`) state.
2. **Frequency Control:** Rotate potentiometer `RV1` for continuous frequency adjustment (50–1000 Hz), or send `+` / `-` in the Virtual Terminal to step by ±10 Hz.
3. **LED Feedback:** The LED continuously pulses from dim to bright and back.
4. **Sleep / Wake:** Press the push button (`PD2`) once to turn off peripherals and enter power-down sleep; press again to wake and restart normal operation.

---

## Tools Used

* **Microcontroller:** Microchip AVR ATmega328P
* **Language:** Bare-metal C (`main.c`)
* **EDA & Simulation:** Proteus 8 Professional (Schematic Capture, PCB Layout, VSM Simulation)
