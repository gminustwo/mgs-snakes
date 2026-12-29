# The Twin Snakes decompilation

C that does what the code of *Metal Gear Solid: The Twin Snakes* (GameCube, USA, GGSEA4) does, written from the game's own
instructions and checked against them. [Twin Snakes Recomp](../README.md), the PC port, runs it.

It includes no assets from the game: checking it, as building the port, takes your own discs. The port's MIT license covers
the port, not this folder: the game is Konami's and Silicon Knights'. Two libraries the game was built with are published
works and come with their notices: the files of zlib 1.1.3 (`Adler32` and `Inf*` in `src/Lib`; `include/Lib/Zlib.h`) and of
Tremor, Xiph's fixed point Ogg Vorbis decoder of 2003 (`include/Lib/Ogg.h` holds its license). Both are altered.

To build the port from it you need nothing of the below: see "Building" in [the port's README](../README.md).

## Setup (to work on it)

- `orig/linked.dol`: the main program and the game's module linked together. A build of the port makes it from your disc:
  `build/<platform>/gen/GGSEA4/linked.dol` (git-ignored, here too).
- MSYS2 clang (`CLANG`, `CLANGXX` to choose another), Python with `capstone` in `.venv`. All of this is run in this folder.
- `sh tools/engine/build.sh` builds the test engine.

## Tools (`.venv/Scripts/python tools/...`)

- `match.py [unit]`: compiles the units with the game's own compiler (not included) and compares the instructions word for word.
- `check.py [unit]`: compiles them with clang for PowerPC and grades every function by running the game's version and ours on
  the same made-up data. Its help explains the grades. They are strong evidence, not proof.
- `brief.py FIRST LAST`: what is known about a stretch of code, to write a unit from. `twins.py`: functions that repeat others.
- `variants.py`, `shuffle.py`: many versions of one function at once, to find the one the compiler turns into the same code.
- `progress.py`: how much is done. `selftest.py`: plants bugs and sees that `check.py` notices.

`GUIDE.md` has the method and rules. `config/functions.tsv` lists the functions (address, size), found by the port's
recompiler; `config/files.tsv` the original source files, as far as the game shows their borders; `config/symbols.txt` and
`config/names/` hold the names. Nearly all of them are ours: the game keeps only a few, in its messages.

## State (2026-12-29)

Every function is written: 18,536 of 18,542 and 100.00% of the code (the six others are start code). 18,309 of them, 95.70% of
the code, come out word for word with the game's own compiler and are proven. 131 (2.03%) differ in registers, order or stack
places and do the same in every test run, 11 (0.22%) differ in a last bit of a number. 65 (1.20%) agree as long as the functions
they call are stand-ins. 20 (0.85%) are reached only in part or not at all by the test runs, and were read.

Twin Snakes Recomp runs 18,349 of its 18,643 functions from here (`../tools/decomp.py`; most of the rest are only labels inside
functions, and the 20 above stay recompiled). It takes what clang makes of the source, so what only the game's compiler sees is
missing there: see "For the port" in `GUIDE.md`.

## Known so far

- The game is a module (`mgso.rel`, 16,660 functions, 4.5 MB) that the main program loads at 0x7F008000, bss at 0x8054A180. It is
  C, built with CodeWarrior GC 1.3.2 `-O4,s -use_lmw_stmw on -fp_contract on -pool off -inline off`, without small data. Most of the
  engine is the one of Metal Gear Solid 2.
- The main program (0x80003100-0x80062240) is Nintendo's SDK of 2003 (1.2.5n, `-O4,p`), the compiler's library and debugger stub, a
  loader, and the sound streaming with Ogg Vorbis. r2 = 0x802864A0, r13 = 0x80285DC0.
- Constants stay with the file that uses them, which gives the original files' borders: about 870 of them.
- Distances are millimeters, a frame is 1/60 s, a circle is 4096.
