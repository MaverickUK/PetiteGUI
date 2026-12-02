<img src="docs/img/logo-banner.png" alt="PetiteGUI: the logo and the name on the Ink desktop's cyan and blue checker" width="100%">

<br />

<p>
  <a href="https://github.com/MaverickUK/PetiteGUI/actions/workflows/build.yml"><img src="https://github.com/MaverickUK/PetiteGUI/actions/workflows/build.yml/badge.svg?branch=main" alt="Build and test"></a>
  <a href="https://github.com/MaverickUK/PetiteGUI/actions/workflows/release.yml"><img src="https://github.com/MaverickUK/PetiteGUI/actions/workflows/release.yml/badge.svg" alt="Release workflow"></a>
  <a href="https://github.com/MaverickUK/PetiteGUI/releases"><img src="https://img.shields.io/github/v/release/MaverickUK/PetiteGUI?include_prereleases&sort=semver" alt="Latest release"></a>
  <a href="https://semver.org"><img src="https://img.shields.io/badge/versioning-SemVer-blue" alt="SemVer"></a>
  <a href="CHANGELOG.md"><img src="https://img.shields.io/badge/changelog-Keep%20a%20Changelog-E05735" alt="Changelog"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/licence-GPL--3.0-blue" alt="Licence: GPL-3.0"></a>
</p>

