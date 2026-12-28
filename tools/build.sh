#!/usr/bin/env bash
# tools/build.sh sim|car
set -e
kind="${1:?podaj sim albo car}"
. "$(dirname "$0")/env.sh"
if idf.py -B "build-$kind" -D SDKCONFIG="build-$kind/sdkconfig" -D IDF_TARGET=esp32s3 -D R32_SOURCE="$kind" build > "work/build-$kind.log" 2>&1; then
  grep -E 'warning:' "work/build-$kind.log" | grep -v managed_components || true
  grep -E 'Project build complete|bytes. Smallest' "work/build-$kind.log"
else
  grep -E 'error:|undefined reference|CMake Error|requirements list' "work/build-$kind.log" | cut -c1-240 | head -20; exit 1
fi
