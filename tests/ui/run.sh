#!/usr/bin/env bash
# Testy ekranu na komputerze: bash tests/ui/run.sh; obrazy trafiają do work/ui/*.png
set -uo pipefail
. "$(dirname "${BASH_SOURCE[0]}")/../../tools/env.sh"
mkdir -p work/ui; rm -f work/ui/*.ppm work/ui/*.png
{ cmake -S tests/ui -B work/ui/build -G Ninja && cmake --build work/ui/build; } > work/ui/build.log 2>&1 ||
  { grep -E 'error:|undefined reference|CMake Error' work/ui/build.log | cut -c1-240 | head -20; exit 1; }
work/ui/build/ui_test work/ui labels > work/ui/labels.log 2>&1 & labels=$!
work/ui/build/ui_test work/ui; rc=$?
wait $labels || rc=1
cat work/ui/labels.log
/usr/bin/python3 - work/ui <<'P'
import glob, os, sys
from PIL import Image
for p in glob.glob(sys.argv[1] + '/*.ppm'):
    Image.open(p).save(p[:-3] + 'png'); os.remove(p)
P
exit $rc
