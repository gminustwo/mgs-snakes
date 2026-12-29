#include "Engine/GameState.h"
#include "Game/Body.h"
#include "Game/Book.h"
#include "Game/C4.h"
#include "Game/CastShadows.h"
#include "Game/Claymore.h"
#include "Game/Control.h"
#include "Game/Ground.h"
#include "Game/HeldGun.h"
#include "Game/Items.h"
#include "Game/LifeBar.h"
#include "Game/LooseThing.h"
#include "Game/MapDoor.h"
#include "Game/MerylAlly.h"
#include "Game/Nikita.h"
#include "Game/PhotoCheck.h"
#include "Game/QuickChange.h"
#include "Game/SnakeLook.h"
#include "Game/SnakeOrder.h"
#include "Game/SnakeReset.h"
#include "Game/Status.h"
#include "Game/StingerSight.h"
#include "Game/WeaponUse.h"

/* What Snake holds and wears, as others ask for it, and how all that belongs to him begins in a new stage. */

enum { kFirstNikitaFrames = 1260 };
enum { kSocom = 1, kRifle = 2, kPistol = 3 };       /* as in Game/HeldGun.c */

/* Models of weapons, and the same with their suppressors (guesses, see Game/HeldGun.c). */
enum {
    kSocomModel = 0x5176B7,
    kRifleModel = 0x31792F, kRifleModelSuppressed = 0x47F3BE,
    kPistolModel = 0x2F1211, kPistolModelSuppressed = 0x2F1212
};

extern u8 lbl_80580944, lbl_80580945;               /* nobody else seems to use them */
extern s32 lbl_80580960;
extern s32 lbl_8058096C, lbl_80580970, lbl_80580974;
extern s32 lbl_80580A2C;
extern void (*lbl_80580ABC)(SnakeActor* self);      /* in place of what the weapon's button does, or NULL */
extern Body* lbl_80580B50;
extern f32 lbl_7F4860A8;

static s32 sGuns[3] = {kSocom, kRifle, kPistol};    /* 7F4860E8 */
static s32 sGunModels[3] = {kSocomModel, kRifleModel, kPistolModel};        /* 7F4860F4 */

s32 SnakeStance(void) {
    if (lbl_80580B64 == NULL) {
        return 0;
    }
    return lbl_80580B64->mWeapon;
}

s32 SnakeItemInUse(void) {
    if (lbl_80580B64 == NULL) {
        return 0;
    }
    return lbl_80580B64->mItem;
}

/* All that has to do with weapons. */
static void WeaponsReset(void) {
    s32 i;

    gWeaponChanged = 0;
    lbl_7F4860E0 = -1;
    lbl_80580B58 = NULL;
    lbl_80580B54 = NULL;
    lbl_80580B48 = 0;
    lbl_80580A24 = -1;
    lbl_80580944 = 0;
    lbl_80580945 = 0;
    lbl_80580946 = 0;
    gClaymores = 0;
    lbl_80580949 = 0;
    gBooks = 0;
    lbl_80580A2C = 0;
    gNikitaTime = kFirstNikitaFrames;
    gNikitaTimeLeft = 0;
    gNikitaState[0] = kNikitaNone;
    MapDoorsClear();
    gNikitaDoor = NewMapDoorBetween(0x6E8E86, lbl_80580AA8, lbl_80580AA8);
    gMissilesFly = 0;
    lbl_8058095C = 0;
    lbl_80580960 = 0;
    NewC4Detonator();
    NewLooseThings();
    lbl_80580000 = NULL;
    lbl_80580974 = 0;
    gNikitaMin.x = -1000000.0f;
    gNikitaMin.y = -1000000.0f;
    gNikitaMin.z = -1000000.0f;
    gNikitaMax.x = 1000000.0f;
    gNikitaMax.y = 1000000.0f;
    gNikitaMax.z = 1000000.0f;
    lbl_7F4860E4[0] = 1;
    for (i = 0; i < 3; i++) {
        if (gState->mWeapon == sGuns[i]) {
            lbl_7F4860E4[0] = sGunModels[i];
            break;
        }
    }
    if (lbl_7F4860E4[0] == kPistolModel) {
        if (gState->x138_ & 0x10) {
            lbl_7F4860E4[0] = kPistolModelSuppressed;
        }
    } else if (lbl_7F4860E4[0] == kRifleModel) {
        if (gState->x138_ & 0x80) {
            lbl_7F4860E4[0] = kRifleModelSuppressed;
        }
    }
}

