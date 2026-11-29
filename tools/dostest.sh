#!/usr/bin/env bash
# End-to-end tests in DOSBox-X (no window), for what the host tests can't reach: scanning for
# GameMinder's !GM_INFO.TXT, the index, running games swapped out (to EMS, then to a file),
# batch files with before:/after:, and GameMinder's play log.
#
# A stand-in game (tests/dos/freemem.c) records how much memory it was given. Run directly
# from DOS first, then from PetiteGUI: with PetiteGUI swapped out it should get nearly as much.
set -euo pipefail
cd "$(dirname "$0")/.."
# DOSBox-X and Python on Windows want Windows paths; elsewhere a path is a path.
hostpath() { if command -v cygpath >/dev/null 2>&1; then cygpath -m "$1"; else printf '%s\n' "$1"; fi; }
# python3, or on Windows (where python3 is often only a Store shortcut) python
PYTHON=${PYTHON:-$(python3 -c "" 2>/dev/null && echo python3 || echo python)}
${MAKE:-make} -s build/PETITE.EXE

WATCOM=${WATCOM:-$HOME/opt/openwatcom}
case "$(uname -s)/$(uname -m)" in
    Darwin/arm64) OWBIN=$WATCOM/armo64 ;;
    Darwin/*) OWBIN=$WATCOM/bino64 ;;
    MINGW*/*|MSYS*/*|CYGWIN*/*) OWBIN=$WATCOM/binnt64 ;;
    *) OWBIN=$WATCOM/binl64 ;;
esac

work=$(mktemp -d)
[ -n "${KEEP:-}" ] && echo "work: $work" || trap 'rm -rf "$work"' EXIT
mkdir -p "$work/PETITE" "$work/GUI" "$work/OUT" "$work/DDRIVE" "$work/CD"
echo "a CD" > "$work/CD/README.TXT"
cp build/PETITE.EXE "$work/PETITE/"
cp build/PETITE.EXE "$work/GUI/"
printf 'scanpath:C:\\GAMES\\MEMTEST\n' > "$work/GUI/PETITE.CFG"
printf 'one\r\ntwo\r\n' > "$work/OUT/EDIT.TXT"
printf 'FILES=30\r\n' > "$work/OUT/CONFIG.SYS"
mkdir -p "$work/MULTI/SUB" # for selecting several: by name A B C, by date A C B
for f in A B C SUB/D; do echo "$f" > "$work/MULTI/$f.TXT"; done
touch -d 2003-03-03 "$work/MULTI/A.TXT"
touch -d 2001-01-01 "$work/MULTI/B.TXT"
touch -d 2002-02-02 "$work/MULTI/C.TXT"
mkdir -p "$work/MANY" # to scroll through: 60 files, and 200 lines
for i in $(seq 10 69); do echo "$i" > "$work/MANY/FILE$i.TXT"; done
for i in $(seq 1 200); do printf 'Line %d of a long file, to scroll through.\r\n' "$i"; done > "$work/LONG.TXT"
mkdir -p "$work/SET"
cp build/PETITE.EXE "$work/SET/"
printf '; my settings\nscanpath:C:\\GAMES\nSaver: clock\n; the end\n' > "$work/SET/PETITE.CFG"
cp -R tests/dos/GAMES "$work/GAMES"
(cd "$work" && export WATCOM INCLUDE=$WATCOM/h PATH=$OWBIN:$PATH &&
    "$OWBIN/wcl" -q -bt=dos -ms -0 -fe=GAMES/MEMTEST/FREEMEM.EXE "$OLDPWD/tests/dos/freemem.c" >/dev/null &&
    "$OWBIN/wcl" -q -bt=dos -ms -0 -fe=PETITE/STALEVEC.EXE "$OLDPWD/tests/dos/stalevec.c" >/dev/null)
