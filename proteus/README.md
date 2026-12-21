# Proteus simulation

## Start with the default inputs

Open [Office16.pdsprj](Office16.pdsprj) in Proteus 9 with the STM32 Blue Pill model available. Its program file is [Office16.hex](Office16.hex), referenced by relative path. Start with **Run** and wait for VT1 to print the complete status block. Use the simulator clock to judge elapsed time.

```text
10:30:10 RTC=1 ADC=1 EE=1 LCD=1
PIR=0C MAN=00 ERR=00 I=10
OUT=2416 REF=3000
Z1=  0%/3603   Z2=  0%/2948
Z3=100%/ 410   Z4= 50%/2006
Z5=  0%/3112   Z6=  0%/3808
```

Each zone shows the requested lighting level followed by the raw ADC code. The hexadecimal masks `PIR`, `MAN` and `ERR` indicate motion, manual control and output communication errors. Bit 0 represents zone 1.

| Change one input at a time | Expected response from the default state |
| --- | --- |
| Click P3 to remove motion | Z3 drops from 100% to 25%. D9 stays on. |
| Restore P3, then turn RV4 from 10% to 90% | Z3 drops to 0% as the light input increases. |
| Set RV8 so OUT falls below 1500 | Unoccupied zones enter 25% standby with REF at 3000. |

RV2–RV7 represent room light levels. RV1 adjusts LCD contrast. The [alternate project](alternate-inputs/Check20.pdsprj) uses different motion and light inputs with the same firmware. Keep [Check20.hex](alternate-inputs/Check20.hex) beside it. [View the second terminal capture](../docs/screenshots/proteus/alternate-inputs.png).

## Manual control

Select a zone with **1–6**. Selection alone leaves the lamps unchanged. Use **#** to raise the output or **\*** to lower it by one group. **7** restores automatic control for the selected zone and **0** restores it for all zones.

The serial parser also accepts `+` and `-`. Send each command on a separate line with CR or LF. For example, send `4`, then `+`, then `s` to request status. These are firmware commands. Interactive input depends on the simulator's serial wiring and terminal configuration.

## Captured scenarios

[Full schematic](../docs/screenshots/proteus/schematic.png) · [Automatic operation](../docs/screenshots/proteus/automatic.png) · [Outdoor standby](../docs/screenshots/proteus/standby.png)

| Zone 4 at 25% | Zone 4 at 75% | Zone 4 at 100% |
| --- | --- | --- |
| [![25 percent](../docs/screenshots/proteus/keypad.png)](../docs/screenshots/proteus/keypad.png) | [![75 percent](../docs/screenshots/proteus/manual-75.png)](../docs/screenshots/proteus/manual-75.png) | [![100 percent](../docs/screenshots/proteus/manual-100.png)](../docs/screenshots/proteus/manual-100.png) |

The manual-control and [EEPROM timing](../docs/screenshots/proteus/eeprom.png) captures document separate scenarios from the report. The timing check used a test clock. The bundled interactive build prints ordinary status blocks, so it will not print the same diagnostic transcript.

## Rebuild

Run `bash scripts/build.sh proteus` from the repository root. Compare the output with the supplied image using `cmp build/proteus/Office16.hex proteus/Office16.hex`. Different compiler versions may produce different binaries. The [board configuration](../hardware/README.md#target-differences) uses a separate clock and pin mapping.
