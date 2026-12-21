# Hardware design

[Controller schematic (PDF)](kicad/Processor.pdf) · [One four-channel output module (PDF)](kicad/Lamps.pdf) · [KiCad source files](kicad/)

The controller reads six indoor light dividers, one outdoor reference and six motion inputs. Each independent 1-Wire bus addresses a DS2408 output module. Four active-low outputs switch the four lamp groups in one zone. The KiCad lamp sheet represents one of six identical modules.

Open `Processor.kicad_pro` or `Lamps.kicad_pro` in KiCad. Keep the local symbol libraries and `sym-lib-table` in the same directory. These files describe the circuit at schematic level.

## Target differences

| Signal or setting | STM32CubeIDE board design | Proteus 9 model |
| --- | --- | --- |
| System clock | 8 MHz HSE × 9 → 72 MHz | 16 MHz HSE, PLL off |
| 1-Wire zones 1–3 | PB5, PB8, PB9 | PB5, PB3, PB4 |
| 1-Wire zones 4–6 | PB13, PB14, PB15 | Same |
| Zone select | PB4 | PA15 |
| I²C on PB6 / PB7 | I²C1 | Software I²C |
| ADC | HAL polling, one channel at a time | Register access with a reset for each channel |
| Startup | Reads the RTC and saved configuration | Sets 10:30:10, selects zone 3 and uses 3000 if the reference is unset |

The two builds share [control.c](../firmware/Core/Src/control.c), startup code and HAL drivers. The simulator replaces [three target files](../proteus/firmware-overrides/). The [build script](../scripts/build.sh) selects them without modifying the CubeIDE project.

## Board connections

| Interface | Pins in signal order |
| --- | --- |
| Indoor light 1–6, outdoor light | PA0–PA5, PA6 |
| Motion 1–6 | PA7, PB0, PB1, PB10, PB11, PB12 |
| USART1 TX, RX, RS-485 direction | PA9, PA10, PA8 |
| I²C1 SCL, SDA | PB6, PB7 |
| SWDIO, SWCLK | PA13, PA14 |

The 7-bit I²C addresses are `0x20` for MCP23017, `0x50` for PCF8583 and `0x52` for 24LC256. EEPROM bytes 0–63 are reserved for configuration. The remaining 32,704 bytes hold 1,022 records of 32 bytes each.

## CubeMX settings

![STM32F103C8T6 pin assignments](../docs/screenshots/cubemx/pinout.png)

[GPIO](../docs/screenshots/cubemx/gpio.png) · [Clock tree](../docs/screenshots/cubemx/clocks.png) · [ADC inputs](../docs/screenshots/cubemx/adc-inputs.png) · [ADC1](../docs/screenshots/cubemx/adc1.png) · [TIM2](../docs/screenshots/cubemx/tim2.png) · [I²C1](../docs/screenshots/cubemx/i2c1.png) · [USART1](../docs/screenshots/cubemx/usart1.png) · [NVIC](../docs/screenshots/cubemx/nvic.png)
