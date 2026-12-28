#!/usr/bin/env bash
# tools/log.sh <sekundy> - log z UART; otwarcie portu restartuje płytkę
. "$(dirname "$0")/env.sh"
python - "$PORT" "${1:-10}" <<'P'
import serial, sys, time
s = serial.Serial(); s.port = sys.argv[1]; s.baudrate = 115200; s.timeout = 0.2
s.dtr = False; s.rts = True; s.open(); time.sleep(0.15); s.reset_input_buffer(); s.rts = False
t = time.time()
while time.time() - t < float(sys.argv[2]):
    l = s.readline().decode('utf8', 'replace').rstrip()
    if l: print(f'{time.time() - t:6.2f} {l}', flush=True)
P
