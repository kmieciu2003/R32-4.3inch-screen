# Środowisko ESP-IDF 6.0. Inne położenie: R32_IDF i IDF_TOOLS_PATH.
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
export R32_IDF="${R32_IDF:-$ROOT/../rusefiscreen/work/esp-idf}"
export IDF_TOOLS_PATH="${IDF_TOOLS_PATH:-$ROOT/../rusefiscreen/work/espressif}"
PORT="${PORT:-/dev/ttyACM0}"
mkdir -p "$ROOT/work"
. "$R32_IDF/export.sh" > "$ROOT/work/idf-export.log" 2>&1 || { cat "$ROOT/work/idf-export.log"; exit 1; }
cd "$ROOT"
