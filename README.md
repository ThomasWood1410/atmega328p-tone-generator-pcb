# ATmega328P Tone Generator & LED Controller (`EE.ELE.250`)

Final project for **EE.ELE.250 (Microcontrollers)** at Tampere University, covering schematic capture, PCB layout, and bare-metal C firmware for an **ATmega328P** system that generates variable-frequency sound (50–1000 Hz) and controls a breathing LED.

## Project Overview

* **Target MCU:** Microchip ATmega328P (programmed in C, simulated in Proteus 8)
* **Audio Output:** Square-wave signal from **50 Hz to 1000 Hz** played via a sounder (`LS1`)
* **Frequency Control:** Analog potentiometer (`RV1`, scaled to 50–1000 Hz via ADC) and UART terminal commands (`+` / `-` in **10 Hz** steps)
* **LED Feedback:** Smooth breathing brightness effect driven by timer/counter PWM when active
* **Power Management:** Push-button / soft on-off control that enters **low-power sleep mode** when off and resumes normal operation when switched back on
* **Serial Telemetry:** Sends the active sound frequency (e.g., `frequency is ??? Hz`) to the Proteus Virtual Terminal every **2 seconds**

## Hardware & Pinout

| Subsystem / Component | Reference | MCU Pin / Interface | Role |
| :--- | :--- | :--- | :--- |
| Microcontroller | `U2` | ATmega328P | Main controller + bypass/decoupling capacitors (`C8`, `C9`) |
| Power Supply | `J2`, `D2`, `U3`, `C6`, `C7` | Power rail (e.g., LM7805 stage) | Regulated board power |
| Crystal Oscillator | `X1` | `PB6`, `PB7` (+ caps) | External clock source (16 MHz specification) |
| Sounder | `LS1` | `PB1` | Variable-frequency square wave (50–1000 Hz) |
| Potentiometer | `RV1` | `PC1` (ADC) | Analog frequency adjustment (50–1000 Hz) |
| LED + Series Resistor | `D1`, `R1` | PWM / GPIO pin | Smooth breathing effect when active |
| Button / Switch | `SW2` / `PD2` | External interrupt / input | Toggles active state and low-power sleep mode |
| Virtual Terminal / Serial | `J5` / `PD0`, `PD1` | UART (`RXD`/`TXD`) | `+`/`-` frequency tuning and 2-second status output |
| ISP Header | `J1` | 2x3 pin header | In-system programming interface |

## Firmware Structure (`main.c`)

* **System Tick (Timer 0):** Tracks elapsed time (e.g., 1 ms tick) to schedule periodic UART frequency reports every 2 seconds.
* **Tone Generation (Timer 1):** Produces the square wave on the sounder output across 50–1000 Hz.
* **LED Breathing (Timer 2 / PWM):** Smoothly ramps PWM duty cycle up and down while the system is in the active state.
* **ADC Sampling:** Reads the potentiometer voltage and maps it into the `50..1000` Hz range.
* **UART Interface:** Parses `+` and `-` characters to step frequency by `±10 Hz` (clamped within `50..1000` Hz) and outputs frequency updates every 2 seconds.
* **Sleep Mode:** Disables active output and puts the ATmega328P into a low-power sleep mode until woken by the button/switch.

## Repository Contents

* `main.c` — Bare-metal C source code for the ATmega328P
* Proteus 8 project files — Schematic capture and manually routed PCB layout
* `Project Report.pdf` — Course report covering execution, design choices, and PCB layout figure

## How to Build & Simulate

1. Compile `main.c` for **ATmega328P** (e.g., in Microchip Studio or `avr-gcc`) to generate the `.hex` file.
2. Open the project in **Proteus 8** and assign the compiled `.hex` file to the ATmega328P.
3. Run the simulation, open the **Virtual Terminal**, rotate the potentiometer or send `+`/`-` to adjust frequency, and test toggling sleep mode with the button.
