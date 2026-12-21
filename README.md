# STM32 · Six-zone office lighting

An STM32F103C8T6 controls four lamp groups in each of six zones. It uses motion, daylight and a work schedule to choose how many groups to switch on. A local keypad and an RS-485 interface provide manual control.

[Run the simulation](proteus/README.md) · [Explore the circuit](hardware/README.md) · [Read the report (PDF, Russian)](docs/technical-report-ru.pdf)

[![Proteus showing the STM32, six output banks, LCD and serial terminal](docs/screenshots/proteus/automatic.png)](docs/screenshots/proteus/automatic.png)

**Why do two occupied rooms get different lighting?** In this capture, `PIR=0C` means zones 3 and 4 both detect motion. Zone 3 reads 410 on the ADC and turns on all four groups. Zone 4 reads 2006 and turns on two. The percentages describe switched groups, not measured light output.

## Try it in a minute

1. Download the repository. Open [Office16.pdsprj](proteus/Office16.pdsprj) in Proteus 9 with STM32 simulation support. Keep the supplied HEX file beside it.
2. Press **Run** and wait for the first status block in **VT1**. Simulation time can advance slowly.
3. Switch **P3** from 1 to 0. With the default potentiometer settings, zone 3 should step from four lit LEDs to one. Restore P3, then increase **RV4** to simulate more daylight.

No simulator installed? Run `sh scripts/test.sh` with a C11 compiler, or [browse the captured scenarios](proteus/README.md#captured-scenarios).

## Inside the controller

| Layer | Implementation |
| --- | --- |
| [Control logic](firmware/Core/Src/control.c) | Five light levels, independent overrides, schedule and CRC-16 record validation. Pure C with no STM32 dependencies. |
| [Peripheral drivers](firmware/Core/Src/app.c) | Seven ADC channels, six PIR inputs, six 1-Wire buses, I²C peripherals and a USART command parser. |
| [Hardware](hardware/README.md) | Blue Pill, PCF8583 clock, MCP23017 keypad/LCD interface, 24LC256 EEPROM and a DS2408 per zone. |
| [Simulation](proteus/README.md) | Two ready-to-run input configurations, with switches, potentiometers and LED banks standing in for physical sensors and loads. |

During working hours (08:00 to 18:10, exclusive of the end time), occupied zones use the full five-step range. Vacant zones keep one group on if outdoor light falls below half the calibrated reference or the local ADC code is below 2458. Otherwise they switch off. The schedule also limits manual overrides.

## Repository guide

| Folder | What you’ll find |
| --- | --- |
| [firmware/](firmware/) | STM32CubeIDE project, CubeMX configuration and board firmware |
| [hardware/](hardware/) | KiCad schematics, PDF exports and pin assignments |
| [proteus/](proteus/) | Runnable simulation, [alternate inputs](proteus/alternate-inputs/) and [simulation-specific source files](proteus/firmware-overrides/) |
| [tests/](tests/) | Control logic tests that run on a computer |
| [scripts/](scripts/) | Build and test commands |
| [docs/](docs/) | Technical report and [screenshots](docs/screenshots/) |

## Build and test

In STM32CubeIDE, choose **File → Import → General → Existing Projects into Workspace**. Select [firmware/](firmware/) as the root directory and import the project named **Office**. Open [Office.ioc](firmware/Office.ioc) in STM32CubeMX to inspect the board configuration. The command-line builds use Bash and Arm GNU Toolchain with newlib-nano on your PATH.

```sh
sh scripts/test.sh          # Host tests, no board or simulator required
bash scripts/build.sh board     # build/board/Office.hex
bash scripts/build.sh proteus   # build/proteus/Office16.hex
```

> **Two targets.** The board design runs at 72 MHz. The Proteus model runs at 16 MHz, remaps three signals and uses software I²C. Use the [target comparison](hardware/README.md#target-differences) before choosing a build. The supplied simulation HEX is for Proteus only.

The [host tests](tests/test_control.c) sweep all 1,440 minutes of the day and 524,288 combinations of ADC code, outdoor state and motion mask. They also check manual overrides, timer rollover, EEPROM slot boundaries and every single-bit corruption of a sample 32-byte record.

Both targets were cross-compiled with GNU Tools for STM32 14.3.1. The rebuilt simulation HEX matched the included file byte for byte. Validation covers host tests and Proteus simulations. Physical hardware and energy savings have not been measured.

## Project background

This coursework project adapts an earlier office lighting design to the STM32 Blue Pill. The [technical report](docs/technical-report-ru.pdf) documents the design, calculations and simulation experiments in Russian. The [CubeMX settings](hardware/README.md#cubemx-settings) and KiCad schematics correspond to the board design.