A small mouse based desktop for CGA, EGA and Tandy PCs designed for simple file management tasks (Copy, move, rename, delete, edit text, run) along with integrated games listing support from [GameMinder](https://github.com/MaverickUK/GameMinder)

<img src="docs/img/ink6.png" alt="Ink: the right-click menu on a file in the C: window" width="400"> <img src="docs/img/ink5.png" alt="Ink: the text editor with a !GM_INFO.TXT open" width="400">
<img src="docs/img/paper1.png" alt="Paper: the File menu open, in black and white" width="400"> <img src="docs/img/ink3.png" alt="Ink: the Games window listing four games with their years" width="400">

## Display support

| Look | Mode | Colours | Runs on |
|---|---|---|---|
| **Paper** | CGA 06h, 640×200 | Black and white, with dithered greys | CGA, Tandy, EGA or VGA |
| **Ink** | EGA 0Eh, 640×200 | 16 | EGA or VGA |
| **Ink (Tandy)** | Tandy 09h, 320×200 | 16 | Tandy 1000 with the standard 640 KB / 624 KB BIOS layout |
| **Wide Ink (Tandy)** | Tandy 0Ah, 640×200 | Four | Same |
| **Wide Ink (Video II)** | 640×200 | 16 | Tandy 1000 SL/2 with recognized BIOS and reserved video RAM |
| **Ink (PCjr)** | PCjr 09h, 320×200 | 16 | IBM PCjr with expanded RAM and a DOS-reserved video page |

Run `PETITE` from DOS text mode. On a compatible Tandy it starts in 320×200 with 16 colors and a compact desktop. Press **F9** or choose the resolution under **Options** (**Opt** at 320×200) to switch to 640×200 and back without closing windows or losing edits. Use `/TANDY` to require 16-color mode, `/TANDY640` to start wide, or `/CGA` for monochrome Paper.

On a recognized SL/2, PetiteGUI can instead start at **640×200 in 16 colors** with Video II. F9 switches between that mode and 320×200. `/TGA2` requires Video II; it is rejected on the EX/HX without setting a video mode. The EX/HX menus and shortcut never offer Video II. Other Tandy models are not assumed to have the same BIOS or memory map.

Load a DOS mouse driver such as CuteMouse first. PetiteGUI checks that the shared video memory is safe before changing modes. Start from a fresh DOS boot: a resident program occupying the top of memory (including Windows XT's `RESERVE.COM`) or linked DOS UMBs can prevent native mode. Tested in DOSBox-X's 8088-class Tandy configuration and on 86Box's SL/2, not yet on physical hardware.

On an expanded IBM PCjr, `PETITE` selects the native 320×200 desktop, or use `PETITE /PCJR` to require it. A memory expansion driver must keep the internal video page (18000h–1FFFFh) out of the DOS allocator. If the page is not protected, PetiteGUI refuses native mode before setting video. It does not offer Tandy or Video II modes on a PCjr. PCjr graphics are emulator-tested, not hardware-tested.

## What it does

- **A menu bar** with drop-down menus: click or press and drag. Check marks, disabled items and keyboard shortcuts.
- **Windows** that move (drag the title bar), resize (drag the size box in the bottom-right corner), zoom to fill the screen (double-click the title bar), come to the front, close (the box at the left) and scroll (the arrows, the track, or the mouse wheel with a driver that reports one, such as CuteMouse 2).
- **Drives and folders:** an icon for each drive (floppy, hard disk, CD-ROM); double-click one for a window on it, a folder to go into it, and `..` to come back up.
- **Running software:** double-click a program to run it, **File › Run…** for a command line, or **File › DOS prompt**; PetiteGUI swaps itself out of memory while anything runs, leaving about 2 KB.
- **A text editor** for TXT, INI and CFG files, AUTOEXEC.BAT and CONFIG.SYS (double-click one), or any file with **Open as text**, or a new file (Ctrl+N). Select with Shift and the arrows or by dragging; cut, copy and paste (Ctrl+X, Ctrl+C, Ctrl+V); find (Ctrl+F, then F3 for the next). It saves with Ctrl+S (or **Save as…** somewhere new) and asks before throwing changes away.
- **Right-click menus** on files (Open, Open as text, Run, Info, Rename, Copy, Move, Delete) and games (Run, Run setup, Game info).
- **Looking after files:** rename (F2), new folder (F7), copy (F5), move (F6) and delete, for files and whole folders, from the File menu, the right-click menu, or by dragging onto another window or a drive's icon. Shift-click, Ctrl-click, Shift with the arrows or Ctrl+A select several to copy, move, drag or delete together. Big jobs show their progress, and Esc stops them.
- **Each file's date**, and sorting by name, size or date (the View menu). **Info** (Ctrl+I) shows a file's size, date and attributes, and switches read-only and hidden; hidden files show dimmed.
- **Nine screensavers** (the **Saver** menu): colour cycling, blank, a starfield, lines, a maze that builds and solves itself, the desktop melting, Life grown from the desktop, a showcase of your GameMinder games, and a clock.
- **Colour schemes** for Ink, in the Options menu: Classic, Slate, Ocean, Forest, Plum, Midnight, Rust and Teal. Each sets the desktop and the colour of title bars and selections, and PetiteGUI remembers the choice.
- **The pointer**, drawn as a squat arrow to suit the tall pixels.
- **Your games**, from GameMinder's metadata: see below.

## Games, with GameMinder

PetiteGUI reads the `!GM_INFO.TXT` file [GameMinder](https://github.com/MaverickUK/GameMinder) keeps in each game's directory and runs games the way GameMinder does.

- **The Games window** (the joystick icon, or Games › Show games, Ctrl+G) lists every game found under `ScanPath`. Pick its columns in the Games menu: year, genre, developer, type, video, sound, memory needed, times played, last played and time played. Click a heading to sort by it. The first time it opens it scans for `!GM_INFO.TXT` files and saves what it found in `PETITE.IDX`, so later opens are instant. **Games › Rescan** looks again.
- **Run a game** with a double-click, Enter or Games › Run (Games › Run setup for its `setup:` program). It uses the game's `exec:`, `before:` and `after:`; batch files go through `COMMAND.COM`.
- **Nearly all your memory for the game:** while a game runs, PetiteGUI swaps itself out to EMS, or to a `SWAP.$$$` file if there's no EMS, leaving about 2 KB behind. In testing, a game got 581 KB with PetiteGUI swapped out, against 584 KB run straight from DOS. A game whose `memory:` won't fit gets a warning first.
- **Play stats shared with GameMinder:** each play is logged to the game's `!GM_LOG.TXT` in GameMinder's format, so GameMinder's counts and times include it.

Settings go in `PETITE.CFG`, next to `PETITE.EXE`, as `key:value` lines like GameMinder's:

```
scanpath:C:\GAMES;D:\GAMES
useems:true
playstats:true
saver:random
saverdelay:5
colours:classic
gamecolumns:year,genre,plays
```

`saver` is `off`, `random`, `cycle`, `blank`, `stars`, `lines`, `maze`, `melt`, `life`, `games` or `clock`; the Saver menu sets it and `saverdelay` (minutes) for you.

`colours` is Ink's colour scheme: `classic`, `slate`, `ocean`, `forest`, `plum`, `midnight`, `rust` or `teal`; the Options menu sets it for you.

`scanpath` defaults to the whole of `C:\`. Swap and launch files go in `%TEMP%`, or next to `PETITE.EXE`.

## Screensavers

<img src="docs/img/savers.png" alt="Eight screensavers in Ink: a zone plate, stars, crossing lines, a maze being solved, the desktop melting, Life, a game from the collection and a clock; then four in Paper" width="800">

After a few idle minutes (the **Saver** menu: 1, 5 or 15; 5 to start with) the chosen saver runs until a key, a click or the mouse moves. They're built for the hardware: **Colour cycle** draws its rings once and then only turns the palette, so it runs as smoothly on an 8088 as on a 486; **Blank** switches the picture off at the card; **Melt** moves whole bytes; the **Game showcase** reads your GameMinder index and play logs, and never scans. **Random**, the default, picks a different one each time (never Blank).

## Quick start

1. Install [Open Watcom v2](https://github.com/open-watcom/open-watcom-v2/releases) (unpack `ow-snapshot.tar.xz` to `~/opt/openwatcom`) and [DOSBox-X](https://dosbox-x.com).
2. `make` builds `build/PETITE.EXE`.
3. `tools/run.sh` runs it on an emulated CGA, at roughly an IBM PC/XT's speed; `tools/run.sh ink` on an EGA; `tools/run.sh tandy` on a Tandy.
4. On a real PC: copy `PETITE.EXE` over, load a mouse driver (`MOUSE.COM` or `CTMOUSE`), run `PETITE` (`/CGA` or `/EGA` to choose the look).

Keys: Enter opens (a folder, a text file, a program, a game), Ctrl+R runs a command, Ctrl+D opens a DOS prompt, Backspace goes up a folder, Ctrl+E opens as text, Ctrl+N a new text file, Ctrl+S saves, Ctrl+G games, Ctrl+I info, F2 rename, F5 copy, F6 move, F7 new folder, Del or F8 delete, Ctrl+W close, ↑ ↓ select (with Shift, several), Page Up and Page Down a windowful, Home and End the first and last, Ctrl+A select all, Esc closes a menu or alert, Ctrl+Q quits. In the editor, the keys edit the text (Shift with the arrows, Home, End, Page Up and Page Down selects), apart from the Ctrl keys above and Ctrl+X cut, Ctrl+C copy, Ctrl+V paste, Ctrl+A select all, Ctrl+F find and F3 find next.

Command line: `PETITE /SCAN` scans for games at once, `/DRIVES` lists the drives it finds, `/LIST` prints them, `/RUN=name` runs the first whose name contains *name*, `/MEM` shows what a swap leaves for a game, and `/SET=key:value` changes a setting (`/SET=saver:clock`).

## Documents

| Page | What it covers |
|---|---|
| [docs/design.md](docs/design.md) | How it's built: the drivers, drawing, redrawing, the mouse |
| [docs/building.md](docs/building.md) | Building, the tests and the screenshots |
| [docs/style-studies.html](docs/style-studies.html) | The four looks first drawn (Paper, Arcade, Ink, Bevel), and why Paper came first |
| [ROADMAP.md](ROADMAP.md) | What's next, and what's left out on purpose |
| [CHANGELOG.md](CHANGELOG.md) | Every change, by version |

## Licence

[GPL-3.0](LICENSE).

## Credits

- **ExecWithSwap**, Copyright (c) 1988 TurboPower Software, "may be used freely as long as due credit is given": `src/swapcore.asm` is GameMinder's NASM port of it, changed for C.
- **[GameMinder](https://github.com/MaverickUK/GameMinder)** for the `!GM_INFO.TXT` and `!GM_LOG.TXT` formats and its rules for running games.


