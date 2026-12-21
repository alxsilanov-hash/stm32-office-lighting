#!/usr/bin/env sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build
"${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Werror -Ifirmware/Core/Inc \
    tests/test_control.c firmware/Core/Src/control.c -o build/test_control
./build/test_control
