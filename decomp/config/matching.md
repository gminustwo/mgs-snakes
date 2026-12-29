# What source makes what instructions

For the game's module (0x7F0080EC and up): CodeWarrior GC 1.3.2, C, `-O4,s -use_lmw_stmw on -fp_contract on -pool off -inline off`. Found by matching; add
what you find, one line each. `config/matching-red-two.md` has the notes for an older version of the compiler (C++): most still hold.

## Registers and order

- Saved registers go from r31 down in the order the variables are declared (parameters first use what is left): `list; i; actor; next;`
- Another order of the same loads and stores: another order of statements. Set a vertex's u, v before its color if the game does.
- A pointer to a struct inside another one, stored through a variable of its own (`Actor* before = (Actor*)&gActorLists[list];`), numbers the
  registers differently from the direct expression. Declare the variable that is loaded last first.
- A variable that is only set inside an `if` and gets a register that is free there: it is declared in that block (Game/NinjaSteps).
- Two fields read before `count++` is stored though only the call after it needs them: locals set first, u8 if the call gets `clrlwi`.
- Only r0 and r3 swapped around a flag: no local for the flags word, but `goesOn = !(p->mFlags & kOver);` directly, in the right place among the other
  statements: all orders of four statements took one run of variants.py (Sound/sd_stream2 FileRead).
- Only the place of `addi rN,rN,size` in a loop differs: `left -= p++->mCount;` against `left -= p->mCount; p++;`.
- `mr r0,r3; mr r3,r31; mr r4,r0` before a call: the argument was a local variable set on the line before, not a nested call.
- `(a = b) != NULL` inside a condition: the store comes after the compare.

## Types

- `addis r0,rN,0; cmplwi r0,0xXXXX`: a signed 32-bit value compared with a constant above 0x7FFF.
- `lis; addi -0x7001` for 0x8FFF stored with `sth`: the field is u16 (an s16 gives `li`).
- Two registers stored together, the second one first (`stw r6,4(x)` before `stw r5,0(x)`): one 64-bit value. The PlayStation 2's graphics
  registers are kept that way (`u64 mAlpha`, constants like 0x48).
- `(x & 0xFF0000) >> 16` on an s32 gives `rlwinm` + `srawi`; `x >> 16` into a u8 only `srawi` + `clrlwi`.
- `rlwinm rN,rN,0,20,17`: `&= ~0x3000`.
- `frsp` after a call: the function returns a double.
- A load that moves up over a store or another load where the game keeps the order: the pointer is not `const` in the game.
- `lwz r5; andc r0,r5,r4` where ours has r0 twice: the loaded value is a u32 (or cast to one).
- `x / 8.0f` becomes `x * 0.125f` by itself, with the operands the other way round than a written multiplication.

## Constants

- Every constant has an address of its own (`-pool off`): `lis; lfs lo(r)`, or `lis; addi; lfs 0(r)` when something stands between them.
  Both come out by themselves from plain numbers in the source. A constant used twice in a file is stored once: their order in .rodata
  is the order in which the file first uses them, so a gap in it tells of a function that was left out by the linker.
- Arithmetic or a conversion (`fctiwz`) on a constant that the compiler would have done itself: a named constant it cannot see yet:
  `extern const f32 kEnd;` at the top and `const f32 kEnd = 3891.2f;` at the end of the file (Game/Backdrop).
- `xoris 0x8000`, 0x4330, `fsubs`: s32 to f32. Without `xoris`: u32.

## Control flow

- `switch` with two cases 0 and 1 compares with 1 first, then 0. `if`/`else if` compares in the order written.
- `for (i = 0; i < count; i++)` over a call-free body: `mtctr`, `cmpwi`, `ble`, `bdnz`. With a call inside: a counter in a saved register.
- `x % 6 == 0`: `divw`, `mullw`, `subf.`; `x % 4 == 0` on a signed value: `slwi 30`, `srwi 31`, `subf`, `rotlwi 2`, `add.`
- `rlwinm.` / `bne +8` / `blr` after a `beqlr`: one `if (!a || !b) return;`, not two (ActorUnlink).
- `cmpwi`, `addi r3`, `bgtlr`, `mr r3`: `return way <= 0x800 ? way : way - 0x1000;`, the plain value first.
- A `while (--count >= 0)` loop whose pointers sit in r31, r30: copies of the parameters in locals, made on top. Those of the parameters
  themselves come after all locals.
- The steps of a `for` in the order written, `sprite++, point++, i++`: that is the order of the `addi` at its end.

## Helpers in headers

- Nothing is ever expanded in place (`-inline off`). An inline function of a header becomes a function of every file that uses it, right after
  the first function that calls it, the last one used first: `Random01`, `Random`, `PrimUseTexture`, `ObjectUseTextures` after BloodSpurtUpdate.
  So a small function that many files have (`tools/twins.py ADDRESS`) is an `INLINE` function in a header, listed in `config/helpers.txt`.
- `tools/helpers.py` compares every listed one with the game's copies. FloatToInt is two words off (the load comes before `stwu`).
- `sth` / `stfs` to `lis -0x33ff` - 0x8000: GXPosition2s16, GXPosition1x16, GXPosition3f32 (Sdk/GXVert.h). `psq_l f, 0(r3), 1, 5`: the
  library's fast integer to float, in assembly.
- `li r0,0; cmpwi; bge; cmpwi; ble; li r0,1; cmpwi r0,0` in the middle of a function: written out there (or a macro), not a helper.

## An actor's file

- Update, end, init, then `New...` at the end: `ActorNew(list, flags, sizeof, 0)`, `ActorSetFuncs`, `if (Init(self, ...) < 0) { ActorEnd(self);
  return NULL; }`. `return NULL` on the failure path and `return self` at the end.
- Made from a script: `mFlags |= 0x80`, then `mSibling`, `mOwner`, `mChild` = NULL and `mMessage = ActorDefaultMessage`, in this order.

## Found in 7F0080EC-7F00C504

- `fnmsubs f0,f0,f1,f0` for `x -= x / 4.0f`; `x -= x * 0.25f` swaps the factors. Likewise `-y / 2.0f`, not `-y * 0.5f`.
- `beq .+8; b END` after a 64-bit test: `if (a || b) return;`, not two ifs.
- A float struct is written and read back in memory (no saved registers over calls) or a global's address is made again after each call:
  its fields were written as `((f32*)&v)[0]`.
- `mr r3; mr r4` before the branches that make a later argument: the conditional is inside the call, `(a = ..., a > PI ? a - 2 * PI : a)`.
- `lwz` of the same field again after each store to its struct: `volatile` (Engine/DiscReader).
- `cmplw` of two float comparisons: `(u32)(a > d) != (u32)(b > d)`. `lbz r0; extsb r6,r0` for an s8 argument: a cast, `(s8)self->mAxis`.
- `srawi; xor; subf`: the compiler's own `__abs`.
- Structs declared later lie lower in the stack frame.
- `psq_l 2(r3),1,3` + `psq_l 0(r3),1,6`: an s32 to float by halves (IntToFloat in Engine/Math.h).

## Found in 7F00C5B4-7F011DBC

- `*at` copied to a global: two words loaded, two stored, twice, after the stores before it: the parameter is `Vec4* at`. With `const Vec4*`
  all four words are loaded first (WarningLamp, SirenAt).
- `clrlwi r5,r3,20` before `rlwinm r3,r3,1,19,19`: the first half has a variable of its own, `low = (angle = Next()) & 0xFFF;`.
- `fdivs f0,f1,f25; fmuls f1,f1,f0`: both lengths in variables, `32.0f * (seen / length)`. Division by a constant power of two comes out as
  a multiplication, but its place differs from that of a multiplication in the source.
- `mr r4,r3` of a u8 result, with the next address made after the first constant: the result went through a u8 variable (SirenAt).
- `clrlwi r3,r30,24` before a `return` of a constant flag: an s32 variable in a function that returns u8.
- `or. r31,r3,r3; stw`: `self = ActorNew(..); gThing = self;`. `cmplwi r3,0; stw r3; beq`: `if ((self->x = New(..)) != NULL)`.
- `fnmsubs` + `fsubs` for a square: the macro lacked parentheses, `at - min * at - min` (Mist, BoxHasBall). It is the game's mistake: keep it.
- A `bl` without a new `mr r4` / `addi r4` may pass on what is in r4 (MoltenPool, PoolUpdate: the old place, not the new one beside it).
- `b .+N` that `--diff` marks with # instead of a star goes somewhere else than ours: a loop taken for an `if` (MotionStreamUpdate).
- `slwi; addi 0x40; add base` (offset first): `&p->mArray[i]` with the array directly in p's struct. `add; addi 0x40`: `(char*)p->mArray + i * 16`.
- `lha r0; mr r27,r0; clrlwi r25,r0,24`: the same place read twice, `head = *at; left = *at & 0xFF;`.
- Dead copies of structs into locals, all loads before all stores: `s32 low[4]; *(Vec4*)low = p->mMin;`. Into a `Vec4` they are dropped.
- Saved registers rotated throughout a long function: look for a `?:` written as if/else. `s16 a = f() ? x : y;` moved CameraRead's three back.
- `rlwinm; neg; addi 2` for `flags & X ? 1 : 2`. `cmpwi; beq; li; blr; li; blr`: a `switch` with `default` first.
- `clrlwi r11,r1,28; subfic; stwux`: a local with `__attribute__((aligned(16)))`.
- `addi r31,r1,0x20` kept over calls for the second of two small arrays, while the first one's address is made anew each time: they are one array,
  `s32 box[2][4]`, passed as box[0], box[1] (LiquidInit in Game/LiquidActor: 181 words to none).
- A branch to the switch's end more than the cases need, before the first `cmpwi`s fall into place: an empty `case 2: break;` (LiquidTaunt).
- `mr r4,r3; mr r3,r30; stw r4,0xaa0(r30); bl ActorLink`: `ActorLink(self, self->mHair = HairNew(...))`; two statements read the field again.
- A double for int-to-float begins at 8: the same double again among the constants means that another source file has begun.

## Found in 7F3B6198-7F3BF15C

- Loads that stay in order (load, convert, store, load ...) where ours are moved above the stores: the pointer parameter isn't `const`.
- A register above those of the parameters (r31): a parameter's or result's converted copy made for a loop, `s32 file = (s32)tpl;`, or a local
  declared after the ones used in the loops (DrawLoadTextures, BallsDraw, ObjectSharpenTexture).
- `stwu r0,x(r3)` right before a `bl`: r3 is the first argument, `v = 0; f(&v);`, even if f is empty (fn_7F3B7568).
- `addi rN; lwz; addi; stw` for each of two counters, in order: both are `volatile` (VBlankCount).
- x computed before an inner loop, but `x * x` left inside it (`fmadds`): the source computes x inside the inner loop (BallDrawStrips).
- `size += x` on a variable known to be 0: `mulli r0; mr rN,r0`. `a = b->c = d` tells which register is stored and which one is used later.
- `for (i = n; i > 0; i--)` gives `mtctr` without a copy of n; two loops over the same thing may need a variable each, declared in their block.
- `srawi; addc` of a 64-bit sum: `(u64)(u32)low + ((u64)high << 32)`. The order of the operands decides the registers.
- Dead stores to a small array whose bytes are then passed on: something reached it by address or by an index variable (LightMainCommand,
  not solved: `u8 v[3]; v[i] = ..` keeps v[1], v[2] in registers over a call and reads v[0] again, as the game does).

## Found in 7F3BF4BC-7F3C470C

- `a * x * 4 + a * y * 4` that we fold into `a * (x + y) * 4`: a cast on each product, `(s32)(n * size) + (s32)(n * other)` (PrimFree, PrimMake).
- `x1 = y - w` kept in a register over a call where ours moves it to its only use: assign in two steps, `y1 = y; y1 -= w;` with w and the
  counter declared at the top of the function (PrimDrawTurnedSprites).
- `mr r4,r6; mr r3,r5; lfd; addi r6; lfd; addi r5; stfd; stfd`: `*to++ = *from++` with a struct of two f64, `to` declared first (PrimsSortAll).
- The element's register is above the counter's though declared later: the parameter itself moves, `lists += count; lists->mData = ..`
  (PrimMakeList).
- `fsubs; fadds` with other registers throughout: `x = x + (x - m)` isn't `x += x - m` (SurfaceFindBoxes: 232 words to 0).
- `fmuls f0,f29,f0` with 0.125: `depth / 8.0f`; the multiplication swaps the operands (SurfaceBoxOutside).
- `mulli; add; addi 0xec` of a size: the constant goes with one of the products, `(n * sizeof(Quad) + sizeof(Head)) + pointSize` (SurfaceNew).
- A second loop over an array: a counter of its own, but the pointer variable of the first loop (SurfaceDrawPlain, SurfaceDrawShiny).
- Zeros stored to local arrays use r0 and another value r7, ours the other way round: compute that value before the zeros (PrimMake).
- Locals that lie higher on the stack were declared earlier: sort the declarations by the addresses in the first `--diff`.

## Found in 7F3C5B1C-7F3CC228

- `li r0,-1; xor` for `~x`: the mask is 64 bits long, `x ^ -1LL` with an unsigned x.
- `const u8* at` and `u8* at` give other registers in a loop `while (c = *at++, c != 0)` (NameHash): try without const.
- `lis; addi; mr r8,r6` before a loop: a pointer of the source's (`s8* at = table; ... at++`), not `table[i]`.
- `lis; addi; lwz r6,0(r4)` for a value used once: an array's or struct's member, `sKind[0]`.
- `lwz r0; cmpwi r0,0; mr r6,r0`: the field is named twice, `kind = p->mKind; if (p->mKind == 0)`.
- Parameters in the highest saved registers: copies in locals, `s32 k = kind;`. The address of a local in one: `PadState* at = &state;` first.
- `sTop = f(next); file = sTop;` against `file = f(next); sTop = file;`: the first keeps `addi; lwz 0(r)`, the second has `lwzu`.
- `rlwinm rN,rN,0,26,23` for `& ~0xC0` on a byte: `*out = (*p & ~0xC0) - 1; p++;`. With `*p++` in it `clrlwi`.
- A struct copied through a `const` pointer: all loads together. Without const in pairs.
- `lhzx; extsh`: `(s16)((u16*)p)[i]`.
- `b` to a shared `li r3,0` out of a loop's switch: `goto end`.

## Found when the units were checked together

- An argument register that nobody seems to set right before a call (r4, then `lis r3; lwz r5`): it still holds the second half of a 64-bit
  result, `s32 time = OSCheckStopwatch(&watch);` (ChannelsDraw). Look at what the function called before it returns.
- `li r0,-0x1000; or` for `x | ~0xFFF`: like `~x` above, the mask is 64 bits long and x unsigned, `(s32)((u32)x | ~0xFFFLL)` (Transform).
- `mr` of a parameter that is only passed on: it is a u32 and the function called takes an s32 (ModelLevelRelocate).
- A `static inline asm` function goes into every file that sees the header, used or not. One with an `asm { }` block inside doesn't.
- `PSVECAdd`, `PSVECSubtract`, `PSVECScale` take three floats (80025FD8, 80025FFC, 80026020); the ones for four (800261B4, 800261D8, 800261FC)
  are `PSVEC4Add` and so on here. `match.py` counts a call to a name that no list has as a wrong word.
- Two helpers with the same code can call different functions: Random01 and RandomBothWays have copies that go on from another number than
  gRandom. `config/helpers.txt` finds only the ones that call the same.

## Found in 7F03414C-7F03AFD4

- `fctiwz; fctiwz; stfd; lwz; stfd; lwz` where ours has both `stfd` first: a float stored into a u16 goes through a cast, `sprite->u0 =
  (s32)(4096.0f * u);` (TrackDustMove).
- `addi rN,self,0x3c` before a loop and `lwz 0(rN)`: a pointer of the source's, `picture++`; `self->mPictures[i]` gives `lwzx`.
- `bgt .+8; b END` after other tests that return: the last part of one condition, `if (a > 0 || b <= 0) return;` (TankGunnerHit).
- `subf.; stw; bgt`: `if ((life -= damage) <= 0)`.
- The callback's `void* data` copied first thing into a typed local takes r31; as a typed parameter it comes after the locals.
- `z = y = x = 75.0f` stores x, y, z in this order.
- `mulli r,-5; addi 0xc8`: `-5 * n + 200`; `200 - 5 * n` gives `mulli 5; subfic`.

## Found in 7F025AC4-7F02A884

- `subf. r5,r3,r27; beq` with later uses of r5: the difference has a variable of its own, `damage = life - f();`, not `damage = life; damage -= f();`.
- `subf.; stw; bgt` on a field: `if ((p->mPart = a - b) <= 0)`.
- `addi r4,r1,0x10; lwz; lwz; stw; stw` twice before a call with `addi r3,r1,0x10`: a Vec4 passed by value (NewTank, fn_7F249A20).
- Pointers to functions called later sit in saved registers by their order: the one called last is declared first (BlendFromEye).
- A first loop's counter in the register of another loop's variable: a counter of its own, declared next to that one (TextPictureTile).
- Inline functions of a header that weren't static (RandomUnsigned to sqrt, 7F02A538-7F02A76C) stand after the function that calls them, but
  their constants come first in the file's .rodata.

## Found in 7F037260-7F039EEC, 7F03B05C-7F03C194

- `li rN,0` of a flag that also serves as the zero of 64-bit tests: `flag = a || b || c;`, not `flag = 0; if (a || b || c) flag = 1;` (BakerPartHit).
- `li r8,0; li r7,0` (the higher register first) among a call's arguments: one 64-bit parameter.
- `lfsu f1,x(r3)`, then a `bl` without a new r3: a pointer in a local that is passed on; the function called ignores it (fn_7F1D2694).
- A parameter in a register above all locals: it is a u32, copied into an s32 local (or the other way round) (BakerMakeTargets).
- A dead `li r3,0` before the end: the function returns 0 and nobody looks.
- The steps of a `for` with several pointers come out rotated: the first pointer stepped in the source comes last.
- A saved register that comes too late by one: `slow = x <= 1 ? 1 : 3;` instead of an initialized local and an `if` (TankGunUpdate).
- `sth` of zeros after a call whose result goes into the next field: that result is in an f32 local of its own, `after = f(); way.x = 0; ...`.

## Found in 7F041BDC-7F043B34 and 7F04D560-7F04E7A4

- `mr rN,r31` of a parameter before a loop, a saved register more than ours, the copy passed on inside the loop: the function called takes a
  u32 where the parameter is an s32. No local variable makes that copy: correct the declaration (TargetInit, BakerWiresInit).
- `li r3; li r4` in the other order before a second `mtctr` loop: a counter of its own for each loop (MantisReadTexts).
- `mr r30,r3; li r3; bl; mr r4,r3; mr r5,r30` around two calls: both nested as arguments, `f(x, Find('p'), Find('d'))`, the last one runs first.
- `-(i * 32)` has a counter of its own and `neg`, `-i * 32` is `neg; slwi`.
- `li r4,9; bne; li r4,2` for `x == 1 ? 2 : 9`, but `bne; li 5; b; li 12` for if/else.
- `x += (s32)(f() - g())` with the floats in each other's registers: the difference had a variable of its own (CircleBob).
- Three floats loaded and converted before the first `sth`: load the fields into f32 locals x, y, z, then store them (MatrixGetPose).
- `stfs 0x124c(r7)` rather than `stfsx` with the index read again: the struct index read from the actor has a local of its own (TankUpdate).
- check.py's "but the test runs say" on a function that matches: try `"opt": "-O0"` for a moment. If it goes away, clang used something undefined
  (an f32 too big for its s16) or a static's real results (0 or 1) where the test made up others (ShowTurret, TankGrenadeUpdate).

## Found in 7F3A2698-7F3A7CF0

- `lbz r5` before the other arguments are made: a byte argument written `x & 0xFF` (or cast to u8).
- `mr r6,r31` as the last argument made: `&self->mControl` written out, although a local `control` holds the same address.
- `mr r27,r3` without another `mr r0`: nested calls as arguments, `f(c, ScriptFind('p'), ScriptFind('d'))`. The last one is evaluated first.
- A loop with its test at the top and a `b` back: `for (;;) { if (f() == NULL) break; ... }`, not `while`.
- `lwz r27; bl; cmpw r27,r3`: the field was put in a local before the call.
- `li r0,-1; stb`: the field is s8. `li r5,0xff; stb`: it is u8.
- `index = at + 1; if (index >= n) index = 0; field = index;` with a variable gives other code than `++field`.
- A loop's pointer declared before its counter gets the higher register.
- `mr r4,r3; stw r4`: the store is inside the call, `ActorLink(self, self->x = New(..))`.
- `cmpwi` that no branch follows: if and else with the same constant in both arms.

## Found in 7F3BA130-7F3BE224

- Two whole copies of a loop, chosen by one test of a pointer before it: the source has one loop with `if (pointer != NULL)` inside, the
  compiler takes the test out (LightsCollect: 827 words differed, then 8).
- `if (sTurns[i])` and `if (sTurns[i] != 0.0f)` give `fcmpu` with its operands in a different order (SphereMapDrawSides).
- `x*x + y*y + z*z` in plain `fmuls`/`fadds` though contraction is on: each square is in a variable of its own (LightReach).
- `length *= length; p->w = length * near;` and `near * (length * length)` differ in the order of `fmuls`' operands.
- `fmr; fneg` of a difference whose value is stored too: `away = a - b; way.x = away; away = ABS(away);`.
- `cror; beq` around an empty branch: `if (a <= b) .. else if (a >= c) { } else ..`.
- `subfic; subfe; andc`: `on ? 0 : 0x8000`.
- `1.0f * x` with the literal is folded; `f32 radius = 1.0f; radius * x` keeps the `fmuls`, `const f32 radius` loses it again (SphereListMake).
- variants.py counts words by position: with a size that is off by one word every variant scores the same. Get the size right first, or
  count the lines of --diff.

## Found in 7F03C1BC-7F041BD4

- `li r7,10; beq; li r7,9` for `x ? 9 : 10` (two neighbors, where ours counts with `cntlzw` or `subfe`): the constants come from an `enum`.
- `lfs f1` before the branches of another argument: the float comes before that argument in the function's parameter list (fn_7F041A9C).
- `beq; b; b` to one place: `if (a != 7) { if (b) { return; } } else { return; }` (OcelotBeginTurn).
- `cmpwi 0; beq; blt; b` with one real case: `case 0`, and the empty `case 1: break; case 2: break;`.
- `srawi; orc`-like code without a branch for a countdown: `x = x <= 0 ? 0 : x - 1;`, not `x > 0 ? x - 1 : 0`.
- A `switch` on a masked u64 that compares signed: `switch ((s64)(bits & 0x81))`.
- `f32` arguments that arrive with `lfd` before the call: the function has no prototype in sight.
- `mr r0,r3; lha r3; mr r4,r0` around two nested calls: the first result goes into the variable that takes the second one's as well,
  `front = Yaw(); front = AngleBetween(a, front) < 0x400;` (OcelotHurt).
- `flag = bits & M` that must live over a call but gets computed late: read the field again, `flag = p->mBits & M; bits = p->mBits;`.
- `adde r3` after the `lmw` of the epilogue: `if (b >= a) { return 1; } return 0;`, not `return a <= b;`.
- `nop` in empty else branches, dead stores to a local and the same address computed again after each call: the function had an `asm { nop }`
  in it, which turns much of the optimizer off. Not written (OcelotRunFrom, OcelotFollowWay).

## Found in 7F014030-7F018E6C

- `fmuls` of a difference with its half, operands the other way round: `x / 2.0f`, not `x * 0.5f` (BoxAround).
- Field reads `to->x - from->x` that ours keeps in a register: the ends were loaded into locals first; `*(Vec4*)size = v;` into an `f32 size[4]`
  keeps the reloads in a loop (LineMeetsBox 318 words to 33, TurnedBoxesMeet).
- A dead copy of a struct on the stack: the same struct copied twice in a row. `a = b = v` leaves none (LineMeetsTurnedBox).
- `rlwinm; neg; andc`: `target & OFF ? 0 : attack & KINDS & target`.
- `and r3,r0,r3` where ours has `r3,r3,r0`: the other operand was a local, `s32 flags = a | b; return flags & bits;` (HudFlagsGet).
- `cmplwi r3,0` after the result was stored, where ours loads the field again: `p = Alloc(); self->mP = p; self->mSize = n; if (p == NULL)`.
- `li rN,-1` among the stores of a new actor: the variable is set as the first statement of that block, not where it is declared (NewStream).
- Two pointers in one register pair the wrong way round: one variable was two, the second one declared first (StreamSoundUpdate).
- A field loaded again right after it was read, with no store between: `volatile` (SoundFill, StreamSound.c).

## Found in 7F3C4748-7F3C58B4 and 7F3CD728-7F3D047C

- Every saved register in another order, the parameters too: the global array written out, `&PAD->mParts[0]`, in place of a local pointer
  to it; the compiler hoists it itself (ObjectPlaceWhole 81 words to 1).
- `li r25,0` where ours has `mr r25,r26` before a loop over an array: the second loop has a counter of its own, declared before the first's.
- `fmr f1..f3` before the branches of a `?:` argument, `f4` after them: the int stands between the floats in the parameter list
  (DownwashRingSet, DownwashMoveRing). The callee's code is the same for either order.
- Two parameters in r31, r30, above all locals, where copies change nothing: `void* p, s32 alpha`, with only p copied to a typed local
  (DownwashRingSet).
- `clrlwi r0,r29` in each branch and `clrlwi r4,r0`: the parameter is an s32, `c ? (u8)alpha : (u8)(s32)(x * (u8)alpha)`.
- `fmuls f1,a,b` with only the operands swapped: the left factor was a local of its own, `u8 alpha = min; x = alpha * life`,
  `part = factor * ratio; height = part * ratio`.
- `fctiwz` twice on one product: the float is assigned to the s16 field directly, without `(s32)`.
- Constants loaded inside a `bdnz` loop: an inner loop of one turn, `for (k = 0; k < 1; k++)` (SparkDotsMakeVertices).
- A dead copy of a vector: through a cast, `*(Vec4*)start = *(Vec4*)&along;`, with `s32 start[4]` (SparkDotsStart: 173 words to 8).
- `rlwinm 28,31,31; xori`: `(flags >> 4 & 1) ^ 1`; `!(flags & 0x10)` gives `cntlzw`.
- The pointers and counters of a `for` step in another order: move them out to the end of the body and try the orders (DownwashFogUpdate).

