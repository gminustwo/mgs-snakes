# How to decompile a unit

Goal: readable C that the authors could have written and that does exactly what the game's code does. Run everything from the repo
root with `.venv/Scripts/python`.

Every function of the game has its source by now. What is left are the few that don't match (`match.py <Unit> --off`; `progress.py` counts them),
names (`fn_`, `lbl_`, `x1c_`) and guesses. The steps are the same for these: for a function that is there, begin with step 4.

1. Pick a file from `config/files.tsv` (first function, last function, count, bytes, name): the original source files as far as the game's
   data shows them. The borders are guesses where nothing repeats: move one when the code says so.
2. `tools/brief.py FIRST LAST` writes `build/brief/FIRST-LAST/` (functions, annotated instructions, callers, data). Read `asm.txt` in parts.
   A fifth of the functions repeat another one: `asm.txt` shows the source of those that are already written. The small ones that many files
   have are `INLINE` functions in a header (`config/helpers.txt` lists them): include it, there is nothing to write.
3. Write `src/<Area>/<Unit>.c`, `include/<Area>/<Unit>.h` if others need it, and `config/names/<Area>_<Unit>.txt` (`ADDRESS Name   # what it does,
   how you know`). `Area` is `Game` (actors, menus, scripts), `Engine` (actors, files, memory, math, drawing), `Sound`, `Sdk`
   (Nintendo's libraries), `Runtime` (the compiler's library, the debugger's stub), `Lib` (zlib, Ogg Vorbis).
4. `tools/match.py <Unit> --off`: the source through the game's own compiler, compared word for word. `--diff NAME` (or an address) shows both side by side: `*` other code, `#` the same text with another address or contents behind it. The
   goal is a match for every function: it proves types, order and inlining, and needs no test runs. Almost 99 of 100 functions do.
5. `tools/variants.py <Unit> <function> <file>` tries many versions of one function at once (its help tells the format; 400 take a few seconds when each block holds nothing but the function). Use it instead of
   editing back and forth. `--shape` ranks them without regard to registers, for when the length or the order is still wrong; `--drop` leaves out
   one statement after the other and shows which one the wrong registers hang on. When only registers or stack places differ,
   `tools/shuffle.py <Unit> <function>` searches the order of the declarations by itself, with `--scope` also the block each stands in, and with
   `--file` ways to write something (`{{one way|||another way}}`) and statements in any order (`@@DECL` ... `@@END`).
6. `tools/check.py <Unit> --jobs 3`: what doesn't match is run next to the game's own code on the same made-up data. Nothing may be WRONG. After
   a fair try leave a function `equivalent` or `mocked`. Behind `matching` it says what the runs are worth if they reached little or logged calls only.
   Calls of functions that only work something out may come in another order or number. Without a unit it checks everything, with only a few runs for functions that match (`--full`: all of them), which takes all of the computer for a minute or two.

`config/matching.md` lists what source makes what instructions. Read it before the first function and add what you find.

## Rules

- The instructions decide. Constants, signedness, evaluation order, NaN behavior (`!(a >= b)` is not `a < b`), the width of loads and stores
  and the order of writes to hardware (0xCC00xxxx) all count.
- C of 1999 as this compiler takes it: declarations at the start of a block, `static inline`, `//` comments work. It must also compile
  with clang (`check.py` does).
- Real structs with fields, checked by `CHECK_SIZEOF` / `CHECK_OFFSETOF`. Unknown fields are `x1c_` (the offset). Raw offset casts only for
  objects nobody has described yet, with a comment.
- An actor's struct begins with `Actor mActor;` (include/Engine/Actor.h).
- Declare the functions you call with their full argument lists, read from what they use: the checker compares only the arguments you declare.
  A function several units call belongs in a header of its owner, once.
- No inline assembly except the vector and matrix helpers the original had in assembly, with the same float math for clang. No
  instruction listings in comments.
- Comments are short and say what the code can't. Mark guesses as guesses.
- `untested` and `partial` are honest results. Never bend code, types or settings to turn a grade green. Leave a function out rather than write
  something you know is wrong. Matches by odd code (`do { } while (0)`, unused variables) are worth less than plain equivalent code.
- Don't copy code whose license doesn't allow it: no SDK sources, no other decompilations (of the Metal Gear games either). zlib 1.1.3 and
  libogg / libvorbis may come from their published sources, with their notices.

- What only its own file uses is `static`, functions and data alike. Such names may repeat in other files: each file's own list in
  `config/names/` counts there.
- Distances are millimeters, a frame is 1/60 s, a circle is 4096: write constants as what they mean (`kGravity`, `100 * i / 31`).

## Names

- A function is found by its name: `fn_7F00E074`, or a name listed in `config/`. Data likewise: `lbl_80556908`. Name something only when you know
  what it does; otherwise keep `fn_` / `lbl_`.
- Files and functions the game itself names in its messages keep that name (`GV_AllocMemory`, `memory.c`). `config/symbols.txt` has what
  the port already knew.

## Settings

`<Unit>.json` next to the source, on top of the folder's `_all.json`: `opt`, `flags` (clang), `mwcc` (replaces the options `-O4,s ...`), `compiler`
(`"1.2.5n"`), `types` (`{"Struct": {"mField": [low, high]}}`, only for values the game really keeps in that range), `args`
(`{"function": {"2": [low, high]}}`: the real range of its second parameter), `globals` (`{"lbl_...": [low, high]}`), `quantizers`, `finite`, `calls`,
`steps`, `lists` (`{"function": 1}`: fills the array of its first parameter, returns how many; its argument 1, counted from 0, is the
room), `expanded` (names the game has only inside their callers), `skip` (`{"function": "reason"}`), `logged` (`{"function": "reason"}`:
runs with logged calls only, for one whose callee stores what it never set; better than `skip`), `differs` (`{"function": "reason"}`: it matches, but
clang makes something else of it, and the reason says why nobody can notice that in the game; `check.py` says when such a line isn't needed). Data whose fields must agree (lists,
counted arrays) may need a builder in `<Unit>.py`, as the ones in `tools/shapes.py`.

## For the port

Twin Snakes Decomp has clang compile these sources for the console's processor and runs the result (`tools/decomp.py` there).

- It never sees what stands under `#ifdef __MWERKS__`. What only the game's compiler gets right by itself (a value a caller leaves in a
  register, a variable nobody sets, an array the game writes past, a parameter it passes without naming it) needs a sound version for clang
  there, and a comment that says why.
- An `asm` function needs a real C counterpart for clang. Where there is none (the processor itself, the stack, the exceptions), the port keeps
  the game's own function: its `config/GGSEA4/decomp_keep.txt` lists them.
- Functions graded `partial`, `untested` or `WRONG` keep the game's own code in the port too, until `check.py` can say more.
- A function may be called with source and destination in the same place, as the matrix functions often are: read everything before writing.
- Constants that belong to one file become copies in the port. It compares them with the game's when a mod is used, and runs the game's own
  function when one of them was changed: so a number the game keeps in its data has to be there, not worked out some other way.