rm -f "$work"/*.o "$work"/*.obj
printf 'scanpath:C:\\GAMES\n' > "$work/PETITE/PETITE.CFG"

cat > "$work/test.conf" <<EOF
[sdl]
output=surface
[dosbox]
machine=svga_s3
quit warning=false
[cpu]
cycles=max
[dos]
ems=true
[autoexec]
mount c "$(hostpath "$work")"
mount d "$(hostpath "$work/DDRIVE")"
mount e "$(hostpath "$work/CD")" -t cdrom
c:
cd \\PETITE
C:\\GAMES\\MEMTEST\\FREEMEM.EXE C:\\OUT\\BASE.TXT direct
PETITE /MEM > C:\\OUT\\MEM.TXT
PETITE /LIST > C:\\OUT\\LIST.TXT
PETITE /RUN=memory > C:\\OUT\\RUN1.TXT
STALEVEC
PETITE /MEM > C:\\OUT\\STALEMEM.TXT
STALEVEC
PETITE /RUN=memory > C:\\OUT\\RUN5.TXT
PETITE /RUN=batch > C:\\OUT\\RUN2.TXT
echo scanpath:C:\\GAMES> PETITE.CFG
echo useems:false>> PETITE.CFG
PETITE /RUN=memory > C:\\OUT\\RUN3.TXT
PETITE /RUN=noname > C:\\OUT\\RUN4.TXT
cd \\GUI
PETITE /CGA /SHOT=4 /DUMP=C:\\OUT\\BACK.BIN > C:\\OUT\\GUI.TXT
PETITE /EGA /SHOT=10 /DUMP=C:\\OUT\\RUNCMD.BIN > C:\\OUT\\RUNCMDO.TXT
PETITE /EGA /SHOT=11 /DUMP=C:\\OUT\\OPENBAT.BIN > C:\\OUT\\OPENBATO.TXT
PETITE /DRIVES > C:\\OUT\\DRIVES.TXT
PETITE /EGA /SHOT=13 /DUMP=C:\\OUT\\FILEOPS.BIN > C:\\OUT\\FILEOPSO.TXT
PETITE /EGA /SHOT=7 /DUMP=C:\\OUT\\EDIT.BIN > C:\\OUT\\EDITRUN.TXT
PETITE /CGA /SHOT=16 /DUMP=C:\\OUT\\EDITOPS.BIN > C:\\OUT\\EDITOPSO.TXT
PETITE /CGA /SHOT=21 /DUMP=C:\\OUT\\WHOLEC21.BIN > NUL
copy C:\\OUT\\INCR.BIN C:\\OUT\\INCRC21.BIN > NUL
PETITE /EGA /SHOT=21 /DUMP=C:\\OUT\\WHOLEE21.BIN > NUL
copy C:\\OUT\\INCR.BIN C:\\OUT\\INCRE21.BIN > NUL
PETITE /CGA /SHOT=22 /DUMP=C:\\OUT\\WHOLEC22.BIN > NUL
copy C:\\OUT\\INCR.BIN C:\\OUT\\INCRC22.BIN > NUL
PETITE /EGA /SHOT=22 /DUMP=C:\\OUT\\WHOLEE22.BIN > NUL
copy C:\\OUT\\INCR.BIN C:\\OUT\\INCRE22.BIN > NUL
PETITE /CGA /SHOT=26 /DUMP=C:\\OUT\\WHOLEC26.BIN > NUL
copy C:\\OUT\\INCR.BIN C:\\OUT\\INCRC26.BIN > NUL
PETITE /EGA /SHOT=26 /DUMP=C:\\OUT\\WHOLEE26.BIN > NUL
copy C:\\OUT\\INCR.BIN C:\\OUT\\INCRE26.BIN > NUL
md C:\\OUT\\PTRC
md C:\\OUT\\PTRE
PETITE /CGA /SHOT=23 /DUMP=C:\\OUT\\PTRNONE.BIN > NUL
copy C:\\OUT\\PTR*.BIN C:\\OUT\\PTRC > NUL
PETITE /EGA /SHOT=23 /DUMP=C:\\OUT\\PTRNONE.BIN > NUL
copy C:\\OUT\\PTR*.BIN C:\\OUT\\PTRE > NUL
PETITE /EGA /SHOT=19 /DUMP=C:\\OUT\\MULTI.BIN > C:\\OUT\\MULTIO.TXT
PETITE /EGA /SHOT=25 /DUMP=C:\\OUT\\KEYS.BIN > C:\\OUT\\KEYSO.TXT
PETITE /CGA /SAVER=cycle /STEPS=60 /DUMP=C:\\OUT\\CCYCLE.BIN
PETITE /EGA /SAVER=cycle /STEPS=60 /DUMP=C:\\OUT\\ECYCLE.BIN
PETITE /CGA /SAVER=blank /STEPS=60 /DUMP=C:\\OUT\\CBLANK.BIN
PETITE /EGA /SAVER=blank /STEPS=60 /DUMP=C:\\OUT\\EBLANK.BIN
PETITE /CGA /SAVER=stars /STEPS=60 /DUMP=C:\\OUT\\CSTARS.BIN
PETITE /EGA /SAVER=stars /STEPS=60 /DUMP=C:\\OUT\\ESTARS.BIN
PETITE /CGA /SAVER=lines /STEPS=60 /DUMP=C:\\OUT\\CLINES.BIN
PETITE /EGA /SAVER=lines /STEPS=60 /DUMP=C:\\OUT\\ELINES.BIN
PETITE /CGA /SAVER=maze /STEPS=60 /DUMP=C:\\OUT\\CMAZE.BIN
PETITE /EGA /SAVER=maze /STEPS=60 /DUMP=C:\\OUT\\EMAZE.BIN
PETITE /CGA /SAVER=melt /STEPS=60 /DUMP=C:\\OUT\\CMELT.BIN
PETITE /EGA /SAVER=melt /STEPS=60 /DUMP=C:\\OUT\\EMELT.BIN
PETITE /CGA /SAVER=life /STEPS=60 /DUMP=C:\\OUT\\CLIFE.BIN
PETITE /EGA /SAVER=life /STEPS=60 /DUMP=C:\\OUT\\ELIFE.BIN
PETITE /CGA /SAVER=games /STEPS=60 /DUMP=C:\\OUT\\CGAMES.BIN
PETITE /EGA /SAVER=games /STEPS=60 /DUMP=C:\\OUT\\EGAMES.BIN
PETITE /CGA /SAVER=clock /STEPS=60 /DUMP=C:\\OUT\\CCLOCK.BIN
PETITE /EGA /SAVER=clock /STEPS=60 /DUMP=C:\\OUT\\ECLOCK.BIN
cd \\SET
PETITE /SET=saver:maze
PETITE /SET=saverdelay:15
dir /a C:\\PETITE > C:\\OUT\\DIR.TXT
exit
EOF
"${DOSBOX:-dosbox-x}" -silent -nogui -nomenu -conf "$(hostpath "$work/test.conf")" > "$work/log.txt" 2>&1 &
pid=$!
for _ in $(seq 1 120); do
    kill -0 "$pid" 2>/dev/null || break
    sleep 0.5
done
kill "$pid" 2>/dev/null || true

"$PYTHON" - "$(hostpath "$work")" <<'EOF'
import os, re, subprocess, sys
w = sys.argv[1]
fails = []

def read(*p):
    path = os.path.join(w, *p)
    return open(path, encoding="latin-1").read() if os.path.exists(path) else ""

def check(cond, what):
    print(("ok   " if cond else "FAIL ") + what)
    if not cond:
        fails.append(what)

base = re.findall(r"free=(\d+)", read("OUT", "BASE.TXT"))
run = re.findall(r"free=(\d+)(.*)", read("OUT", "RUN.TXT"))
batch = read("OUT", "BATCH.TXT")
listing = read("OUT", "LIST.TXT")
mem = read("OUT", "MEM.TXT")
log = read("GAMES", "MEMTEST", "!GM_LOG.TXT")
index = read("PETITE", "PETITE.IDX")
print(mem.strip())
print(listing.strip())

check(len(base) == 1, "the stand-in game ran directly: %s KB free" % (base[0] if base else "?"))
check("4 games in C:\\GAMES" in listing, "the scan found all 4 games, nested and nameless ones too")
check("NONAME" in listing and "Deep Down" in listing, "a game with no name: is listed by its directory")
check(index.count("\npath:") == 4 and "scanpath:C:\\GAMES" in index, "PETITE.IDX holds the 4 games")
check("plays:3" in index and "minutes:175" in index and "last:2026/11/24" in index,
      "PETITE.IDX has the play stats from a !GM_LOG.TXT")
check("developer:Nobody Soft" in index and "type:Shareware" in index and "video:EGA" in index and "sound:AdLib" in index,
      "PETITE.IDX has GameMinder's other details")
check(len(run) == 4, "the game ran four times from PetiteGUI (EMS, EMS past a stale vector, the swap file, the Games window)")
if base and len(run) >= 2:
    b = int(base[0])
    for (free, args), how in zip(run, ("EMS", "EMS, past a stale vector", "swap file", "EMS, from the Games window")):
        lost = b - int(free)
        check(lost <= 4, "swapped to %s: the game got %s KB, %d KB less than run directly" % (how, free, lost))
        check(args.strip() == "hello world", "its arguments arrived: %r" % args.strip())
check("INT 66h points into PetiteGUI (ignored)" in read("OUT", "STALEMEM.TXT"),
      "/MEM lists a vector a program left pointing into PetiteGUI's memory")
check("Starting" in read("OUT", "RUN5.TXT") and "Couldn't" not in read("OUT", "RUN5.TXT"),
      "and a game ran anyway: %r" % read("OUT", "RUN5.TXT").strip())
check("before" in read("OUT", "BEFORE.TXT") and "after" in read("OUT", "AFTER.TXT"),
      "before: and after: ran around the batch game")
check("batch" in batch, "the batch game ran, with its argument")
check(log.count(">") == 4 and log.count("<") == 4, "!GM_LOG.TXT has four plays in GameMinder's format")
check(bool(re.match(r">\d{4}/\d\d/\d\d \d\d:\d\d\n<\d+\n", log)), "the log lines look like GameMinder's")
check("wasn't found" in read("OUT", "RUN4.TXT") or "No game" in read("OUT", "RUN4.TXT"),
      "a game whose program is missing is reported, not run")
check("SWAP" not in read("OUT", "DIR.TXT") and "PETITE.BAT" not in read("OUT", "DIR.TXT").upper(),
      "no swap file or launch batch file left behind")
check(os.path.getsize(os.path.join(w, "OUT", "BACK.BIN")) == 16384 if os.path.exists(os.path.join(w, "OUT", "BACK.BIN")) else False,
      "back on the desktop afterwards (the screen was dumped)")
if os.path.exists(os.path.join(w, "OUT", "BACK.BIN")):
    os.makedirs("build/shots", exist_ok=True)
    subprocess.call([sys.executable, "tools/dump2png.py", os.path.join(w, "OUT", "BACK.BIN"), "build/shots/back.png"])
    print("     the desktop after the game: build/shots/back.png")
edited = open(os.path.join(w, "OUT", "EDIT.TXT"), "rb").read()
check(edited == b"Hi\r\none\r\ntwo\r\n!", "the editor saved a typed line and kept CR LF: %r" % edited)
check(not os.path.exists(os.path.join(w, "OUT", "PETITE.$$$")), "no temporary file left from saving")
ops = read("OUT", "EDITOPS.TXT").replace("\r", "").split("\n")
check(ops[:1] == ["Untitled 4 1"], "a new file typed in, copied, pasted, found, cut and pasted: %r" % ops[:1])
new = open(os.path.join(w, "OUT", "NEW.TXT"), "rb").read() if os.path.exists(os.path.join(w, "OUT", "NEW.TXT")) else b""
check(new == b"one 2one two three\r\nfour\r\n three\r\nfour", "and saved as NEW.TXT, with CR LF: %r" % new)
check(ops[1:2] == ["NEW.TXT 0"], "Save as took the new name, nothing left unsaved: %r" % ops[1:2])
check(ops[2:3] == ["CONFIG.SYS 1"], "CONFIG.SYS opened in the editor from a folder: %r" % ops[2:3])
multi = read("OUT", "MULTI.TXT").replace("\r", "").split("\n") + [""] * 6
check(multi[0].split() == ["..", "SUB", "A.TXT", "C.TXT", "B.TXT"], "sorted by date, newest first: %s" % multi[0])
check(multi[1] == "3 SUB", "Shift-click, then Ctrl-click off and on: three selected: %r" % multi[1])
check(multi[2] == "1 0 1 1", "the three copied to D: together, and not the fourth: %r" % multi[2])
check(multi[3] == "1", "Info made a file read-only (R, then Enter)")
check(multi[4] == "0 0", "and, read-only, it was still deleted when asked to be: %r" % multi[4])
check(multi[5] == "3 0", "Select all, then Delete, emptied D: %r" % multi[5])
keys = [l.split() for l in read("OUT", "KEYS.TXT").replace("\r", "").split("\n")] + [[]] * 4
if len(keys[0]) == 2 and len(keys[1]) == 5 and len(keys[2]) == 3 and len(keys[3]) == 4:
    rows, vis = map(int, keys[0])
    page = vis - 1
    check(keys[1] == [str(rows - 1), str(rows - 1 - page), "0", str(page), str(rows - 1)],
          "End, Page Up, Home, Page Down, Ctrl+End in a list of %d (%d showing): %s" % (rows, vis, " ".join(keys[1])))
    check(keys[2] == ["6", "3", "0"], "the wheel: two notches down 6 rows, one up 3, the selection left be: %s" % " ".join(keys[2]))
    check(keys[3][:2] == ["1", "632"] and keys[3][2] == "0" and int(keys[3][3]) < 632,
          "a column changed with the Games window zoomed: it stays zoomed, and unzoomed it's narrower: %s" % " ".join(keys[3]))
else:
    check(False, "keys and the wheel in a list (KEYS.TXT): %r" % keys[:4])
def dump(*p):
    p = os.path.join(w, *p)
    return open(p, "rb").read() if os.path.exists(p) else None
for look in ("C", "E"):
    shown, away, over, none = (dump("OUT", "PTR" + look, "PTR%s.BIN" % k) for k in ("SHOWN", "AWAY", "OVER", "NONE"))
    check(None not in (shown, none) and shown != none, "%s: the pointer shows (the mouse driver drew it)" % ("Paper", "Ink")[look == "E"])
    if look == "C":
        check(away is not None and away == shown, "Paper: drawing elsewhere leaves the pointer showing (INT 33h function 10h)")
    else:
        check(away is not None and away == none, "Ink: drawing anywhere hides the pointer (the EGA's registers are in use)")
    check(over is not None and over == none, "%s: drawing over the pointer hides it" % ("Paper", "Ink")[look == "E"])
for scene, what in (("21", "windows opened, raised and closed, a folder scrolled and selected in"),
                    ("22", "the editor scrolled, typed in and selected in"),
                    ("26", "a folder left with \"..\"")):
    for look, name in (("C", "Paper"), ("E", "Ink")):
        a = os.path.join(w, "OUT", "INCR%s%s.BIN" % (look, scene))
        b = os.path.join(w, "OUT", "WHOLE%s%s.BIN" % (look, scene))
        same_screen = os.path.exists(a) and os.path.exists(b) and open(a, "rb").read() == open(b, "rb").read()
        if not same_screen and os.path.exists(a) and os.path.exists(b):
            os.makedirs("build/shots", exist_ok=True)
            for src, out in ((a, "incr"), (b, "whole")):
                subprocess.call([sys.executable, "tools/dump2png.py", src, "build/shots/%s%s-%s.png" % (out, scene, look)])
            print("     build/shots/incr%s-%s.png and whole%s-%s.png show the difference" % (scene, look, scene, look))
        check(same_screen, "%s: %s, drawn a piece at a time, match the screen drawn whole" % (name, what))
for k in ["cycle", "blank", "stars", "lines", "maze", "melt", "life", "games", "clock"]:
    for look, size in (("C", 16384), ("E", 64000)):
        p = os.path.join(w, "OUT", look + k.upper()[:7] + ".BIN")
        data = open(p, "rb").read() if os.path.exists(p) else b""
        drawn = len(set(data)) > 1
        ok = len(data) == size and (not drawn if k == "blank" else drawn)
        check(ok, "the %s saver ran in %s and %s" % (k, "Paper" if look == "C" else "Ink",
                                                    "left the screen black" if k == "blank" else "drew"))
cfg = read("SET", "PETITE.CFG").replace("\r", "")
check(cfg == "; my settings\nscanpath:C:\\GAMES\nsaver:maze\n; the end\nsaverdelay:15\n",
      "/SET changed one setting and added another, keeping the rest: %r" % cfg)
runcmd = re.findall(r"free=(\d+) fromrun", read("OUT", "RUNCMD.TXT"))
check(len(runcmd) == 1, "File > Run... ran a command through COMMAND.COM, with its arguments")
if base and runcmd:
    lost = int(base[0]) - int(runcmd[0])
    check(lost <= 8, "and it got %s KB, %d KB less than run directly (COMMAND.COM stays under it)" % (runcmd[0], lost))
check(len(re.findall(r"free=", read("OUT", "BATCH.TXT"))) == 2, "a batch file double-clicked in a folder ran")
drives = read("OUT", "DRIVES.TXT")
check("C: hard disk" in drives and "D: hard disk" in drives and "E: CD-ROM" in drives and "B:" not in drives,
      "the drives found: %s" % drives.strip().replace("\r", "").replace("\n", ", "))
codes = read("OUT", "FILEOPS.TXT").split()
check(codes == "0 0 0 0 0 0 7 6 0 0 0".split(),
      "file operations returned what they should: %s" % " ".join(codes))
def same(a, b):
    a, b = os.path.join(w, *a), os.path.join(w, *b)
    return os.path.exists(a) and os.path.exists(b) and open(a, "rb").read() == open(b, "rb").read()
check(same(("OUT", "MEMBACK", "FREEMEM.EXE"), ("GAMES", "MEMTEST", "FREEMEM.EXE")) and
      same(("OUT", "MEMBACK", "!GM_INFO.TXT"), ("GAMES", "MEMTEST", "!GM_INFO.TXT")),
      "a folder copied to D: and moved back to C: arrived whole")
t0 = os.path.getmtime(os.path.join(w, "GAMES", "MEMTEST", "!GM_INFO.TXT"))
p1 = os.path.join(w, "OUT", "MEMBACK", "!GM_INFO.TXT")
check(os.path.exists(p1) and abs(os.path.getmtime(p1) - t0) <= 2, "copies keep their files' dates")
check(not os.path.exists(os.path.join(w, "DDRIVE", "MEMTEST")), "the move across drives took it off D:")
check(same(("OUT", "MOVEDDIR", "RENAMED.BAT"), ("GAMES", "BATCH", "GO.BAT")),
      "a file copied, moved into a new folder, the folder renamed, the file renamed")
gone = [p for p in (("OUT", "GOCOPY.BAT"), ("OUT", "NEWDIR"), ("OUT", "DELME"), ("GAMES", "INSIDE"))
        if os.path.exists(os.path.join(w, *p))]
check(not gone, "and nothing left where it was moved or deleted from %s" % (gone or ""))
print("%d failed" % len(fails))
sys.exit(1 if fails else 0)
EOF