## Found in 7F0208B8-7F0259FC
- When only registers or stack places differ, shuffle by machine: the order of all declarations (moved to the function's start), of the
  independent assignments, and two or three ways to write each doubtful statement; keep what doesn't make it worse. Nine functions that
  hand-written variants had not solved matched within a minute each (CameraWorkUpdate, ControlStand, TextDrawRuby).
- `srawi; mullw; addze; add; add` for a pixel's address: `p + x / 2 + y * pitch`, neither grouped nor through an index.
- An extra `clrlwi` before a shift of a u8: `u8 old = bits; ... bits = old << 2;`.
- A u8 result that is or-ed with `clrlwi; or`: keep it in an s32, then `|=`.
- Bits replaced without `rlwimi`: `flags = old & ~M; flags |= kept;` with a local for each part.
- `bne +8; b end` where `beq end` would do: the last operand of a `||` whose body is `return;`, followed by another `if (...) return;`
  (fn_7F0259FC).
- `addi; stwx; stw` against `addi; stw; stwx` when a list grows: `list[count] = x; count++;` against `list[count++] = x;` (CameraRemember).
- A sum stored and used again without a reload: a local for the sum, the use first and the store after it (ControlStand).
- A `lis/addi` of a flag's holder folded or not, and `beq` at a loop's top: `for (;;) { if (p == NULL) goto last; ... }` with the code for the
  end behind the loop (fn_7F02593C), against `while`.
- `if (a || b) continue;` instead of a nested `if` moves a loop's locals to other registers (CameraWorkUpdate).
- What follows a struct in its owner: `((Part*)(self + 1))->mField` is not hoisted into a register as `((Whole*)self)->mPart.mField` is
  (fn_7F023170).
- A float constant that is only off in the last bits says how it was written: 0x4A3FBF67 is `1000000.0f * PI`, 0x3AC90FDF `2.0f * PI / 4096.0f`
  with PI 3.1415937f.

## Found in 7F3B0FD0-7F3B2CFC and 7F3B3D8C-7F3B5A78
- A sum nobody reads that the game still collects, `x |= y` in a loop: the variable has another use elsewhere in the function, here as a
  loop's counter (ShadowPassPictures). With no other use the compiler drops it; a made-up loop over it leaves a `bdnz` behind.
- A field loaded again right after its test: the first test is inside a longer `if` than you wrote. Compare the targets of the branches too:
  they are marked # (ShadowDrawLists).
- Two loops over lists with an `item` each: a variable for each, with its own type (`Shadow** shadows`), 39 words to 12.
- `entry->mFlags` tested twice: without a local for it (ShadowPassOld, 12 words to 0).
- When moving one declaration at a time gets stuck, try every pair of places for the two variables that are swapped (5 words to 0).
- A color of variables: `GXColor c = (GXColor){r, g, b, a}; f(c);` or `f((GXColor){r, g, b, a})`: they differ in which stack place is higher.
- `lfs` of the constant before the field in a halving: `x / 2.0f`, not `x * 0.5f`.
- A global array's address set before calls and made anew at its first uses: `(T*)&array` in the assignment (RefractionPass, 261 words to 56).
- `for (i = count; i > 0; i--)` with a counter of its own instead of using up `count` (28 words to 1).

## Found in 7F3A7D6C-7F3AD780

- `mr` of a pointer or number that ours leaves out: the copy goes through another type. `(SortedParts*)buffer` where the buffer is declared
  as another array; an s32 given to a u32 parameter (in a loop the `mr` stands before it); `SortedPart** next = (SortedPart**)item`.
  So a `mr` ours has too much can be a callee's parameter with the wrong sign (DisplayListAlloc: ObjectBuildLists 145 words to 13).
- `addi r24,r24,0x80` kept as its own step, ours adds at the use: the sum goes to a u32 local; `add; addi 0x80` on one register for an
  address: `(PartList*)&bytes[size + 0x80]`.
- Registers alone differ: the order of the declarations decides. Moving lines at random and keeping what is not worse (48 orders at a time
  through tools/variants.py) solved RenderView, SortedDraw and MatrixSlotFor in under a minute each. The structure must be right first: the
  same variables, also a local pointer to a global array that is used in a loop.
- `lwz; mtctr; cmpwi; ble` before a loop over a list: `for (i = list->mCount; i > 0; i--)`.
- `cmpwi; bge out` where ours has `blt; b`: two ifs in place of `if (i < 0 || i >= n) return;`.
- Stores of constants among divisions in another order: the order of the assignments; all 24 orders of four fields are quickly tried
  (ChannelSetPlanes).
- `lfs` of a struct's fields one by one between comparisons: `y = at.y;` right before its first use (ObjectMakeBox).
- One differing `addi` to a local's first values: the constant list itself is wrong. match.py shows no `#` for it.

## Found when 7F025AC4-7F053354 was checked

- Two saved registers swapped through a whole function, and no order of declarations changes it: a value is passed on through a variable of
  its own, `drive = VolumeByDistance(..); level = fn_80052050(drive);` instead of a nested call (TankDrive, 225 words to 0). One copy more
  or less anywhere can turn the order round: try it far from the first difference, too.
- `x > 0 ? x : -x` and `__abs(x)` give the same instructions with other registers, and so does a variable for the first of two such values
  that are compared, `across = dx > 0 ? dx : -dx; isSteep = across <= (dz > 0 ? dz : -dz);` (OcelotCornerAt).
- A size that is 8 too small and ours ends in `addi r1; blr`: config/functions.tsv has the function's end as one of its own.

## Found when the units around 7F01D5A4 and 7F3BB1C4 were checked

- A parameter that is passed on to a function whose own parameter has the other sign gets a copy, and that takes a register above the
  locals: all saved registers move. Compare the signs with the callee's first (AimTargetNext, 74 words to 46: `s32 grounds` for a `u32`).
- A cast at every caller (`(void*)maps`) means that the parameter's type is wrong: give the function the callers' type.
- Matching alone doesn't settle a parameter's width: `u8` and `s8` can both match in the function itself, and only the callers tell them
  apart (`extsb` or `clrlwi` before the call: LightSetBack). The same goes for results, `s16` or `s32` (`extsh` after the call).

## Found in 7F0734AC-7F0772A4
- `lis; addi; ...; lfs 0(r)` for a call's constant where ours has `lis; lfs lo(r)`: the callee's float parameters stand before some of its
  ints (HindGunAim: 28 words to 0 in HindShoot). The callee's own code is the same for any order: try the places through variants.py.
- `lis; lwz lo(r)` for a global in `4096 / n * (global % n)` where ours has `lis; addi; lwz 0(r)`: the remainder was put in a local first,
  the quotient after it (HindStop, 8 bytes too long before).
- `mr r27; add r27,r27,r3` for a sum of results: `n = 0; n += f(); n += g();`. `n = f(); n += g();` changes registers between them.
- `divw` of an `__abs` with other registers: its result goes into a local first, `length = ABS(a - b); x = -y / (length / 160);`.
- `if (x % 4 == 0) { return; }` at a function's end leaves the test behind; an empty `{ }` leaves nothing.

## Found in 7F077334-7F07A678

- `lwzu r7,x(r3)` for a struct copy, with r3 untouched before the next call: the global itself is that call's argument, `v = kNone; f(&kNone, ..);`.
- `li r3,1` as the first thing, then a jump to the end on a failed condition: `result = 1; if (a && b) { ... result = 2; } return result;`.
- `fcmpu f1,f0` with the zero second: `if (length)`, `length != 0.0f` has the zero first (HindBossShoot, HindPlaceMissile).
- `mr r0,r3; lwz r3; mr r4,r0` around a call: the result has a variable of its own that nothing else in the function uses.
- `lfs f2,x; fmuls f2,f2,f1; ble; lfs f2,max; stfs`: `v = a[i]; v *= k; if (v > max) v = max; a[i] = v;` in single steps (HindBossUpdate).
- Not solved: eight functions of the module load through a parameter before `stwu` (six copies of FloatToInt, HindPlaneMake, HindLineMake).
  `__restrict` on HindLineMake's parameters lets its loads pass the stores (size right, 15 words left), but not the `stwu`. Compiler
  versions 1.3 to 2.0, `-ipa`, `-proc`, const, register and the scheduling pragmas make no difference.

## Found in 7F0846C4-7F089160

- `lfd` of a round number such as 0.5 before a call: the function called isn't declared in sight (PSVEC4Scale without Sdk/MTX.h, RexFeet).
- `li r6,0` before a call whose callee never reads r6: one more parameter; without it the caller comes out too short (RexSetTask).
- A struct's fields read back from the stack between calls where ours passes the constant on, and a stack frame 0x10 too large: `f32 a[4];
  *(Vec4*)a = *from;` in place of a `Vec4` (RexOpenLid).
- Several globals set in a row to addresses: size and folding of `lis; addi` depend on the order of the statements. Try all orders (RexFire,
  229 words to 0).
- `f32 part = time / x;` with `time` loaded once at the top: f1 where `time /= x` takes f31. Both occur in one function (RexTread).
- A last pair of saved registers that a random shuffle doesn't get right: every pair of places for the two (306 orders, RexBendLeg).

## Found in 7F093FE4-7F099068

- `cmpwi` of a value far before the `bge` that uses it: the sign of another variable decides, `if (speed < 0) way = -way;` (JeepRollWheels).
- Saved registers one place off in an init with several `Body*`: a variable for each body, and the second one set before the first one's
  calls (JeepInit: 136 words to 0). A pointer that is set by `?:` takes its place by its declaration; set by `if` it gets an extra `mr`.
- `cmpw; bne; lwz; cmpwi; beq; cmpw; beq` with the first comparison twice: `if (a == b && !c || a != b)` (LiquidMotion).
- `addi r5; lfs f2; lis r4; lfs f1, 0(r5)`: the floats come before the color in the callee's parameter list (LightAddPoint).
- One word without a visible difference in `--diff`: a local's initializer has other contents. Dump it from the game (JeepOnRoad).

## Found in 7F07F98C-7F08459C

- `mr r0,r3; mr r3,rN; mr r4,r0` between two calls: the first result goes through a local, `s32 n = F(p); if (G(self, n))` (7F081358).
- `c ? A : B` with two neighboring numbers: enum constants give other code than the literals (7F081020).
- A pointer walked down from the end of a list: `p = &list[count] - 1; for (i = count; i > 0; i--, p--)`, not `&list[count - 1]` (AllyMessages).
- Two Vec4s in separate blocks and a frame too large: one `Vec4` at the function's top serves both (7F082E80).
- A loop over targets that sets flags twice, other registers: `Target* target = &self->mTargets[i];` in the loop (AllyWakesUp).
- Only the words with a static's address differ (#): another unit's list has the same name; the unit's own `config/names` list needs it.

## Found in 7F07A678-7F07F4F4

- Other arguments are loaded before `li rN,0` and the tests: the condition itself is the last argument, `f(a, b, x && !y)`, not a local (7F07D1D0).
- `addi r0; extsh r3,r0; sth r0; cmpwi r3` on a counter: `s16 time = self->n + 1; self->n = time; if (time > 150)`, not `++self->n > 150` (7F07DEA4).
- `b` to the default right in front of the first case of a switch: a case shares its label with it, `case 3: default:` (7F07F4F4).
- `addi r0,rN,-14; cmplwi r0,1; ble`: `x == 14 || x == 15`; written as `x != 14 && x != 15` it stays two comparisons (7F07D638).
- `li r4,6; ...; beq; li r4,5`: `n = 6; if (c) n = 5;`; `c ? 5 : 6` is done without a branch (7F07EDDC).
- `li r3; mtctr; li r6,0` in a loop that looks for a flag: the flag is cleared inside, `for (..) { isOff = 0; if (..) { isOff = 1; break; } }`.
- The object is loaded before a struct is cleared, its matrix's address after: `object = ...; turn.y = turn.z = turn.x = 0; f(&object->mMatrix);`.
- Only the order of the `mr`s before a call differs: write `&self->mBody` in place of the local that holds it, or the reverse (AllyInit).
- A function of another unit goes one word off after a new name: two statics share it. Rename one (sSwings in MerylActor.c and MerylAlly.c).

## Found in 7F062000-7F068894

- A callback's first `li 1` and the loads of a flag in another order: `RavenHit* hit = data;` before the test (RavenHitFunc).
- `subf.; bge; neg` on a difference of two locals: `d = a - b < 0 ? -(a - b) : a - b;`; with the difference in a variable first it is
  branchless (RavenAimFrame).
- `addi r3,r3,1` after `lwz r0` at the end of a function: `turn = 1; turn += f() % 3; return turn;` (RandomTurn).
- A constant struct copied in the middle of a block: a block of its own from there on, with the struct's initializer (RavenTurnBones).
- A field loaded again although the test's value is still in a register: the field and the one it is copied to are of an `enum` type, not s32
  (RavenTurnSide, RavenTurnBack: `RavenPhase mPhase`).

## Found in 7F06E1D8-7F07348C

- Loads and stores of a struct's fields strictly in turn, where ours loads all of them first: the parameters are not `const` (fn_7F06E70C).
- `if (c) at = a; else at = b;` that goes by way of a second copy on the stack, 0x20 bytes too big each time: `Vec4* to = &at; *to = a;`
  (fn_7F06FEDC).
- A call's float loads before or after an integer argument's: where the floats stand in the prototype. Try the places by machine, under
  another name; one differing word is then only the name (fn_7F188BE8).
- `fmuls f2,f2,f3` with the constant last and 0.25 loaded late: `/ 4.0f`, not `* 0.25f` (RexLook).
- The same constant converted to an integer twice, both at once: it was in a local that also went into the struct (RexUpdate).
- `f() * x` with the operands swapped, whichever way it is written: the random number in a local first (fn_7F072C88).
- Only float registers differ in a long function: x, y, z declared in each block instead of once on top (RexLook, 29 words to 3).

## Found in 7F0688AC-7F06E150

- Two parameters in each other's registers, `stw r4` straight from the argument: a function they are passed to takes the other sign,
  `(u32)name` at both calls (RexInitBody; so fn_7F022FB4's name is probably a u32).
- `cmplwi 3; beq; addi -4; cmplwi 1; ble; cmplwi 6`: `self->x == 3 || self->x == 4 || self->x == 5 || self->x == 6` on a u32 field. With the
  field in a local the pairs merge differently (fn_7F069670).
- One float stored into two s16 fields and converted twice: it is in a local, without a cast at either store (LaserGun).
- Floats kept in memory over calls (`stfs 8(r1)` ... `lfs 8(r1)`) where ours takes f30, f31: `Vec4* angles = &turn; angles->x = ...`
  (RexMissileInit).
- `cmpwi` whose result nobody uses: `c ? 50 : 50` (fn_7F069670).
- A constant struct copied where the code that turns something to a goal begins: again a block of its own with `Vec up = {0, 1, 0}`
  (RexMissileUpdate, fn_7F069D10).
- `fmr f0,f1; fmr f1,f31; fmr f2,f0`: both arguments of Atan2F in locals first (fn_7F069D10).

## Found in 7F08E4C0-7F093F54

- A parameter that seems unused, and one local in the wrong register: the parameter is that local, assigned anew in the function (RoadShow).
- The declarations decide the registers, the assignments the order of the instructions: declare first and assign in the other order
  (BulletAim, BulletMakeTarget).
- `lis; lfd` of the int-to-float constant comes first: `frames *= 2.0f`, not `frames = frames * 2.0f` (HindHoverEase).
- `mr r0,r3; ...; mr rN,r0` around the next call's arguments: the result changes its type in the assignment, here s32 to u32 (RoadMakeGround).
- `add r0,last,n; ...; addi r0,n,15; add r0,last,r0` where ours keeps last + n: `at = n + 15; at = last + at;`, one local for each step
  (fn_7F093820).
- `mulli; addi 0x1dc; lwzx` for a field of an array's element: a pointer to the element in a local, then the field (fn_7F0939F8).
- Two loops that clear arrays, with separate zeros in the first: each has a loop variable of its own (RoadInit).
- Differences of products converted to integers, in swapped registers: both products in s32 locals (RoadCross).
- `lwz r0, sTable+4` in one load: two static pointers, not an array of two (RoadBegin).
- `rlwinm rN,rM,31,24,31` on a byte: `(u32)byte / 2`; `byte >> 1` gives srawi.

## Found in 7F043B88-7F048778
- `addi r0,rN,-0xe; cmplwi r0,1; ble`: `a == 14 || a == 15` inside a larger `||`, negated by a macro; `a != 14 && a != 15` gives two compares.
- `for (..; target++, i++, part++)`: the pointer stepped first in the source is stepped last in the code (MantisPlaceTargets).
- `srawi rN,r0,31` for the upper half of a u64 zero: a chain with an s16 in it, `self->mHitKind = self->mThrowKind = 0;`.
- `mr r31,r3; ...; mr r3,r0` around two calls: the first result is a local of its own, the second is nested (fn_7F047974).
- Floats stored to a vector and loaded again one by one: `((f32*)&angles)[i]` on a Vec4, not an f32 array (fn_7F0470C4, 72 words to 0).
- `li r3,-9` for a mask argument: the parameter is s32, not u16 (ButtonsGive).
- A flag cleared by `else { isOff = 0; }` in the loop is hoisted to after `mtctr` (fn_7F0472A0).
- `and r0,r0,r4` after `xor; srawi` has the greater side's register as the other operand: our `>` had to be `<` (fn_7F046C98). A few register
  words can be a wrong condition, and a `b` where ours has `blr` another jump target: read the operands before trying variants.

## Found in 7F053538-7F05881C
- Float constants loaded before a call into saved registers, with a loop of one turn around the block: `for (i = 0; i < 1; i++)` (BallFly).
- The second of two vectors has its address in a saved register: `Vec4 line[2]` (SwarmWayFree).
- `neg; add` of two calls' results: locals `before = f(a); now = -f(b);`, then `now + before`; two calls in one expression also run in an
  order that clang doesn't keep.
- `srwi rN,x,31; addi r0,rN,-1; and`: `x >= 0 ? x : 0`; `x < 0 ? 0 : x` gives `srawi; andc` (WolfShowLife).
- `lfs f1, x; ...` with ScriptArgs: the values first, then mCount and mValues (WolfCallBeaten).
- A frame 0x10 too large for two addresses passed on: one of them is a Vec4, not an s32 (WolfInitGun).
- A static's name in config/names counts for all units: a plain `kAngles1` made another file's table WRONG DATA.

## Found when 7F043B88-7F07348C was checked

- A function that is given to others as a callback has the callback's own parameters: `void* data`, copied into a typed local. With the typed
  parameter and a cast at the call the first loads came in another order (`lwz 0x94` before `lwz 0x90`: fn_7F070854, fn_7F071144).
- All saved registers rotated and a local for `&self->mBody`: write the address out in one of its uses. Try each use alone and all pairs
  (RexMissileInit: only the third call, 56 words to 0).
- A copy of a parameter in another sign (`u32 maps = map;`) can be one copy too many as well: RavenMakeTargets, 6 words to 0.
- x, y, z of two blocks far apart in the same float registers are the same variables: compare the registers before you give each block its own.
- Search by machine: the choices of all doubtful statements and the orders of the declarations together, not one after the other.

## Found when 7F0734AC-7F099068 was checked

- A parameter in r31, above every temporary, where ours has it below all locals (RoadMakeGround): one more s32 or pointer local with a short
  life in the longest loop turns it round, though the instructions stay the same (`to = self->mFloorNext;` at both uses: 70 words to 11).
  Not solved and not used: no natural source for the last 11 (the first loop's `shape` belongs above the loop's temporary).
- Score a register-only difference by the order of the registers, not by the words: a shift by one makes every word wrong (JeepRoad.c).
- Running match.unit() in threads gives wrong scores: it has one object file per process. Use processes.

## Found in 7F0CA924-7F0CC3D8

- `mr r31,r4` of a pointer that was just loaded, used once more far below: the local is set, but the field is named again in the next
  expression, `prim = self->mPrim; points = self->mPrim->mPoints[self->mPrim->mBuffer];` (ShockRingUpdate).
- A struct written to three places, one of them never read: `last = next; at = next;`. `at = last = next` drops the dead copy, and the frame is
  0x10 too small (RexRayUpdate).
- `addi 100` before the other summand is ready: `pitch = a + 100; pitch += b / 8;` in two steps (StingerSceneUpdate).
- Two zeros, one in a saved register and one on the stack stored from it: `x = 0; y = 0;`. `x = y = 0` makes a second `li` (StingerSceneReadPad).
- Only the order of a call's `mr`s and of a callback's address: here too `&self->mTarget` written out in that one call (RexRayInitTargets).

## Found in 7F0CC3E4-7F0D126C

- `fadds; stfs x; stfs y` with the sum's fields loaded before both stores: y is assigned first in the source, the scheduler lets x pass
  (LiquidHang, 42 words to 0).
- `li r0,1; li r3,25; stw r0` between the load and the `divw` of an expression that is compared afterwards: it was put in a local before the
  store (LiquidLie).
- A clamp whose value goes from r3 to r0 and is stored from there: if / else if on the local; a nested `?:` adds a `mr` (LiquidTurnToSnake).
- Two saved registers swapped, no order of declarations helps: one of the two set by `?:` in place of a value and an `if` (LiquidDodge).

## Found in 7F0D12EC-7F0D6254

- `li r6,0; li r5,0x100` for a u64 argument is `0x10000000000LL`: r5 is the upper half (LiquidStrike). The same constant in the lower half differs
  by two words only.
- A size 4 too big in many functions at once: two tests that return are `if (a) return; if (b) return;`, not `if (a || b) return;`.
- `lwz r12, field` before `cmplwi r12,0` and the call: the pointer to the function is in a local, `act = self->mAct; if (act == NULL) act = ..`.
- `lfs f0, const; fadds f1; stfs f0; stfs f1`: the sum's statement comes first, `at.y = h + 500.0f; at.x = 1575.0f;` (LiquidHang, 34 words to 0).

## Found in 7F0E1280-7F0E5ACC

- `add r29,list,i*8; lha 4(r29)` in a loop over a list's entries: `list->mItems[i].mField` written out at each use; a pointer to the entry gives
  `addi 4; add; lha 0` (WalkerWalk).
- `lwz 0x9c; clrlwi.` for a u64's lowest bit, without the usual `and; xor; or.`: `(s32)target->mHit & 1` (GuardTakeHits).
- `extsh r28,r3` in one step for a yaw used later as an s32: the function called returns s16, the variable is s32 (WalkerArrives; see "Results
  that are s16").
- `lhz; sth` of an array's element into an s16: the array is u16 (WalkerObey).
- `cmpwi r0,0; ble` where ours has `extsh.` after a chain of `==` on the same s16 field: the field was put in an s32 local for all tests (WalkerWaits).
- `mr r5,r30` or `addi r5,r30,0x30` of the owner where a local holds the same address, with the registers of all other locals off as well: one use
  written out, `&self->mBody` (RoadGuardInit: only the call to fn_7F3828F4, 51 words to 7, then the order of the declarations).
- `fmuls f0,f0,f1` with 0.5 last: `y = x / 2.0f` or `x *= 0.5f`; `y = x * 0.5f` swaps the operands (RoadGuardUpdate has both).

## Found in 7F0A82EC-7F0ACE90

- `li r3,12; cmpwi; bne; li r3,13; mr r29,r3` where ours counts with `cntlzw` or `subfe`: also for `==`, for a comparison `>` and in an argument,
  the two neighbors are constants of an `enum` (GuardLies, GuardStaggers, GuardIsDragged). An enum for the whole table of motions did six at once.
- `mr r0,r3; addi r3; rlwinm r0,r0,2,29,29` for `list[rand() & 1]` as an argument: the index is in a local (GuardFlinches).
- `li rN,0` at the top, a call and `b` to the `mr r3,rN` at the end: the early case is the `if` of an if/else with one `return isHurt;` after it.
  An early `return isHurt;` puts `li r3,0` in place (GuardTakeHits).
- `lwz r0; sth a; sth b` in one branch: `b = a = x;`, two assignments load it twice (GuardGoesBack).

## Found in 7F0ACF64-7F0B1A5C

- `bgt .+8; b end` behind an early exit's `bne end`: one condition, `if (a != 0 || b <= 0) { return; }`. Two ifs give a plain `ble` (FightRunState).
- The registers of two locals want one order and their `li` the other: declare both in the registers' order and set one with a statement of its own
  (FightFindZone: `s32 number; s32 farthest = 0; .. number = 0;`).
- `li r0,0; li r4,1; stw r0,time; stw r4,state` with only r0 and r4 swapped in ours: the state is set first in the source (FightRunState, six times).
- `lwz r3,buttons; li r0,-0x80; stw r0,x; ori r0,r3,..` against `lwz r0; li r3`: `buttons |= ..;` comes before `x = ..;` (GunThink).
- `subfic r3,r3,0; subfe r3,r3,r3; andc r3,r0,r3` with r0 = 0: `return x != 0 ? 0 : 0;` (GunNext).
- A pointer into the actor computed again for one call: `&self->mBody` written out there though a local holds it (GarageDriverInit).

## Found in 7F0A2B40-7F0A8264

- Constants kept in f30/f31 around a block that runs once: a loop of one turn, `for (i = 0; i < 1; i++)` (the flashes of Torture.c).
- r30/r31 swapped for a value that is one of two constants: `if (a) x = 32; else x = 0;`, not `x = a ? 32 : 0` (TortureActCurrent).
- `start + 136 + times[i]` and `start + times[i] + 136` differ in registers: write the constant where the game adds it (TortureActCurrent).
- The address registers of `list[rand % n]` swapped: the index is in a local of its own (TortureActDie).
- A message's words stored in another order: `message.mWords = words;` comes first and the words are set through `message.mWords[0]`
  (TorturerSend).
- `base + count - 1` and `&base[count - 1]` differ in the order of the additions (TortureReadDone).
- `b` into the body of another case: a `goto` there (TortureFrame).

## Found in 7F0B1F08-7F0B8038

- `lis; addi r5; lwz 0(r5)` for a count used once, and `clrlwi` of a name in the first free register: the name is a `u16` local declared
  first, not `x & 0xFFFF` in a u32 (RappelFindOther).
- One register steps by 500 per row and `r - 500` is made from it, where ours keeps two: a `y` set before the loop and stepped at its end;
  `y = 500;` stands before the other pointers are set (RappelInitRope).
- `srawi` of three values into free registers and other registers for all locals: `x >>= 2` was `shortX = x >> 2`, a local of its own
  (RappelNoteState).
- `li r0; mr r3,r0; b; mr r3,r4`: `if (...) { most = x > 0 ? 4 : -4; step = most; } else { step = x; }` (RappelDrawLower).
- A sum's register and a product's swapped before `srawi; addze`: `y = f() * 500; y /= 4096;` in two statements (RappelDrawLower).
- `speed = speed * 700 / 1000; swing->mTo = speed;` keeps the quotient in the local's register (RappelSwing).
- Halfwords stored back into the stack and read again before three stores: all three values are masked in locals first (RappelLookAround).
- `lwz r12` of a function pointer after the argument's load and before its `++` is stored: `act = self->mAct; act(self, self->mFrame++);`
  (RappelFrame).

## Found in 7F0B8128-7F0BB40C

- The whole start of a function scheduled otherwise, the addresses of two constants made first: a pointer parameter was `const` in ours and isn't
  in the game (fn_7F0B8128, 21 words to 0). Worth a try whenever only a start is left.
- `subf.; bge; neg; clrlwi` for a difference's size where ours has `srawi; xor; subf`: the difference is written out three times,
  `(a - b < 0 ? -(a - b) : a - b) & 0xFFF`, not put in a local first (fn_7F0B8128).
- `li r3,0` at the top and `beqlr`, `bnelr`: `s32 can = 0; if (a && b && !c) { can = 1; } return can;` (JeepSnakeCanBeHit).
- One `extsh` per value for several uses of an s16 parameter: a cast `(s16)x` at each use (GlyphVertices).
- `addi; add` with the two small terms added first: `y + a + b` without parentheses (MenuFont.c).
- An early `clrlwi` of a u8 parameter: it is put in a u32 local inside the condition (MenuFont.c).

## Found in 7F0DC64C-7F0E1210

- `extsh r29,r3` in one step for an s32 that later takes other values too: `wall = VecYaw(v);` where VecYaw returns s16 (AmbusherWalk).
- `lbz r28; extsb. r28,r28`: the field is an s8 and the local an s32. A cast of a u8 field gives `lbz r0; extsb. r28,r0`.
- `x * 3.0f / 4.0f` loads 3 and 0.25 in another order than `x * 3.0f * 0.25f` (fn_7F0DD028, 18 words to 0).
- `addi r3,r31,off` before the first test of a field that is then read through r31: the test goes through the pointer in the source,
  `acts->xf44_`. With `self->mActs.xf44_` the two are swapped (AmbusherHit1).

## Found in 7F0F1E74-7F0F76A4

- A 64-bit test of a flags word whose `and` halves are swapped against ours (`lwz r3,0; lwz r5,4; and r0,r3,r0; and r3,r5,r4` with 0x800 in r0): the
  bit is in the high word. `x & 0x80000000000LL`, not `x & 0x800`; match.py shows only seven words that look like another order (TowerGuardThinkAim).
- `cmplw` against a count but `cmpwi` against a constant for one variable: an s32 with a cast in the first, `(u32)zone >= ground->mZoneCount`
  (TowerGuardEntryAbove). A pointer local for the row, declared first, saves the second `mulli`.
- A value kept in another register after `a = f(a)`: give the result a local of its own and reuse an older local for the next one (`next = f(place);
  here = PlaceZone(next);`, TowerGuardFindWay, 51 words to 0).
- `rlwinm r4,r5,10,16,21` stored as a short: `(u16)(i * 0x400)`; without the cast the loop counts in steps of 0x400 (TowerGuardInitWaits).
- `mr r3,rN` before `lhax r4,r4,r0` in a call `f(self, table[g() & 1], n)`: g's result is in a local first (TowerGuardKicks).
- `bgt .+8; b END` can also be the second half of `if (a != 0 || b <= 0) return;` (TowerStateUpdate).
- A jump table one entry longer than ours: a last `case N: break;` (TowerStateUpdate).
- `cmpwi r26,3; ble` at a loop's end: `i <= 3` in the source, not `i < 4` (TagHolderEnd).

## Found when 7F0C0FEC-7F0E5ACC was checked

- Not solved: BlastBoxInit (7F0DC7B4) loads all four words of both `const Vec4*` parameters ahead of the stores to the struct, ours copies them in
  pairs. `__restrict` on the box or on the parameters, parameters by value, local copies, casts, and all orders of the statements don't do it.
- match.py doesn't care whether a variable is `static`: `static s32 lbl_X` next to a header's `extern s32 lbl_X` matches, though two files
  share it. Search include/ for the address before you make a variable static.

## Found when 7F099108-7F0C0F90 was checked

- Before you give up on a function, look for its near twin in another unit: AmbusherWalk solved GenomeWalks as it stood (77 words to 0).
- `mr r31,r3; mr r28,r4` in the parameters' order, where ours turns the two round: the local that walks from the first parameter is set right
  before its loop, not where it is declared (GlyphsDraw).
- Two saved registers swapped, though no order of the declarations helps: try the narrower type for the one that comes from a conversion,
  `s16 to = VecYaw(v)` in place of `s32 to = (s16)VecYaw(v)`, and then the orders again (GuardFindAim).
- Not solved: `li r31,0; ...; mr r29,r31` for locals that get equal constants in a `case` (fn_7F09FC94; chained assignments, copies, enums and
  other types don't do it); a table row's address made a second time after the test of its last field (RexFloorMove).

## Found in 7F0E5ADC-7F0E98B0

- A sum of products that keeps its order and goes on into a fresh register (`add r5,r6,r5; add r5,r5,r3`): the sum starts from 0,
  `hurt = 0; hurt += a * 3000; hurt += b; hurt += c * 2;`. One expression is regrouped, `hurt = a * 3000; hurt += b;` stays in a's register
  (fn_7F0E82D0).
- `(x & 0xF0000000) >> 28`, not `(u32)x >> 28`: the instruction is the same, but the registers of the arguments next to it change (fn_7F0E8C5C).
- `addi r3,r31,N; lha r0,N(r31); ... lha r0,N+2(r31)` and then a call with r3: only the first test goes through the pointer,
  `turn->x != 0 || acts->mAimTurn.y != 0` (GuardTurnTo).
- `rlwinm` where ours takes a color apart with `srawi` and a mask: the color is a u32 parameter (NewRayGlow).
- An absolute value without a branch is `__abs(x)`; the `?:` form spoils the registers (fn_7F0E6B1C).

## Found in 7F11B94C-7F1214D4

- A `nop` after a test, and equal ends of `if` and `else` that stay apart: the source had an empty `asm { nop }` there (CarriedGunUpdate; not
  written that way).
- `addi r0,r3,1; sth r0,N(r31); extsh r3,r0` and no second load: the new count is a local s16 that is stored and then used,
  `number = work->x2ac_ + 1; work->x2ac_ = number;`, not `++work->x2ac_` (AloneSearch in WatcherPartner.c).
- `if ((flags & 2) == 0) return 0;` keeps its place with a u64 `flags`, `if (!(flags & 2))` is turned round (PartnerPasses).
- A call's result that waits in r0 and moves to a saved register after the next load: the calls of the condition behind it are in the other
  order, `PlaceMap(a) == PlaceMap(b)` calls b first (AloneSearch).
- Two swapped registers in front of `xor; srawi 1; and; subf; srwi 31` are no matter of allocation: `x < 1500` and `x > 1500` differ in nothing
  else (PartnerPasses). check.py says WRONG.

## Found in 7F10B808-7F10F3DC

- Loops and struct copies unrolled, and two or three saved registers stored with `stw` instead of `stmw`, in every function of a file: the
  file was built with -O4,p. Give the options in `<Unit>.json`, as a list and not as one string (MovingWalls, DebugLines).
- A `void*` parameter copied into a typed local changes the saved registers: type the parameter, or cast at each use.
- `mulli; addi 0x60; add` for an element of an array in a struct: a local pointer to the element.
- A struct copy from a global that loads all its words first: the global is declared `const`, and a cast doesn't take that away. The same goes for
  `const` pointer parameters; without `const` the words are loaded and stored in pairs (Curve, WallTurn).
- Insertion at a list's head: `next = list->first; list->first = x; x->next = next;`.
- Of the steps at a loop's end the one written first comes out last; `layer--, i--` in the `for` itself is one more order to try.
- Several arrays walked together: a local pointer for each, declared in the registers' order (FaceBlend).
- `mtctr` from a register that nothing in the source seems to name: the count has no local, `i < count * (corners + 1)` stands in the
  loop's test and again in the call before it (DebugLinesInit, 15 words to 7).
- Not solved: a loop's constants (`lfs f0`, `addi r0,r31,1`) loaded before the statements that stand ahead of the loop (DebugLinesInit).

## Found in 7F117300-7F11B578

- Two parameters (self, name) in r31, r30, above all locals, and every other register moved by two: one local with a short life was missing far
  below, `special = self->mSpecial = NewX(...); ActorLink(self, special);` in place of the assignment as an argument (CorpseInit, 161 words to 0).
  Copies of both parameters come close (9 words), but leave `mr r31,r4` too late: a sign that it isn't them.
- `addi r19,r24,0x310` kept for two calls, and then the same address again as `addi r29,r28,0x10`: two locals, the first by way of self,
  declared last, the second by way of the part of it, declared early (CorpseInitTargets, 201 words to 0).
- `mfcr r0; lwz r31; rlwinm r3,r0,2,31,31` at the end, the bit taken after r31 is back: `if (a > b) { return 1; } return 0;`, not
  `return a > b;` (CorpseLooksDown).
- `return self->mAny == 0 ? all : any;` (SeenFromIsSeen): the form of a last choice between two locals counts.
- A static copy of a header's INLINE may call another copy of the function behind it: ControlLieOnSlope calls 7F12A86C, the one here 7F173A34.

## Found in 7F113430-7F117284

- Loads through `const` pointers that come after stores to the result: the result's parameter is `__restrict` (fn_7F115684, fn_7F114954). Loads and
  stores strictly in turn: the source's parameter isn't `const` (fn_7F115048, fn_7F11406C).
- The game doesn't fuse a product that is used twice, clang does, and check.py says WRONG or shows other last bits: `#pragma STDC FP_CONTRACT OFF`
  as the function's first line (fn_7F114954, fn_7F113430).
- Inline asm that CodeWarrior reorders: `asm volatile { }` (MatrixTurnX).
- `ble; li r3,1; b; li r3,0` at the end: `return a > b ? 1 : 0;` or a local; with `if (a > b) { return 1; } return 0;` it becomes `mfcr`
  (ViewInFront; the other way round in CorpseLooksDown).
- `x * 0.0f` really multiplied: the 0 came from a struct's field, `at.x = 0.0f; ... plane.x * at.x`. Written out it is dropped (ViewsAbove).
- A load that is used again later in a dot product: an assignment inside it, `from->x * (x = goal->x) + ...` (fn_7F11383C, 25 words to 0).
- An early `extsb` of a parameter: it is `s8` and is passed on to a `char` parameter (fn_7F115568).
- `x / 2.0f` and `x * 0.5f` are the same instruction with the operands swapped.
- A store that ours moves down past the load of a table's field: the table isn't `const` (`static GearKind kKinds[]`; GearSetInit, with the
  assignment inside the call of ActorLink 17 words to 0).
- Not solved: the registers of a function of 7 float locals (fn_7F113430, two searches of 400 seconds and more stayed at 12 words).

## Found in 7F127940-7F12D5BC

- `mr r0,r3; ..; mr r4,r0; mr r3,r30` where ours loads the arguments the other way round, or a parameter in too low a register: the function
  called takes a u32 map. fn_7F1025F8 does (fn_7F12D00C); so does fn_7F129784 itself.
- `mr r31,r23` of a parameter passed to two calls: `u32 at = place;` and `PlaceZone(at)`, `PlaceMapBit(at)` (fn_7F129F98).
- `mr r28,r31` of a local that ours joins with its source, a saved register and four bytes fewer: only the order of the declarations, the source
  first (fn_7F12C780: 276 words to 0). So try the orders even when the sizes differ.
- `addi r20,r31,1` kept in a low register over two loops: `count + 1` written out in each, not a local `all` (fn_7F12A1E0: 66 words to 13).
- `lwzx r11` of a sum's first term before the loop's `lis`: `back += table[a][b]` after `back = 0`, not `back = ..` (fn_7F12A1E0).
- `cmpwi; bne; b` to the same place: `if (a == 50 && b == 0 && c == 1) { s32 unused = 0; }`; only the first test stays (fn_7F12B868).
- `lbz r3; bl; ..; u8` of a volume passed on: a u8 local, an s32 gives one more `mr` (fn_7F128FBC).
- `li r28,0; li r30,0; li r27,0; li r25,0` with the counter's zero first: `for (k = 0, best = 0, widest = 0; ..)` (fn_7F12A080).
- `li r5,0; sth r5` where a pointer's NULL is also the zero stored in an s16: one chained assignment, `x = (s32)(at = NULL);` (fn_7F129314).
- `lfs` of a parameter's second field only after the first result was stored, with the float registers swapped: the parameter isn't `const`
  (fn_7F12D2EC, 9 words to 0). variants.py keeps the header's prototype, so this has to be tried by hand.

## Found in 7F0FB64C-7F101A44

- `lwz` of a limit once and used twice: `size = left > N ? N : left;` with N in a variable; as a constant it is loaded twice (StageLoad).
- The lowest saved register holds a struct's `mLast`: `while (p != self->mLast)`, no local for it (the compiler takes it out of the loop).
- `bdnz` with two pointers walking and no index: `for (i = count; i > 0; i--) *to++ = *from++;` (HeldCopy).
- In a loop `addi` of the counter before `addi` of the pointer: `for (...; i++, part++)` (MapFilePlace, CrossingsMake).
- `nor; and` where ours has `andc`: `others = ~MapBit(..); x &= others;` (MapPartCommand).
- Two `mulli` of the same product: `count * sizeof(X)` in one place, pointer arithmetic in the other (MapFilePlace).
- A matching function that fails its test runs after a made-up count: look whether the array ends at the counter itself (sFiles and sFileCount).
- `slwi; addi 2; lhzx` for an element after the one indexed: a pointer first, `at = &shorts[n]; f(at[1]);` (FootBegin). `lhax` instead of `lhz; extsh`: `*(s16*)&at[n]`.
- An allocation's sum with its sizes unmerged: `sizeof(A) + sizeof(B) * layers`, without casts; `layers * sizeof(B)` merges the terms (fn_7F10F760).
- Struct copies by two doubles in several loops, each with a stack place of its own: one local at the function's top (MotionMirror).
- Only registers differ in a long function with many loops: whether two loops share a counter or have their own decides, more than the order of declarations (fn_7F10F9E8).

## Found when 7F0E6000-7F10B808 was checked

- One `mr` too many, or all registers shifted by one, around calls: the callee's parameter has the other sign. `MapNumber(u32)` instead of
  `s32`, and one `||` of the two calls with the assignments in it, took fn_7F1025F8 from 42 words to 0.
- An argument list on the stack written as a stream: `s32* value = values; *value++ = ..;`, with the count set before the pointer (TrapRun).
- A short list with its count in front is one `s8[4]` whose values start at [1]; no struct and no macro that reads past an array (EventTrap).
- Two flags stored as words where the header has bytes: read the function that fills them before the one that reads them (Control.mWallFlags).

## Found when 7F10B808-7F133180 was checked

- A value made in r4 instead of r0 before an unrelated argument: `(x & 0xF0000000) >> 28` in place of `(u32)x >> 28` there, as the twin
  function had it (fn_7F12DF84, 6 words to 0). Compare every statement with the twin's, not only the one that differs.
- Callers settle the parameters of a function that only stores them in bytes: `s8` parameters broke three callers, s32 is right
  (MotionSetSounds).
- `static` tables of two units with one name and the address in only one names list: the other unit gets wrong words or WRONG DATA. List both
  (JailGuardActs, MerylAlly).

## Found in 7F15E3E8-7F163C2C

- `mullw r0,r0,r28` of two results where `(b % 8 + 1) * frames` gives `r0,r28,r0`: both factors are in locals, the one called first declared
  first, `frames = f(); times = g() % 8 + 1; x = times * frames;` (fn_7F162058). Both calls in one expression match as well, but clang turns them round.
- A field loaded between `li` of a flag word and the test that sets it, used only by the call below: a local declared after the flags,
  `s32 options = 0; s32 lies = acts->mLies;` (fn_7F15EF6C, 12 words to 0).

## Found in 7F1343F4-7F13994C

- Two saved registers swapped in an mObey function (acts r31, orders r30, its twins the other way round): the results of the calls in some of the
  cases go through one local, `motion = f(acts); g(acts, F, motion, acts->mOrders);` (WatcherBox.c, 26 words to 0; not the first case's).
- One `li r7,0` for a zero stored in three fields and for the `0` of a choice, where ours makes two: `x = c ? 5 : 0;`, not a local set to 0 and an
  `if` (WatcherTell.c, 32 and 46 words to 0).

## Found in 7F16716C-7F16CC1C

- `li r3,1; b; li r3,0` at the end of a switch with one case: `return 1;` in the case and `return 0;` behind the switch. A `default: return 0;`
  with `return 1;` behind it is a word longer (the mObey functions of WatcherReturn.c and WatcherSearch.c).
- Two fields that are compared, loaded in the other order (`lha r3` before `lwz r0`), and the first one used again as an index: it is in an
  s16 local, `number = work->x2ac_; if (work->x2a8_ > number)` (fn_7F16CAE0).

## Found in 7F1458D0-7F14B98C

- `lha r4; extsh. r0,r4; stw r4` where ours has `lha r0; cmpwi`: a field read into an s16 local that is tested and then stored (WindSoundUpdate).
- `li r6,0` once for two fields and a local that is changed afterwards: one chain, `work->x314_ = work->x318_ = pace = 0;` (fn_7F14AA44).
- `add r30,r0,r30; addi r30,r30,0x2f`: `volume += (s32)f() + 47;`; two statements turn the operands round (WindSoundPlay).
- `lha r4; mr r31,r3; bl` with the last result still in r3: it is the call's first argument, `f(yaw, now)`, not `f(now, yaw)` (NextSpot).

## Found in 7F13FD40-7F1457F4

- `lwz` of hi | hi and lo | lo, then `li r4,0; li r0,0x400` with r0 on the *first* word: the bit is in the high word, `& 0x40000000000LL`; written as
  `& 0x400` only 7 register words differ (SnakeThreatens in WatcherHeldUp.c). `lis r5,4` before `li r6,1` is `0x4000000000001LL`, `li r5,4` one
  digit group less.
- `or r6,r6,r3; or r7,r7,r5` in place, where one expression takes fresh registers: `kinds = a; kinds |= b;` (there too, 7 words to 0).
- `addi r0,r3,-2; clrlwi r0,r0,24; cmplwi r0,5` on an s8: `x == 2 || x == 3 || ... || x == 7`; `x >= 2 && x <= 7` stays two comparisons.
- Two cases of an mObey function swapped give the same instructions but another jump table: only the `#` at its address shows it (Obey).

## Found in 7F139A38-7F13FB78

- `li r5,0x5f; beq; li r5,0` in a call's argument, where ours has no branch: `c ? kMotionStand : kMotionRadio` with enum constants also when one
  of them is 0 and they are no neighbors; an `if` on a local moves the function's address (Obey in WatcherFight.c).
- `lwz r6,orders` again after a call that makes another argument: that call's result is in a local first, `motion = f(acts); g(acts, act,
  motion, acts->mOrders)`. Nested, the field is read before the call (Obey in WatcherFight.c).
- Not solved: `(flags & BITS) == BITS` on a u64 with two bits, `xor r3,r3,r5` where ours has `xor r3,r5,r3` (fn_7F13FB78;
  the types, the order and form of the operands, and locals for mask, flags or result, 1,265 forms, change nothing).

## Found in 7F133248-7F1342B0

- `cmplwi rN,0; addi rN,-1; addi rM,-0x10; bne` at a loop's end, entered by `b` with `slwi rM,rN,4` before it: `for (i = count; i-- != 0;)` over
  `list[i]` with a u32 i (SenseParts).
- Not solved: the address of SnakeActorPtr, taken out of a loop by the compiler, in r25 where ours has r27, 2 words (SenseParts; about 60 ways to
  write it and 1,600 orders of the declarations don't change it, nor do a
  local for the address or one variable for both loops).
- Nested loops over teams, groups and members, only registers differ: take `team`, `group` and `work` out of the blocks to the function's top;
  `work; team; group; s32 k, m, i;` matches as it is, else shuffle.py finds the order in under 60 tries (SquadForget, SquadCountWithout).
- One value in another saved register than ours, all the rest right: it shares a variable with a loop's counter further down (SquadCommandInit).
- `add r0,r0,r30` where ours has `add r0,r30,r0`, one call's result kept over another call: `second + first`, each in a local (SquadReadPlaces).
- `subf. r3; neg r0,r3; blt; mr r0,r3`: `x >= 0 ? x : -x` written out as a macro over a difference (SquadWarnSnake).

## Found in 7F16C920-7F1709B8

- `add; lwz 4(r)` where ours has `addi 4; lwzx`, in a loop over a global struct: the count is read through the local pointer, the element by the
  global's name (`i < squad->mTeamCount`, `gWatcherSquad.mTeams[i]`, fn_7F16FF38).
- `cntlzw; rlwinm. ...; beq` once, then `cmpwi 0; beq` at every choice between two tables: `s32 isFirst = !isSecond;` and `isFirst ? a : b`.
- A switch's compare tree with another pivot: a case is missing, often an empty one whose number is next to a neighbor's. Try each neighbor (fn_7F16D6DC).
- `lwz r4,X; ... li r3,1000; bne; mr r3,r4; mr r4,r3`: `length = X; if (a) { length = b ? 1000 : length; }`.
- `mr r4,rN` where one caller and the function itself disagree about s32 and u8 (`clrlwi` in one of them, whichever is tried): what the
  function hands it on to takes a u8 as well. Change all three before writing an extra local for it (fn_7F16E180, fn_800501FC's volume).
- Copying a `const Vec4*`'s vector loads and stores its words in another order than a `Vec4*`'s: the parameter has no const (fn_7F16E4C0).
- `add r5,r5,r3; lwz r3,0x28(r5)` in a chain of tables, ours all in r3: a local for each table, moved on with `+=` (fn_7F16CEF4).

## Found in 7F1588E0-7F15E1C4

- `extsh r29,r3; mr r3,r29` for a yaw that is then handed to a function with an s32 parameter, ours one `mr` and one register more: an s32
  variable, and the function it comes from returns s16 (fn_7F158A98).
- `li r3,A; ...; bgt; li r3,B; stw r3` with r3 and r4 swapped around it: `x = life <= 0 ? B : A`, not a local that is set twice, and not
  `life > 0 ? A : B` (3 words; fn_7F15A4F8).
- check.py's "ours lacks the call AbsF()" is no mistake of the source: name the file's own copy in `config/names/` (`7F158C08 AbsF`).
- `ground - height < 1000.0f` with the difference in f3 and the height in f1, ours the other way round: the difference is in a local that is
  used again for something else, `y = ground - height; if (y < 1000.0f) ...; y = 1500.0f + height; to.y = y;`. A local with one use
  changes nothing (fn_7F158E24, fn_7F0E9E38).

## Found in 7F163D8C-7F16709C

- `li r4,0; rlwinm.; beq; li r4,0xa; lwz; sth` for a flag: `n = 0; if (x & F) n = 10; p->m = n;`. `x & F ? 10 : 0` is `rlwinm; neg; and`
  (WatcherRounds, SetGait).
- `clrlwi r5,r6,0x14` between a test and its branch, ours in both arms: the masked value has a local in the block around the inner `if`.
- `add r6,r5,r0` (base first) after a call that returns the index: the index is in a local, `n = f(way); at = way->mPoints[n];` (GoToPoint).
- match.py finds a file's copy of a helper (WatcherDo) by the functions in its `config/names/` list: a list with data only makes
  matching functions fail with # and check.py say "ours lacks the call WatcherDo()". Name a function at each end of the file.

## Found in 7F185850-7F1899C8

- A flag that the game keeps on the stack while a loop's own term (`i * kDots / 4`) has the saved register, ours the other way round: the flag is
  an s32 that is set from a u8, `isRight = (u8)(Random() & 1);`. No instruction shows the cast. A `u8` flag gives the same registers but `cmplwi`
  (LongArcMakePrim, ShortArcMakePrim: 75 and 81 words to 0).
- A distance's squares, `fsubs f3; fsubs f2; fmuls f3; fmuls f2; ..`, in two kinds: `x *= x;` for each (NearestVertex), or `xx = x * x;` in a variable of
  its own when the differences are in other registers than the squares (SmokeColumnMove).

## Found in 7F189AA4-7F18CA74

- The zeros and constants of a straight block scheduled a little later than ours, though its twin with a loop matches: a loop of one turn,
  `for (i = 0; i < 1; i++)`, here too (FlickerPanelMakePlain, 6 words to 0).
- `add r3,offset,start; add r3,base,r3` for an address: `base + offset + start` on a `char*`; `base + (offset + start)` is regrouped. After a
  loop's `return` it was `&((char*)table)[found + start]` that gave `add r3,start,table; add r3,found,r3` (CodecFilesLoad, CodecFileFind).
- No `addi` for one pointer at a loop's end, a size too big by 4 or 8: the game forgets to step it. It is the game's mistake, keep it
  (FlickerPanelGlow: all corners get the first one's alpha).
- `clrlwi.` alone for a multiple of 16 of an s32: `(x & 0xF) == 0`; `x % 16 == 0` takes five instructions.
- `fcmpo` with a constant 0x80000000: `< -0.0f` is in the source (FlickerPanelWait).

## Found in 7F1A8B0C-7F1AD6F8

- The registers of a loop's pointers, when a second loop below walks the same arrays: pointers and a counter of its own for that one, all declared
  at the function's top; shuffle.py then finds the order in about 130 tries (BombGasUpdate, 71 words to 0).
- `fctiwz` temporaries on the stack that ours gives a place each: an if/else chain that sets a local, not a nested `?:` (BombGasUpdate).
- `lfs f1; fmuls f1,f1,f0` for `sinf(2 * PI * x)`: `x *= 2.0f * PI;` in a step of its own (PictureWobbleMove).
- `or r6,r8,r6; or r6,r7,r6`: `r << 11 | (b | g << 5)` (FilmGrainInit).
- `beq` over the last call of a `New..` function too: ActorSetMessage stands outside `if (self != NULL)`, a mistake of the game's (NewCameraDrops).
- `addi r4` before `addi r3` for a call with two addresses, `WallNormal(&normal, walls)`: the second one is a pointer that steps on,
  `wall = walls; WallNormal(&normal, wall++);`, though nobody uses it afterwards (ScatterUpdate, SceneGrainsUpdate).

## Found in 7F1AD894-7F1B1AE8

- `li rN,0xfff` 40 instructions before its use, the zero in a register of its own: a loop of one turn around the block that writes the vertices,
  inside the loop over the buffers (DriftPanelInit, 90 words to 0). Conversions that use the stack places of earlier ones again: the same
  after a block (DriftPanelDraw, 126 words to 0).
- `lwz 0; lwz 4; slwi 8; or; slwi 16; or; slwi 24; or`, one instruction less than ours: a color in steps, `rg = a | b << 8; rgb = rg | c << 16;
  f(.., rgb | d << 24)` (SceneEffects.c, 20 functions).
- `mr r31,r3` for a call's result that is used once, where ours goes by way of r0: the variable had another value before, `body = Find(..); body =
  Ask(body);` (fn_7F1AE9A4).
- `fsubs f3,f2,f0; fmuls f3,f3,f3; fmuls f1,f1,f3`: one step for each, `x = a / 40; x = 1 - x; x *= x; n = 128 * x;` (StreakBurstUpdate, 146 words to 0).
- `fctiwz` once before a loop and `stfd; lwz` for every use inside it: an f32 local with a constant, stored in the u16 without a cast (StreakBurstInit).
- Not solved: `li r7,0` for a last argument before all others are made (fn_7F1AE700); `mr r31,r3` as above for a variable with no other value
  (fn_7F1AF794).
- `object = actor = Find(..); object = Ask(object);` for a result that others use too, and of two packed colors the first one finished in its first
  variable, `color = a | b << 8; rgb = color | c << 16; color = rgb | d << 25;` (fn_7F1AFD24, 49 words to 0).

## Found in 7F1B1CD0-7F1B5B0C

- `slwi; slwi; slwi 0x19` before the `or`s of two packed colors: each color in steps, and the last step back in the first one's local:
  `c = r | g << 8; rgb = c | b << 16; c = rgb | a << 25;` (fn_7F1B2CC0, 22 words to 0).
- `mr r31,r3` where ours has `mr r0,r3; ..; mr r31,r0` for `Make(Get(a), Get(b))`: one local that is used twice, `body = Find(a); body = Get(body);`,
  and the second one's Find in a local too (SceneGunSlingStart).
- A part of 0 to 1 with a test of the length: `f32 part = length == 0.0f ? 0.0f : time / length;`, not an if (FadeValue in SceneBodyFade).
- `slwi rN,rN,1` in a register of its own: `to = words[1]; to *= 2;` (SceneBodyFadeMessage).
- `if (*alpha)` of a float is another order of the words than `if (*alpha != 0.0f)` (LineBurst).
- brief.py can name a wrong number after a tree of branches: the `lis` that it joins with an `addi` came from another path (IsLeftOut). Compare with --diff.

## Found in 7F1A03F4-7F1A46E8

- One conversion slot (8 bytes of frame) too many: temporaries share a slot only across basic blocks, so a block ends somewhere else. Look at the
  targets of the branches first: the statements after the `if` were inside ours (SceneCameraLook).
- Two saved registers swapped: `gState->mWeapon` written out at every use, no local for it (WeaponCheck, ItemCheck).
- One `li r4,0` stored to a pointer global, to an s32 field and kept as a NULL local: `x = (s32)(gPtr = next = NULL);` (LipSyncUpdate).
- `lis; or.; stw r3`: `if ((self = sGlobal = ActorNew(..)) != NULL)`, the global set inside the `if` (NewBackLight).
- `rlwinm b; rlwimi a; rlwimi g; rlwimi r`: the color is packed from the highest byte down, `a << 24 | b << 16 | g << 8 | r`, in a local before the
  call (BackLightMessage).
- `mr r0,r3; mr r3,rN; stw r0; mr r4,r0`: `texture = self->mTexture = TextureFind(..);` (SceneLaserInit).
- Swapped operands of `fmuls` after a call: `zoom = f(); field *= 1.0f + zoom;` (SceneCameraUpdate).

## Found in 7F1A47E0-7F1A8A5C

- `li r5,0` before the `lis` of ActorDefaultMessage in a New function, all else right: parameters stored with `sth` are `s16`, not `s32`
  (NewDemoFigureGlow).
- `lwz p; slwi; add; addi 31; rlwinm`, where ours adds 31 to the index first: `p = base; p += first;`, then the rounding up (DemoSightNumbers).
- A Vec4 template copied to a low stack place, fields stored there, then copied to the variable: `v = (Vec4){a, b, 1.0f, 0.0f};` (DropPlace).
- `srwi r0; mr rN,r0` and `addic; subfe r0; mr`: `x = a || b ? 1 : 0;` (WaterDropsUpdate).
- Two fields that change places: the second one goes into the local, `y = b; b = a; a = y;` (DropInit).
- `lha a; lha b` of two angles before either is scaled: both differences first, then both `*=` (DemoSightMoveCross).

## Found in 7F1B5C20-7F1BAC10

- A color of four numbers, `or r0; or r0; or r0` in the order of the numbers: `rg = a | b << 8; rgb = rg | c << 16; f(rgb | d << 24)`; one expression is
  regrouped. With two colors in one call, the first may be finished in its first variable: `color = a | b << 8; rgb = color | c << 16;
  color = rgb | d << 25;` (fn_7F1B99F4, 16 words to 0).
- `x - 496 + 256 - 240` where 256 is loaded before 496, and the other operand order in `fadds`: 256 is in a local, `f32 middle = 256.0f;
  x = x - 496.0f + middle - 240.0f;` (ScopeDrawScale, 12 words to 0).
- Conversions of two fields interleaved: both differences first, then both multiplications, `t.x = ..; t.y = ..; t.x *= D; t.y *= D;` (ScopeMoveCross).
- A GXColor with one changed field, its copy higher on the stack than the first: `f((GXColor){0, 0, 0, alpha})`, not a local (MonitorLinesDraw, GrayBarsDraw).
- `mr r30,r5` too early in a message function: the first parameter has the actor's type, in place of `void*` and a local (SceneViewMessage).

## Found in 7F1C1228-7F1C6658

- `mr r31,r3` right after a call and before the next call's own arguments, where ours goes by way of r0: one variable is set twice,
  `body = figure = f(..); body = g(body);` (SceneHeadMarkStart).
- `mr r0,r3; mr r3,rN; mr r4,r0` before a call: the inner call's result was put in a local first, `glint = NewGlint(..); ActorLink(self, glint);`.
- `fmuls; fadds` where ours has `fmadds`: the product stood in a statement of its own, or it is a macro's argument used twice (MeshStainAdd).
- Two halves worked out in parallel (both `lfs` early, both `fdivs`, then the sums): `dx = ..; dy = ..; x = 256.0f + point->x + dx; y = ..` (RippleMove).
- `a *= a;` as a statement and `3.0f * (128.0f * a) + 128.0f * b` in the last one: the squares stand first, the rest folds nowhere (RippleInitPoints).
- `x * 0.5f` with the operands the other way round: the source says `/ 2.0f` (PickupTextDraw).
- `fctiwz` of a constant 0: `f32 none = 0.0f; ... (s32)none`; the literal is folded (PickupSparkle).
- `2.0f - scale` with the registers of the two exchanged: `place.x = place.z = 2.0f - scale` stands before `place.y = scale` (PickupPlaceObjects).
- A switch on 1 and 2 with a default that tests 1 and then 3: there is a `case 0:` at the default (PickupReadOptions).
- `lfs f1` before `lwz r5` for a call: the float comes before the integer in the callee's parameters (PickupFall).
- Two uses in one saved register although their values have nothing to do with each other: one variable, used again (PickupSparkle's distance).
- `if (a || b) return;` over a long function gives `beq; b`; two ifs with a return each give one `bne`.

## Found in 7F1935A0-7F197518

- `fctiwz` of a constant that ours folds: the constant is in an f32 local, `f32 red = 25.5f; c.r -= (s32)red;` (ZoomUpdate).
- `lfs f1,field; lfs f0,=0.5; fmuls f1,f1,f0`: the source says `/ 2.0f`; `0.5f * x` and `x * 0.5f` both give the other order (SwayUpdate).
- `addic r3,r3,-1; subfe r3,r0,r0` with a stored pointer: `if ((p = Alloc()) == NULL) return -1; return 0;`.
- `subf r3; stw r3` where ours uses r0: the function returns what it stores, `return sDigits = x % 1000;` (CodecScreenSetFrequency).
- `li r0,0; ..; li r0,1; cntlzw`: `return (a || b) ? 0 : 1;` (fn_7F194C68).
- `addi r3,r3,5; stw r3; cmpw r3`, no second load: `if ((self->mTime += 5) < self->mWait)`; as two statements it is loaded again (StaticUpdate).
- Two of a call's float arguments worked out before the others, their constants first in .rodata: the integers go into f32 locals, and each is
  scaled in a step of its own, `f32 a = t[2]; a = ANGLE(a);`. With `f32 a = ANGLE(t[2]);` the local is folded back (ChangePlaceFace, 68 words to 0).
- `cmpwi 7; ble` for a bound of 8: `if (i < 0 || i > kCount - 1)` (CodecMemoryText).
- `li` of r3 before that of r4 and r5, far from the call: look at the numbers again, 0 and 4 were swapped (MemoryInit).
- Float locals get f1, f2, .. in the order of their declarations, but a field that the compiler keeps in a register by itself comes before all of
  them. If the game has such a value in a later register, it is a local of the source: `headY = headAt.y;` (ZoomFindGoal: 35 words to 4, then
  the statements in the same order in each branch). Before that a thousand orders of the declarations had changed nothing.
- `add r3,rand,length; add r3,wait,r3`: `wait + f() % 100 + length` without parentheses; the compiler groups it by itself (StaticChoose).

## Found in 7F19C688-7F1A02F4

- A counter one register off in a loop far below: one local too many above it. `self->mFrameSet` written out twice in place of `set` (CodecFaceInit,
  9 words to 0, though the loop with `set` looked the same).
- `mr r5,r26` for a color where another one gets `clrlwi`: the callee takes an s32, though it only stores a byte (fn_7F2E1B58), and the local is an
  s32 at the function's top. With `u8` for both the call looks right, but a later local takes another register (CodecFacePlace).
- `(u32)x` at two uses of one parameter means that the field and the callee's parameter are u32: correct those (CodecFaceShow).
- Many versions of one function under different names in one file: 200 a second instead of 4. Compare each with match.differs().
- `fmadds f0,x,K,y` with the value loaded before the constant, where `K * x` and `x * K` both load the constant first: K was a local,
  `f32 scaleX = 80.0f / 104.0f;`, though the constant is loaded anew at every use (CodecFaceShow).
- Parameters in the highest saved registers (r31, r30, r29), above all locals: they are passed on to functions, or stored in fields, whose type
  is the other one (`u32` where the parameter is `s32`). Every such use must have the right type before the registers fall into place; one
  alone changes little (CodecFaceShow: 105, 100, 20 words, then none).
- A nested loop whose counters start with `li` of their own, after a store of 0 that ours shares with them: the outer counter is another
  variable than the one of the loop before (CodecFaceInit: 783 words to 9).
- `addi rX,y,4; addi rZ,h,-8; add`: `y + 4 + (h - 8)`, not folded to `y + h - 4` (CodecFacePlaceFrame).
- Several quotients as float arguments that sit in saved registers: each in an `f32` local first (fn_7F19C850).
- A stand-alone `x / 1.3f` stays a division; only divisors that are powers of two become multiplications.

## Found in 7F1BACC0-7F1C10A8

- `moved = self->x; self->x++;`, not `moved = self->x++`: the registers change (ItemWindowMoveGroups, ItemWindowMoveRow).
- A value from one of two tables: an assignment in each arm of an if/else, not `?:` (ItemWindow.c, GET_GROUP_ITEM).
- All locals at the function's top and one variable used again for several things: ItemWindowDrawGroup from 141 words to 0.
- `groups[at]` written out in the comparisons, `group = groups[at]` only after them (ItemWindowDrawGroups).
- A sum rounded up: the sum in a step of its own, then `x = ROUND_UP(x)` (ScreenPanelUpdate).
- The order of a call's float and integer parameters shows in the order their loads come (fn_7F1BE860).
- Not solved: `li r31,0; mr r30,r31; mr r29,r31` for three s16 set to 0 (BubblesUpdate), as in fn_7F09FC94. A loop of one turn around the first
  of them leaves only the two `mr`, for which ours has `li` (2 words; not used).

## Found when 7F1A03F4-7F1C6658 was checked

- Two saved registers swapped that no order of the declarations puts right: a product and its division in two steps, `x = size * part; x /= 128;`, for
  each of the values in a row, not only for the two in question (ItemWindowDrawRow, 7 words to 0).
- `lwz r6; ..; addi r6,r6,N` for a pointer into an object and `li` of the counter before it: the loop counts down, `for (i = object->mCount; i > 0;
  i--)`, without a local for the count (MeshStainSetObject).
- A packed color's loads and shifts in another order than ours, the float among them: the float stands before the integers in the callee's parameters
  (fn_7F1C1228, 13 words to 0). Check this first when a call's words are only shuffled.
- One variable read by two files as `s8` and `u8`: the reader decides (`extsb.`), the writer of 0 and 1 matches with both (gMonitorIsRunning).

## Found in 7F204788-7F208AA0

- `lis r5; addi; lfs` of a constant scheduled too early around `0.5f + 2048.0f * Atan2F(..) / PI`: the angle is in a local first, `yaw = Atan2F(..);`
  (ExplosionInit; with `u32 grounds` 150 words to 0).
- `clrlwi; addi 0xf0` and no `xoris` before 0x4330: the sum is a u32 local, `u32 strength = (Random() & 0xF) + 0xF0;` (ExplosionUpdate).
- Constants loaded straight into f1 at the end of a chain of ifs, where ours uses f0: `part *= strength; return part;`, and `part` holds the length
  before (fn_7F2050F8).
- Two `b` to the same place, the second one never reached, in front of a switch's first body: an empty `case 1: break;` stands first
  (RainSprayUpdate, 248 words to 84). The rest was all inner locals at the function's top, those of the inner loop first.
- A pointer that is loaded in a loop sits in the register of a pointer used after the loop: it is that variable (BeamShadowPlace, 6 words to 0).
- `addi rA,table; addi rB,table,4` and both step by 8: two pointers into a table of pairs (BeamShadowPlace, 71 words to 6).
- `subfic r0,n,24; mtctr; cmpwi n,24; bge`: `for (i = n; i < 24; i++)` (GunLampUpdate).
- `fmuls f0,f0,f1` twice with 0.015625: `/ 64.0f / 64.0f`.
- Float registers of two values swapped, one of them 0 or a product: `x = a > 0.0f ? a * b : 0.0f;` in place of a value and an `if`
  (GunLampUpdate, 12 words to 4).

## Found in 7F1DFC90-7F1E44B4

- Registers of a loop swapped, or `mr r4,r5; addi r5,16; stfs 8(r4)` for `place++->z = 0.0f`: that loop has its own counter, `n` in place of the `k`
  of the loops below (BloodScreenUpdate; BloodJetUpdate too).
- `clrlwi; add; addi -0x20` with the field added first: `x += (Random() & 0x3F) - 0x20;`. `x = (Random() & 0x3F) + x - 0x20` adds the -0x20 first.
- The pointers' `++` at a loop's end come out in another order than they are written, the first two last: all orders tried by a script
  took BloodJetUpdate from 15 words to 9.
- `kind = n % 5;` before `drop = n / 5;` decides registers though the instructions are the same (fn_7F1E2AD8, 23 words to 0).

## Found in 7F1DB934-7F1DFBB8

- One value into two buffers, stores in turn: `vertices2[n].u = vertices[n].u = value` (SplashDropsMakePrim); the one stored first stands last.
- A global pointer in its last register from its load on: `if (sTint == NULL) { self = sTint = ActorNew(..); .. return self; } self = sTint;`, not
  `self = sTint; if (self == NULL)` (NewScreenTint, 148 words to 0).
- `li r31,4` between `cmpwi` and `beq`: `count = f() ? 8 : 4` (NewSprayGusts). `count = 4; if (f())` sets it before the call.
- `mulli rA,i,20` and then `slwi rA,4` / `mulli rA,12`: `first = i * 20;` and `points += first`, not `points += i * 20` (GustMove).
- A `lwz` from the stack inside a loop, where ours stands before it: the loop writes that field of the struct (GustStart; what the source did isn't known).

## Found in 7F1D7004-7F1DB83C

- A struct copied from a parameter, scheduled differently from another copy beside it (`lwz; lwz; stw` before the next loads): the parameter is
  `Vec4*`, not `const Vec4*`. `const` changes what the scheduler thinks can overlap (WakeAdd, 15 words to 0).
- `add rN,prim,buffer*4` kept over a long loop for one load after it, where ours keeps `buffer*4` and adds again: a second pointer is read from the
  same prim before the loop and moved along in it, though nobody uses it (WakeUpdate 334 words to 70, RipplesUpdate 200 to 59). Without the moving
  in the loop it is dropped too early and changes nothing.
- One word in the wrong place among `li r0`s and stores to two vertex buffers: `vertices1[n].x = vertices0[n].x = value;` (RipplesMakePrim).
- An address written out twice instead of a local for it, or the reverse (RisingBubblesUpdate, 3 words).
- `mr r3; mr r4; li r5,0` with these three registers rotated: the counter is the innermost block's last local (WakeMakePrim, 56 words to 0).
- 0x40C90FDF is `2.0f * 3.1415937f`; 6.283187f gives ..DE (WakeUpdate).

## Found in 7F1CEB10-7F1D2D04

- An outer loop of one turn leaves its trace: `li i,0` after the constants of the loop (0x4330), or constants loaded before a block that runs
  once. Look at what the prim is made with: one strip is `for (strip = 0; strip < 1; strip++)` (WaterRingFill, WaterColumnHit).
- All registers above r25 rotated: which pointers and counters are ONE variable in several loops matters more than their order. A search over
  the merges of variables whose lives don't overlap took LampTrailMove from 55 words to 4 in a minute, where orders alone found nothing;
  `point` and `speed` declared for the whole function, not in each block: WadingSplashUpdate 28 to 2.
- A counter used in two loops, given a second name for the second one: WaterColumnFill 32 words to 10.
- Colour bytes `rlwinm rN,rM,16,24,31` kept over a loop: `s32 g = color >> 16 & 0xFF;`; `u8 g = color >> 16;` gives the same code with other registers.
- `u = 4096.0f * x` before the loop and `4096.0f * u` in it give the same code: the constant is moved out (WaterColumnFill, 10 words to 2).
  `= (s32)(4096.0f * ..)` before the store into a u16 moves a `li` by two places (2 to 0).
- `f31 = 1.5; f31 += Random01()`: `x * (1.5f + Random01())` inside an argument, not a local for it (WaterColumnHit).
- An address from `lis; addi` straight in its last register, where ours has an `mr` more: write the cast array in the loop instead of a pointer to it
  before the loop (WaterColumnShape, gScratchpad).
- `buffer = prim->mBuffer;` stands before `prim->mHidden &= ..` when its `lwz` does (WadingSplashUpdate, 45 to 28).

## Found when 7F1E8EF4-7F20D7F0 was checked

- A second loop that starts with the pointer the first one moved: no second local for it, the same one is used on (LensSnowUpdate). That is another
  behavior, not only another register: the next texture's flakes read other times. check.py said "partial", not WRONG; look at such grades by hand.
- `buffer = 1 - buffer;` just before the last load that needs it, instead of `1 - buffer` as the index (GroundPrintsFade).
- `self->mSize = way.y = 150.0f * Random01() + 50.0f; self->mSize *= size;`, with `way.x = 0; way.z = 0;` in the one-turn loop (ThrownSmokeInit).
- A turn matrix written out: products `xy = x * y` first, `rest * xy` in the elements (SnowStormUpdate). Each half has a counter of its own there.
- A float that is `n - 1` first and the sum after: `share = n - 1; share = 0.01f + share * gust;` keeps it in one register (SnowStormUpdate).
- Many copies of a small function with other orders in ONE file compile 100 to 250 a second, against a few a second one by one. Float and integer
  registers are given out apart, so their orders can be searched apart.

## Found when 7F1C6658-7F1E45D8 was checked

- Two loops one after the other, all registers rotated: the second one has its own counter, and the locals of an `if` block inside it are
  declared in that block (WakeUpdate, 70 words to 0; RipplesUpdate, 59 to 0, with all loop variables declared at the top of the else branch).
- A pointer that is set and never read (`darkerVertices`) can be needed: without it 322 words of WakeUpdate and 198 of RipplesUpdate differ.
- The order of the statements that set the pointers before a loop: `last`, `vertices`, `points`, after the other locals (GustMove).
- A copy of a small function right before its first caller is a static function of that file; right after it, an INLINE from a header.
  FloorAngles stands before it in four files, so it stays static in each: moved to a header, BloodFallInit and BloodJetUpdate lost their match.
- Not solved: a constructor that reads its color argument before it stores to the actor (NewFloatingText, NewSpinTrail, 20 and 19 words).
  For NewSpinTrail const, a pointer, `__restrict` and other struct types changed nothing.

## Found in 7F225038-7F228CE4

- `a * s + b * s` with the wrong product fused into `fmadds`, and `a * s` computed once where the game does it anew for each vector: the vector
  is written whole, `edges[0] = (Vec4){0.0f, a * s + b * s, c * s, 1.0f};` (LightRingNew: 362 words to 0). Field by field the products are shared.
- `li 2; addi r0,k,-2; xoris; addc; subfe; and`: `k >= 2 ? 0x80 : 0`. `k < 2 ? 0 : 0x80` and `k > 1 ? 0x80 : 0` each give something else, and
  `k < 2 ? A : B` with a branch in the same loop must stay as it is: change one condition at a time (LightRingsMakeGlow).
- `lwzx r3; addi r0,r3,1; stwx r0; stwx r3`: `x = x++;`, the game's own mistake: x stays as it was (StunMarksUpdate).
- `cmpwi 4; bne end; cmpwi 5; bne end` on one value: `x == 4 && x == 5`, never true; keep it (HeadFlashUpdate).
- The steps at a loop's end: the statement written first comes out last, the others keep their order (SparkPopUpdate).

## Found in 7F212C80-7F217D04

- `beq .+8; b` right after a call's `cmpwi r3,0`, though the body for 0 comes first: a `switch` on the result with `case 0:` alone (RadarSpotUpdate).
- `divw; slwi 30; srwi 31; subf; rotlwi 2; add.` is `x / 100 % 4 == 0`, not `x % 100 == 0`: read the sum's constant and the mask (CameraShoots).
- `li r24,0` only behind the test, and `extsh r24` before it: `name = x; if (!isFound) { name = 0; }`; `?:` skips the load (SightFindGuard).
- `self->mWait = self->mWait - n;` in place of `-=` swapped the registers of a u16 and an s32 far around it (CameraDisturbed, 12 words to 0).
- `subf r3; clrlwi r3; cmpwi; bltlr; subfic r0; neg r3,r0`: a step for each, `way = b - a; way &= M; if (way >= H) { way = N - way; way = -way; }`.
- `lha r0; rlwinm r0,r0,1,16,30` for `s * 2` stored with `sth`: `(u16)(s * 2)`; without the cast `slwi`, and the schedule differs (CameraInitRadar).
- Two copies of one static function with one name (SightHolds) and a 0.0f stored twice next to each other in .rodata mean two source files.
- Not solved: the loop counter and the offset the compiler makes for `order[i]` in each other's registers (ShuffledPlacesInit; 1,500 orders and
  30 forms of the loops).

## Found in 7F217DB8-7F21BBD8

- `fctiwz` stack slots out of the written order: all four u, v in f32 locals first, then the four stores (HeadSignUpdate, 215 words to 0).
- All four bytes of a color stay in registers, the first one too: `s8 color[4]`; with u8 or GXColor the first is loaded again (LetterBoxMake).
- Two f32s in each other's registers whatever the order of declarations: an `f32 at[2]` in place of `atX, atY` (LensFlareUpdate, 11 words to 0).
- A loop counter in the highest register behind the pointers the loop moves: declare it in the inner block after them (LensFlareMake, 19 words
  to 0; first the pointers' order was found, then the counter's place).
- `count = *run->mAt << 8; run->mAt++;` and `*run->mAt++` differ in when the pointer is stored (SignLoop, 14 words to 0).
- `addi r5` directly in the second of two if-chains but `addi r0; mr r5` in the first: one variable for both, declared at the top (fn_7F219808).
- `mr r0,r3; ..; mr r5,r0`: the call's result is kept in a local first.
- `stfs` order of `a = b = 0.0f` is right to left: swap them when only two stores differ (TimedPictureInit).
- A call to the right helper marked with `#` is another copy of the same code: name the file's own copies in its names list (LetterBoxMake).
- Not solved: `(hi << 8) + start`, then `+ lo`: the compiler regroups the sum (HeadSignSetProgram, 7 words, 400 forms).

## Found in 7F230E64-7F235D54

- Arrays of one big struct, each index computed by `addis`/`addi` anew where the game holds five bases in registers: a local pointer to every
  array at the function's top (DotsMove, 328 words to 28). The bases' registers go down in the order these pointers are declared.
- `x * 0.0625f` in the source gives `fmuls c,x`; the game's `fmuls x,c` was `x / 16.0f` (and `/ 2.0f`): the constant comes second (DotsMove).
- `at -= n;` on the same f32, not a new `part = at - n`, keeps the value in one register; it stands before the index is clamped (DotsMove).
- A local needed in one block, `mask`, and one of a later loop, `count`: declared at the top one after the other, they get the same register
  (DotsMove, the last 5 words).
- `lis; lis; lwz flag; addi A; lwz pressed; cmpwi; bne; load B`: `buttons = flag == 0 ? B : A`, not an `if` that changes it (QuestionUpdate).
- A constant one bit beside every decimal one: a difference of two constants over a third, `(0.18f - 0.06f) / 192.0f` = 3A23D70B, where
  0.000625f is 3A23D70A. The neighbors `(320 - 80) / 192` and `(2 - 0.3) / 192` showed it (QuestionUpdate).
- `fmuls; fadds` where ours is one `fmadds`: the product is a local of its own, `step = a * b; x += step;` (QuestionDraw, DotsMove).
- A loop that counts from -50 to 0 while the array's offset starts at 0: a second counter, `i++, n++`; `[i + 50]` starts the offset at -600 (LineMake).
- A copy of a struct that is passed on only later: the first call gets the original pointer, though both hold the same (RadioBurstUpdate).

## Found in 7F22CCD0-7F230C88

- The first parameter in r31, above the other saved ones, which stay in their order below it: it is copied through another type, `x = (Vec4*)to;` for a
  `Matrix* to`. `&to->mRow[0]` is folded back. Where the copy is made shows in the place of the `mr` (fn_7F22F204: set right before its first use, 50 words to 0).
- `lfs` of a constant ahead of the test that makes the other side positive: `0.999999f < ABS(x)` with a macro; an `if` on x first loads it late (there too).
- A block of 0x10 bytes on the stack that nothing touches, next to three vectors: they are the rows of a local `Matrix` (fn_7F22F408).
- `fmuls diff, part` with `part` made before all else: `diff * (time / length)` written out in each line; a local `part` turns the operands round
  (ColorMix in ScreenGlow.c, 3 words to 0).
- A zero color loaded from .rodata, then `stb` of one value four times: `f((GXColor){x, x, x, x})` (ScreenGlowDraw).
- `at = 0x1000 - at; .. table[at]` in each arm keeps one conversion slot and `lhzx`; the sum inside the brackets is folded into the load's offset
  (fn_7F22F6C4).
- `clrlwi r3,r3,30` in place, then the `!= 0` of it: the call's result is in a local without the mask, `hit = f(); x = x << 1 | ((hit & 3) != 0)`
  (SightWatchUpdate).
- Loads through a parameter that wait for stores to the stack: it isn't `const`, and no cast in the function makes up for it (fn_7F22F07C).

## Found in 7F24C00C-7F250E10

- `fmuls f,x,c` with the constant second: a local and `y *= c`; `x * c` in one expression puts the constant first (SightPlaceFrame, SightMoveScales).
- An invariant quotient (`fdivs` in front of a loop, its divisor in a high register that the loop uses too) is written inside the loop:
  `goal += step / SCALE` (SightMoveScales, 11 words to 1).
- `lis r3; lis r5; addi r4,r3` for the constants of `6 - distance / 2000`: `size = VecDistance(..); size = 6.0f - size / 2000.0f;`, two statements.
- `fneg` of a loaded constant beside the constant itself: a local, `limit = 100.0f; if (x < -limit || x > limit)` (SightDistance).
- A name counted beside the index: `name++` as the body's last statement, `for (..; name++, i++)` and `for (..; i++, name++)` are three different orders.
- `lbz; cmpwi` without `extsb` on a signed byte: `(self->mState & 0xFF) == n` (Stinger, StingerSight).
- A `#` at a plain `lfs` is a wrong number, even if every register fits: 4.0f for 6.0f (SightMoveScales).
- Not solved: `fcmpu f0(zero),f1` after `if (v.w != 0.0f)` on a Vec4 on the stack; `!= 0.0f` swaps the registers, `if (v.w)` only the operands
  (ThermalMoveArrow, ThermalMoveCross, about 140 forms; NightVision has the same two).

## Found in 7F220134-7F224F98

- All values into locals first, then all stores (`sx`, `sy`, `u`, `v`, and `cr = (cr - 0x80) * 2 + 0x80`), and r, g, b set after GXBegin
  (ShardsMakeEdges, 363 words to 0). There `if (a)` on a float is not the same as `a != 0.0f`.
- `addi; lfs 0(r)` for a constant: two variables (`left`, `top`) that hold the same constant.
- A quotient the game computes before a loop can still be written inside it, `width / 512.0f`: the compiler takes it out by itself.
- A sum written out in both products instead of kept in a local, and `self->mTime++` after the locals (ViewPass, 84 words to 0).
- `(s8)(s32)f` matches as `(s8)f` does, and clang then agrees with the game out of range too.
- `s32 size; size = side * 2;` as a local of its own, set after other statements, for two allocations (LensWaterInit).
- `bend.x = way = way / K * part;`: the game overwrites the value it goes on with. Found by check.py, not by the instructions' look.
- Not solved: r3 and r4 swapped for two converted floats before `sth` (ShardsMakeLeave, ShardsMakeAppear, 4 words each); `(i * 2 + isOdd) +
  row * 23` next to `isOdd + (i * 2 + row * 23)` in one loop (ShardsInit); WaterMove and WaterMakeList, registers only (hundreds of orders each).

## Found in 7F246D54-7F24BF70

- Constants loaded after `mtctr`, one register fewer: sprites of one point each, `for (k = 0; k < kDotPoints; k++)` inside the loop over pieces
  (LaserMakeDots). The same loop of one turn makes conversions share their stack slots (GlowInit).
- `lwz r4,obj; lwz r3,flags; andc` on an s32 field: `flags = (u32)flags & ~(bit << view)`; `&=` gives r3 and r0 (HeldGunUpdate, 13 words to 0).
- Two `stfd` of one `fctiwz`: `v = 4096.0f * x; a = v; b = v;` with v an f32 (LaserSetColors).
- A Vec4 copied into a stack slot that nobody names: plain copies (`far = muzzle` after another copy of muzzle was changed) make it by
  themselves; a local for it gives two (HeldGunUpdate).
- `n - K` used twice in float products, its register and the constant's `lis` swapped: a u32 local in the block (HeldGrenadeUpdate, 13 words to 3).
- `cmpwi r3; li; beq; b` for one special case: a `switch` with a single `case`, not an `if` (HeldGunUpdate).
- Not solved: `kind * 8`, shared by two tables at the end of HeldGrenadeUpdate, in r24 where ours takes r25 (3 words, about 700 forms).

## Found in 7F235E20-7F239FD8

- Every saved register in another order, the parameters above all locals, and a `mr r0,r3` too much after the 64-bit shift: `s64 kinds = 1LL << kind`,
  not u64, though TargetSetKind takes a u64 (BlastAttackMakeTargets, 113 words to 38). A parameter changed under a condition lives in a
  local, `strength = force; .. strength /= 2;` (38 to 16); a flag test written out twice instead of a local (16 to 7).
- `fmuls f1,f2,f1` where `x * 0.5f` and `0.5f * x` both give `f1,f1,f2`: `x / 2.0f` (C4InitTarget, BlastAttackMakeTargets).
- A local Vec4's fields loaded anew in a loop where ours keeps them in f27..f31: it is read through a pointer, `Vec4* box = &size;` (BlastAttackHit,
  149 words to 0).
