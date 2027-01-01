// What a mod's "feature" switches on in the program (mod_store.h): the parts that data alone cannot do.
//   big_heads  everyone's head drawn larger (here)
//   one_hit    any hit is Snake's last one (here)
//   southpaw   the two sticks change places in play (input.cpp)
#include <cmath>

#include "mod_store.h"
#include "runtime.h"
#include "settings.h"

namespace rt {

// --- Big heads ---------------------------------------------------------------------------------------
// A body is drawn from its parts' matrices (object + 0x1BC, 0x144 bytes each, the matrix first: a row for each of the
// part's own axes, then its place), and ObjectSkin makes the skin's matrices from them for each view it is drawn in.
// Everyone in play is on the same 21 parts (Snake, guards, the other characters) and the cutscenes' bodies begin with
// them: 2 the chest, 11 the neck, 12 the head. The head's three axes are longer while the skin is made, and put back
// after: nothing else of the game sees it, so eyes, aiming and hits stay where they are.
void hle_ObjectSkin(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("ObjectSkin"));
    if (!orig) fatal("hle_ObjectSkin: ObjectSkin is not hooked at its symbols.txt address");
    constexpr u32 kParts = 0x1BC, kPart = 0x144, kParent = 0xCA, kHead = 12, kNeck = 11, kChest = 2;
    constexpr float kLarger = 1.75f;
    const u32 obj = c.r[3];
    const auto part = [obj](u32 n) { return obj + kParts + n * kPart; };
    if (!modstore::feature(modstore::Feature::BigHeads) || !isMem1(obj) || !isMem1(part(21)) || s16(rd16(obj + 0x5C)) < 21 ||
        s16(rd16(part(kHead) + kParent)) != s16(kNeck) || s16(rd16(part(kNeck) + kParent)) != s16(kChest)) {
        orig(c);
        return;
    }
    u32 was[3][3];
    for (u32 row = 0; row < 3; row++)
        for (u32 i = 0; i < 3; i++) {
            const u32 at = part(kHead) + row * 16 + i * 4;
            was[row][i] = rd32(at);
            wr32(at, fbits(bflt(was[row][i]) * kLarger));
        }
    orig(c);
    for (u32 row = 0; row < 3; row++)
        for (u32 i = 0; i < 3; i++) wr32(part(kHead) + row * 16 + i * 4, was[row][i]);
}

// --- One hit -----------------------------------------------------------------------------------------
// What hits Snake (a bullet, a fist, a blast) takes from his actor's own life and marks his target, the thing of him that can
// be hit; the status record still has his life of the frame before. Then SnakeUpdateLife, every frame: a ration in his hand
// gives him life again if he has none left, and the record gets his life. Last the game takes up the hit: he flinches, or
// dies if nothing is left. So a marked hit takes the rest here, before all that. What wears him down without one (the cold,
// gas, no air, a cigarette, a fall) does so as before, and Ocelot's torture counts a life of its own.
void hle_SnakeUpdateLife(Ctx& c) {
    static const GuestFn orig = lookupOrig(gameSym("SnakeUpdateLife"));
    if (!orig) fatal("hle_SnakeUpdateLife: SnakeUpdateLife is not hooked at its symbols.txt address");
    constexpr u32 kHit = 0x74C, kOwnLife = 0x782;  // (his actor's: the low word of what hit his target, bit 0: it did damage)
    constexpr u32 kLife = 0x11E;                   // (the status record's)
    const u32 snake = c.r[3];
    if (modstore::feature(modstore::Feature::OneHit) && gameInPlay() && !tortureRunning() && !settings::get().invincible && isMem1(snake) &&
        (rd32(snake + kHit) & 1)) {
        const u32 at = statusField(kLife);
        const s32 before = at ? s16(rd16(at)) : 0, now = s16(rd16(snake + kOwnLife));
        if (now > 0 && now < before) {
            logf("mods", "one hit: it took %d of his %d, and now the rest", before - now, before);
            wr16(snake + kOwnLife, 0);
        }
    }
    orig(c);
}

}  // namespace rt
