#!/usr/bin/env bash
# Boot a 640 KiB PCjr profile with DOSBox-X's reserved 32 KiB video page.
set -euo pipefail
cd "$(dirname "$0")/.."
${MAKE:-make} -s build/PETITE.EXE
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/OUT" "$work/MANY" "$work/DDRIVE"
cp build/PETITE.EXE "$work/"
"${NASM:-nasm}" -f bin tests/dos/jrpointer.asm -o "$work/JRPTR.COM"
cp -R tests/dos/GAMES "$work/"
printf 'scanpath:C:\\GAMES\n' > "$work/PETITE.CFG"
for i in $(seq 10 69); do echo "$i" > "$work/MANY/FILE$i.TXT"; done
cat > "$work/pcjr.conf" <<CONFIG
[dosbox]
machine=pcjr
memsize=0
memsizekb=640
[cpu]
cputype=8086_prefetch
core=normal
cycles=fixed 5000
[dos]
xms=false
ems=false
umb=false
[autoexec]
mount c "$work"
mount d "$work/DDRIVE"
c:
PETITE /SHOT=0 /DUMP=OUT/AUTO.BIN
PETITE /PCJR /SHOT=21 /DUMP=OUT/WHOLE.BIN
JRPTR
PETITE /PCJR /SHOT=23 /DUMP=OUT/PTRBASE.BIN
PETITE /TGA2 /SHOT=0 /DUMP=OUT/BAD.BIN > OUT/REFUSE.TXT
ECHO OK > OUT/DONE.TXT
EXIT
CONFIG
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy "${DOSBOX:-dosbox-x}" -silent -nogui -nomenu -conf "$work/pcjr.conf" > "$work/log.txt" 2>&1 || { cat "$work/log.txt"; exit 1; }
python3 - "$work/OUT" <<'PY'
from pathlib import Path
from sys import argv
out = Path(argv[1])
def read(name):
    data = (out / (name + ".BIN")).read_bytes()
    assert len(data) == 32769 and data[-1] == 9, name
    return data[:-1]
desk = read("AUTO")
# All four interleaved banks contain the native packed desktop.
for bank in range(4):
    b = desk[bank*8192:(bank+1)*8192]
    assert b.count(0x31 if bank % 2 == 0 else 0x13) > 1000
assert read("WHOLE") == read("INCR")
assert read("PTRBASE") == read("PTRAWAY") == read("PTROVER")
assert read("PTRSHOWN") != read("PTRBASE") and read("PTREDGE") != read("PTRBASE")
assert not (out / "BAD.BIN").exists()
assert "Video II needs" in (out / "REFUSE.TXT").read_text()
assert "OK" in (out / "DONE.TXT").read_text()
print("PCjr native four-bank graphics, scroll, cursor, Video II refusal and return to DOS: PASS")
PY
