#!/usr/bin/env bash
# Build from the same CubeIDE sources for both targets.
set -euo pipefail
cd "$(dirname "$0")/.."
target=${1:-board}
case "$target" in
    board) name=Office ;;
    proteus) name=Office16 ;;
    *) echo "Usage: $0 [board|proteus]" >&2; exit 2 ;;
esac
out="build/$target"
mkdir -p "$out"
flags=(-mcpu=cortex-m3 -mthumb -Os -ffunction-sections -fdata-sections
       -DUSE_HAL_DRIVER -DSTM32F103xB -Wall -Wextra)
if [[ "$target" == proteus ]]; then
    flags+=(-DHSE_VALUE=16000000U -Iproteus/firmware)
fi
flags+=(-IOffice/Core/Inc -IOffice/Drivers/CMSIS/Include
        -IOffice/Drivers/CMSIS/Device/ST/STM32F1xx/Include
        -IOffice/Drivers/STM32F1xx_HAL_Driver/Inc)
objects=()
for source in Office/Core/Src/*.c Office/Core/Startup/*.s Office/Drivers/STM32F1xx_HAL_Driver/Src/*.c; do
    base=$(basename "$source")
    if [[ "$target" == proteus && ( "$base" == main.c || "$base" == app.c ) ]]; then
        source="proteus/firmware/$base"
    fi
    obj="$out/$base.o"
    arm-none-eabi-gcc "${flags[@]}" -c "$source" -o "$obj"
    objects+=("$obj")
done
# Keep the link order stable across toolchains and host locales.
ordered=()
while IFS= read -r obj; do
    ordered+=("$obj")
done < <(printf '%s\n' "${objects[@]}" | LC_ALL=C sort)
arm-none-eabi-gcc -mcpu=cortex-m3 -mthumb -TOffice/STM32F103C8TX_FLASH.ld \
    --specs=nano.specs --specs=nosys.specs -Wl,--gc-sections -Wl,-Map="$out/$name.map" \
    "${ordered[@]}" -o "$out/$name.elf"
arm-none-eabi-size "$out/$name.elf"
arm-none-eabi-objcopy -O ihex "$out/$name.elf" "$out/$name.hex"