- `mr r0,r3; lwz r3,obj; mr r4,r0` before a call: the result and the object both go through locals, in this order (C4Init).
- `add r7,r7,r5` for `x + (x + 240)`, one operand order off in every other form: a local for x, then `top = x + 240`, `x + top` (DiskChangeUpdate).

## Found in 7F242B98-7F246CA4
- Registers off all over a long function whose size is right: every local at the function's top, those with a value (`f32 x1 = ..`) too, then
  shuffle.py; it doesn't move several set in one line, so give each its own declaration first (PhotoCheck: 85 words to 23).
- A pointer into the element and the counter swapped: the pointer is declared at the top, between the walking pointer and the counter
  (PhotoSquaresPrepare).
- `addi name; addi i; rlwinm; addi offset` at a loop's end: `name++, i++`, not `i++, name++` (MapGraphFindBars).
- A `switch` whose first comparison is with too low a number: a `case` with nothing in it but `break;` stands at its top (PauseScreenUpdate).
- `li r3` or `lis r3` of a name made after the floats of a call: the callee has the s32 parameter behind its f32 ones (fn_7F27FF9C).
- Not solved: `li r29,0; ..; mr r28,r29` once more, a flag and a counter before a loop (PhotoCheck).

## Found in 7F228D8C-7F22CC28

