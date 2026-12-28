#!/usr/bin/env bash
# tools/build.sh sim|car
set -e
kind="${1:?podaj sim albo car}"
. "$(dirname "$0")/env.sh"
if idf.py -B "build-$kind" -D SDKCONFIG="build-$kind/sdkconfig" -D IDF_TARGET=esp32s3 -D R32_SOURCE="$kind" build > "work/build-$kind.log" 2>&1; then
  grep -E 'warning:' "work/build-$kind.log" | grep -v managed_components || true
  grep -E 'Project build complete|bytes. Smallest' "work/build-$kind.log"
else
  grep -nE 'error|Error|undefined' "work/build-$kind.log" | head -20; tail -3 "work/build-$kind.log"; exit 1
fi
