#!/usr/bin/env bash
# Testy logiki niezależnej od sprzętu na komputerze: bash tests/host/run.sh [nazwa]
set -uo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/../.."
shopt -s nullglob
out=work/host; mkdir -p "$out"
src=(components/vag/*.c components/car/*.c components/settings/settings_{default,valid}.c components/log/{mlg,log_logic}.c)
existing=(); for s in "${src[@]}"; do [ -f "$s" ] && existing+=("$s"); done
inc=(); for d in vag car settings log; do inc+=("-Icomponents/$d"); done
rc=0
for t in tests/host/test_${1:-*}.c; do
  name=$(basename "$t" .c)
  if gcc -std=gnu17 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all "${inc[@]}" -Itests/host "$t" "${existing[@]}" -lm -o "$out/$name"; then
    echo "== $name"; "$out/$name" || rc=1
  else
    echo "== $name: błąd kompilacji"; rc=1
  fi
done
exit $rc