- Temporaries in r31/r30 above the locals where a scratchpad work area is used: a macro with the cast at every use
  (`#define kWork ((BurstWork*)&gScratchpad[0x840])`), not a local pointer (LeakBurstMake, 50 words to 0 with shuffle.py).
- `slwi; addi 0x5c; stfsx` for a member array in a loop where ours steps an offset: a loop of one turn around it, index `n * kPuffs + i` (LeakCloudMake).
- `slwi rN,buffer,2` made early and kept over a long loop: pointers from `mPoints[buffer]` and `mVertices[buffer]`, set before that loop and
  stepped in it though nobody reads them there; the second loop uses the same variables (LeakCloudUpdate, 158 words to 4).
- A pointer not loaded again for a second store: a chain, `push = a->mDamage->x00_ = b->mDamage->x00_;` (LeakyThingHit).
- `fneg; fadds` for PI / 2 - atan: two statements, `angle = -atanf(..); angle = PI / 2.0f + angle;` (LeakStream.c).
- Not solved: `li r30,0` before `addi r26,r26,0x5c` at the second loop of LeakCloudUpdate, ours in the other order with r29 (4 words, over 3000 forms).

## Found in 7F23A070-7F23E814

- `srwi r0,r0,5; mr r10,r0` for a flag from a comparison: `isQuiet = 0; isQuiet |= side == 1;` (GrenadeUpdate).
- `s16 += 4096.0f * VecLength(..) / 240.0f` with other registers: the length goes through a local first (GrenadeUpdate).
- Two constants loaded before the first of three divisions of a vector: the statement for y stands before x and z, `way.y *= 0.5f;` (GrenadeUpdate).
- `mr r0,r3; mr r4,r0` between two calls: the result goes into a u32 local though the function returns s32 (GrenadeUpdate); a `mr` too much
  at a call's argument can be the same thing the other way round (BlastDamageHit).
- A Vec4's floats kept in registers over a loop where the game loads them each time: `f32 size[4]; *(Vec4*)size = target->mSize;` (BlastDamageMakeTargets).
- Not solved: `mr r23,r3` before the argument registers after `1LL << weapon`, ours after them (BlastDamageMakeTargets, 2 words).

## Found when 7F230E64-7F2558B0 was checked

- A local and the address of an array's element in each other's saved registers, no order of declarations helps: the local isn't there. Its value,
  `(s32)y % 128`, is written inside the loop's switch, and the compiler takes it out of the loop (MapGraphBars, 13 words to 0; both values at once,
  with only one of them written there it gets worse).
- An actor that only one file seems to know: compare its size with the structs of its neighbors, C4Detonator was C4.c's list (0x30 + sizeof(C4)).

## Found in 7F283C20-7F285634

- `frsp f2,f1; stfs f1; lfs f0,y; fsubs f1,f31,f2; fadds f0,f0,f1` after EaseF: `step = lag; lag = EaseFBy4(lag, 0.0f); step -= lag; y += step;`.
  `y += before - lag` has other registers (LadderEaseHeight).
- `lis; addi r31` for a static struct after the first calls, right behind `cmpwi time,0`: a local pointer that is set there,
  `ladder = &sLadder; if (time == 0)`. Without it the address is made again at each use (LadderHold).
- A field loaded again as a second argument for a function that doesn't use it: the function has that parameter (LadderKeepPlace).
- `lis; addi 0x5db0; lwz 0(r4)` next to `0x5d9c`: a variable of its own. An element of an array has its offset in the `lwz` (LadderFall).

## Found in 7F260174-7F2666C8

- `lis r4; addi r5,r4; ..; lis r4; lfs f1,0(r5); addi r8,r4` for a float and an address among a call's arguments: a float stands before that pointer
  in the callee's parameters. Tried by machine under another name for the callee, one differing word per call is then only the name: 26 functions
  that call fn_7F2600FC and its two brothers (count, at, offset, speed, frames, size, spread, alpha).
- `li rN` of two counts before a loop's constant and `stb` before `stfsx` in it: the counts are set before the loop, the bytes first in it (GunShots).
- Color floats stored among a call's arguments, after the `sth` of two Angles: the angles are set first in the source (fn_7F260178).
- `x * r - 30` as `fmadds` with -30: the source adds, `5.0f * Random01() + -30.0f` (fn_7F260178).
- Tables that are `static` inside a function have no address for check.py ("ours lacks the call .."): put them at file level and into the names list.

## Found in 7F266844-7F26B214

- A texture's corners off by 3 words in a loop: `left` and `top` as s32 locals, `left = 4096.0f * u;`, set inside the loop where the game converts there
  (ChamberSmokeGrow, ChamberSmokesInit).
- `u + 0.5f` with the operands swapped next to `/ 2.0f`: the half is a local, `f32 size = 0.5f;`, and `u + size` (GunFlashSlowInit).
- Sprites filled in a loop, 5 words off: the counters `i, k` declared before the sprite's pointer (GunFlashPuffsFill, MuzzleFlashFill).
- A frame 0x20 too big, two more float registers saved: a local Vec4's fields are read through a pointer to it, `Vec4* from = &eye;` (CasesUpdate, 665 words to 134).
- `stw 0` before the quotient of two converted ints is stored: the number in a local first, then the 0, then the quotient (CasesInit, 33 words to 13).
- `if (n >= k) { return 1; } return 0;`, not `return n >= k;` (ChamberSmokesFade).
- Not solved: f2 and f5 swapped for `v` and a corner made before the loop (GunFlashInit, 5 words, about 1,500 forms and 900 tries of shuffle.py).

## Found in 7F29A564-7F29E874

- `addic; subfe` on a register that has just been set to 0 or 1, that 0 also used as the zero of 64-bit tests: `busy = a || b ? 1 : 0;`. With an `if` that
  sets it and `busy != 0` afterwards it takes two registers (fn_7F29C47C).
- `lis` of PI before the other operand is converted, `fmuls f1,f1,f0`: one f32 local, `angle = facing; angle = PI * (angle / 2048.0f);` (fn_7F29E238).
- `mfcr; rlwinm; cntlzw; srwi r3,r0,5` without a mask in a u8 function: `if (x > 0.0f) { return 0; } return 1;`, not `return !(x > 0.0f);`.
- `addi r0,r3,-10; clrlwi 16; cmplwi 1; ble` for an s16: `x == 10 || x == 11` written out, on a local. Bounds (`>=`, `<=`) give two compares; a pair at the
  end of the row (`x == 29 || x == 30`) stays two compares (fn_7F29E874).
- `slwi; addi 7; lbzx`: a pointer to the array's element in a local first (fn_7F29B3C4).
- `slwi; addi -0x10; add`: `message = message + count - 1`, not `+= count - 1` (fn_7F29A564).
- `li r4,0; lis r3,0x10; addi r6,r3,2; lis r5,0x8000`: SnakeStatus(0, 0x8000000000100002LL), two u64.
- check.py says WRONG, "game bad address, ours ok", for a field that is read without effect: clang leaves the read out, `"opt": "-O0"` keeps it (SnakeStand).

## Found in 7F25A10C-7F25ECD4

- An element's address made in two steps with one register, `lwz r28,0xb8; add r28,r28,r8`: `point = prim->mPoints[buffer]; point += index;`, not
  `&prim->mPoints[buffer][index]` (MissileSmokeFill).
- New locals in the block that makes one more puff after the loop, not the loop's own pointers used again (MissileSmokeMove, 41 words to 13).
- `n++` stands in both branches at a loop's end: `if (n < count - 1) { n++; } else { puff++; n++; break; }`; ours joins them after a `break` without
  the `else` (MissileSmokeMakePrim).
- The parameters in the lowest saved registers, `self` in r31: too many variables of our own. `count - 1` written out in the loop, not in a local, and
  `blocks = whole != 0 ? whole : 1;` did it (MissileSmokeMakePrim, 99 words to 5).
- `(x & 0x7FF) * (x & 0x800 ? -1 : 1)` in one expression, without a local for the sign (SmokeRingMove).
- `0.0001f * kFullTurn` and `kFullTurn / 10000.0f` differ in the constant's last bit: compare the bits (LaunchSmoke, BackBlast).
- Two pointers into the scratchpad, 0x10 apart, set after PrimUseTexture, not one pointer to a struct (BackBlastUpdate).

## Found in 7F27F0D4-7F283C10

- An s32 scaled by a float: `x = x * s;`, not `x *= s;` (ObjectWallsInit, 189 words to 0).
- One value stored in several places: the order of the chain is the order of the `stw`/`sth`, from right to left. `size.y = size.x = size.z = 150.0f`
  stores z, x, y (FallAct); `turn.y = rotation.y = yaw` stores rotation first (JumpIsHere).
- Two copies of a Vec4 and a third in the frame that the game hasn't: `high = middle = at = position;` in one statement, not `middle = at; high = at;`
  (ClimbIsHere, 251 words to 0).
- `lwz r7,0(r3)` where ours has r6, next to a call with `&camera->mTarget`: mEye and mTarget copied as elements of one array,
  `Vec4* pose = &camera->mEye; eye = pose[0]; target = pose[1];` (ElevatorInit, 5 words to 2).
- `if (n >= 5) break;` before the body and the call in the loop's condition: `while (ScriptMore() != NULL) { if (i >= 5) { break; } ..`, not `&&`.
- The pair of mCount and mValues of a ScriptArgs: mValues first in the source though its `stw` and the `sth` look mixed (ClimbTell).
- `extsh r30; addi r29,r30,-0x400` where ours uses r29 for both: the difference has an s32 variable of its own, declared above the others, `s16 yaw;
  s32 beside; .. beside = yaw - 0x400;` (ElevatorInit).
- An `addi` one place too early in three cases of a switch (PanelAct; 500 forms brought nothing): YawTo returns s16.

## Found in 7F28B8A0-7F28F978

- A struct copied from a parameter: `const Vec4* push` instead of `Vec4* push` loads all four words first and needs one register more, so r31 is saved
  and the function gets a frame (fn_7F28DC5C, 24 words to 0).
- `cmpwi` after a call whose header says u32: `(s32)f() != 0`. A plain cast without the comparison is dropped (SnakeWalkAct).
- `lis r5; mr r4,r3; addi r3; addi r5`: the call among the arguments was a statement of its own, `eye = &ViewGet(0)->mEye;` (SnakePeepUpdate).
- `rlwinm r3,r30; ori r3,r30; mr r30,r3`: `if (x) { state |= 2; } else { state &= ~2; }`, not the ternary (ArmsPlayMotion).
- `xori r0,r0,1; b; li r0,1; stw r0`: here it is the ternary, `on = (flags & 1) ? on ^ 1 : 1;` (TrembleUpdate).
- One Vec4 set from a global, and a second copy of it a few lines later without new loads: `push = way;`, not the global again (ArmsMove).
- A loop's counter and an address taken out of the loop have each other's registers: pointers used in the loop are declared at the top of the function
  and not in the loop's block. The order among them didn't matter (ArmsFollowSnake).
- Doubles for int conversions sit 8 bytes too low in the frame: the local array of two floats is a Vec4 (TrembleUpdate).
- `mr r0,r3; li r3,0; mr r5,r0` before the 64-bit shift: the number was put into a variable; `1LL << f()` gives `mr r5,r3` (UseBarsCommand).

## Found in 7F285830-7F28B880

- A frame 0x10 too large and a Vec4 kept in two places, although it is copied only once in each branch: `f32 at[4]; *(Vec4*)at = from;`, not a
  `Vec4` (SnakeStuffsBody 128 words to 0, LockerFall 36 to 0, SnakeInLocker).
- `lwz r5,off(r3)` in a setter of two instructions where ours loads into r3: the function returns something, `return self;` (LockerWallAddFlags; the
  callers show nothing of it, so what it returns is a guess).
- A lone `b` between a switch's comparisons and its first case: two empty cases with different numbers (`case 0: break; case 5: break;`) before it
  (LockersUpdate).
- `mr r0,r3; ..; mr r30,r0` where the game has `mr r30,r3`: a nested call taken apart, with the same variable for both results:
  `grounds = MapsGrounds(map); grounds = fn_7F103FC0(grounds, ..);` (LockerNew, 959 words to 91).
- `xoris` (a signed conversion) of a value fresh from `clrlwi`: `s32 most = (u8)(a > b ? a : b);` (SnakeInLocker).
- Four numbers from the same sums, registers in turn: `to[3] = from[3];` but `to[1] = a.y;` written out again (LockerNew, the last 20 words).

## Found in 7F275210-7F279D40

- A dead `b end` after a loop or a block: `switch (f()) { case 0: ...; break; default: return; }`, where an `if` leaves no second jump (PhotoNewName).
- A jump table though only four of the states do something: the others are listed as cases with a `break` of their own (PhotoLayoutEvent).
- `cmplwi r3,0` before `stw r3,x(self)`, and the member loaded again after the branch: `if ((self->x = f()) == NULL)` (PhotoInit).
- `clrlwi. r3,flags,31; ...; cmplwi r3,0` later: the flags are a `u32` parameter; `cmpwi` with `s32` (GunBulletInit).
- `beq next; b end` for the last of several reasons to return: one `if (a || b || (c && d) || e) { return; }`, not one `if` for each (TimeBombUpdate).
- A stack copy that nobody reads stays when it is written through a cast, `gVuVec = *(Vec4*)&start = *from;`. PointPlace is then three
  instructions off, and what is left is the `stwu` after loads through a parameter that is listed above as not solved.
- Whole numbers and floats go into registers of their own, so a function that matches can still have them in the wrong order in its
  prototype. Its callers show the order: SplintersMove matched only with WallBounce's `grounds` before the two floats.

## Found in 7F270F68-7F275108

- A constant's `lis` gets the highest register, and `count % n` is worked out again: written out at each use, no `step` local (WeaponParts.c).
- `lwz` of a counter before everything else: the local is set at its declaration, and the pointer to the parts before the float work (Lever).
- `addi rN,self,off; stw` to a global although a local holds that address: `lbl = &self->mOwnBody;` written out (HeldBookInit, 73 words to 0).
- `lfs f1,x; lfs f0,const; fadds f0,f1,f0` with a negative constant: it is in a local, `f32 back = -200.0f; z = x + back;`. `x - 200.0f` gives
  `fsubs`, `x + -200.0f` the other registers (WornBoxUpdate, 7 words to 0).
- `fnmsubs` with the 0.5 in f0 and the difference in f1: `(a - b) / 2.0f`, not `0.5f * (a - b)` (WornBoxInit).
- `mr r27,r3` after `addi r3,self,off; stw r3`: `body = sBody = &self->mBody;` (WornBoxInit, 194 words to 3).
- `frsp f0,f1; stfs f1; fneg f0`: `x = a < b ? (b = a) : c; y = -x;`. With `if` and `else` x is stored twice and loaded again (WornBoxWear).
- `fadds; b; fadds` with the constant loaded in both branches: `if (a > b) h = 60.0f + a; else h = 60.0f + b;`, not `60.0f + max` (WornBoxWear).
- `li r3,19; cmpwi r0,19; bge; mr r3,r0`: `count = 19; if (n < 19) count = n;`. The ternary has other registers (fn_7F274A3C).
- Two words of a message in the wrong order and registers: `words[1] = item < 0;` comes before `words[0] = 0;` (TellItem).
- `beq` to the end for the last of several tests, where ours has `bne; b`: the function's body is inside the `if`, no early return (WornBoxUpdate).

## Found in 7F29594C-7F29A220

- A local that holds a field has the field's sign too: `u32 map = self->mControl.mMap;`. With s32 the only sign of it was other registers
  and the order of a few loads (fn_7F298744, 172 words to 0; fn_7F296240).
- A pointer in the wrong saved register: `pad = self->mPad; buttons = self->mPad->mButtons;`, the field written out again the second
  time, not `pad->mButtons` (fn_7F2994D4).
- `li r3,1; b; li r3,0` after a float compare, where `if (a < b) return 1; return 0;` becomes `mfcr; srwi`: `return a < b ? 1 : 0;`
  (fn_7F296054). The same for a 64-bit mask, where the `if` becomes `cntlzw` (fn_7F296D94).
- A loop that is entered at `lwz rN,next(rN)`: the head of the list isn't used itself, `while ((p = p->mNext) != NULL)` (fn_7F296570).
- `beq` to a common `li r3,1` at the end from several places: `goto none;`, not a `return 1` at each (fn_7F298744).
- `beq; b` round a load of the other value, and the result then changed by an `if`: the ternary fills one local, and
  `if (c) high = 0x3FF; else high = highest;` the second one (fn_7F2994D4).

## Found in 7F26B2D4-7F270F48

- Two or three words left at `fadds f1,f1,f2` or `fmuls f4,f4,f3` with the operands the other way round, the first one from a call: the result was
  put in a local and changed there, `slow = Random01(); slow += 1.2f;`, `by = 4.0f * Random01(); by *= PI / 360.0f;` (BlastPuffsMove).
- Registers that no order of the declarations gives, with a size and a `count - 1`: they aren't variables. The compiler takes `n < count - 1` out
  of the loop itself. Two loops of the same form have their own variables, in a block of their own (BlastPuffsMakePrim, 47 words to 6).
- `cmpw; bge X; addi n,1; b Y; X: addi n,1; b out`: `if (n < last) { n++; } else { n++; break; }`, not `if (n++ >= last)` (the same).
- `li r29,1; beq; mr r29,groups` before a loop: `loops = groups != 0 ? groups : 1;` as a statement, not in the loop's test (the same).
- `stfd; stfd; lwz; lwz` for two conversions, where ours has `stfd; lwz; stfd; lwz`: no `(s32)` cast on them (the same).
- `cmpwi r0,1` after `lbz` of a u8 field: `(s32)self->mHasHit != 1`; an enum's constant or `!(x == 1)` gives `cmplwi` (BlastPuffsMove).
- `lfs f0,-20; fmadds` for a value that is lowered: `10.0f * x + -20.0f`; `- 20.0f` gives `fmsubs` with 20 (Cartridges.c).
- Not solved: NewPieceSmoke (28 words), the color argument read before the stores, as NewFloatingText above.
  Three `u8` locals set after the store of the message: 25 words, no real gain.

## Found in 7F255750-7F259930

- Registers of a function full of float constants wrong (SplinterSetPicture, 48 words to 0): long expressions put in steps, a variable each,
  `u = n % 2; u = 4096.0f * u;`, `v = (..) / (..); part = 10.0f * v; part %= 4;`.
- `lwz r3,prim; lwz r6,0xb4(r3); addi r4,r3,0xb8; addi r5,r3,0xc0; lwzx` four times: `buffer = self->mPrim->mBuffer;` in a local, the prim
  written out each time, `self->mPrim->mPoints[buffer]`, `[1 - buffer]` (SplintersMove).
- `addi r11,n,1; cmpw; blt; lwz r11,first; mr n,r11`: `n = n + 1 >= end ? first : n + 1;` (SplinterFade).
- A sum `first + (random % 12 + 16)` that ours makes as `(first + rest) + 16`: the length goes into a local first (SplintersMake).
- Two fills one after the other, each with counts from 0: what is `li; li` in the game and `li; mr` in ours is one variable too few: every fill
  has its own counts in its own block (SplintersMake, 128 words to 12, as BlastPuffsMakePrim).
- The distance in two statements, and an assignment inside a sum, `atX = 20.0f + (x = cross->mPlace.x);` (NikitaDisplayMarkTarget, 21 words
  to 0). A shift in steps, `own >>= 8; own <<= 12;`, isn't folded to one `rlwinm` (SnakeHands).
- Not solved: `fcmpu` with its operands the other way round after `if (v.w)` (CameraDisplayMoveHorizon, CameraDisplayTurnCross: one word each,
  as ThermalMoveArrow); a value copied to two locals by two `fmr` where ours joins it with the second (SplinterFade).
  For SplinterFade `all = alpha = now;` with the declarations in the order alpha, all, now gives both `fmr`, but an extra `addi` for the zero.

## Found in 7F279E3C-7F27F024

- Rectangles drawn by GXPosition2s16: each has its own s16 corners, and a corner is set just before the vertex that needs it first
  (`x1 = FINE(x + 4);` between two vertices). One set of locals for all of them was far off (BarDraw, 830 words to 299, own ones: 146).
- A sum in the wrong order: the compiler moves constants and what stays the same. `y - 1 + bar->mHeight` gives `add; addi -1`,
  `y + bar->mHeight - 1` the other way round.
- `while (1) { if (bar == NULL) break; .. }` for a loop with its test at the top and a `b` back to it (LifeBarsUpdate).
- `cmpwi 2; beq; bge default` in a switch over 0, 1, 2 with a dead `b` after the tests: there is a `case 3:` beside `default:`.
- Callback's `void*` into a typed local (`LifeBar* bar = data;`): the `mr` comes later and the global's address keeps its register.
- `text[i]` in a loop instead of a pointer of one's own (TextWidth, 6 words to 0).
- `width = f(); self->mWidth = width;` and `width` as the later argument: `mr r6,r3; stw r6` (SnakeAirInit).
- if/else instead of `?:` for a value from the script swaps two saved registers (TrapFloorInit).
- `x | ~0xFFF` on an s32 with an extra `li -1`: the mask is 64 bits wide, `(s32)((u32)x | ~0xFFFLL)` (PlateTransform).
- `*flags = *flags &= ~8;` stores twice (MessageWalls).
- Not solved: BarDraw (258 words, only registers and a few places in the order); the game keeps `lists` and `shown` on the stack and leaves r14 alone.

## Found in 7F2C0C60-7F2C574C

- A global set from another global, then a function's address into a second one: the game stores the first value before the address, ours the
  other way round until the two statements changed places (TAKE_OVER with KEEP_ACTS in SnakeSwimActs, 8 words to 0 in two functions).
- `lfs f2` through its own `addi` with the wrong register before a call: the float parameters stand further to the front of the prototype,
  among the whole numbers. Nothing else shows it; try the places (fn_7F353EE0, 4 words to 0).
- A list walked with `next` read ahead: `next` is declared before the node itself (fn_7F2C5604, 10 words to 0).

## Found in 7F2EE16C-7F2F3E54

- An angle's `lfd` of the conversion before the `lfs` of its factor, and the angle in the register above its cosine: the factor is in an f32 local,
  `step = 2 * PI / 32; angle = i * step;`, with `angle, c, s` declared for the whole function (ScopeShadeCorners).
- `fadds f0; fsubs f1` for two bounds where all later pairs use f1 and f2: the first pair has locals of its own (MarkedWallUpdate).
- `rlwinm r0,r3,19,15,31` of rand(): `(u32)(rand() * 4) / 0x8000`; a shift by 13 would keep two bits more (MarkCutOff).
- `c ? -5 : 0` without a branch wants the literal; with an `enum` constant it branches. Libraries' error codes are `#define`s (zlib).
- One `b` too few before a switch's only case, `case 0: break;` there already: one more empty case, `case 2: break;`, before or behind it
  (HangSwingMove).
- zlib 1.1.3 matches as published, but for the memory: blocks, tables and window are taken one after the other from the caller's (Lib/Zlib.h).

## Found in 7F2EA218-7F2EE0D8

- One `extsh` before two or more GXPosition3s16 and then only `mr`, in a register of its own: the short is cast twice, `(s32)(s16)depth`
  at every vertex (RadarDrawMovingWalls; the rectangles of DisplayLists.c).
- `clrlwi r0,r3,25` of a u16 is `x & 0x7F`; `x % 128` gives five instructions more (RadarUpdatePanel).
- Position from three shorts: x, z, y, in the order in which the call takes them, not that of the struct (RadarDrawWalls, 7 words to 0).
- A struct copied by pairs of `lwz` from a pointer that isn't `const`; with `const Vec4*` the order is another one (RadarTurn, 24 words to 0).
- Two products turned to whole numbers before both stores: two locals (PictureCutToSize).
- RadarDrawMarks (178 words to 0), a long function where only registers were left. The first variables take r31 and f31 downwards, later ones
  reuse what is free: a register shared by a flag, a color and a counter in separate branches says that `i` and `color` are declared for the
  whole function, before the loop's pointer. `edge = isTop ? kTop : kBottom`, not `if`. A box around a point: `x1 = x2 = at->x;` for both axes, then
  `x1 -= reach / scale; x2 += reach / scale;` without locals for the two quotients. `above = at->y; above -= center.y;` in two steps.
  `if/else` for a float from a field or a constant, where `?:` gave the registers of the next two floats changed about.
- Not solved: `lbz r0,3(color)` before `stmw` and the parameters' `mr`, ours after them (fn_7F2EAB18, fn_7F2EADBC, fn_7F2EAEA0: 7 or 8 words);
  the registers of fn_7F2EAC20 (25 words at best with a mix of locals and casts, over 500 forms tried).

## Found when 7F279E3C-7F29E874 was checked

