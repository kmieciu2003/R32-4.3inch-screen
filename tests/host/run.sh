#!/usr/bin/env bash
# Testy logiki niezależnej od sprzętu na komputerze: bash tests/host/run.sh [nazwa]
set -uo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/../.."
shopt -s nullglob
out=work/host; mkdir -p "$out"
src=(components/vag/*.c components/car/*.c components/settings/settings_{default,valid}.c components/sdlog/{mlg,log_logic}.c)
existing=(); for s in "${src[@]}"; do [ -f "$s" ] && existing+=("$s"); done
inc=(); for d in vag car settings sdlog; do inc+=("-Icomponents/$d"); done
one() {
  local name; name=$(basename "$1" .c)
  if gcc -std=gnu17 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all "${inc[@]}" -Itests/host "$1" "${existing[@]}" -lm -o "$out/$name"; then
    echo "== $name"; "$out/$name"
  else
    echo "== $name: błąd kompilacji"; return 1
  fi
}
rc=0; pids=(); tests=(tests/host/test_${1:-*}.c)
for t in "${tests[@]}"; do one "$t" > "$out/$(basename "$t" .c).log" 2>&1 & pids+=($!); done
for i in "${!pids[@]}"; do wait "${pids[$i]}" || rc=1; cat "$out/$(basename "${tests[$i]}" .c).log"; done
exit $rc
