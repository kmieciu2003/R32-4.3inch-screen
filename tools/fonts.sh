#!/usr/bin/env bash
# tools/fonts.sh - tworzy components/ui/fonts/*.c z fontu Inter (OFL). Wyniki są w repo; uruchamiać po zmianie znaków.
set -e
cd "$(dirname "$0")/.."
INTER="${INTER:-/usr/share/fonts/truetype/inter-zorin-os}"
mkdir -p work/npm work/fonts components/ui/fonts
[ -x work/npm/node_modules/.bin/lv_font_conv ] || npm i --prefix work/npm lv_font_conv@1.5.3
[ -x work/venv/bin/python ] || { python3 -m venv work/venv; work/venv/bin/pip -q install fonttools; }
for w in Bold Medium; do work/venv/bin/python tools/fonts.py "$INTER/Inter-$w.ttf" "work/fonts/$w.ttf"; done

PL='ąćęłńóśźżĄĆĘŁŃÓŚŹŻ'
ALL=' !"#$%&()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[]_abcdefghijklmnopqrstuvwxyz'"'$PL°·—…←↑→↓„”"
CAPS=' ?-./%0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZĄĆĘŁŃÓŚŹŻ—↑↓'
gen() { # rozmiar grubość znaki
  work/npm/node_modules/.bin/lv_font_conv --font "work/fonts/$2.ttf" --symbols "$3" --size "$1" --bpp 4 --no-compress --no-prefilter \
    --format lvgl --lv-include lvgl.h --lv-font-name "inter_$1" -o "components/ui/fonts/inter_$1.c"
}
gen 250 Bold '0123456789PRNDSM—' &
for s in 104 92 76; do gen $s Bold "$CAPS" & done
for s in 44 32; do gen $s Bold "$ALL" & done
for s in 24 20; do gen $s Medium "$ALL" & done
rc=0; for j in $(jobs -p); do wait "$j" || rc=1; done; exit $rc