- Two types with the same fields in two files, one of them for the head of a list as an array, `lbl[3]`: it is the `mNext` of the other file's struct
  (SnakeMessages). Before making a type look who else uses the global: `grep` for its address in src/ and include/.
- An s16 local in place of an s32 can move another variable's register (fn_7F2994D4: `s16 slope` puts the pitch into the right one, 14 words to 2), but
  then the test `slope != 0` is `extsh.` and not the game's `cmpwi`. Not solved; the s32 is kept, it has the same instructions.
- A comparison of instructions without their registers helps when the size is off by a word (build/scratch/rev279/shape.py).

## Found in 7F2D79F4-7F2DCEB8

- Arrays that are used together may be one: the address of the second one's first row was kept in a register, as only an address inside an
  array is. `whole[8][4]` instead of `whole[4][4]; pieces[4][4]` (Game/SlidingDoor.c).
- `(f32)count / 2.0f * size` is a multiplication by 0.5, but with other registers than `0.5f * (f32)count * size` (Game/MosaicBox.c).
- Two words of a flag swapped registers: `s32 is = a && b;` instead of `s32 is = 0; if (a && b) is = 1;`.
- `mr r27,r29` of one address: name the buffer each time (`gScratchpad` in the call and in the assignment), not through a second local.
- An empty loop that reloads and stores a message pointer in each turn: a `switch (message->mWords[0]) { case 0: break; }` was in it.
- `x < 0 ? -x : x` gives srawi, xor, subf in registers of its own, where `__abs(x)` takes others.
- A chain `a = b = c = v` stores from the right: the order of the stores tells how the chain was written.

## Found in 7F2C5878-7F2C976C

- `beq .+8; b END` for a test at a function's start: `if (p == NULL || (x != 2 && ... && x != 30)) return;`, not the test turned round.
- A result that is NULL unless a condition holds: a local set to NULL, then the call under `if`; `c ? f() : NULL` gives other registers.
- A float field tested against zero: `!mirror->mPlane.x` and `mirror->mPlane.x == 0.0f` differ in their instructions (fn_7F2C9350).
- GXPosition3s16 with sums of floats: the sums written in the call, without f32 locals (fn_7F2C9350).
- Rows of a matrix changed one after the other: try each row's product and its updates together, in every order of the rows, before trying
  products first (ViewMirrorUpdate, 54 words to 37; not solved. An inline function for the row gives another size).

## Found in 7F2CDDF8-7F2D2E70

- A color byte of a parameter that keeps the lowest free register over a loop: `color >> 8 & 0xFF` written inside the loop, not a local before it
  (TestBoxInit).
- `lbz` of all bytes of a color first, then four products, `add r4,r9,r4`: `u8 r = from.r; r += (s32)(part * (to.r - r));` for each, stored at the
  end (ColorBetween).
- `srawi; clrlwi; rlwinm 5/6` for a 565 color: a `u16` built in steps, `all = r; all <<= 5; all |= g; all <<= 6; all |= b;` (ColorTo565).
- Two copies of a returned struct on the stack where the game has one: the function gets a pointer for its result (ColorBetween).
- A size that depends on a flag, once or twice as much: `(more != 0 ? 2 : 1)` and `(more != 0) + 1` give different code; try both (fn_7F2CE9D0).
- Constants for calls loaded into saved registers at the end of both branches of an `if`: locals that both branches set to the same values. Set once,
  before or after, they are put into each call instead (GoalMove, 405 words to 21).
- `li r5..r7` of a call before the branches of a `? :` that makes its last argument: the assignment stands in the call, `f(a, n = x ? 1.0f : 2.0f)`
  (GoalMove).
- `lfs; stfs` in pairs where ours loads all first: the source pointer is not `const` (FloorHeight, GoalInit).
- `mulli; addi 0x1ec; add; lwz 0(r)` for a row of a matrix in an array: a pointer to the matrix in a local first (PartPlace).
- `lis; addi; lfs 0(r)` in ours, `lis; lfs lo(r)` in the game before a call: float parameters stand too far back in our prototype (LightAddSpot: they
  come before color and flags, as in LightAddPoint).
- Parameter and first local in each other's saved registers: the parameter has its real type; `T* self = voidPointer;` makes one more variable
  (fn_7F2D1DE0, fn_7F2D2900).

## Found in 7F2BB4A0-7F2C0928
- `li r4,0x1000` of a shift behind the loads of both pointers: `flags = (u32)flags & ~(bit << n)`, not `flags &= ~(bit << n)` (fn_7F2BC438).
- `rlwinm. r0; beq; cmpwi r0,0; beq` to the same place: one condition twice, once unsigned and once with an `(s32)` cast (fn_7F2C0474).
- `cmplwi r31,0` right on a loaded s32 that calls take as s32: `if ((u32)map == 0)`. A u32 local gives a copy `mr` for those calls instead (fn_7F2BC730).
- The other way round: `mr r31,r28` of a local that is only passed to u32 parameters goes away when the local is u32 (fn_7F2BCDFC, 27 words).
- Three floats of a copied vector in swapped registers whatever the order of the declarations: the copy is an array, `f32 step[4]; *(Vec4*)step = *by;`
  (fn_7F2BDFD4).
- `addi r0,r3,lo; mr r3,r0; b` against a plain `addi r3`: `if / else` that sets a pointer, not `? :` in the call (fn_7F2BEC84). The same for two locals
  in each other's saved registers: `? :` makes a temporary with a number of its own (fn_7F2BCDFC).
- `clrlwi r4; cmpwi r4; ..; extsh r0,r4; cmpwi` for an angle brought into half a turn: an s32 local with `(s16)` in the later comparisons. An s16 local
  adds `mr r4,r3` (fn_7F2BCDFC).
- A constant stored to a float between `x = f();` and `y = x;` can stand between them in the source too: `frsp` and the stores move (fn_7F2BCDFC).
- The words of a vector constant are loaded where its declaration stands: open a block for it behind the statements before (fn_7F2BE8FC, fn_7F2C0108).
- Declarations first and all assignments after them, a mask `~bits` with a local of its own: registers of a loop over parts (ObjectPartsShow).

## Found in 7F2FDAF0-7F301AD8

- `mr rN,rM` of an s32 parameter before a loop that only passes it on, and all saved registers one off: the called function takes a u32. Make the
  parameter u32 as well (BoneChainMove, 1408 words to 19; `u32 map` in FeetPlace).
- `lfs f1` of a float argument before the `lwz` of a pointer argument that stands before it in the prototype: the prototype has the two in the wrong
  order (PartsPush: `size` comes before `inverses`).
- A Vec4 constant's four words are loaded into saved registers before a loop: `static const Vec4` in the loop's block. A compound literal is read in
  the loop, a plain local with an initializer goes over the stack (BoneChainMove).
- `beq` past the body after each of two calls, `b` into the body between them: `if (a) { if (!f()) goto past; } else if (!g()) goto past;`, not
  `a ? f() : g()` (BoneChainMove).
- A product computed at once though it is used after a call: its variable is one that is set several times. A variable of its own is put in
  where it is used (BoneChainMove).
- `addi r0,rN,-1; mulli; addi 0x1ec; add` for the last element's row: `*(Vec4*)&p[n - 1].mRow[3]` (BoneChainMove).
- The words of a local Vec4 are loaded in the loop though one never changes: `*(volatile Vec4*)&way` (PartFromRoot; BoneChainReset 48 words to 12).
- `mr` of two parameters in the other order at the top: the copy is made in a call's argument, `f(&pose[at = part])` (PartFromRoot).
- When a function is still longer or shorter than the game's, count only the instructions that an alignment of the two leaves over: words by position hide
  progress (1623 of 1645 differed by position with some 40 really different).

## Found in 7F2DCF94-7F2E0C48
- Four locals filled from one constant, the last one declared first, and ours with 0x10 more stack: one statement, `a = b = c = d = lbl;`, not four
  initializers (LiftMoveFloor).
- `mr r0,r3; mr r29,r0` of ours for the first of two calls that stand in a third one: no local for it, both calls stay in the argument list; the
  last argument is worked out first (LiftInit: `f(control, ScriptFind('p'), ScriptFind('d'))`). check.py's clang takes them in the other order and says so.
- `add r0; cmpwi r0; stw r0` where ours loads the field again: `if ((self->mOpening += step) > full)` (DoorUpdate).
- A register that a loop seems to set only for itself (`addze r5` at its end, `li r5` before it): look whether the top of the loop reads it. It is a
  variable carried into the next round, and match.py alone shows only other registers: check.py said WRONG (DoorFold).
- `lwz; lwz; stw; stw` twice for two copied vectors where ours loads all eight words first: the source pointers aren't `const` (DoorSetWall).
- A local that isn't set on one way through the function: clang makes something else of it. `#ifndef __MWERKS__` with what the register holds in the
  game, and a comment (ScreenAddObject).

## Found in 7F301B04-7F3056DC
- `lfd` of the int conversion before the factor's `lfs`: the number is in an s32 local first, `s32 n = ScriptNextNumber(); x = 0.001f * n;`
  (StripRead, 250 words to 0).
- `fmadds; fneg` where ours has `fnmadds`: the sum is in a f32 local, then `x = -value` (StripSway).
- `lbz; extsb; stb` to the stack, later `lbz; xoris` without `extsb`: an s8 local set from a `u8*`. The compiler loses the sign there
  (FindNearestVertex, 92 words to 55).
- A constant turned into an integer before a loop (`fctiwz`, then a stack place) and stored in it: `f32 none = 0.0f; s32 last = none;` and `last`
  in the loop. With `none` alone its stack place is another one (FindNearestVertex).
- `fsubs f29; fneg f1,f29` and later `fdivs f29`: `a = -(nx = x); .. b = nx / 4096.0f;` (FindNearestVertex, 158 words to 92).
- All saved registers permuted: write down which variable has r31, r30, .. in the game and declare the variables in that order at the top, with
  the assignments apart; those on the stack go by the same order from the high end (FindNearestVertex, 55 words to 13; ClothMove).
- `fmr f0,f1; fmr f31,f0` for the result of a call kept over another: the variable is set only once. In the game's code it is used for an
  earlier value too (ClothBlow, 37 words to 20).
- `addi r24,r24,-2` before the pointers' steps: `while (left > 0) { ..; left -= 2; p += 2; }`, not a `for` (ClothPose).
- `lfs f0,const; fcmpu f0,f1`: `0.0f == x` (SetQuotient, ClothMove).
- `x * 128 / n`, not `(x << 7) / n`, when the operands' registers are swapped (FadedPictureStep).

## Found in 7F2D2EE0-7F2D78E4

- A table's element: the index in a local, `n = RANDOM(4); a = sTable[n].x; b = sTable[n].y;`, not a pointer to the element (ShotStreaksInit).
- `u8* pad = (u8*)gScratchpad;` with the cast gives other registers than without, though it is a u8 array (DustRingsUpdate: 137 words to 10).
- `addi r4,rN,0x10a0` at the use, rN = self + buffer * 0x200, where ours keeps the whole sum on the stack: `s16* old = self->mWiden[buffer];`
  before the loop, `old + 4` inside it (RexMissileTrailUpdate: 530 words to 85).
- Two saved registers swapped and shuffle.py finds nothing: give a second loop its own counter, then shuffle again (RexMissileTrailUpdate: 6 to 0).
- `mr r7,r29` of a zero for a loop's second induction variable where the game has `li r7,0`: that loop's counter was used by an earlier loop.

## Found in 7F2E0CF4-7F2E58D8
- One `extsh` per s16 local before several calls that take shorts, then only `mr`: `(s16)u0` at each use (PicturesDraw, 788 words to 203).
- Four corners that are turned: each in variables of its own, turned in place, `old = x; x = old * cosine - y * sine; y = old * sine + y * cosine;`.
  With shared from/to variables the products are shared too and not fused (PicturesDraw, 0x40 bytes).
- `move = list->mAt[n] = &all[i];` in one statement, where the pointer and the global's address have changed registers (fn_7F2E4DE4).
- Pointer parameter in r31 above the locals, and a typed copy changes nothing: the parameter itself is `void*` (fn_7F2E5104). For a number the
  same goes with the sign: `u32 name`, copied into an `s32` after the test for NULL (fn_7F2E425C).
- `lis; addi; lwz r4,0(r4)` once for a global used many times: `if ((self = gScreen) == NULL)` (fn_7F2E4330).
- A field stored and loaded again before its use, `stw 0x10; lwz 0x10; stw 0x44`: `a->from = a->to; a->shape->state = a->from;` (TrackStep).
- `addi r3,-0x61` apart from the multiplication: `letter -= 'a'; x = width * letter;` (PictureSetText).
- A color's byte in an array scaled: `color.r *= r`, not `x = x * r` (PictureFade). `default: return;` first in the switch when its branch comes
  first (PictureSpreadAlpha).
- `addi r,0x84` offsets from the object for each kind of it: a union in the struct, not casts to larger structs (Picture.c).

## Found in 7F2C9780-7F2CDC68

- One loop after another that copy between two arrays, `mr r7,r5` of an address used again later, every loop's counters in other registers: each
  loop has counters and pointers of its own (a block each), and the pointer kept is a variable, `heights = ..; to = heights;` (WaveTileMove).
- `add r28,x,row; addi r28,1` where ours reuses the sum: `x + 1 + z * kSide` instead of `x + z * kSide + 1` (WaveTileMakeSurface, WaveWaterInit).
- `mulli rN,-0xE1; add; addi`: `x + (kSide - 1) * kSide + self->mTilesX * -kCells` (WaveTileMakeSurface).
- `z * 0.25f` calculated anew in the inner loop: it is `z / 4.0f` there; a product by a constant is taken out of the loop (WaveTileInit).
- `cmpwi r5,8` that no branch follows, after a loop that returns from inside: `if (i == kWatched) { return; }` at the end (WaveWaterWatch).
- Four products that are subtracted in one place and stored in another, their registers off: written out twice, not kept in variables
  (WaveWaterPush, 21 words to 9). The last 9: a local for just one of two alike values, declared after those that use it.
- The object's register above those of the parameters: addresses behind it calculated as `(s32)self + size` or with self declared last
  (NewWaveWater); a sum's order kept by beginning with `sizeof(X) +` and the last product in a variable.
- `fmuls; fmuls; fadds; fsubs; fmadds`, no `fmadds` for the first sum: both products are variables, `speed = a + b - height;` in one statement and
  `speed = speed * pull + old;` in the next (WaveTilePull).
