#!/bin/sh
# builds & runs the host tests of the lora core against a simulated sx127x, needs only a C compiler
# usage: tests/run.sh

set -e
here=$(cd "$(dirname "$0")" && pwd)
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT

${CC:-cc} -std=c11 -Wall -Wextra -Wpedantic -Werror -O1 -fsanitize=address,undefined \
    -I"$here/../LoRa" "$here/test_lora.c" "$here/../LoRa/LoRa.c" "$here/../LoRa/LoRa_waveshare.c" -o "$out/test_lora"
"$out/test_lora"