/* And with items. */
static void ItemsReset(void) {
    lbl_80580B50 = NULL;
    lbl_80580B4C = NULL;
    gItemChanged = 0;
    lbl_7F4860E1 = -1;
    lbl_80580950 = 0;
    lbl_80580954 = 0;
    lbl_80580958 = 0;
    lbl_805809A0 = NULL;
    lbl_805809A4 = NULL;
    lbl_805809A8 = NULL;
}

static void StatusReset(void);

void SnakeStageReset(void) {
    StatusReset();
    fn_7F07AA5C(0, 0);
    if (gState->mFlags & 0x1000) {
        BelongingsUse(0);
    } else {
        BelongingsUse(1);
    }
    lbl_80580A1C = 0;
    lbl_80580ADC.mNext = NULL;
    lbl_80580AD4.mNext = NULL;
    lbl_80580AC8 = NULL;
    lbl_805809AC = 0;
    lbl_80580AC4 = NULL;
    lbl_80580AC0 = NULL;
    lbl_80580ABC = NULL;
    lbl_80580AB0[0] = NULL;
    lbl_80580AB0[1] = NULL;
    lbl_80580AB0[2] = NULL;
    lbl_80580AAC = -1;
    WeaponsReset();
    ItemsReset();
    gWeaponsBarred = 0;
    gItemsBarred = 0;
    gWeaponFlagsBarred = 0;
    gItemFlagsBarred = 0;
    gWeaponsBarred2 = 0;
    gItemsBarred2 = 0;
    lbl_7F4860A8 = 1.0f;
    if (gState->mLastWeapon < 0 || gState->mLastWeapon >= kWeapons) {
        gState->mLastWeapon = 0;
    }
    if (gState->mLastItem < 0 || gState->mLastItem >= kItems) {
        gState->mLastItem = 0;
    }
    lbl_80580964 = NULL;
    lbl_80580968 = NULL;
    lbl_8058096C = 0;
    lbl_80580970 = 0;
    lbl_80580A7C = lbl_7F493220;
    lbl_80580B64 = NULL;
    gSnakeControl = NULL;
    SnakeActorPtr = NULL;
    lbl_80580B44 = NULL;
    lbl_7F4860AC[0] = 640;
    lbl_7F4860AC[1] = -800;
    lbl_7F4860B4[0] = 1024;
    lbl_7F4860B4[1] = -1024;
    lbl_7F4860BC = 16;
    lbl_7F4860C0[0] = 16;
    lbl_7F4860C4[0] = 0;
    lbl_7F4860C4[1] = 0;
    lbl_7F4860CC[0] = 0;
    lbl_7F4860CC[1] = 0;
    lbl_7F4860D4 = -1;
    lbl_7F4860D8 = -1;
    lbl_7F4860DC = -1.0f;
    lbl_805809B8 = NULL;
    lbl_805809B4 = NULL;
    lbl_805809B0 = 0;
    lbl_80580AF0 = 0;
    fn_7F27E020();
}

static void StatusReset(void) {
    gSnakeStatus = 0;
    gSnakeStatus2 = 0;
}

/* What a stage leaves for the next one: whether he had the bit 0x1000000. */
void SnakeKeepStatus(void) {
    if (SnakeStatus(0x1000000, 0) != 0) {
        gState->x138_ |= 1;
    }
}

void SnakeTakeStatus(void) {
    if (gState->x138_ & 1) {
        fn_7F07AA5C(0x1000000, 0);
        gState->x138_ &= ~1;
    }
}

s32 fn_7F2BBB00(Vec4* to, s32 map, Vec4* at, s32 r6, s32 r7) {
    if (lbl_80580964 == NULL) {
        return 0;
    }
    return lbl_80580964(to, map, at, r6, r7);
}