- Two `if (..) return;` where `||` gives another order (CastShadowStart).
- Not solved: WaveTilePull 3 words (the last loop's counter in r5, the game has r3), WaveWaterTextureSize 4 words (r0 and r5 the other way round).

## Found in 7F2F3EA8-7F2F8060

- A vector's second half loaded again after a copy into a matrix' row: `row->x = v` through a `Vec4*` at the row keeps the reload where
  `mRow[3] = v` makes a copy on the stack (HangBetweenMove).
- `li r6,0xf` ahead of the store before it: the local is initialized at the top of the outer block (Hangings.c's FOLLOW, 50 words to 0).
- `rlwinm; rlwimi` is `flags & ~0xF000 | hidden << 12`; a further `& 0xF000` puts everything after it elsewhere (322 words).
- `if (p != NULL && x == p->y) { switch .. }` around the whole rather than an early return (fn_7F2F6B9C, fn_7F2F7248).
- One index variable per loop: the first of several loops has a counter of its own (GearPiecesUpdate, GearPiecesEnd).
- An array's elements by index, `swinging[i].mPart`, not through a pointer to the piece; and a size written out twice, `count * sizeof(Object*)`,
  not kept in an s32 (GearPiecesInit, 37 words to 14).
- `if ((self->x = GV_AllocMemory(..)) == NULL) return 0; return 1;` rather than `return self->x != NULL` (HangLagAlloc).
- Not solved: a vector's w loaded again in every round of a loop that doesn't change it (HangFallMove, HangLaterMove, HangLaterMoveFree). Only
  `at.w = at.w;` at the loop's top gives it, then all three match; the plain form is kept. Something natural must store it there.

## Found in 7F2F8140-7F2FDA38

- `mr r23,r21` of a parameter kept for a whole loop: it is `s32`, the functions it goes to take `u32`. With `u32 grounds` 142 words became 39 (HairMove).
- `fmuls f30,f31,f28` before calls, used only after them, where ours multiplies at the use: `part = a; part *= b;` (HairMove).
- `cmpwi r3,0; beq` straight after each of two calls, but `or`, `cmpwi` of a flag in the third arm: `goto` in each arm, no shared flag (HairMove).
- One address `add r6,r6,r16` made in the base's own register: a pointer to that element, set before the other element is read (HairMove).
- `addi r7,r10,0x30; add` for a matrix's last row where ours has the 0x30 in the `stw`: `((Vec4*)&matrices[n])[3]` (HairStart).
- `lwz r4,0(r29); lwz r3,0x50(r4); andc r0,r3,r7`: a `u32` turned around into an `s32` of its own, `s32 keep = ~hide;` (HairUpdate).
- `beq .+8; b` before an if and else: a `switch` with one case and a `default` (HairUpdate). Two ifs instead of `||` do the same (ResultTell).
- `addi r3,r3,-4` at a loop's top, `mtctr` of the count itself: `while (i > 0) { i--; .. }` (HairSetParts).
- All loads of a run of constants before their stores: every line through the same pointer, `hair->`, not `self->mHair.` (HairSetPart).
- A loop's `li r,26` outside of two loops: `text[n] = ..` with an index, not `*text++`; the second loop with its own counter (PlayCodeToText).
- clang makes one number of a field that all entries of a static const table share. A test run with an index outside the table then differs:
  give the parameter's real range in `<Unit>.json` (Hair).

## Found when 7F2BB4A0-7F2E0C48 was checked

- Fields stored to a local struct strictly in turn, though ours loads them all first and the struct is handed to nobody: it is one element of an
  array whose other element's address goes to a call, `Matrix at[2]` (TwinGunShotHitEffect; the last 5 words).
- Three products and three mirrored rows, 42 words in other registers: one local for all rows, each row done to its end, `twice = DOT(row, way);
  twice *= 2.0f; row -= twice * way;` (TwinGunShotHitEffect, 42 words to 5). `x = 2.0f * DOT()` and `2.0f * x` in place differ.
- Not solved: ViewMirrorUpdate's rows (37 words). That form, matrices in an array and `f32 [4][4]` don't help there.

## Found in 7F312110-7F3140F8

- `cmpwi -6; bge` without a `beq`, then `cmpwi 0; beq; bge; cmpwi -4; beq; b` though -4 does nothing: -4 is the one that is *missing* between runs of
  cases with one target. List what the library's function can return (-1, -2, -3, -5, -6, -13, -128): eight functions at once (MemoryCard.c). A tree
  that no list seems to fit: try all subsets of the likely numbers through variants.py.
- `lwz r0,p; subf r0,r0,r0; lhax`: the offset of a struct's first field, `(s32)&p->first - (s32)(char*)p`. With the same casts on both sides the
  compiler works out the 0 by itself (MakeHead).
- `mr r4,r6; rlwimi r4,r0,0,31,31; mr r3,r4`: `next = x << 1; next = (next & ~1) | (bit & 1); return next;`; `x << 1 | (bit & 1)` is one `rlwimi`.
- A parameter in the lowest saved register, below a local, the others above it: those are copied into locals, `at = data; left = size;` (Scramble).

## Found when 7F2E0CF4-7F3056DC was checked

- `lwz r4; mr r30,r4` for a member that is kept and also passed on: a local for it, and the field itself in the first call, `place = self->mNext;
  .. f(self, self->mNext);` (HangingMakeRoom, 38 words to 0). For a value with several uses try every mix of the local and the field by machine.
- Not solved: a local vector's w that nothing in a loop changes, loaded again in every round: HangFallMove, HangLaterMove, HangLaterMoveFree,
  StripMeasure, BoneChainReset, PartFromRoot. All of them match with `v.w = v.w;` as the loop's first statement, so one thing in the original does it
  for all (a macro?). A hundred others don't: arrays, unions, casts, pointers, copies through other types, a local of the loop, compound literals.
- Not solved: `lbz r0,3(color)` ahead of `stmw` (DisplayLists.c). The module has it in four functions: these three and 7F314578.
- PointApply and NormalApply (w = 0) have the same instructions and differ in a constant. tools/dol.py compares the constants' values now; twins.py
  and brief.py still list both under one name.
- A field that is `lbz` without `extsb` is never below 0: a test for that is dead code, not a loop without an end (PicturesDraw's mOrder).

## Found in 7F32B594-7F32F430

- A packed color's bytes in other registers: `s32` locals with `& 0xFF`, not `u8` (LampBurstColor).
- A field written, then used without being loaded again, while the other field of the sum is loaded behind the calculation: one statement,
  `p->angle += (p->step = ...);` (MagazinePagesUpdate, MagazinesUpdate). `if ((p->open += p->speed) > x)` moves the store behind the `fcmpo`.
- Two vectors made from two `Vec*` by compound literals, and ours loads both sources at once: the sources aren't `const` (BoxToTarget, 39 words to 0).
- `addi r4,r7,N; mr r31,r4`: the call has the whole path, `&object->mParts[0].mMatrix`, though a local for mParts exists (MagazineBox).
- `li rA,0; li rB,0` before a loop over an array where ours has `mr rB,rA`: the loop's counter is a variable of its own (MagazinesScatter).
- `clrlwi 20` before `rlwinm 1,19,19` in an angle made signed: `(a & 0xFFF) - (((a & 0xFFF) >> 11) << 12)`, not `(a << 1) & 0x1000`.
- `x - 1 == 0 ? 0 : 2` gives `addic; subfe; andc`; `x - 1 != 0 ? 2 : 0` gives `subfic; subfe; and` (MagazinesUpdate).

## Found in 7F34456C-7F3484E4

- One of two global tables, the default loaded first (`addi r5` without a `mr`): `end = flags & X ? &sTop : &sBottom;`, not a value and an `if`.
- `x > 4 ? x - 4 : 0` gives `srwi; subfc; subfe; and`; `x <= 4 ? 0 : x - 4` gives something else.
- `fmuls; fmuls; fadds` that isn't fused to `fmadds`, twice in a function: each block has variables of its own for the squares (MarkOnFloor, 23 words to 0).
- A `b` too many in a switch: an empty `case 2: break;` (BulletMarksReadMessages).
- A loop that counts a parameter down: try `i = count; while (--i >= 0)` and one more loop variable for the last loops
  (PutElevatorInit, 64 words to 0).
- `(a - b) / 16.0f` and `(a - b) * 0.0625f` differ in the order of fmadds's operands.
- Not solved: FootShadowFall, 11 words, only which of f28 and f30 holds the slope and which the sine. The order and place of the three locals
  (60 ways) and about 640 shuffles change nothing.

## Found in 7F3198D8-7F31DC80

- `cntlzw r3,r3; srwi r6,r3,5; ..; mr r30,r6` for a flag that is passed on and kept: `isSeen = !Next();`. With `Next() == 0` the result goes
  straight to the saved register (BriefingReadOptions, 5 words to 0).
- A `b` to the end of a switch that nothing reaches: the cases that do nothing stand first, with a `break`. Which values are listed among them
  decides the tree of compares, so try the sets by machine (CardReaderLook, CheckFindKind, CheckCard).
- `lwz r4; mr r31,r4` for a member used as an index at once: `before = p->mMark; p->mNext = sUp[p->mMark];` (BriefingChoose).
- `cmplwi` on a masked signed word whose switches are signed: `(sSeen & M) == (u32)M`.
- One counter for all loops of a function or one for each, and the order of the declarations: both at once by machine (CheckStep, 7 words to 0;
  CardReaderFindOthers, 5 to 0).
- `crclr cr1eq` ahead of a call: a prototype with `...` is in sight. OSReport's is in Sdk/OS.h.

## Found in 7F305A40-7F30B5B0

- `addi r5,r5,0x1ec; add; stw 0(r5)` for a matrix's last row in a struct's member array: `((Vec4*)&object->mParts[i].mMatrix)[3] = v;`, not `.mRow[3]`
  (PartSwing.c). For a matrix behind a pointer `.mRow[3]` gives the `addi` itself.
- `mr r3,r5` ahead of the test although only the branch needs it: `Vec4* to = speed;` for a `void*` parameter (fn_7F305EE4).
- A menu's button compared with 0x8000 by `addis r0,r5,0; cmplwi`: the pressed buttons are signed (PadRepeat's fields are `s32` now).
- A clamp or an absolute value of a difference with `fneg f1,f1` in place and three separate slots for the conversions: the macro got the whole
  expression, `ABS(58.0f - y)`, not a local (fn_7F308CC0).
- A case that is only `b` to the end but has its own place in the jump table: it sets the variable to what it already holds
  (`number = self->mValues[self->mChoice];`, fn_7F309888). `break` alone, `x += 0` and `x = x` leave no `b`.
- `bge` to the default's block and no comparison with 0 in a small switch: there is no `case 0`, only the default (fn_7F309888).
- Two globals of the same name in the lists (`kTexts`) are marked `#` in a third file that has it as `extern`: a global needs a name of its own.

## Found in 7F31DD40-7F322638

- An angle folded to -2048..2047: `(a & 0xFFF) - (((a & 0xFFF) >> 11) << 12)` and `(a & 0xFFF) - ((a << 1) & 0x1000)` give nearly the same
  instructions, in another order. When a turn function comes out 4 bytes short, try the other form, and one `s16` local that is used again for
  each axis (Game/Bottles.h, MatrixTurnXZY).
- A field that is stored and then used from the register (`fmuls; stfs; fadds`, `subf; extsh; sth; add`) is an assignment inside the
  expression: `at.x = from->x + (speed.x = f())`, `turn += spin -= (spin + turn) / 8`, `if ((turn += spin) == 0)`.
- `addze r30; cmpwi r30` against ours with a `mr` in between: `if ((parts = count / 2) > 1)`, not two statements.
- Counted loops here run `for (count = n; --count >= 0; thing++)`, with count declared first and the moving pointer last.
- "2 words differ, two registers swapped" before a `subf` may be a real difference: TitleRipple had `start - y` for `y - start`. Read which
  register holds what before trying variants; check.py found it, match.py's count did not say so.

## Found in 7F314128-7F319808

- `slwi` of an index before the store of the stepped counter: take the address first, `s32* next = &queue[(*read)++]; ... return *next;`
  (fn_7F31438C).
- Three registers set from one address of `""` (`addi r5; mr r28; mr r29; mr r27`): `third = second = first = "";` as a statement after the
  locals, not three initializers (fn_7F314F54). match.py counted it as registers only, but check.py called it WRONG until then.
- A field read again at the first use inside each case, though a local holds it: the source has the field there, `*box->mTextKind`
  (fn_7F314F54).
- The pivot of a switch is off: list the results that do nothing as empty cases (fn_7F315530). A first `case kCardReady: break;` gives the
  dead `b` (fn_7F316FB0).
- Flags kept over a call without `extsh`: an s32 local, also for an s16 result (fn_7F314178).
- `mr r4,r3` of a string literal: a `char*` local passed on as `const char*` (fn_7F314578).
- `stwu`-like stepping against indexed stores: `*queue++ = 0` and `queue[i] = 0` differ (fn_7F31676C). A real 2D array member `mRow[i][k]`,
  not a cast to a row struct (fn_7F318EE8).
- match.py's "constants the game does not load" finds a double that was read as a float: 0x3FE00000 00000000 is 0.5, not 1.75.

## Found in 7F33C984-7F3405D8

- `add r0,r4,r0` where ours adds into the other register: both terms in locals and the sum back into one of them, `left = wait + left;` (DustUpdate).
- `u8 before = a = b; left += before; if (before != 0)`: a chained assignment's value goes on in a local of the field's own type (DustUpdate).
- Floats of a square's corners in other registers: every edge in a local, and the field that several edges need in an `f32` declared *last*,
  which gets the highest register; set the locals in another order than they are declared in (ButtonPlace, 24 words).
- `lwz lwz stw stw lwz stw`: a copy of three of a Vec4's words, `*(Vec*)a = *(Vec*)b`.

## Found in 7F340698-7F3444BC

- `clrlwi` before `rlwinm` in `(a & 0xFFF) - ((a << 1) & 0x1000)`, and our function 4 bytes short: one s32 local that is used again for each axis
  holds the low half, `turn = by->z & 0xFFF; .. turn - ((turn << 1) & 0x1000)` (MatrixTurnBy in Game/BookObject.h).
- A `?:` that makes a pointer argument must come before the load of another argument: a local of type `const Vec4*` for it; with `Vec4*`, or with
  the `?:` in the call, the load moves up before the branches (FenceInit).
- `mr r28,r4` after `addi r4,r6,0x1bc` where ours has them the other way round: two pointers, `first = object->mParts; part = first;`, the call
  takes the first (BookBodyMiddle).
- Two constants in each other's registers: the value from the first is assigned inside the expression of the second,
  `v = (s32)(4096.0f * (rest = 1.0f - share))` (FenceMoveShade); `share = a; share /= b;` keeps the difference in the saved register.
- A stack address held in the wrong saved register at the end of a function: a needless local at its start (a `Model*`) took its place (FenceMakeWall).
- `blt; b` around a value: `x >= 0 ? x : y` (LampFlareSeen).

## Found in 7F327830-7F32B560

- `lwz r26,0xc0(r7); ... add r26,r26,r0` (the loaded base's register is used again): two statements, `p = base; p += i * n;`; `&base[i * n]`
  takes another register (MakeEdges).
- Two `stfd` and then the two `lwz` of float to s16 conversions, instead of one between them: assign the float without a cast (MakeEdges).
- `sth r0,2(r3); add; stw` with the index still in r0: `corner = &points[piece->mPoints[0] = c]` (MakePieces).
- Two loop counters swapped in one of two loops only: the loops don't share the counter you think; try the inner loop's (MakePieces, `k`).
- `fcmpo f1` right after a call whose result is also stored, then `frsp f1,f1` for its next use: `if ((v.w = f()) < 0.0f)` (fn_7F32A51C).
- Registers of a compound literal's copy all one off: write the whole path in it, not a `part` local (fn_7F328808).

## Found in 7F3227F0-7F327330

- `x / 64.0f` and `x * 0.015625f` have the same constant and instructions, but other float registers: try the division when only those differ
  (SliceHit, 16 words to 0).
- `add; addi -8` where ours folds the -8 into one of the terms: the sum goes into an s32 local first, `turn = a + b; x = turn - 8;` (SliceHit).
- `lhau r0,0x44(r31); mr r30,r31` where ours keeps the old pointer and adds 0x44 to every offset: `below = ++other;` in one statement.
- A constant pool that begins with constants the first function doesn't use, the same ones in several files: `static const f32` in their common
  header (Bottles.h), or constants of an INLINE function defined at the top.
- A call's result kept for later while its arguments' set-up is in the way: assign the first call inside the second,
  `found = f(grounds = MapsGrounds(x), ..)`, with the floats declared before the s32s (WallSmokeAt, 83 words to 0).

## Found in 7F337D5C-7F33C8BC

- Two copies of one loop, one of them without the statements of an `if`, a test before both and the constants loaded before that test: the source is
  one loop with `if (texture != NULL) { ... }` in it, whose condition doesn't change (the compiler splits it; not when a loop is inside). PrimFillSquares.
- An angle's short way with `clrlwi` before the `rlwinm` and the same registers for both: `(a & 0xFFF) - (((a & 0xFFF) >> 11) << 12)`,
  not `(a & 0x800) << 1` (MatrixTurnXY, 23 words to 0; several files have a copy).
- `mr r30,r31` of a parameter that ours leaves out: one pointer variable that serves twice, set from the parameter by a cast first
  (`rows = (Vec4*)to`, not `to->mPlaces.mRow`) and to something else later (fn_7F33BF50, 112 words to 0).
- `bgt .+8; b end` near the start: the last part of `if (!a || x <= 0) return;`, not two `if`s (SearchLampHit).
- Zeros from .rodata to the stack, three fields over them, then a copy to another Vec4: `{ Vec4 max = { 0, 0, 0, 0 }; max.x = ..; a = max; }`, each in
  a block of its own (SearchLampTargets).
- `extsh` of what was just stored instead of a new load: `turn += (spin -= f());` in one statement (FloorHang).
- `add r0,mul,rnd+1`: `i * gap + (Random() & 3) + 1` without parentheses around the last two (FallFragileInit).
- A second copy of Random in what looks like one file: the border between two (FallingFloor, FallingFloorMove).

## Found when 7F305A40-7F32B560 was checked

- `bne .+8; b END` for the second of two conditions that both leave: one `if (a || !b) return;` (BottleTargetHit, 32 words to 0).
- A `lha` of a parameter's field behind the `sth` that ours moves it above: the parameter isn't `const` (WallSmokeInit, 14 words to 7). With
  `x = p->x + (Random() & 0x1FF) - 0x100;` in one line and no parentheses, not `r = ...; x = p->x + r;`, the other 7 went, too.
- An angle's halves in swapped registers in the second of two calls: one s32 local that holds the low half for both,
  `turn = a & 0xFFF; f(turn - ((turn << 1) & 0x1000));` (ShardTurn, 3 words to 0).
- Not solved: AlbumRun's title. The game keeps `choice + the title's offset in Album` and indexes the album's address with it; only a hand-made
  offset does that. About 290 forms of the index, the pointer and the first read, tried by machine, don't.
- Not solved: fn_7F314578 and fn_7F3147A8 load `menu`'s fields ahead of `stmw`, and later ahead of stores to other objects. `const` and
  `__restrict` on the parameter, alone and together, change nothing.

## Found in 7F37D708-7F381784

- Two quotients of one field and their digits, the registers off: each quotient with its digits before the next one, and its remainder as a step,
  `minutes = x / 3600; tens = minutes / 10; ones = minutes % 10; seconds = x / 60; seconds %= 60; ..` (TimeLeftUpdate, 15 words to 0).
- `cmpwi 299; bgt` and then a second `cmpwi 300`: `x <= 299` in the source; with `x < 300` the two comparisons become one (EscortMeet).
- A `beq` to the shared `li r3,0` at the end: the tests stand inside `if (a != 1 || b) { .. return 1; }`, no early `return 0;` (EscortSnakeIsWeak).
- `mr r0,r3; lwz r3; mr r4,r0` once more: `s32 name = ScriptNextNumber();` in the block, then the call (EscortInit).

## Found in 7F361710-7F36342C

- Two pairs of locals share the saved float registers, `fmuls f29,f28,f1; fmuls f28,f28,f1`: the later values have variables of their own
  (`x`, `y` for `spread`, `size`), declared after them (DropFountainUpdate, 9 words to 0).
- Not solved: `mr r5,r28; addi r6,r3,lo` in the first of four equal steps, the other way round in the next three (PointWakeUpdate, 2 words,
  about 350 forms). Taking both pointers' `++` into locals at the top of one step turns the pair round in the step AFTER it.

## Found in the review of 7F32B594-7F34C938

- `lfs f1` before `mr r3; lwz r5` of the integer arguments in one caller, while all other callers match with the float last: the float stands
  before one of the integers in the prototype. fn_7F33BF50 is (at, to, part, map); only PotatoBoxUpdate shows it (2 words to 0).
- Two pointers of one struct (`mPoints[0]`, `mVertices[0]`) loaded and then moved on by an index, the loads and `slwi`/`mulli` in another order:
  the pointer that is used second is set and moved first (PotatoBoxHole, 8 words to 0).
- Not solved: PowerBoardUpdate keeps `&self->mTarget` in r31 over the first call though it is used once. A local gives that only in a loop of one
  turn, and then the load of gCurrentMap comes too early (2 words). About 80 forms; the source has none of them.

## Found in 7F381794-7F384AF4

- A load through a parameter ahead of the stores that precede its use: a local set at its declaration, `StormMember* storm = work->mStorm;`
  (GuardShieldInit).
- Two converted products computed before either is stored: both in `s32` locals, `s32 y = ..; s32 z = ..;`, then the stores (ShieldShake).
- `li r3,40; beq; li r3,80; ..; mr r7,r3` after a call: a local set by a plain if/else, not `?:` in the argument (GrenadeGoOff).
- A `b` nothing else explains in a small switch: a case that only breaks, `case 2: break;` (ThrownGrenadeUpdate).
- `clrlwi.` right before the last `blr`: `if (gPause & 0x1F) { return; }` as a function's last statement.
- A loop that searches a list and does nothing with what it finds: the game keeps it, clang drops it, and check.py then says the game reads a bad
  address and ours doesn't. `{"opt": "-O0"}` in the unit's json (Eyelids).
- `lis r4` where ours takes r3, then a `bl` with no `mr r3` before it: r3 still holds self and the function called has it as its parameter, though it
  doesn't use it (TimeCounterPause). Until that was right 900 forms of TimeCounterUpdate and 1,700 orders brought nothing; then the order of the
  statements did it (minutes, their digits, then the seconds, as in TimeLeft).

## Found in 7F384BCC-7F38A150

- `lwz rA,global; extsh; mulli rB; lwz rA,0(rA)` with the index and the pointer's registers swapped, for a point of a patrol: only the index is in
  a local, `s16 number = words[1];`, and `gMaps->mWays->mPatrols[number].mPoints->x` is written out for each coordinate. A local for the point
  or for the table spoils it (Storm.c, ReadMessages; 6 words to 0 after some 25 forms).
- A box from a size with the two halves computed once: `min.x = -(size->x / 2.0f)` first and `max.x = size->x / 2.0f` after it, the division
  written twice; `min.x = -max.x` gives another order of the stores (BoxIsHidden). Its Vec4* parameters aren't const.
- `li r5,0` before a call though the function called reads two parameters: it has a third one that it doesn't use (StormInit, ZonesResetWalker).

## Found in 7F390000-7F3959B8

- A frame 0x10 too small and one register order wrong after a call that fills a `Vec4*`: the function called writes two of them, `Vec4 at[2]`
  (ChooseWay; with one it would write over the stack).
- A constant loaded into f31 before the call whose result it is multiplied with: `spread = 1000.0f; spread *= VecDistance(..) / 10000.0f;`.
- `xor r3; subf r3` where ours computes the absolute value in r0: `turn = f(); turn = __abs(turn);`, not `__abs(f())` (GoToSnake).
- `sth r0` twice, without reading the short back in between: `a = b = x;` in one statement (Wake38).
- `bne` to the `li r3,1; blr` of the next test: `if (a != 3 || (b = ..) != 0) return 1;`. The tests after it, with a `li; blr` each, are ifs of
  their own (EndsHold).
- Only `bl Random` is marked with #: the copy that the function calls lies before the unit, as the original's file begins in the unit before
  (StormWork.c and StormThink.c are one file). The unit's list of names gives the copy's address.

## Found in 7F3635F0-7F368D70

- Registers follow the declarations, loads the statements: when no order of the initialized declarations gives both, declare without values in
  the order of the registers and assign below in the order of the loads (GullCommands.c: five functions, 6 to 19 words to 0).
- `fmuls f3; ..; fadds f1,f3,f0` where ours has `fmadds` or f1 throughout: the product has a variable of its own, and the sum is the next statement
  (`off = 0.02f * RandomBothWays(); length = off + a / b;`). What the product reads is then loaded again after the call, too.
- Two saved registers swapped around a number that is only handed on: the local has the parameter's type, `u32 name` and not `s32` (fn_7F3642CC).
- `cntlzw; rlwinm. r0,r0,27,26,26`, a test that never holds: `!flags & 0x20` for `!(flags & 0x20)` (AimTargetFindNamed).
- `stb; lbz; cmplwi` instead of `clrlwi.` for a count in a u8 field: `x--; if (x == 0)`, not `if (--x == 0)` (GullWalk).
- `mr r0` missing in a clamp: `if (x > 900) x = 900; else if (x < -900) x = -900; field = x;`, not `?:` (GullLean).
- `extsh r29,r3; mr r3,r29` for an s32 that takes another value later: the function called returns s16 (GullYawAlongWall).

## Found in 7F34C9C4-7F3509AC

- `ble; b; fmr f1,f2; stfs f1`, the larger of two in the register of the first, where ours needs a new one: no locals, the fields are written out
  in each `?:` (`low.y = a[n].y < a[n + 4].y ? a[n].y : a[n + 4].y;`, CranePlaceWalls, 290 words to 0).
- A `b` before a switch's first test: an empty first case (CraneUpdate). Volumes: the (u8) casts that look needless are needed (CraneVolume).

## Found in 7F35D3F8-7F361660

- The first parameter in r31 above every temporary (0x4330, the loop counters), ours below all locals, 218 words: an argument's nested call,
  `f(self, prim, TextureFind(n))`, has a local, `texture = TextureFind(n);`. `void* actor` with a typed copy looks like progress but leaves
  `stw 0x30(r31)` where the game has `stw 0x30(r3)`: then the parameter is typed (WaterfallInit; RoadMakeGround is a like case).
- Floats of a call that are loaded last, through `addi r11`: the f32 parameters stand at the end of the prototype (WaterfallMovePuffs).
- `f32 u; vertex->u = 4096.0f * u;` without a cast gives each conversion its own stack slot (WaterfallMakePuffs).
- Two Vec4s side by side, the later one filled first or the schedule off: `Vec4 places[2]`.
- `0.6f * 100.0f` is 0x42700001, one bit above 60.0f: a "rounding" that is a constant.
- `fadds f0,f0,f30` where ours has f30 first: the constant has a local, `faster = 50.0f; x = self->mSlowest + faster;`.
- An Angles lower on the stack than those of an earlier loop's block: it is declared in a later block of its own.
- `rlwinm g; srwi r` of a color's bytes in this order: written in this order, g first. s32, not u8 (WaterfallMakeDrops).

## Found in 7F368E1C-7F36E3B0

- `slwi; rlwinm` of an index's parts ahead of the first call, where ours takes them apart only at their use: the byte is read anew for each part,
  `column = order[i] % 4; layer = order[i] / 8; row = order[i] / 4 % 2;`. With the byte in a local, a part that is used once moves to its use.
  The parts declared at the function's top, before the local for `self->mFlock`, gave the last registers (GullMakePoints, 58 words to 0).
- `lis; lis; addi; lfs; lwz` of an `s32` global that is turned into a float, the global's address first in ours: the factor stands in the variable first,
  `drift = 0.3f * (1.0f - part * part); drift = lbl_80575900 * drift;` (GullSinkToGoal, 55 words to 0). `drift *= ..` leaves two words.
- `fmuls; fsubs` where ours has `fnmsubs`: a cast ends the contraction, `1.0f - (f32)(4.0f * x)`; a local for the product does too (GullFlyAbout).
- Two saved registers changed: `victim = self->mVictim` declared before `flock = self->mFlock` (GullChase, 28 words to 0).
- `bne` to the block that follows and `beq` past it: `if (a != 16 || a != 0x80000)`, which is always true (GullMoveOn).
- Not solved: in GullGoToPerson two vectors overlap by 12 bytes, at r1+8 and r1+0xC (4 words). Locals of two blocks side by side don't share their place.

## Found in 7F38A200-7F38FDE0

- The epilogue's `lmw` before the last `or r3`: the value goes through a local, `result = a | b << 8 | c << 16; return result;` (fn_7F38A2D4).
  With `subfic; addic; subfe` behind the `lmw`: `if (x != n) { return 1; } return 0;`, not `return x != n;` (fn_7F38BA28).
- `ble .+8; b exit` where ours has one `bgt exit`, at the end of both arms of an `if`: each arm is one `if (a || b || c) { return; }`, not three
  (fn_7F38CA50, 110 words to 0).
- `extsh r3` and sums that are compared with the wrong operand's register: the angles are s16 locals, not casts (fn_7F38B8D4).
- A field that is stored after the others although its pointer was loaded first: `member = work->mStorm;` as a local, the store last in the text.
- `add r3,order,count; addi 1; sth`: `count += order + 1;`, not `count = order + count + 1;` (fn_7F38BF1C).
- `cmplwi rN,0xff` where the game has `cmpwi`: the u8 of the table goes into an s32 local first.
- Three parameters in r27 to r29 below the loop's locals, ours above them: the first one is assigned anew (`place = PlaceZone(place);`), and a
  function that a LOCAL is passed to takes a u32 (fn_7F12D0BC). 700 forms brought nothing until that declaration was right (fn_7F38C304).
- One long function whose registers are all shifted, with `mr r0,r3; ...; mr rN,r0` missing after some calls: each value kept over calls is a variable of its own, not one variable used again (GullFlockMakeGulls: 617 words to 52).
- `add rN,random,side; add rN,table,rN` with side worked out before random: `side = Random2(..) == 0 ? a : b;`, then `table[i] + Random(..) + side`. All
  in one expression gives the same words, but clang calls the two the other way round: WRONG in check.py (GullFlockMakeGulls).

## Found in 7F350A28-7F354B48
- A loop over one thing (`for (i = 0; i < 1; i++)`: `li rN,0`, `mullw` by it, no jump back) can hold the next loop. The sign: the inner loop's constants are loaded before the outer one's calls (fn_7F354680, 139 words to 26 with the order of locals, then 0).
- A saved register numbered below `self` that only holds an address twice: the address is written out twice (`f(scratch + 0x3000); noise = scratch + 0x3000;`), not kept in a local (fn_7F353558).
- `&self->mTarget` written out in one call where the others use the local `target` changes when the next arguments are loaded (fn_7F354234).
- `srawi` for a color's top byte: r, g, b are s32 locals, `color >> 24` and `(color >> 16) & 0xFF` (fn_7F353BA8). `srwi` or `rlwinm`: `(color & 0xFF000000) >> 24` into u8 r, g, b, a (fn_7F3519E0).
- `cntlzw`/`or` without jumps: `(a == NULL) | (b == NULL) | (c == NULL)`.
- An actor's function whose registers are all one off: `void* data` as the parameter and `self = data` among the locals (fn_7F35290C).
- Two loops over the same array: a pointer of its own for each (fn_7F350AB0).

## Found in 7F379204-7F37D658

- `a < b - c || a > b + c` in float registers one off (f3/f2 swapped): `middle = zone->x` and `half` are both locals, middle first (fn_7F379734 and three more).
- `mr r31,r29` before a loop for a value that never changes: a u32 local handed to an s32 parameter inside it (PlaceAway).
- `or r3,r0,r3` after `lmw` in a short function: the result is put in the local first, then returned (PlaceOfZone).
- `add r4,r0,r3; stw 0x60(r4)` for an array in a struct where ours adds 0x60 to the index: the array is cast at the access,
  `((s32*)(void*)state->mBits)[i]` (DogTags.c).
- `stw r3,x(r30); mr r4,r3` between a constructor and ActorLink: `ActorLink(owner, self->x = New(..))`.
- A call to a small copy that isn't the unit's own (`#` on `bl MatrixPlace`): it is another file's extern function with the same code; tools/twins.py names them.
- An s32 parameter that lies among the locals' registers: it is copied into a local (`s32 goal = to;`) (fn_7F379FDC, 36 words to 13).
- `or r3,r0,r3` after the epilogue's `lmw`: the value goes through a local first, `result = a | b << 8 | c << 16; return result;` (PlaceOfZone, 7F377324).
- `bgt .+8; b end` for one of several early returns: two conditions in one if, `if (work->mFlags & A || !(work->mLife > 0)) { return; }` (BoxAdd, 7F3746C8).
- A vertex loop whose saved registers are all moved: the second loop walks with pointers of its own, declared after the counters, and the first loop's
  pointer is declared before the arrays' (WaterFoamMakePrim, 30 words to 0).
- `mr r29,r26` for an inner loop's offset, ours `li r29,0`: an empty loop before it counts with the inner loop's counter (Measure, 7F374A98).
- Two registers in each other's place in the second of two loops: the outer loops have counters of their own, the inner one is declared first (SearchRun, 7F3749E4).
- `fmuls f0,f0,f2` for a half: `(a + b) / 2.0f`; `* 0.5f` and `0.5f *` give the factors the other way round (Middle, 7F376840).

## 7F3596C0-7F35D348 (TagNames, FoamPatches, GradientBox, BubbleStreams, Drip, DripSource)

- A register of an earlier loop used where the game has two: one pointer in two loops was two variables. Splitting `point` and `sprite` put
  12 of 16 saved registers right (BubbleStreamsUpdate). Score such a search by pairs of registers in the wrong order, not by words.
- `a + (b + (c - f()))` with the last sum's operands swapped: the last part in a variable, `s = c - f(); s = b + s;` (TagNamesInit).
- `slwi; mulli 0xc` in place of one `mulli 0x30`: the index has its own variable, `first = next * 4;` (FoamPatchesAdd).
- `f() & g()`: this compiler calls g first, clang f, and check.py says "ours lacks the call". Two locals say the order, and `(b & a)`
  still matches; with one local the operands of `and.` swap (DripUpdate).
- A color's parts in swapped registers: `u32` or `s32` parts, and `(color & 0xFF00) >> 8` beside `color >> 24` (DripSourceMakePrim).
- `x.b = x.a = v` stores a first (BubbleStreamsMakePrim).

## Found in 7F354BF0-7F359560

- Which locals a long loop keeps on the stack: those declared first among the ones used least. Eighteen pointers stepped together matched at once
  with `i, k` and then the pointers in the order of the struct's fields (SpriteBurstInit, 118 words to 0, SpriteBurstUpdate, 213 to 0).
- `rlwinm g; srwi r` of a color's bytes, two words off with `u8`: `s32 a, b, g, r;`, g set first (SpriteBurstMakePrim).
- The address of a global in a saved register one off from ours: no local for it, write `&gChannels[0].mCamera` in both calls (GullDropOnViewInit).
- `lis; addi` of a constant Vec4 before a call that ours moves behind it: a `const Vec4*` local set before the call (GullDropOnViewMakePrim).
- `li r0,1; ... li r0,-1` in a register behind all named locals: `f() * (g() % 2 == 0 ? -1 : 1)` in the expression, no `sign` (FeathersInit, 143 to 0).
- `fcmpu` with the zero second for a truth value made a float: `(f32)(a < b) ? a : b`, without `!= 0.0f` (FeathersUpdate).
- `lbzx` and no `extsb` before a `switch`: the field is u8. The first values of a loop in each other's scratch registers: their order (FeathersUpdate).
- The second of two loops with locals of its own took them in the reverse order of their declarations.

## Found in 7F39AD54-7F39D554

- A result that is converted, scaled and converted back, its constant loaded through an `addi` of its own: a step for each, `now = f(); now -=
  since; time = before + now / 5; time *= 1.5f; return time;` (fn_7F39ADA8, 21 words to 0).
- `clrlwi` by 16 between `addi r0,r3,-22` and `cmplwi r0,1`: `x == 22 || x == 23` on an s16 local, not an s32 (SnakeDiesOfGas).
- A product used by two others, all float registers one off: written out in both, `a * (K * n)` and `b * (K * n)`; a local for it gives other
  registers whatever the order of the declarations (RippleChange, 8 words to 0). The `n++` stands after the loads that follow.
- `li r3,1` ahead of a long switch and `beqlr` all through it: `kind = 1; switch (..) { case ..: kind = 2; break; } return kind;` (SoundKind).

## Found in 7F404A54-7F408DDC

- `(f32)` of a u8 taken from a color comes without `xoris`; with it, the source is `(s32)(color >> 8 & 0xFF)` on a u32 color (SmokeWispsInit).
- A constant inside the bracket is loaded before the one that makes its factor (32, then 255), though the factor is used again later: it is assigned
  inside the expression, `u = column * (32.0f * (pixelU = w / 255.0f)) + left;` (SmokeWispsMakeVertices, with all effects of this kind).
- `fmuls; fadds` with a call between them, no `fmadds`: the product has a local of its own, `width = 31.0f * pixelU; f(width + u);`.
- `li r0,0` for a store and a global's `addi` two places too early before a `mtctr` loop, whatever the order of the statements: an outer loop of one
  turn, `for (k = 0; k < 1; k++)`, around it (EdgeTrailMakeVertices, 4 words to 0).
- `a[i] = a[i - 1]` with `addi r0,i,-1; slwi; add` of its own: the index is in a local, `before = i - 1` (EdgeTrailMove).

## Found in 7F3E567C-7F3E9138 (FlatRings, SceneTrail, DriftTrail, SceneCone, ConePuffs)

- `mr r30,r5` in each case of a message function, not at its top: the parameter is `void* value`, cast to s32 at each call (SceneTrailMessage).
- The smaller of two quotients: `low = ..; high = ..; x = low < high ? low : high;`, one `low` and `high` for r, g and b, no MIN (NewConePuffs).
- `count + (rows - 1)` that ours adds the other way: `pieces = rows - 1; pieces = count + pieces;` (NewConePuffs).
- Saved registers of a loop over a Prim's two buffers: `s32 i` first, then the four pointers in the order of their loads; the counter
  below other locals of the function likewise (FlatRingsMakePrim, FlatRingsStart, 18 words to 0).
- A color's bytes: `s32` parts with `color >> 8 & 0xFF` where `u8` and `u32` parts give other registers (FlatRingsMove).
- A struct copied in an if/else over a second copy on the stack: `Vec4* begin = &from; *begin = ..` (ConePuffsStart).
- `(low + (high - low) * Random01()) * EffectSpeed()` matches, but clang calls Random01 first. `speed = EffectSpeed(); growth = low + ..;
  x += growth * speed;` matches and says the order; without `growth` one word differs (ConePuffsMove).

## Found in 7F408EA8-7F40CE1C

- Addresses of local arrays kept in registers over a loop (`addi r31,r1,0x78` before it, `add r3,r31,r25` inside), where ours makes them anew in
  each turn: the arrays have one more dimension, of 1, and the loop stands in another of one turn: `for (k = 0; k < 1; k++)` around
  `corners[k][i]` (BloodSheetUpdate: 375 words to 0). Pointer variables for the arrays come close but take other registers in short loops.
  The same outer loop moves `li i,0` behind the stores before it (BloodSheetMakeVertices).
- `fmr f1,f0; b` for `return 0.0f` before `bl sqrtf`, no copies after it: `square = sqrtf(square); return square;` (VectorLength).
- `clrlwi r3,r3,16` of a u16 result that is only returned: it went through an s32 (RandomDegrees).
- `li r8,0; stw r8; mr r6,r8`, a zero copied where ours loads it twice: both are elements of `s32 alphas[2]`, each set by a statement of its own
  (`alphas[0] = 0; alphas[1] = 0;`, BloodSpatterUpdate 10 words to 0; its neighbor BloodSheet keeps such an array). It doesn't explain the same
  sign in RingsMove and ArcSparksDraw.
- `0.5f + 2048.0f * f() / PI` loads the 0.5 last; with the call's result in a variable of its own it is loaded first (BloodSpatterPlace).

## Found in 7F39D640-7F3A25B8 (MerylMoves)
- `distance > length ? 1 : 2` gives `subfc; srwi; subfe; addi 2`, `distance <= length ? 2 : 1` gives `srawi; subfc; adde; addi 1` (MerylLookForSnake).
- `cmpwi; li 0x3e; ble; li 0x3f` right after a call: the result in a local first, `away = f(); motion = A; if (away > N) motion = B;`. With the
  call in the `if` the first `li` comes before it, `?:` counts (MerylStaggers).
- `extsh r0,r3; stw r0; mr r30,r0`: `yaw = self->mYaw = f();` with an `s16 f()`; two statements give 81 words (MerylLookForSnake).
- `beq .+8; b end` for the second of two calls: `if (a(self) || b(self)) return;`; two ifs give `bne end` (MerylPlaysScene).

## Found in 7F3DD7A4-7F3E11F0 (LightTrail, TurningRings, EffectTables, GrowingRings, TwinEffect)

- One result of `fctiwz` stored twice, each time through a stack slot of its own: the float goes to the u8 without a cast, `v[0].r = r * dark; ..
  v[2].r = r * dark;`. With `(s32)` in between the slot is shared and the frame smaller (TurningRingsDraw).
- `lwz r4,0x78; stw 0x7c; lwz r0,0x7c` around the first of several maxima: `most = self->mRed;` stands before the line that stores the next color (NewTwinEffect).
- `fmuls f1,f2,f1` for `(a + b) / 2.0f`, and `fmadds f,x,h,h`: `x / 2.0f + 0.5f` (LightTrailAdd).
- 57 to 60 words in a caller after a header got the parameters in another order, though the function itself matches in every order: try the places of the
  floats against the caller (NewGrowingRings in FootSplash).
- Not solved: a Vec4 on the stack whose w is never set is copied in a loop; the game loads the w anew each time, ours takes it out of the loop, and a saved
  register with it (GrowingRingsAdd; TurningRingsAdd, there also x and z of a Vec4 set before the loop). It stops when the vector's address goes to a
  function or w is written in the loop, but the game does neither. About 45 forms.
- Four stack slots of conversions in LightTrailDraw, 14 words to 0: the sprite is written in a loop of one turn, as in HeadlightDraw (below).
- Perhaps one cause for seven leftovers (GrowingRingsAdd, TurningRingsAdd, SceneWavesPlace, ScreenCopySetCorners, ScreenHazeInit, less surely
  RushSparksStart and CaterpillarTrackSetUp): the game treats a local Vec4 as if a store through a pointer could change it, so its loads stay behind
  stores and inside loops. Ours does that only when the local's address goes into memory or to a call. What in the source does it isn't known.

## Found in 7F400224-7F404954

- `li r31,0` before `if (p != NULL) { Free(p); p = NULL; }` and a second `li r0,0` for the next field: a loop of one turn over an array of
  one, `for (i = 0; i < 1; i++)`; its constant moves out of the loop (HeatTrailFreeCloud, 11 words to 0).
- Reads through a pointer that ours moves ahead of the stores to a local vector: the parameter isn't `const` (HeatTrailAddSparks).
- `fmuls f1,f1,f0` with a constant factor last, and its load late: a step of its own, `fade = a * b; fade *= -1.0f;` (HeatTrailAddSparks,
  20 words to 0). `x * -1.0f` in the argument puts the constant first.
- `fcmpo; blt` to the else part, no `cror`: `if (!(ABS(x) < 0.0001f))`, not `>=` (HeatTrailFrame, 164 words to 0).
- `fmuls` by 0.001953125 with the constant second: `x /= 512.0f` (HeatTrailDraw).
- prim->mBuffer and a pointer in each other's registers: `buffer = self->mPrim->mBuffer` in a local, used for both sets (GlowTail, PlacedGlowFrame).
- `*(Vec4*)start = *at` into an `f32 start[4]`: gives the float registers that a Vec4 local doesn't (GlowTail).

## Found in 7F3E1520-7F3E5470 (ShadePuffs, ShadeBeam, Headlight, SpriteFountain)

- Locals in f29, f28, above the constants (f24..f27) that a loop keeps in registers: they are no locals. The expression, `2048.0f * yaw / PI + ..`,
  stands inside the loop and the compiler takes it out (SpriteFountainMakeNew, 29 words to 1).
- `fmadds` with its two factors changed about, one of them 1 or -1: the choice is in the expression, `(f() < 0.5f ? 1 : -1) * (..)`, no local.
- Constants 0 and 1 above the other constants, 41 words: the locals that a table gives are set right before their use, behind the struct copy,
  not at the top of the loop's body (ShadePuffsMakeNew).
- Conversions with stack places of their own where the game uses the earlier ones again: the vertex is written in a loop of one turn,
  `for (k = 0; k < 1; k++)` (HeadlightDraw, 14 words to 0).
- `li r0,b; cmpw a,b; bge; mr r0,a` for a minimum: both sides in locals first, `down < up ? down : up`; a macro gives two branches (NewSpriteFountain).

## Found in 7F3D0554-7F3D468C (DownwashGust, SparkStreaks, RushSparks, SparkSource, DriftSmoke, SmokeRows, ScreenCopy, CaterpillarTrack)

- `extsh.` straight on the `lha`, and loads mixed with a constant struct's at a function's start: the `Angles*` parameter isn't `const`
  (SparkStreaksStart 169 words to 0, SparkDotsStart 173 to 0).
- Addresses of `points[n]`, `points[n - 2]` each worked out anew, no `-0x20(rN)`: `*(Vec4*)&points[n - 2]` (CaterpillarTrackAdd, 140 words to 4;
  the 4 were prim->mBuffer, which wants a local).
- The initializer of a local Vec4 stays although it is overwritten before its use: it is read as `*(Vec4*)&place` (CaterpillarTrackSetUp, 117 to 2).
- A dead matrix copy stays on the stack: its fields are written as `((f32*)&matrix)[12]` (RushSparksStart).
- Two loops in two cases, `self` and the counter in each other's registers: each loop has a counter of its own, `case 0: { s32 i; ..}` (SmokeRowsMessage).
- `fneg f1` stored only after the second struct copy: copy both structs first, then change both (SmokeRowsUpdate).
- Local arrays that are set in one order and lie on the stack in another: those up to 32 bytes lie apart, below the larger ones (ScreenCopyDraw).
- `li r6` for the counter and r7 for the pointer: the counter is declared before the initialized pointer (CaterpillarTrackClear).
- x, y, z in r31-r29: fields of a local `Angles` set one by one, not three s16 (RushSparksStart).
- `PI + (PI / 4 * Random01() - 3 * PI / 16)` in one expression, no local (DriftPuffStart, 27 to 0). `PI / 18.0f` is one bit off `10.0f * (PI / 180.0f)`.
- `clrlwi` of a parameter in the callee while the caller passes the whole word: an s32 parameter and `u8 full = alpha;` (DownwashGustShow).
- Not solved: ScreenCopySetCorners, 4 words: a load that ours moves over a store. Only `volatile` on both sides gives it, and nothing else speaks for that.
  RushSparksStart, 3 words, one `stfs` two places early, about 1000 forms. CaterpillarTrackSetUp, 2 words, two `addi` changed about, about 130 forms.

## Found in 7F3E9388-7F3ED82C (puff source, hot spot, aurora)

- Constants loaded in another order before a loop, one of them through an extra `addi`: the value is computed inside the inner loop, at the calls
  that use it, and the compiler moves it out itself (PuffSourceEmit 328 words to 2, `MatrixTurnXTo(&way, &way, RADIANS(pitch))`).
- `mr r6,r0` of a value that several sums use first: the expression is written out in each sum (`self->mRed + (self->mRange >> 1)`), only the
  later, changed copy is a local (CurtainFlicker 177 words to 0).
- The converted int stands on the right in `fmuls f2,f3,f2` although its random number was taken first: `(40.0f * R + 40.0f) * (R < 0.5f ? 1 : -1)`
  in one expression; the call on the right runs first (AuroraMake). `part = ...; part * sign` with `sign` set before does it in PuffSourceEmit.
- Inner and outer counter have changed registers, and no order of declarations helps: the outer loop goes on using the `i` of the loops before
  it, the inner one has its own (AuroraMake 14 words to 3).
- `add r24,r5,r0; add r24,gap,r24`: `end = begin + (gap + n * 2)`, which the compiler sorts anew (AuroraMake).
- Whole structs filled and never read stay on the stack when they are written through casts: `((Vec4*)&at)[3] = ...; *(Vec4*)&first = ...;`
  (AuroraDraw 333 words to 20, the rest was where `fold = 0` stands).
- `fmuls f0,x,c` against `fmuls f0,c,x`: `x / 32.0f / 4.0f` against `x * 0.03125f * 0.25f` (AuroraFill); an own `/ 4.0f` also moves the load.
- Not solved: `groups - 1` computed before `count` is added (NewPuffSource, 2 words), about 100 ways tried; `li r3,-1` before the inner loop of
  HotSpotDraw, where ours is in it (6 words).
- Two alike values of one function that no order of declarations puts right are a small array that never reaches the stack: pitch and yaw as
  `s32 angles[2]` (PuffSourceEmit, 2 words to 0). The review of 7F3E9388-7F40CE1C found it, there and in BloodSpatterUpdate below.
- Values of a call's arguments that sit in registers between the hoisted constants, in the order of the arguments from the last to the first: they
  were never locals, `Add(..., 2.0f * PI * Random01(), 0.17f * Random01() - 0.09f, ...)` (JetBurstFrame).
- `rlwinm r4,rC,24,24,31; ... stb r4` where ours takes a new register and moves `mr r4` up: `self->g = color >> 8 & 0xFF` with the mask written
  out, though it changes nothing (RibbonInit, RollInit).
- `addic. ; subfe r3,r0,r0; lmw` for 0 or -1: `if (!Make(self)) { return -1; } return 0;`; with `? 0 : -1` the `lmw` moves up (RollInit).
- A long function that differs only at its start and in registers: all orders of its first four to seven statements with variants.py take
  seconds, and did it three times (DropsFrame, RibbonFrame, JetDraw).
- `fctiwz` of 0.0f for an s16 parameter: an f32 local set to 0.0f just before the call (RollFrame).

## Found in 7F3D483C-7F3D94D0 (GustFog, GustSmoke, SceneGust, SceneWaves, ScenePrints, FeatherStream)

- A loop with `b` to its test though it begins at 0, or an index multiplied out anew before each inner loop (`slwi r4,r9,4`) and constants
  loaded without an `addi` of their own: the two counters are set in one chain in the `for`. `for (row = n = 0; ...)` gives the `b`
  (SceneWavesDraw), `for (n = i = 0; ...)` the `slwi` (half of SceneWavesPlace); separate statements or a comma give neither.
- Three corners store a color's byte from the parameter and the last from a register of its own (`clrlwi r12` at the top): the parts are
  s32 locals set with (u8) casts, and the order they are set in (a, b, g, r) counts as much as their declarations (ScenePrintSetUp).
- `mullw r0,r3,r18` and not `r0,r18,r3` for a call's result times a sign: the sign's `? :` stands in the product, before the call
  (FeathersInit).
- A place taken out of a matrix, kept on the stack and put back (`stfs` ... `lfs`) where ours holds it in f29 to f31: written and read
  through a pointer to the local (FeathersUpdate). `x->z = x->y = x->x = 0.0f` through a pointer also keeps a Matrix that nobody reads.
- Arrays of Vec4 with starting values 8 bytes too low in the frame: `__attribute__((aligned(16)))` on them (ScenePrintPlace).
- A message function without `mr` of its first parameter: that parameter has its real type; with `void* data` and a local there is a copy,
  unless the default calls ActorDefaultMessage(data, ...) (SceneWavesMessage, ScenePrintsMessage).
- Not solved: two Vec4 locals copied to and fro in a loop are read again from the stack each time; ours takes z and w out of the loop.
  volatile gives the size, but another order (SceneWavesPlace).

## Found in 7F3F1D80-7F3F689C (scene streaks, charge, rings, spark fountain)

- `lfs` of a copied Vec4's fields one slot later, among the `stw` of the next copy: the fields are read as `((Vec*)&from)->x` (ChargeMoveBalls, 4 words to 0;
  a copy as four ints does it as well).
- `addi r3,r1,..` before the `addze` of a signed division: `self->r = color & 0xFF` with the mask written out (FountainInit, 5 words to 0; a third case).
- A constant loaded before anything else: the assignment stands inside the division, `-16.0f / (frames = 15.0f / time)` (ShootFrame).
- One `addi` too many for the constant at a function's start: `time = FrameTime();` first, `step = 8.0f * time;` after the first struct copy
  (RingsMove, 520 words to 184).
- A value in f31, above the hoisted constants: it isn't a local but part of the expression (`.. * sinf(..) + (12.0f * Random01() - 6.0f)`, RingsMove 29 words to 8).
  Two random numbers in one expression run in another order with clang, though: check.py calls it WRONG unless the function matches, so it has locals.
- Not solved: `li r29,0; mr r27,r29` for `count = 0; for (n = 0; ..)` where ours has two `li` (RingsMove, ArcSparksDraw), about 250 forms.

## Found in 7F3FBB20-7F40012C (BlastCloud, ChargeBeam, BeamTarget, ArcSparks)

- The registers of hoisted constants turned round in some of the loops (f21 to f24, 41 words, no order of declarations helps): the second product
  goes through a local that a later loop uses as well, `reach = mSize * (..); length = time * reach;` (BlastCloudFrame to 0).
- Constants before a loop loaded factor first, then the zero: `growth.y = growth.x = 10.0f * ..` stands before `pull.x = 0.0f; ...`. `stfs x; stfs y`
  of one value is `size.y = size.x = v` (BlastCloudFrame, 700 words to 41).
- A frame 0x10 too large for ours, the second `fctiwz` with a slot of its own: the conversion is written in both branches, each with its whole
  expression; a shared f32 local joins the slots (ChargeBeamChargeFrame).
- `li r6,2; stb r7` where ours stores first, a and b in changed registers: every part of the color with its mask, `color >> 16 & 0xFF`
  (ArcSparksInit, 5 words to 0; the same as in FountainInit).
- `divwu; srawi; addze` after the first Random, not before it: `spread / 2` is written out in both sums, spread is `s32 = (s16)(..)`
  (ArcSparksFrame, 10 words to 0).
- `fmuls f0,f0,f2` for a middle: `(a + b) / 2.0f`; both `0.5f * (a + b)` and `(a + b) * 0.5f` give `f0,f2,f0` (ArcSparksDraw).
- `*to = sList[i].mRow[3]` with `add r5,base,index` first: a local pointer to the element (BeamTargetPlace).
- check.py reaches only the early returns of a phase's function with `void* data`, because it can't fill it: with `ChargeBeam* self` and a cast in the
  PhaseFuncs table it runs all of it (ChargeBeamFrame, 8% to 100%).
- `#` on an `addi` whose text is the same: a constant one bit off. 50 degrees are `50.0f / 180.0f * PI` (3F5F66F4), not `50.0f * PI / 180.0f`
  (3F5F66F3); check.py calls that only "rounding" (ArcSparksDraw).
- Not solved: ArcSparksDraw matches but for `li r29,0; mr r27,r29` (3 words) with its random numbers inside the expressions, 29 words with them in
  locals, as it stands because of clang's order. ChargeBeamFrame: registers only.

## Results that are s16

- VecYaw, VecPitch and YawTo return s16, not s32 (their own code is the same for both). The caller's `extsh rN,r3` straight into a saved register is
  the sign: an s32 local with a plain call. `s32 x = (s16)f()` with an s32 result makes `extsh r0,r3; mr rN,r0`, an s16 local no `extsh` at all until
  its use. A wrong result type bends the callers: 31 of them had s16 locals, helper variables or casts that weren't needed, and PanelAct, MantisDie,
  AnglesTo, SwarmAim, GullYawAlongWall and fn_7F379FDC had been given up.
- When only registers or one `mr` resist hundreds of forms, doubt the declarations of the functions called before the text: change the sign or width of
  each parameter and result in a scratch copy, and look at the other callers.
- AngleWay, AngleBetween and AngleFromTo do return s32: with s16 some 160 callers change.

## Found in 7F395C20-7F39AD00

- The first two locals below the parameters' registers although the game has the parameters lower: `void* actor` and `u32 maps` are copied into a
  typed local and an `s32` declared after two others (PutFigureInit, 120 words to 2).
- `mr rN,r3; clrlwi. r0,r3,16` and `clrlwi` again at each later use: a `u16` local that takes the result of a `u16` function. An `s32` with a cast
  keeps the narrowed value in one register. fn_8004F994 and fn_7F3981E8 return `u16`; fn_80050158, fn_800501FC and fn_7F16E180 take one.
- `mr r5,r30; clrlwi r3,r3,16` before a call: the `u16` result stood in a `u16` local first; as a nested call the `clrlwi` comes first (fn_7F397FF4).
- `lfs f1; lfs f2` before the other arguments' `li`: the floats stand before them in the prototype (fn_80050098).
- `cmpw k; beq end; bge ..; b end` for cases that do nothing: empty `case`s are nodes of a switch's tree like any other, and so are the gaps
  between them. Their number moves the middle: try sets of them until the constants compared come in the game's order (SoundCommand).
- `rlwinm.; beq +8; b end`: a `switch` with one `case 0` (SoundCommand, MusicStep).
- `lis; lis; addi; lwz r3,0(r3); stw r3` where ours has `lwz r0,lo(r4)`: the function returns what it stores, `return sSaved = sGoal;` (fn_7F39991C).
- A load, its store, then the next load into the same r0, where ours loads all first: the struct stored to is `volatile` (MusicStatus).
- `stw` at `+4`, then at `+0`: `a[0] = a[1] = 0;`.
- `li r3,k` first, then `li r3,n; blr` in each case: a local that begins with k and is returned at the end; `return n;` in the cases puts it last.
- A `b` that nothing reaches behind an `if`: a loop of one turn that a `break` leaves (MusicVolumes, 2 places, to 0).
- Two loops over the same table: a counter of its own in each block, `s32 n` (MusicStep, 21 words to 8). Still open there: the order in which 0 and
  the constants are loaded before the two loops, about 360 forms.
- A 64-bit or 32-bit constant printed with seven digits can be a neighbor: 1.570796 is 3FC90FD8, the game has 3FC90FDB, 1.5707964.

## Found in the review of 7F34C9C4-7F36E3B0

- One piece of one: many effects are written for several pieces and have one, so a loop of one turn stands around the loop over the points, not
  before it. Signs: a constant that stays inside `for (i = 0; i < 1; i++)` behind a call (an outer loop keeps its constants, an innermost one
  loses them; GullDropOnGroundMakePrim, GullDropOnGroundMakeUnder); loads before a memcpy in another order than any order of the statements gives
  (FoamPatchesUpdate, all 720 failed, the twin PointWakeUpdate has the outer loop). Look at the twin's loops first.
- A color's bytes in rising registers though they are set r, g, b: they are taken in the inner loop, `sprite->r = color >> 24`, and the
  compiler moves them out (BubbleStreamsMakePrim).
- `rlwinm; srawi; clrlwi` for g beside `rlwinm; mr` for b: all four parts with a mask on an s32, `(color & 0xFF00) >> 8`, into u8 locals. And
  `li r0,0x1000` one place earlier: the float before it is stored without a cast (GradientBoxMakeSides).
- Two results of a mix in other float registers: the mix goes back into the locals of the second vector, `bx = rest * ax + part * bx;`, then all four
  are stored (TurnMix).
- `others` read from `mPoints[(n + 1) % 2]` before `points`, and `alpha`, `random`, `old`, `count` in the blocks that use them: BubbleStreamsUpdate
  30 words to 8. Not solved: alpha in r20 and count in r23, ours the other way round (some 40,000 forms).
- Not solved: `li r5,0; li r0,0x20; mr r6,r5` (DripSourceUpdate). A loop of one turn around the second loop gives exactly this `li; mr`, but
  only with `if (i >= n) {0} else {..}` the game's registers, and then the branch is turned round (5 words).

## Found in 7F41AC8C-7F41BD00 (SceneDust, DustCloud, SceneBodyDouble)

- `rlwinm g; rlwinm b` of a color's parts between loads, ours b first: shift and then mask, `g << 8 & 0xFF00`, `b << 16 & 0xFF0000`, not
  `(g & 0xFF) << 8`. Both have to be written so; one alone changes nothing (SceneDustMessage, 4 words to 0).
- `lwz r7; lwz r8` of a call's integers behind the `lfs f1` to `f5`: they stand behind those floats in the prototype. The callee and the callers with
  constants match with either order (NewDustCloud in C4Wall.c); only a caller that loads its arguments shows it.

## Found in 7F412CA8-7F416C0C (puff trails, ScreenLens, CloudBlast, FlatSquare, CloudImpact)

- `rlwinm` of g's byte before b's where ours has b first, in a color that is added up in its field: shift, then mask, `color += g << 8 & 0xFF00;`, not
  `(g & 0xFF) << 8` (SmokePuffTrailMessage, SceneCloudBlastMessage, SceneFlatSquareMessage: 3, 6 and 4 words to 0).
- A field loaded once for two sums, `f32 speed = self->mSpeed; f32 least = 15.0f * speed;` ahead of a list of assignments: the constant 15 then comes first
  in .rodata, and that order tells it (FirePuffTrailSetCloud, 41 words to 0).
- Float registers rotated in a color turned round (`0.1f * most + (most - r)`): the alpha, though it is converted alone, is set before r, g and b
  (FlatSquareMakePrim; set after b it is 19 words off).
- `corners[1][4]` in a loop of one turn for two arrays whose addresses stay in registers, here too (FlatSquarePlace, 43 words to 0).

## Found in 7F438918-7F43C71C (LoneGuardActs, LoneGuardGun)

- `addi r3; extsh r0,r3; sth r3; cmpwi r0` on an s16 counter: `if (++self->mCount == 64)`. With a local, `count = self->mCount + 1; self->mCount = count;`,
  it is `addi r0; extsh r3,r0; sth r0; cmpwi r3`; `self->mCount++; if (self->mCount == 64)` loads it again.
- `li r4,0xc; clrlwi.; beq; li r4,0xb` in the middle of a call's arguments: a ternary between two enum constants. Plain 11 and 12 become `neg; addi`, and
  a local with an `if` puts the other arguments behind the test (fn_7F43A228, fn_7F43A3A8).
- `slwi; addi -0x10; mr; add` in front of a loop from the last message to the first: `mMessages + count - 1`, not `&mMessages[count - 1]`, and a counter
  of its own for the loop, `for (left = count; ...)`, declared after the pointer (LoneReadMessages).
- `stfs x; stfs z; stfs y` of a Vec4 filled in by hand: the statements stood in that order (x, z, y), here twice, next to one in the order x, y, z.

## Found in 7F442808-7F447888

- `mr r26,r27` of a pointer just made, later uses divided between the two, and hundreds of words off: `&self->mControls[i].mControl.mPosition`
  is written out in some calls although a local `control` holds the address (six functions of WolfDogsActs). A local for both leaves no copy.
- `lwzx r6,r26,r28` / `lhax r0,r22,r25` with `addi r28,r6,0x4f0` made at the top: a local pointer (`Body* body = &self->mBodies[i]`) to it.
- Two `mulli` at the top with each other's registers, no order of the declarations helps: the locals are set by statements, the one used
  last first (fn_7F442D00, fn_7F4467E4).
- `add r9,r0,r27` where ours has `add r9,r27,r0`: `x = x + 16 + i * 4`, not `x += i * 4 + 16` (fn_7F444100).
- A map kept in the wrong register or `cmplw` for `cmpw` of places: maps are u32, places s32, each result in a local of its own.

## Found in 7F455104-7F45905C (PointMark, StreakMath, FlowStrip, ShotFlash, ShotTracers, PuffSpray, FineSpray)

- A loop over a struct's arrays that walks a pointer per array (`addi` for each before the loop, `addi` for each at its end): write those pointers,
  declared in the order of their registers, set in the order of the first `addi`s, and put the `++` at the end in the order of the last ones
  (PuffSprayUpdate, FineSprayUpdate: 220 to 232 words to 0).
- The bytes of a packed color as floats: `(color & 0xFF0000) >> 16`, not `color >> 16 & 0xFF` (ColorToFloats, 11 words to 0).
- `x *= 0.75f` on a u8 is not `x = 0.75f * x`: the operands change places (FlowStripUpdate).
- `fmuls; fadds` where ours becomes one `fmadds`: the product has a local of its own (ShotTracersUpdate).
- check.py's "memory ... game 0x4000000, ours 0x1000000" on a function that matches, a state byte next to an alpha: the float was out of a u8's range.
  `sprite->a = (s32)(old->a + 64.0f * step)` gives the same words, and clang then agrees (ShotFlashUpdate).

## Found in 7F430044-7F434024 (FuelTanks, HindWreck, BlastDrum, ScriptPlume, DeskFigure, OneUp, AlertLight)

- The script's name in a saved register above the locals of an init: the parameter is u32, fn_7F022FB4 takes an s32 (TanksInit, DrumInit). The other
  parameters stay s32; the inits of HindWreck, DeskFigure match with s32.
- A loop's counter one register too low or high though no order in its block helps: a variable of another loop's body (`s32 distance`) is declared at the
  function's top, before the counters (DrumUpdate, 6 words to 0; each of the two first loops has a counter of its own).
- `nor r6,r3,r3` before a global's index is loaded: the mask is a local, `s32 others = ~MapBit(1); gJoinedMaps[gShownGrounds] &= others;`.
- The element's address made after the first call in a loop's body: `pieces[i].mControl...` written out, no local pointer (TanksInit, DrumUpdate).
- `lfs; fmadds f0,f1,f0,f0` with one 0.5 for both: `x / 2.0f + 0.5f`, not `x * 0.5f + 0.5f` (WreckUpdate).
- `lfs f0,4(rB); addi r4,rB,0x10` before a loop over the other seven: `lowest = points->y; point = points + 1;` with two pointers (FigureHeight).

## Found in 7F416D44-7F41ABE0 (SpikeFlash, SceneImpact, FireWall, SmokeSpout, FireSpout, ActorGroup, BodyLenses)

- A color's bytes added up into a field: `color += g << 8 & 0xFF00; color += b << 16 & 0xFF0000; color += a << 24;`, alpha without a mask
  (`SCENE_COLOR_SET` in Game/SceneColor.h; the messages of SpikeFlash, SmokeSpout and FireSpout).
- Integers of a call loaded in another order than ours: the order of the callee's parameters, seen only by a caller that loads them
  (NewCloudImpact takes `kind` before `time`; SceneImpactMessage).
- Registers off through two loops that each make an actor: one variable at the function's top for both (FireWallMake, 45 words to 0).
- Not solved: loads and stores of a local array's x, y, z strictly in turn, ours loads y before it stores x (SpikeFlashInit, SpikeFlashSmallInit,
  7 words each). With the array in one struct with an Angles that goes to a call the order is right, but then the array's address is 8 off (7 words
  again). About 100 forms.

