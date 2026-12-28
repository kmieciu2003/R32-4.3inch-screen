#!/usr/bin/env bash
# tools/flash.sh sim|car - wgrywa program i tablicę partycji; ustawienia (nvs) zostają
set -e
kind="${1:?podaj sim albo car}"
. "$(dirname "$0")/env.sh"
b="build-$kind"
python -m esptool --chip esp32s3 -p "$PORT" -b 921600 write-flash --flash-mode dio --flash-size 16MB --flash-freq 80m \
  0x0 "$b/bootloader/bootloader.bin" 0x8000 "$b/partition_table/partition-table.bin" 0x20000 "$b/r32_screen.bin" 2>&1 | grep -E 'Hash of data|rror|atal'
