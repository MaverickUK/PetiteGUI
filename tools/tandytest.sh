#!/usr/bin/env bash
# Exercise the native DOS driver on a 640 KiB 8088-class Tandy configuration.
set -euo pipefail
cd "$(dirname "$0")/.."
${MAKE:-make} -s build/PETITE.EXE
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/OUT" "$work/MANY" "$work/GAMES/MEMTEST"
cp build/PETITE.EXE "$work/"
"${NASM:-nasm}" -f bin tests/dos/holdtop.asm -o "$work/HOLDTOP.COM"
WATCOM=${WATCOM:-$HOME/opt/openwatcom}
case "$(uname -s)/$(uname -m)" in
    Darwin/arm64) OWBIN=$WATCOM/armo64 ;;
    Darwin/*) OWBIN=$WATCOM/bino64 ;;
    MINGW*/*|MSYS*/*|CYGWIN*/*) OWBIN=$WATCOM/binnt64 ;;
    Linux/aarch64) OWBIN=$WATCOM/arml64 ;;
    *) OWBIN=$WATCOM/binl64 ;;
esac
(cd "$work" && export WATCOM INCLUDE=$WATCOM/h PATH=$OWBIN:$PATH &&
    "$OWBIN/wcl" -q -bt=dos -ms -0 -fe=GAMES/MEMTEST/FREEMEM.EXE "$OLDPWD/tests/dos/freemem.c")

for i in $(seq 10 69); do echo "$i" > "$work/MANY/FILE$i.TXT"; done
cat > "$work/tandy.conf" <<CONFIG
[dosbox]
machine=tandy
memsize=0
memsizekb=640
[cpu]
cputype=8086_prefetch
core=normal
cycles=fixed 4000
[dos]
xms=false
ems=false
umb=false
[autoexec]
mount c "$work"
c:
PETITE /SHOT=0 /DUMP=OUT/AUTO.BIN
PETITE /TANDY /SHOT=1 /DUMP=OUT/MENU.BIN
PETITE /TANDY /SHOT=21 /DUMP=OUT/WHOLE.BIN
PETITE /TANDY /SHOT=23 /DUMP=OUT/PTRBASE.BIN
PETITE /TANDY /SHOT=10 /DUMP=OUT/RUNBACK.BIN
PETITE /CGA /SHOT=0 /DUMP=OUT/PAPER.BIN
HOLDTOP
PETITE /TANDY /SHOT=0 /DUMP=OUT/OCCBAD.BIN > OUT/OCCUPIED.TXT
PETITE /SHOT=0 /DUMP=OUT/FALLBACK.BIN
ECHO DOS OK > OUT/DONE.TXT
EXIT
CONFIG
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy "${DOSBOX:-dosbox-x}" -silent -nogui -nomenu -conf "$work/tandy.conf" > "$work/log.txt" 2>&1 || { cat "$work/log.txt"; exit 1; }
python3 - "$work/OUT" <<'PY'
from pathlib import Path
from sys import argv
out = Path(argv[1])
def read(name, size=32768):
    b = (out / (name + ".BIN")).read_bytes()
    assert len(b) == size, (name, len(b))
    return b

desk = read("AUTO")
# Native plane bytes for the blue/cyan checker, not CGA or a blank dump.
assert desk.count(0x55) > 1000 and desk.count(0xaa) > 1000
assert read("MENU") != desk
assert read("INCR") == read("WHOLE"), "scrolling differs from full repaint"
base = read("PTRBASE")
shown, edge = read("PTRSHOWN"), read("PTREDGE")
assert shown != base and edge != base and shown != edge
assert read("PTRAWAY") == base and read("PTROVER") == base, "cursor left stale pixels"
read("RUNBACK")
assert "fromrun" in (out / "RUNCMD.TXT").read_text()
read("PAPER", 16384)
assert "32 KB of safe video memory" in (out / "OCCUPIED.TXT").read_text()
assert not (out / "OCCBAD.BIN").exists()
read("FALLBACK", 16384)
assert "DOS OK" in (out / "DONE.TXT").read_text()
print("Tandy graphics, menu, incremental scroll, moving/clipped cursor, child launch/return, occupied RAM refusal and DOS return: PASS")
PY
sed 's/machine=tandy/machine=cga/; /^PETITE /d; /^HOLDTOP/d; /^ECHO DOS OK/i PETITE /TANDY /SHOT=0 /DUMP=OUT/BAD.BIN > OUT/REFUSED.TXT' "$work/tandy.conf" > "$work/cga.conf"
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy "${DOSBOX:-dosbox-x}" -silent -nogui -nomenu -conf "$work/cga.conf" > "$work/log.txt" 2>&1 || { cat "$work/log.txt"; exit 1; }
grep -q "Tandy mode needs a Tandy 1000" "$work/OUT/REFUSED.TXT"
test ! -e "$work/OUT/BAD.BIN"
echo "Non-Tandy refusal: PASS"