## Found in 7F459134-7F45C98C (SceneGlitter, SceneMissile, SceneRibbon, SceneFlame, SceneSpurt)

- `lwz r22,0xb8(r3)` for several arrays first, then `add r22,r22,r16` for each: `point = prim->mPoints[0];` for all, then `point += i;`
  (SceneGlitterAdd, 9 words to 0).
- `add rA,self,i*4` once at the top of a loop's body, then `lfs 0xa5c(rA)`, `0xe5c(rA)` in all branches: pointers to the elements set there,
  `alpha = &self->mAlpha[i];`, though the other arrays of the same step are still written `self->mFade[i]` (SceneGlitterUpdate, 209 words to 0).
- One pointer more than there are registers: of two locals used equally often (a counter, a walking pointer) the one declared later stays in a register,
  the other goes on the stack (`spin` before `i` in SceneFlameUpdate). A wrong choice also adds an instruction, so all after it counts as wrong.
- `lwz` of eight pointers of two Prims: the order of their loads follows the order of the statements; now, new, before, before of one Prim after
  the other. Only the right order gave the right registers for the addresses (SceneFlameUpdate, 49 words to 11).
- `lis; addi; lfs 0(r)` beside `lis; lfs lo(r)` for constants in a list of products: the order of the statements decides which constant gets the
  short form (size, appear, change, fade, grow in SceneFlameUpdate).
- `li r0,-5; or`: the game's own mistake, `orders |= ~kLeaves` where `&=` is meant (SceneMissileUpdate).

## Found in 7F4340AC-7F4385AC (ZoneShade, LoneGuard)
- Two boxes for a wall, eight `stw` with the y and w of both first and the second one's address in a saved register: `s32 box[2][4]
  __attribute__((aligned(16)))`, filled by statements in just that order, `box[1]` in the call (LoneInitWall; an initializer list copies from data).
- `extsh. r4,r5` beside `mtctr r5` for a loop's count: `s16 count = patrol->mCount; if (count < 0)`, or an s32 tested as `(s16)count`. The counters'
  registers wanted the point's pointer declared after `i, k` (LoneInitWays).
- An angle's arc tangents with `fmr f3,f1; fdivs; fdivs; fmr f30,f3`: sine and cosine have variables of their own, x, y, z others; two
  variables used again for both need one saved register more (LoneMatrixAngles).
- `li r0,0; b; li r0,0xc` for a part's index: plain if/else, and the whole path `SnakeActorPtr->mObject->mParts[part].mMatrix.mRow[3].x` written out
  for each field (LoneAimAtSnake; `?:` 82 words, a pointer to the part 44).
- `rlwinm r0,r0,0,0x1f,0x1d` is `&= ~2`, not `~1`: match.py's "1 words" was a real mistake.
- A target's function takes `void* data` and copies it, `LoneGuard* self = data;`: with the type in the parameter `li r4` comes before `mr r3`
  in the first call (LoneHit).
- A loop over a script's values, `bl; cmplwi; beq end; cmpwi i,n; beq end; ...; b`: `for (;;)` with two breaks. `while ((at = ScriptMore()) != NULL)`
  is turned round.
- `s16 bits = point->w;`, and the detail only where it is asked for, `else if ((s16)POINT_DETAIL(bits) == 4)`: a local for it is worked out
  before the first test (fn_7F437E7C).
- `(s32)(status64 & 0x200000) != gState->x`, the status read first and on the left of `cmpw`: both sides are locals, `s32 was = ..; s32 now = ..;`
  (fn_7F435EA8, 1 word to 0).
- self and time in each other's saved registers, all else right: one value more that leaves no instruction. `POINT_YAW((s16)point->w)` for `(s32)`:
  the mask swallows the `extsh` (fn_7F438054, 22 words to 0).

## Found in 7F448018-7F44C554 (WolfDogsThink)

- The base address and `control` in each other's saved registers: `self->mControls[i].mControl.` written out at some of the uses only; random
  subsets through variants.py found which (fn_7F4485A4, 20 words to 0).
- One `i` for all loops of a function, not i and k; `found = 0` as a statement, not an initializer (WolfDogsUpdate, 12 words to 0).
- `ZoneAt(PlaceMap(next), PlaceZone(next))` nested, no local for the zone (240 words to 0). clang calls the two in the other order, so check.py
  remarks on a function that matches.
- The compiler's own loop counters above our variables (r31-r21, r20-r14) and ours the other way round, 310 words: one `s32` local handed to
  a parameter that is u32. `u32 bit = MapBit(..)`, as its callee has it, and all is right (WolfDogsInit). Found by leaving out one statement
  after the other and looking which one turns the registers round: a quick search for any function that is right but for its registers.

## Found in 7F42B80C-7F42FF94 (ChainBlast, HindEnding, Hopper, FloatingCrate)

- Saved registers of loops over arrays in the struct: each element's address written out in full at every use (`&self->mPieces[i].mControl`,
  `&self->mPieceBodies[i]`), no local pointer (EndingUpdate, 37 words to 0; BlastInit, with one `i` for all loops; BlastUpdate, 30 to 14).
- `cntlzw; srwi 5` in the wrong saved register around `n = flag == 0`: `n = flag ? 0 : 1` gives the same instructions with the game's
  registers (BlastUpdate, 14 words to 0).
- `mr` of the name before each of several calls of fn_7F022FB4: the Init's own parameter is `u32 name`, the function's stays s32 (BlastInit).
- `fmuls; fadds` where ours contracts to `fmadds`: the product goes into a local that is used twice, once as `-dx + x`, product first in the
  sum: `places[0].x = dx + at.x; places[2].x = -dx + at.x` (CrateHit). `at.x + dx` still contracts.
- `addi r3,r28,0x30; ..; mr r31,r3` at the top: `sList[n] = &self->mControl;` written out, `control = &self->mControl;` only after it (CrateInit).
- `addi r29,r1,0x18; mr r5,r29` for the second of two s32[4] ends of a wall: one array, `s32 ends[2][4]` (CratePush, CrateInit).
- `fneg; fmuls 0.5`, the constant loaded first: `-y / 2.0f`, not `-y * 0.5f` (HopperUpdate).
- A float global read through a saved base after a call that had it as an argument: the local `point` is also what the call gets (HopperDepth).
- `a >= b ? step : -step` added to a float: the old places go into locals `atX`, `atZ` first, both read before the first comparison (CratePush).

## Found in 7F43C71C-7F4420F8 (OtaconVisit, CaveWay, WolfDogs)

- Saved registers of a long act that is right but for registers: a call in it gets `&self->mControls[i].mControl.mPosition` written out, though the
  local `control` is at hand; the instructions are the same (fn_7F441938, 85 words to 9; fn_7F4420F8, 54 words to 0 with the next line).
- `lfs` of a constant one place too early before `fctiwz; sth`: `from.x = position.x` without the cast `(s32)` (the same two functions).
- `clrlwi` of two parameters in the wrong order: `a %= 4096u; b %= 4096u;`, not `&= 0xFFF` (fn_7F43DA60).
- A loop over parts with only registers wrong: the pointer of the loop and the one used before and after it are locals of the function's top,
  the latter declared before the vectors (fn_7F4406B8, 25 words to 0).
- The result of fn_7F1029CC in the register of a value that is dead by then: a local of its own, declared next to that value, before `goal` (CaveWayTurn).

## Found in 7F41BDE8-7F421924 (MovieDecoder, MovieMemory, the movies' VP3.1 decoder Lib/Vp3*)

- This library has options of its own: `-O4,p -opt nopeephole,noschedule -inline off -sdata 0 -sdata2 0`, no `-use_lmw_stmw` (in each unit's .json). Signs: calls of
  _savegpr_N / _restgpr_N, `clrlwi` and then `cmplwi` with 0, `lis; addi; lwz 0(r)` for a global.
- A field stored and used at once without a reload: `word >> (left = 31)`, `word >> --left` (Vp3ReadBit, Vp3ReadBits).
- `stw r3; mr r30, r3` after a call is `next = *at = f();`, the other order is `*at = next = f();` (MakeTree).
- `clrlwi` missing after `x == 1 ? 0 : 1` into a u8: `(u8)0 : (u8)1` (NextShort).
- `x / 2` and `x >> 1` of an unsigned aren't the same expression to it: written both ways, the shift is there twice (FindPixels).
- The order `divwu; srwi; mullw`: the quotient is a local of its own (ReadModes). `place = order[i]; table[place] = k[i];` for the index loaded first (MakeTables).
- A row of loops where only the registers of counter and pointer change from loop to loop: each loop has its own, in a block (FindPixels).
- `row = superRow * 4` rather than a second counter `+= 4`: the compiler makes that counter itself and it gets another register (MapPlane).
- `li r0, -1` inside a loop that is unrolled: the inner four stores are written out (Vp3MakeMap).
- `sum + a * 8 + 8` and `sum + (a * 8 + 8)` are added in another order; the first gives `addi` before the last `add` (Vp3SetSize).
- u8 `tree += 48` has no `clrlwi`; `tree = base + 48` has, and is taken out of the loop (Vp3ReadTokens).
- Not found: what gives `li r28, 0; mr r27, r28; mr r26, r28` instead of three `li` (ReadVectors).

## Found in 7F40CF0C-7F412BBC

- `addi r0,puffs,4; lfsx f1,offset,r0` again for every use, and nothing taken out of the loop, where ours has `addi r6,offset,4` once at its top:
  a loop of one turn inside, `for (k = 0; k < 1; k++)`, though the index is `i` alone (PuffCloud's five updates, 128 words to 19).
- `1.0f - a / b` with the loads around it in other registers: two statements, `part = a / b; part = 1.0f - part;` (the same updates, 19 words to 0).
  In PuffCloudMessage the division belongs to the second one: `near = VectorLength(&way); near = 1.0f - near / 50000.0f;`.
- `lfs f29,u; .. fmadds f29,x,y,f29`: `u = texture->mU;` first, then `u += ..`; `.. + texture->mU` loads it into a register of its own
  (PuffCloudMakeSprites).
- Floats made before a loop and stored to a local vector in it: a local for each (`x = goal->x - at->x;`), `way.x = x;` in the loop
  (SprayDotsInit, 196 words to 18).
- 80018540 is fmod: BloodSourceMessage takes the part behind the point with `fmod(many, 1.0)`.
- Not solved: `0.7f * length` calculated anew in each turn of a loop that takes `0.5f * width` out. It comes out right only when `length` is
  assigned in the loop: with `length = length;` anywhere in it all words match, as with `v.w = v.w;` in HangFallMove above (BloodStreakPlace).

## Found in 7F42763C-7F42B6C4 (Wavelet, WaveCoder)

- `neg; or; srwi` four times and only registers and order differ: `((a & m) ? 1 : 0) + ..`, not `((a & m) != 0) + ..` (GetPass 28 words to 0,
  PutPass 26 to 0). The order of the lines `a1 = ..; b0 = ..;` is worth a try with it.
- The registers of an absolute value swapped (`lha r3; srawi r4,r3` and ours the other way): `point = *at++; size = point < 0 ? -point : point;`
  instead of ABS (BandMeasure 7 words to 0).
- `mr r3,x; lfs f1` or `lfs f1; mr r3,x`: how far back the f32 stands among the parameters. Only as sixth or seventh of seven does the load
  come after the `mr r3` (WaveRound in PictureTransform).
- `(width + height + 8) * 4` gives `addi r0,height,8; add r0,width,r0`; with `* sizeof(f32)`, which is unsigned, it adds first (PlaneTransform).
- Under -O4,p a loop of 4 with `a[-i] = a[i]` is unrolled into separate `slwi; lfsx` (RowTransform); `*to++ = *from++` or an index decides
  between twice and four times (PointsToFloats).
- Copies of parameters behind a loop that does not use them: the assignments stand there, not at the declarations (`row = points;`, GetPass).
- `addi r5,r5,-1` right behind the load in a counted loop: `while (count != 0) { point = *at++; count--; ..` (PutPlanes).
- Not found: what keeps `lis; addi` of five constants in registers instead of `lis` with the low half in each `lfs` (RowTransformBack).

## Found in 7F4505F0-7F455018 (Wisp, FadingLight, BodyFlames, Wisps, ShadowWalls, WallShadows)

- `addi -1; add` for a rounded-up division: `(a + (s32)(x) - 1) / a`, from left to right. Any other grouping adds first (40 words to 0).
- The wrong one of two variables lies on the stack and the size is a few bytes off: give two halves of a function the SAME variables (body,
  object, flag, counter) instead of one set each (WallShadowsUpdate 547 words to 86, shuffle.py then 50).
- The address of a field in a stack slot from the function's start: a local for it (`Vec4* light = &self->mLight;`).
- The registers of a matrix out of an axis and an angle: the products inside the expressions (`(1.0f - c) * (x * x)`), not all in locals
  (TurnAbout 59 words to 31; with a local for xy alone 24).
- `li` of a local's first value comes later than the declaration: assign it where the game does (`mine = NULL;` after the setup).
- Two paired-single lines in the other order than written: `asm volatile { }` keeps the order (TurnX).
- C and paired singles in one function: `register f32` variables instead of f0.. in the block, or the compiler keeps its own floats off
  those registers. shuffle.py doesn't move `register` declarations.
- `psq_l f3, localArray` doesn't compile: `register f32* p = array;` and `psq_l x, 0(p)` gives `8(r1)`.
- `1.3f - 1.0f` is 0x3E999998, not 0.3f: a range written as `low + (high - low) * random` with constants.
- Not solved: MakeThingShadow. Its two loops over the archives share their registers in the game. `left = count; at = archives;` in the first one gives
  that, but turns round the two loads in front of it (12 words to 4). TurnAbout (y and 1.0f) and the second half of WallShadowsUpdate: some
  20,000 forms by machine; body, i of its own there: 46 words. No other type of a field or parameter helps, most break functions that match.

## Found in 7F44C638-7F4504B4 (SnakeModelChange, SpiralPuffs, RingPuffs, ShockTrail, DustBlast, Bolt, BoltFlash, SceneBolt, BoltSparks)

- `rlwinm; extsh` of a color's bytes before a loop and `stb` in it, with `self`, `at` and the color in the wrong registers: they are locals inside the
  loop, `s16 g = color >> 8 & 0xFF;` for all four, which the compiler hoists (SpiralPuffsInit 19 words to 0, no order of declarations did it;
  RingPuffsInit 179, BoltFlashInit 41 to 2). `s32` ones ahead of the loop with `(s16)g` at the store look alike but are colored earlier.
- One saved float register in two places of an if and its else: an `f32 angle` in each block, not one for both (DustBlastInit).
- `fmuls f0,f0,fN` where a call's result stands in fN and ours has them the other way round: name both sides, `second = cosf(..);
  first = reach * cosf(..); x = first * second;`. This also fixes the order of the calls, which clang turns round in `reach * cosf(a) * cosf(b)`
  (check.py: "matching but the test runs say"). `f() * (0.7f * (g() & 1 ? 1.0f : -1.0f))` calls g first: `sign = ..; amount = f(); amount * (0.7f * sign)`.
- `far = out * part` with `out = reach * f();` before it: `reach * f() * part` and `far *= part` put the call's result in another register (BoltSparksInit).
- A dead `b end` in front of a switch's first body where `case 0: break;` brings nothing: `case 0: return;` (SceneBoltUpdate, 118 words to 0).
- `lfs` of a constant for a store behind an `asm` block goes into a register the block names: make that one a `register f32` of its own
  and leave the others as they are; the compiler then reuses it (SideOf in Bolt.c).
- A saved copy of f1 and a second register for `bend * length`: the product isn't stored back into the parameter; written in the loop, the compiler hoists it.
- check.py on this Mac: clang makes `fnmadds` of `-fmaf(a, b, -(c * d))`, whose zero comes out as +0 in the test engine (the console: -0).
  `y * -root` instead of `-fmaf(..) * root` avoids it.
- Not solved: the order of the copies, constants and colors ahead of the loop of BoltInit (46 words; the loop and all sizes are right).

## Found in 7F421C20-7F42757C (RangeCoder, WavePicture, PhotoPack, Vp3Places, Vp3Transform, Vp3Rebuild)

- The VP3 library: `-O4,p -opt nopeephole,noschedule`. Without the scheduler the order of the statements is the order of the code.
- Products of a transform: `t = C6 * x; u = C2 * y; t >>= 16; h = t;`, one or two shared temporaries for all of them, and the sums in
  new variables (Vp3TransformAll, 10 and 7 to 0). In Vp3Transform4 two variables swap their roles between the loops (9 words to 0).
- `x + 8 + y` gives `add; addi 8` with x first; `(x + y) + 8` doesn't.
- `*(at + x - pitch)` gives `addi; subf`, `at[x - pitch]` something else (Vp3FilterDown).
- Arrays indexed by the loop's counter, not pointers moved by hand: the compiler makes the pointers itself, in the game's order
  (WavePictureFromPixels 28 words to 0). `(u32)width * 2` isn't shared with the shift of a signed index.
- `li rA,0; mr rB,rA` at a loop's start: the counter was used before; `li; li`: it is its first use.
- Big functions with the right size and wrong saved registers: order the declarations by the game's r14..r31, up or down (Vp3Rebuild 39 words to 0).
- One variable can be a flag first and an index later (`near` in Vp3Rebuild).
- `add r3,r3,r5` in place for a pointer parameter: a local of another type (`u32* from = (u32*)pixels`) moves (Vp3CopyBlock).
- `size = self->mWaiting + size; return size + 1;` differs from one expression (CoderBytesWritten).
- check.py: "game did not return, ours ok" for a loop over random sizes: ranges for the sizes in the unit's .json ("types").
- Not solved: the registers of two locals in CoderFinish (12 words) and Vp3MakePlaces (24 words).

## Found in 80018500-8001C0C8 (the main program: EXI, SI, the processor's registers)

- Every function one or two words off by the place of `mr`, `slwi`, `li` alone: the file was built without the scheduler, `"-schedule", "off"` (Sdk/EXI: 1 to 19 of 23
  functions). The neighbors Sdk/UART and Sdk/SI have it on.
- The parameters in the highest saved registers, above the bases of the data: one of them is assigned again further down (`delay = time - now;`, SITransfer).
- `cmpw r4,r28` before a loop though r4 is 0 there: the counter is a `long`, the bound an `int` (EXIImm).
- A helper expanded in one function but a `bl` where that one is expanded itself: the helper is a little larger, a local for the shift and `if (a) { if (b) ... }`
  for `if (a && b)` (SIGetStatus in KeepResponse and SIGetResponse).
- The bus clock at 0x800000F8 read again for a second comparison: `volatile` (SIGetType).
- `neg; or; srawi; addi 2`: `if (x) return 1; return 2;`; `x ? 1 : 2` makes a branch (FloatKind).

## Found in 8000CF98-80011520 (the compiler's library, and the threads in front of it)

- The threads and the makers' printing (Engine/Thread, Engine/ConsolePrint) are the module's compiler and options, not the library's. The library: `"compiler": "2.6"`,
  `-O4,p -inline auto,deferred -str reuse,pool,readonly -use_lmw_stmw on`; its functions lie in the reverse order of the source, pooled texts too (Runtime/Decimal).
- `neg; addic; subfe` for a pointer that is or isn't there: `p != (T*)0 ? 1 : 0`; `p != NULL` leaves the `neg` out (fn_8000D778).
- Registers all shifted by one or two in a function without inlining: declare the locals without values and set them below (DecimalMultiply: 98 words to 14).
- `lwz x; lwz y` of a list's two ends before all stores that link a new element: an inline function that gets both ends as parameters (PoolAllocSmall: 102 words to 0).
- `bne` to the second of two blocks where ours has `beq`: a `?:` in an inline function, with the condition written the way the game jumps (RoomAt in Runtime/Alloc).
- 64-bit `/`, `%` and conversions: clang calls helpers of its own names. Under `#ifndef __MWERKS__` call `__div2u`, `__mod2u`, `__cvt_dbl_usll` by name (Runtime/Decimal).

## Found in 8002F888-80034F3B (the main program's AI, AR and AX: 1.2.5n, `-O4,p -inline auto`)

- A stack frame too large by several words with nothing in them: a small inline function used many times, not a macro: each copy of its parameter
  has a place (`Write(u16 word)` in AXBuildCommandList: 14 words).
- The high half of an s64 loaded and never used: the variable is `volatile` (sLateTime in AXOut). Zeros stored before the address of the next loop's
  array is loaded: `volatile` too, for each of them but not for the parameter stored between them (AXOutInit).
- `add. r4` against `add. r0; mr r5,r0`: the assignment is in the condition, `if ((step = sum / 160) != 0)` (AXPrintDepop: 240 words to 0).
- `for (i = 0; i < n; i++) at[i] = 0` is unrolled by up to 80, `*at++ = 0` by 32; `*to++ = *from++` counted down needs 8 bytes less of the stack than
  counted up. Blocks copied with fixed offsets: `a[0] = b[0]; a[1] = b[1];`, no loop.
- A pointer computed into r3 and then moved to a saved register, only because a call gets it: what uses it is an inline function (StopVoice in AXVoices).
- `x++; x %= 3;` for several counters: in pairs, one counter after the other, however far the scheduler takes the halves apart (AXProcessAux).

## Found in the review of 7F40CF0C-7F434024

- An effect of one piece whose twin has many (BloodSplat beside BloodStreak): the loop over the pieces is there in both, `for (n = 0; n < kSplats; n++)`
  with `mCorners[n][i]`. It shows in constants loaded ahead of `fneg` and in float registers (BloodSplatPlace, 24 words to 0).
- Not solved: `lis; addi` kept for the five constants of ODD (RowTransformBack). A loop of one turn makes such pairs, but not in any of 1,300 places
  and forms tried. The float instructions are the game's, in its order: what check.py finds rounded differently is clang's doing.
- Not solved, now with declarations moved into inner blocks as well: BloodStreakUpdate, BloodSplatUpdate, SprayDotsInit, CopyPlane, PuffCloudUpdateColors
  and PuffCloudUpdateFilm (1,300 to 17,000 forms each); SpikeFlashInit (525 ways to write the array and its reading).
- "but the test runs say .. ours LightsAt .. 0x9c" for a matching function: clang leaves out a test for NULL behind a use of the pointer.
  `"flags": ["-fno-delete-null-pointer-checks"]` in the unit's .json (DeskFigure, Hopper, FloatingCrate).

## Found in 80026470-8002AC00 (DVD*, the main program's 1.2.5n, `-O4,p -inline auto`)

- Red Two's sources as C match nearly unchanged: `static inline` for the helpers that are expanded, s32 for BOOL, plain (signed) char.
- A frame 8 bytes too big in a function whose parameter nobody uses: it has none, though its address is kept as a function that takes one; where
  the function is expanded no copy of the argument is made either (DVDStateReadFileTable).
- A frame 8 bytes too small with the same code: a local that is set and not read (DVDCancelAsync, the order before it is replaced).
- `addi r4,r31,0x20` for one buffer and `addi r3,r31,0` for its neighbor: two aligned variables, not one struct (that gives `addi; addi`).
- A compare with one word of .data after others with constants: a loop over a table of 1 or 3 entries, unrolled (DVDCommandDone).
- The library returns 32 bits where the module tests 8 (`clrlwi.`): DVD_BOOL in Sdk/DVD.h.

## Found in 8001508C-800184E0 (the compiler's library: math)

- The C library's math (Runtime/Math*, 1.3.2): `-O4,p -inline auto -fp_contract on`; ReduceLargeAngle also `-use_lmw_stmw on`. In `a * K1 + b * K2` it matters whether K1 and
  K2 are `static const f64` or #defines: the other product goes into the fmadd (PowCore). `Size(x)`, an inline function around `__fabs`, keeps the result in a register where
  `__fabs` itself is read back from the stack.

## Found in 80043C3C-80048EEC (GX's second half, texture files, the debugger's port; 1.2.5n `-O4,p`)

- The library sets bits with `__rlwimi`: SetBits in Sdk/GXCommand.h. `x >> 1 & 3` as its value merges into one rlwimi. Where a `li; rlwimi; addi`
  chain has one shift inside it, the shifted value was in a local first (GXSetScissorBoxOffset).
- `x = x & ~(1 << n)` for a field, not `&=`: the address is computed once, `addi rN,gx,off; stw 0(rN)` (GXSetTevOrder).
- A register freed too late in a line of writes to the hardware: the word is put together in a local before the first write (GXLoadPosMtxImm).
- `(field & 0xFFC00) >> 10` against `field >> 10 & 0x3FF`: registers and the order of the neighbors (GXSendTexSize).
- `x / 2.0f` gives `fmuls x,c`, `x * 0.5f` gives `fmuls c,x` (GXProject, GXSendViewport).
- One jump in a chain of compares goes elsewhere: a `case` that only breaks counts as well, also in switches without a table (GXSetGPMetric: 35 and 22).
- Two registers swapped to the end of a function: one local for two values that never live together (GXSetTevOp), or two locals where we had one
  (GXSetChanAmbColor).
- `lis; addi` of an array again in each block, where ours keeps it in a register: it belongs to another file (TPLGetPalette). A function's address
  loaded at the top though it is used in one branch: a local pointer to it.
- A parameter moved to the highest saved register instead of the lowest: a local copy of it is what the function uses (GXInitTexObj).
- A loop's `li r29,0; cmpw r29,r4` that ours folds: the counter is `int` and the limit `long` (LONG_WORDS, DbgPortTransfer).
- "game also calls" itself in the logged runs, for a function that starts with its loop: `differs` (NameCopy).

## Found in 80020048-80026218 (OS from the interrupts on, MTX: 1.2.5n, `-O4,p -inline auto`)

- After an `asm` function the rest of the file is compiled without the peephole pass: `b .+4`, `mr; cmpwi` and `lis; addi r0; mr` stay.
  If the assembly function isn't in our file: `#pragma peephole off` (InitUser).
- A frame 8 bytes too small and nothing else: one more local that is used, e.g. a call's result before it is compared:
  `encode = OSGetFontEncode(); if (encode == 1)` (OSLoadFont; `u32 old` in OSSetSoundMode).
- One of several expansions of a function is a call: that one stood in an inline function of its own (ReadPacked in OSLoadFont).
- Paired singles and constants through r2 (PSMTXTrans, PSVECMag): a C function with `register` variables; the constants are set in C, the rest is in
  `asm { }` blocks, in the game's order. The numbers of the float registers follow the declarations (PSMTXQuat: `zero` before `one`).
- `fabs` without `frsp` behind it: an inline function `register f32 x; asm { fabs x, x }` (MTX44Inverse).
- A compare tree where ours has a jump table: a case was missing from a group (InterruptApplyMask).
- `volatile` on one field makes the game's second load of it: `mCount` in OSSemaphore.
- An empty function that is called: `#pragma auto_inline off` around it (ModuleLinked).
- Not solved: frames 0x10 too small in OSResetSystem and 0x30 in OSInitMemory, everything else the same (locals and inline functions tried in
  some 90 forms); the registers of the inner loop in OSGetFontTexel (47 words, no instruction missing).

## Found in 80034F3C-80038B98 (ReverbHi, AXFX, MIX, DSP)

- `lis; addi rA; lhz 0x500a(r3)` for `gDspRegs[5] = gDspRegs[5] & mask | bit`: the register read and written in one statement. Through a local
  in a nested block the address is made first and used for both (DSPAssertTask, 4 words).
- 4 bytes of the frame for each use of an expanded helper (0xB0 for 43 of them): it has a local of its own, here `u16* zero = &sVolumes[904];
  return zero[volume];`, set after the range checks; set at the top it adds an `addi` to each use (MIXInitChannel, MIXUpdateSettings).
- Sums are regrouped, so parentheses mislead: `r0 = auxA + left; r0 += front; r0 = fader + r0`, first operand last, is plain
  `fader + auxA + left + front`; `back - 30` before `fader +` is `fader + back - 30`.
- `mr r3,rN` where ours has `addi r3,rN,0` for a call in a loop over a table: `sChannels[i].x` throughout, no pointer variable (MIXInit).
- Not solved: ReverbHiCreate, 112 words of registers only; the order of declarations, `long`, one or more counters, the helpers' locals change nothing.

## Found in 8005CEF4-80062234 (Tremor: res012, sharedbook, skstuff, synthesis, vorbisfile, window, bitwise, block)

- The decoder is compiler 2.5 (2.6 and 2.7 give the same), `-O4,s -use_lmw_stmw on -pool off -inline off,deferred -sdata 0 -sdata2 0`: a file's functions lie in
  reverse order, a header's inline functions each behind the one that calls it.
- `cmpw rN,rBound` or `mtctr` with a bound read once from a `const` pointer's struct, though the loop stores: compilers from 2.5 on. 1.3.2 and 2.0 read it again
  whatever the source (`__restrict`, const fields and local types change nothing). 1.3.2 matched all files without const pointers and hid this.
- A second copy of an `int` count for one argument of a call (`mr r25,r29`): the parameter is `unsigned long` (the library's size_t), not u32 (qsort).
- `extern int abs()` in a loop stops the compiler from hoisting anything over it: the published `abs` is `__abs`.
- `cmplwi r3,0; li r3,-1; blr`: `if (f == NULL) return -1; return -1;`: _fseek64_wrap, which can't seek.

## Found in 80003100-800071B8 (the main program's start and loader)

- 800055E0-800071B8 is compiled like the module (no small data, `-O4,s`, 1.3.2), not like the libraries: no .json needed.
- A saved register that is higher than those of the addresses taken out of a loop: the value reached the variable without a detour. `!(a & 1 << s)`
  instead of `(a & 1 << s) == 0` moved `s = f();` to r31 (WatchThread); `if (c) x = 5; else x = 0;` instead of `c ? 5 : 0` moved x down among the
  declared variables (AskAndFadeIn).
- `&array[first + 1]` written out in the loop instead of a pointer variable: its register comes before those of all declared variables.
- `extsh r29,r29` once in the callee although the caller extends as well: the parameters are `const s16` (DrawTexture).
- `mr r6,r24` for a parameter that is used once: assigned to a local on its own line, `at = data;`, not where that is declared.

## Found in 80038BD4-8003F6B0 (the memory cards)

- A frame 8 bytes too small or too big, a field loaded again just before a call, or a result copied `mr r30,r0` that ours leaves out, all with the
  right code otherwise: 32-bit numbers are `long`. `"-d", "LONG_WORDS"` in "mwcc" and `"-DLONG_WORDS"` in "flags" make u32 and s32 long (types.h).
- `stw r0,x(r13); lwz r0,x(r13)` right after each other: that variable is `volatile`, or behaves so (CARDUnlock's random numbers).
- A frame 8 bytes too small around an expanded `rand`: it returns s32, and the caller keeps what it returned in a variable of its own.
- Clang's `-finline-functions`, with `-mllvm -inline-threshold=10` for getters only, in "flags": the test runs then see the calls that the game has.

## Found in 8004D6B4-800520D8 (Sdk/AXArt*, Engine/CR_SystemView, Engine/SystemMemory, Sound/SoundMath, Sound/sd_sound)

- Sound and memory units of the main program: `-O4,s -use_lmw_stmw on -fp_contract on -inline off -sdata 0 -sdata2 0`, pooling left on.
- The order of a pooled bss: variables with an initializer (`= NULL`, `= 0`) first, as they are defined; the others where the code first
  uses them. A function that uses more than two of them takes the pooled base, so both have to be right (Sound/sd_sound: TablesInit).
- sd_sound.c pools its variables but not its constants and texts; no 1.3.2 we have does that. `#pragma pool_data off` around a function that
  uses no variables is enough (SoundPlaceIt); one with both stays (fn_8004EEAC). GC/1.3.2r is an edited compiler, not the game's.
- `mr r5,r29` where ours has `clrlwi r5,r29,24` or the reverse: a u8 parameter handed on as u8 is not cut again, an s32 is. Tells the type
  of a parameter from its callers (WatcherHush, SpeechStop, fn_800501FC).
- `lwz r0; andc r0,r0,rM` and not `lwz r4; andc r0,r4,rM`: the mask is a u32, not an s32 (fn_800501FC).
- `fneg; fadds` for `3.14f + -x`, which becomes `fsubs`: the negative one in a variable first (SoundPlaceIt).
- `fmr fV,f0` behind both branches of an if: they set a local of the block, which is copied to the variable after it (SoundPlaceIt).
- `x = --gCount;` and not `gCount--; x = gCount;`: the index is then shared by later `array[x]` (fn_8004F500, 21 words to 0).
- An empty loop that asks again looks like an if with the jump the wrong way: match.py marks the branch with # only (fn_8004D6B4).
- `number & 0xFFFF` and `(u16)number` as an argument differ in when it is made (fn_80051C34).
- `system = &gSystem` before a call keeps the base in a saved register (fn_8004D6B4).
- An integer-to-float conversion of a constant 0: a chain of assignments through a u32, `f = g = part->mChanged = 0` (Art3DInit).

## Found in 80052124-80057794 (Sound/sd_stream, sd_stream2, sd_mem, sd_ogg, Lib/Codebook)

- `lbz; extsb; ... rlwinm` with other statements in between: the flags went into a local s8 before them, `s8 flags = file->mFlags;` and
  `!(flags & X)` later (FileRead: 154 words to 8; the last 8 are r0 / r3).
- A field loaded after others although the source order says otherwise: the first part of the sum in a block's own local,
  `u32 offset = chunk->mOffset * 2; x = head->mStart - offset + chunk->mFirst` (ChunksFill), `u32 rest = length - chunk->mOffset;` (VoiceThread).
- `add r31,r29,r28` ahead of a call and the same sum again after it: two different expressions for one address, `(u32*)file + i` beside
  `file->mTo[i]`; `&file->mUsedTo[i]` is merged with the others (FileUsed).
- `mr r27,r25` ahead of a loop that hands `from` to a function: from is u32 and the parameter s32 (FileRead).
- Two parts of a thread's loop with registers of their own: the second part's `file` and `i` are declared at the top of the outer loop's body,
  the first part's again in its block (FileThread). `{ Sound** at; s32 i; for (at = best, i = 0; ...) }` likewise (StreamsChoose).
- `cmpwi r3,3; beq; bge end; b end`: the other cases are written out, `case 0: case 1: case 2: break;` (FileThread).
- `cmpwi` for a u8 field: `(s32)field == 1` (StreamRequestFilled). Loads in source order where ours moves them: volatile fields.
- An empty `case` in front of the others changes the order of the compares (sd_ogg).
- `return id` of the old value: `u32 id = sNextId++;` leaves r3 alone (StreamNextId).
- `"-str", "readonly"` when the texts lie in .rodata, away from the jump tables: offsets from the base were 0x78 too large (StreamPrepare).
- Only the first two saved registers turned round (the parameter in r31, the first local in r30): the parameter is a `void*` that the function copies into a
  variable of the real type (OggReadComments 5 words to 0; a copy of the same type changes nothing).

The main program's picture system (FrameBars, CR_System, VMBase; compiler 1.3.2, `-O4,p`):

- A place in a tiled picture is one expression inside the loops, with no variable for the line: `to + ((y >> 2) * tileLine + (x >> 2) * 64) + (y & 3) * 8 +
  (x & 3) * 2`. The compiler takes the fixed parts out by itself and numbers them before the variables (fn_8004CD08 10 words to 0).
- `mr r29,r0` for a pointer that then walks: the code indexes, `row[x * 2 + 1]`, and the compiler makes the pointer (XfbToTexture).
- `lwz r4,n(r3)` where ours has the address in r4: the old value has a variable, `u32 stuck = system.mStuck; system.mStuck = (stuck + 1) & kMask;` (WatchChip).
- Saved registers of two variables turned round, in no order of the declarations: one of them is u32 (fn_8004C964).
- `sthx`-loops with volatile registers: their numbers go up in the order of the declarations, saved ones go down (fn_8004D098).
- A loop that clears a global table, unrolled 8 times with `addi rN,4` and the table's address loaded anew each time: byte offsets,
  `for (i = 0; i < N * sizeof(u32); i += sizeof(u32)) *(u32*)((u32)table + i) = 0;` (VMClearTable).
- Texts at an offset from the first one of the file: `"-str", "pool"` (CR_System).
- Stores that stay in front of a read of another field: that field and the one that is stored are volatile (BeforeRetrace, DrawIsDone).

The main program's system functions, first half (OSInit to OSFont; compiler 1.2.5n, `-O4,p -inline auto`):

- A value that is made (`clrlwi r5,r0,16`, a load) and never used: a comparison with nothing behind it, `if ((mail | gDspRegs[3]) != 0x544348) {}`. A
  variable that is only set goes away earlier (OSInitAudioSystem 24 words to 0).
- A frame 8 too large, only the saves differ: a parameter is copied into a local (`const u8* from = packed;`). Give the parameter that type (Unpack).
- `addi r3,r31,0x10` anew at each call where ours keeps `&sState.mContext` in a register: go through a pointer, `State* state = &sState;` (OSFatal).
- The end time of a waiting loop: write it into the condition; a 64-bit local for it takes other registers (OSFatal).
- `stbx r9,r19,r7` and later `add r9,r19,r7; stb -1(r9)`: an index in a local, `pixels[n]`, `pixels[n - 1]`; no pointer to the place (DrawText).
- Functions that run on into each other: several `asm` functions one after the other, and `entry` for a name inside one (OSInit's vector).

The main program's picture, controller and sound memory functions (VI, PadDriver, PadClamp, AM, SP: 8002AE74-8002F80C; compiler 1.2.5n, `-O4,p -inline auto`):

- Two registers turned round wherever a global is counted or tested, in many functions at once: its type is `long`, the library's s32. `LONG_WORDS` for the whole
  unit; truth values stay `int` (PadDriver: 7 words in each of five functions to 0; PadMakeStatus2; VI's Fit, where MIN and MAX work out their argument twice).
- `cmpwi 2; beq; cmpwi 3; beq` where ours folds the two into a range: the compared value is an `int` (an enum), not a `long` (VIConfigure).
- `srw r28,r31,r29` of a global just loaded, ours loads into r7 and copies: no local for it, the global itself at every use (PadTypeCallback 190 words to 0).
- Other saved registers in every `case`: each case has its own variables, in a block (SPPrepareSound 247 words to 0).
- `clrlwi. r0,r4,28` with the masked value in another register: two variables, `kind = type & ~0xFF; if (!(type & 15) && (kind & ...` (PadReceiveCheckCallback).
- A function that has to stay a call but is expanded: one more local for a value used twice, `keep = ~mask;` (PADReset in PADInit).
- `x == 0 ? 2 : 1` for `if/else` with two constants: the registers behind it change (Fit in VIConfigure, 41 words to 15).
- The last step of a value goes to r0 while the steps before it stay in r5: the result has a variable of its own (VIConfigure's `value`).
- Assignments in front of a loop: their order decides, not only that of the declarations; try all of them with variants.py (SPInitSoundTable, AMInit).
- A comparison moved up between the parts of a bit field: `(config & 0x300) >> 8` for `config >> 8 & 3`; same instruction, other order (VIInit).
- A frame too small by one slot, only the offsets differ: a value tested or masked once has a local of its own (`on = sEnabledBits & bit; if (!on)` in PADRead,
  `kind = mode->mTvMode; scan = kind & 3;` in VIConfigure). The result of a call in a local adds no slot.

## Found in 7F29F488-7F2A3E08

Snake squats, lies, crawls (SnakeCrawl) and leans on walls (SnakeLean): all 16 functions match with the module's usual settings.

- Two ways out of a function. `beq END` straight there: `if (a) return; if (b) return;`. `bne .+8; b END`: `if (a || b) return;` (fn_7F2A01F0, 158 words to 0).
- `li r28,0; li r3,0` where two flags are cleared and ours copies one (`mr r0,r28`): `right = left = 0;`, and the two set in that order above it as
  well (fn_7F2A29A4). Two statements in either order don't do it, unless the flags have locals of their own.
- `beq default` in a compare tree and ours has one more `beq`: cases that share the `default:` body are left out (fn_7F2A323C, fn_7F2A3A28; 102 words to 0).
- An argument register that is right in a comparison but the wrong one of the two for the call behind it: the call has its arguments the other
  way round, `EaseFBy4(0.0f, left)`, a quarter of what is left (fn_7F2A1D40).
- Two vectors at each other's stack places: swap their declarations (fn_7F2A05C4).

## Found in 7F2A41E4-7F2A8B30 (SnakeLies, SnakeWall, SnakeCorner, SnakeGrab)

- `lwz r4,0xb64(r3)` and one `srawi` skipped by `bne`, where a `?:` inside a long `&&` gives two loads and a `b`: `flags = p->mFlags; if (side == 0)
  { flags >>= 2; } if (flags & 0x300) { ..; goto ready; }`, and the other case behind it without `else` (CornerLook, 635 words to 0).
- `clrlwi r5,r30,16; mr r0,r5; rlwimi r0,r3,16,0,15`: the lower half is a `u16` local, `now = far; x = (held + 1) << 16 | now;`. A u32 with
  `& 0xFFFF` puts the `rlwimi` the other way round (fn_7F2A6D10).
- A function pointer loaded before the test of its struct's flags: both the struct and the pointer are locals set at the top (CornerBeginAim).
- `lha r3; extsh. r0,r3; slwi r3`: an s16 local, `pitch = angles.x; if (pitch < 0) { pitch = pitch * 2 / 3; ..` (GrabBend).
- A name with a counter that walks a list: the pointer declared before the name and the count (fn_7F2A528C).

## Found in 7F2B2438-7F2B6A0C (SnakeKnocked, SnakeHang)

- Two sums and two products of a vector's x and z, all registers off: each coordinate done to its end, `at.x += o.x; at.x *= 0.5f; at.z += o.z; at.z *= 0.5f;`
  (fn_7F2B56B0, 11 words to 0). The compiler mixes the two lines by itself, so the order of the instructions doesn't tell.
- A direction and the same one less an origin in one register: still two variables, `stick = direction - PadGetOrigin();`, not `direction -= ..`.
  The order of the declarations helps only after that (fn_7F2B4FCC, 7 words to 0).
- `extsh r4,r0` after a `c ? a : b` of two shorts in a call: an s32 local set by if and else, or a cast on one of them (fn_7F2B2E50).
- `subf; cntlzw; srwi; addi 0x1d` for an index: `x == y ? 30 : 29` with literals or `#define`s (fn_7F2B2614).
- `li r5,2; li r6,0` for TargetSetKind: the kind has 64 bits, 0x200000000.

## Found in 7F2AD824-7F2B222C (SnakePlants, SnakeAims, SnakeInBox)

- Two absolute values whose steps are mixed, each in one register from the `addi` on: `x = a - 0x80; y = b - 0x80; if (x < 0) { x = -x; } if (y < 0) { y = -y; }`.
  `__abs` puts the difference into a register of its own (fn_7F2B1A90, 10 words to 0).
- The largest of several bytes, `lbz; lbz; cmpw; bge; mr`: `if (most < p->b) { most = p->b; }`, not `?:` (fn_7F2B1A90, fn_7F2B1268).
- A load between a `lis` and its `lfs`, where ours has an `addi` more: that statement stands before the constant's (`hasStick = ..; part = 0.0f;`, fn_7F2B1268).
- `mr` after a choice of two constants: they are unsigned and go into an s32, `s32 mask = c ? 0x4000U : 0x10U`.
- `lfd` of a constant for a parameter that takes a float: the callee's declaration says f64 and should say f32 (fn_7F296C4C).
- A test run that differs by an address on the stack: a field indexes a callee's local table; give it its range in `types` (SnakeActor.xf40_: 0 to 3).

## Found in 7F2A8D5C-7F2AD710 (SnakeHold, SnakeBlows, SnakeShoot)

- A constant stored before two local structs are filled: `Vec4 back;` first and `back = (Vec4){..};` after the store, not an initializer (13 words to 0).
- `s32 isBusy = a || b; bones = ALL; if (isBusy) { bones = ARMS; }` where a `?:` gives other branches (fn_7F2AB418).
- `x = f == 0.0f ? slope : f` and `x = f != 0.0f ? f : slope` differ in the order of their branches: try both (fn_7F2AB418).
- A switch whose first compare is with another case than ours: `case 3: default:` written together moves the middle of its tree (fn_7F2AB418).
- `mr` where an s16 local gives `extsh`: the local is an s32, even when s16 brings the other registers nearer (fn_7F2A9DE0, still open).

## Found in 7F2B6F94-7F2BB3F4 (SnakeLands, Snake, SnakeBlur)

- `lis r3; addi r3,r3; lwz r4,var; add r3,r3,r4` for a constant plus a variable, where ours has `addis; addi`: a local that is changed on a line of its own,
  `s32 name = 0x72EF36; name += view;`. `name + view` in the call is folded (SnakeNewEyes, 59 words to 0).
- `li r3,hi; li r4,0` (or `lis; addi` for r3 only) before a call that takes a u64: the bits are in the upper half, 0x3010000000000, not 0x30100.
- Nobody sets r4 before a call that takes a pointer, then r5 and r6: the second parameter is a u64, which begins at an odd register. There is no r4.
- `li r27,-0x59` and `clrlwi` at the call, for a parameter that is u8: the local is an s8 (fn_7F2BAAD8). A u8 gives `li 0xa7` and no `clrlwi`.
- `li r6,0` that is also the zero of the 64-bit test, then `li r6,1; clrlwi r6`: `f(bits) ? 1 : 0` for a u8 parameter; `!= 0` gives `addic; subfe`.
- All registers of a function off: swap the first two locals, `snake = lbl_80580B64; isDone = 0;` (fn_7F2B7090, 21 words to 0).
- `lwz r12,act; cmplwi r12,0; ..; mtctr r12` with stores between: the function pointer is a local set before the test (SnakeActs).

## Matching functions that clang's runs tell apart (Sdk, Sound, Lib/WaveCoder)
- Paired singles that load a whole matrix before they write over it work in place (MatrixInvert calls MTX44Transpose(to, to)): the C beside them for
  clang needs a copy first, or it spoils the matrix.
- A float made a u32: 0 in the game for what is below 0, 0xFFFFFFFF for NaN and what is too much; anything elsewhere. `TO_U32` (Runtime/Convert.h) gives
  the same words and the game's numbers with clang, and check.py then needs no "differs" (SoundPlaceIt: a NaN distance was silence, clang's full volume).
- Made-up `void*` that should lead to a unit's own struct: a shape for a type among its globals can fill `w.objects['void']` (Sound/sd_ogg.py).
- A callback variable that the game sets once: its real address in `globals` (`[0x7F39B104, 0x7F39B104]`), and the runs call the real one (sStreamLimits).
  `args` takes a list of addresses for a pointer that is always one of a table's (AMArrived).

## Found in the review of the main program (80003100-8002F888)

- Only two registers swapped for part of a function: one variable used for two loops may be two (`count` for the bytes, `pairs` for the words), and the
  order of the declarations of all the pointers counts, too (MemoryCopyForward in Runtime/MemoryCopy, compiler 2.6: 7 words to none).
- A public name in a library's file takes that name from everybody else: PoolAlloc in Runtime/Alloc made NewStream (Game/StreamPlayer) WRONG. Use `static`.

## Found with the small functions that were left over

- A file whose list in config/names has none of its functions takes its copies of the headers' helpers from the start of the module: they "match", but
  as another file's. One line with the copy's own address is enough (PartHit, SceneEffectsB, WatcherMotions, WatcherHits).
- A helper's copy that doesn't match is in no report, because check.py leaves out what headers define: the six of FloatToInt (7F02A864, 7F0A2604,
  7F304BE8, 7F328C80, 7F343D68, 7F344778). In runs they do the same as the game's. 30 more ways to write it in C don't bring the load before `stwu`.
- `li r3,4; oris r3,r3,4; mtspr 914..917`: SetQuantizers, in Engine/CR_System and once more in Game/MapLoad.
- `clrlwi` on the argument and the result of a call: the file had its own idea of the types; with the right declaration it is written
  `(u8)LipSyncMouth((u16)name)` (NinjaAct), `(u8)OSGetResetButtonState()` (GameTask).

## Where clang makes something else of matching code
- An enum with a value of 0x80000000 or more: all its names are unsigned for clang, signed for the game's compiler. `id % kResources` then differs for
  a negative id. Counts go into an enum of their own (Engine/Resource.h).
- Two random numbers in one expression, the sign on the right first, and every form with one local 1 word off (`fmuls` operands swapped): two locals,
  `size = 40.0f * R() + 40.0f; angle = size * sign; angle = kHalfTurn * angle; x = angle / 180.0f;` (AuroraMake).
- `(b - a) / 2.0f + a`: the game fuses it, clang only with `-ffp-contract=fast` in "flags" (Engine/Ease).
- A function that calls itself: `-fno-inline-functions -fno-optimize-sibling-calls`, or clang makes a loop of it and the logged calls differ (Object).
- `static inline` helpers that the game calls: `-Dstatic= -Dinline= -fno-inline` lets the test runs see and compare them (Engine/Ease).
- Callers of HeapAlloc and HeapFree in Memory.c: `logged`, as the runs answer only the game's calls to them otherwise.

## Found when clang's version was compared (CardMenu to MantisCard)

- Two or more random numbers among one call's arguments: the game makes the last argument's first, clang the first one's. Locals set in the
  game's order match when the call stands alone (JetFrame); in a loop with hoisted constants they get lower float registers than the
  temporaries did (JetBurstFrame, 15 words, 200 forms): then `#ifdef __MWERKS__`, as in BreakObjectReset. The factors of
  `(f(2) * 2 - 1) * (g(..) + 700)` are called from the left by both compilers.
- A float put into an s16 field that is read again in the same function: the game reads the lower half, clang keeps the whole number.
  `turn.x = (s32)(..);` gives the same instructions and settles it (HindBossFly).
- A static whose name isn't in the file's own list in `config/names/`: the test runs say "game 0x.., ours 0x0" for its address (FeatherStream).
- `MatrixPlace` in a file that has no copy of it behind the caller: it is `MatrixReadPlace` (7F173EA8), which match.py takes for a copy.

## Found when the SDK's explanations were checked
- A float made a u32: `TO_U32(x)` of Runtime/Convert.h. It gives the same words, and clang calls `__cvt_fp2unsigned` by name: no difference left.
- The game's compiler moves volatile writes to different registers of one array past each other when it expands small functions (AIInit): under
  `#ifndef __MWERKS__` in the game's order.
- "clang calls F where the game's compiler expanded it" can be proven: a copy of src with an always_inline copy of F, checked with MGS_SRC and MGS_OBJ
  set to folders in build/scratch: nothing may differ then.
- A saved register one off in an early `case`, right in the later ones: two flags of a later case, `isGround, isLeftGround`, are declared at the function's top (SnakePlants fn_7F2AE874, 2 words to 0).
- Not solved: SnakeBlows fn_7F2A9DE0. With all locals of the cases at the top (100 words to 45) only `frame`, the result of a call, has r30 for r27; an `s16 frame` puts all right but for an `extsh` the game hasn't.
- Not solved: SnakeAims fn_7F2B0460, `number * 2` and `n & 0xFFFF` in each other's registers (9 words): 900 more forms, orders and splits of the locals changed nothing.

## Found when clang's version was compared (SceneEffectsB to Torture)

- A float that can be below 0 put into a u8 or u16: the game keeps the lower bits, clang makes 0 of it. `c->r = (s32)(0.9f * r);`
  gives the same instructions and settles it (ShardsMakeEdges). `-Wfloat-conversion` finds such places.
- A MakeVertices or MakePrim that reads `prim->mPoints` before its loop: with NULL and no points only the game fails. The real range of the count in `args`
  settles it (ShadeBeam).

## Found when names and declarations were gone through (batch 18)

- `(s16)` in front of VecYaw, VecPitch and YawTo, which return s16, changes nothing in 35 of 37 files. In two it has to stay: `yaw = (s16)VecYaw(&way)`
  in SnakeHits and `((s16)VecYaw(...) + 0x800) & 0xFFF` in MerylAllyMoves.
- A unit's first list in config/names makes match.py look for its inline copies there: calls of AbsF get a `#` until the list names the file's copy
  (`7F292CC4 AbsF` for Snake's).
- Yaw goes up to the left: right is yaw - 0x400 (CameraWork's stick origin and Pad's StickDirection).

## Found when clang's version was compared (CR_System to FilmGrain)

- `TransformPoints(&from, &from, 2)` with `Vec4 to; Vec4 from;`: it counts on `to` lying behind `from` on the stack, which only the game's compiler
  does. `Vec4 ends[2];` gives the same words (BoxEdgeTouches).
- A local that is read and never set on that way: look up which register it is and what the callers keep there, up to the first that writes it. Only one bit
  counted, 0 in every caller: `flags = 0` under `#ifndef __MWERKS__` (ObjectSeeParts).
- "game bad address, ours ok": put the address of the failing instruction beside the C. A read whose result is thrown away, or one before an early return,
  is harmless; "differs" says which caller proves that the pointer is there.
- "0 runs" with models: made-up pointers end after four levels, so a figure has no parts. A builder for the outermost struct in `<Unit>.py` (FeetOnGround,
  Bubbles); a function that takes `void*` gets its object through `w.objects['void']` (BreakObjectHit).

## Is a "differs" line complete?

- check.py stops at the first difference, so a true reason can hide a second one. Take the reason away in a copy (`MGS_SRC`, `MGS_OBJ`): the order of the
  calls said by locals, the made-up value in its real range, `__mod2u` by name; the runs must then agree. FormatLongLong also saves a `__mod2u`, FormatDouble
  also changes mKind (Runtime/Printf): both harmless, but not in the reason.

## Found when clang's versions of FoamBubbles to MantisActs were checked

- A float stored in an s16 that may not hold it, and read again in the same function: the game cuts it to 16 bits, clang goes on with the whole
  number (C leaves it open), without a word that differs here. For clang through s32 first: LOWER_HALF in Game/LightRays.
- A local that is not set in some frames may still have a sure value in the game: look what its register holds in the only caller (MantisDodge).

## Found in the second review of the units that don't match all the way (MapLoad to sd_sound)

- A pointer that is only read isn't always `const` in the game: with `const RoutePoint* to` the loads came in another order (RouteArrive, to 0 words).
- `cmplwi` against a parameter that the callers give small numbers: it is a `u32`, although every caller matches either way (AimTargetNext).
- Two pointers set from one product, `points + h * pitch`: write the product out where the game multiplies, and declare the locals in the order of their
  registers (NewBands, to 0 words).
- "untested" with a builder missing: `w.field(cls, name)` can find a nested struct's field of the same name. Take a neighbor whose name is there only
  once, and add the distance (`beside` in Game/StreamSound.py and Game/SpecialMenu.py).
- A difference only in a counter that the made-up world set beyond its table: give its real range in `"globals"` (Game/MapLoad.json, Game/EventTrap.json).

## Found when clang's versions of TrapFloor to OSThread were checked

- `s64 -= long` where the long is negative: compiler 2.5 takes it for unsigned (`li r0,0; subfe` instead of `srawi`), so the result is 2^32 too low;
  clang does it right. `-= (u32)more` for clang only: with the game's compiler it is 6 words off (_get_next_page in Lib/VorbisFile).
- A local whose address goes to a function that doesn't always set it, in a block inside a loop: the game finds the last round's value in it, for clang
  it is a new one each time. One variable outside the loop for clang (STEP_POINT in Lib/SharedBook).
- Is it only what is built in? Let the unit's own functions run for real on both sides and log only the calls to others: then nothing may differ
  (DVD, OSThread). An `out` argument may still show what an earlier call left on the stack.

## Found when clang's version was compared (Map to SceneEffects)

- A function declared with fewer arguments than it has matches, as the register happens to hold the right thing, but on another machine nothing passes
  it: `NewPsg1Sight(r3)` gives the same words as `NewPsg1Sight()` (SceneEffects). Compare a unit's own prototypes with the definitions.
- Where the game itself leaves an argument out (the size of NewScopeDisplay, in a float register), a cast of the function costs the match
  (`mtctr`); a declaration of its own under `#ifdef __MWERKS__` doesn't.
- "game bad address, ours ok" and no other difference, none at all with `"opt": "-O0"`: clang left out a read that isn't needed on that way through.
- To see what the game reads and never set: run its own function twice with other leftovers in the stack and registers (Bench.run's `junk`).
