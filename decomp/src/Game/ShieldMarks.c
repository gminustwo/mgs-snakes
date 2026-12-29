#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectFlags.h"
#include "Engine/Resource.h"
#include "Engine/Transform.h"
#include "Game/BouncingPiece.h"
#include "Game/ShieldMarks.h"
#include "Game/SoundPlace.h"

/* The marks on the guards' shields: up to 64 holes and cracks of bullets and 16 stains of blood, each a small model that goes where its
   shield goes. A shield is a bent plate, 500 wide and 800 high. */

#define SHIELDS 8
#define HOLES 64
#define STAINS 16

#define HALF_WIDTH 250.0f
#define HALF_HEIGHT 400.0f
#define BEND 1000.5f                /* the radius of the circle that it is a part of */
#define PI 3.1415937f

typedef struct ShieldMarks {
    Actor mActor;                   /* 0x0000 */
    Body* mShields[SHIELDS];        /* 0x0030  NULL: free */
    Lighting mHoleLights[SHIELDS];  /* 0x0050  the shield's, a little brighter */
    Lighting mStainLights[SHIELDS]; /* 0x0450  brighter still */
    Object* mHoles[HOLES];          /* 0x0850 */
    Vec4 mHolePlaces[HOLES];        /* 0x0950  seen from the shield */
    u8 xd50_[0x400];
    s16 mHoleTurns[HOLES];          /* 0x1150 */
    s32 mHoleShields[HOLES];        /* 0x11D0  which of mShields, -1: free */
    Object* mStains[STAINS];        /* 0x12D0 */
    Vec4 mStainPlaces[STAINS];      /* 0x1310 */
    u8 x1410_[0x100];
    s16 mStainTurns[STAINS];        /* 0x1510 */
    s32 mStainShields[STAINS];      /* 0x1530 */
} ShieldMarks;
CHECK_SIZEOF(ShieldMarks, 0x1570);

static ShieldMarks* sMarks;
/* 0, 1: the last hole is a crack at that side; -1: it isn't */
static s32 sCrackSide;              /* below, above */
static s32 sCrackEnd;               /* z below 0, above */
/* models, and how far from the edge a mark must be for them */
static s32 sStainSizes[2];
static s32 sStainModels[5];
static s32 sCrackSizes[3];
static s32 sCracksBelow[3];
static s32 sCracksAbove[3];
static s32 sCracksLeft[3];
static s32 sCracksRight[3];
static s32 sHoleSizes[6];
static s32 sHoleModels[6];

static s32 StainMake(ShieldMarks* self, s32 number, s32 shield, s32 kind) {
    self->mStains[number] = ObjectNew(ResourceGet(ResourceId(sStainModels[kind], 'k')), 0x34, 0);
    if (self->mStains[number] == NULL) {
        return 0;
    }
    ObjectAddFlags(self->mStains[number], 0x400000, 0x1000);
    self->mStains[number]->mGroups = self->mShields[shield]->mObject->mGroups;
    ObjectShow(self->mStains[number]);
    ObjectSetLighting(self->mStains[number], &self->mStainLights[shield]);
    return 1;
}

static s32 HoleMake(ShieldMarks* self, s32 number, s32 shield, s32 kind) {
    Model* model;

    if (kind < 100) {
        model = ResourceGet(ResourceId(sHoleModels[kind], 'k'));
    } else {
        kind -= 100;
        if (sCrackEnd != -1) {
            if (sCrackEnd == 0) {
                model = ResourceGet(ResourceId(sCracksLeft[kind], 'k'));
            } else {
                model = ResourceGet(ResourceId(sCracksRight[kind], 'k'));
            }
        } else {
            if (sCrackSide == 0) {
                model = ResourceGet(ResourceId(sCracksBelow[kind], 'k'));
            } else {
                model = ResourceGet(ResourceId(sCracksAbove[kind], 'k'));
            }
        }
    }
    self->mHoles[number] = ObjectNew(model, 0x34, 0);
    if (self->mHoles[number] == NULL) {
        return 0;
    }
    self->mHoles[number]->mGroups = self->mShields[shield]->mObject->mGroups;
    ObjectShow(self->mHoles[number]);
    ObjectSetLighting(self->mHoles[number], &self->mHoleLights[shield]);
    return 1;
}

static void HoleFree(ShieldMarks* self, s32 number) {
    if (self->mHoles[number] != NULL) {
        ObjectHide(self->mHoles[number]);
        ObjectFree(self->mHoles[number]);
        self->mHoles[number] = NULL;
    }
}

static void StainFree(ShieldMarks* self, s32 number) {
    if (self->mStains[number] != NULL) {
        ObjectHide(self->mStains[number]);
        ObjectFree(self->mStains[number]);
        self->mStains[number] = NULL;
    }
}

#define LIGHTING_ROWS (sizeof(Lighting) / sizeof(Vec4))
#define AT_LEAST(x, least) ((x) < (least) ? (least) : (x))

static void ShieldMarksUpdate(ShieldMarks* self) {
    Vec4 color;
    Angles turn;
    s32 i;
    Lighting* light;
    Vec4* colors;
    Lighting* bright;
    Vec4* brightColors;
    Vec4* place;
    s32* owner;
    s32 isSeen;
    Body** shield;

    shield = self->mShields;
    if (shield == NULL) {
        ActorEnd(self);
        return;
    }
    light = self->mHoleLights;
    bright = self->mStainLights;
    colors = light->mColors;
    brightColors = bright->mColors;
    for (i = 0; i < SHIELDS; i++) {
        if (*shield != NULL && (*shield)->mObject != NULL) {
            light->mPlaces = (*shield)->mObject->mLight->mPlaces;
            *(Matrix*)colors = (*shield)->mObject->mLight->mColorRows;
            color = colors[3];
            color.x = AT_LEAST(color.x, 32.0f);
            color.y = AT_LEAST(color.y, 32.0f);
            color.z = AT_LEAST(color.z, 32.0f);
            colors[3] = color;
            color = colors[1];
            color.x = AT_LEAST(color.x, 32.0f);
            color.y = AT_LEAST(color.y, 32.0f);
            color.z = AT_LEAST(color.z, 32.0f);
            colors[1] = color;
            bright->mPlaces = light->mPlaces;
            *(Matrix*)brightColors = *(Matrix*)colors;
            brightColors[3].x = 128.0f;
            brightColors[3].y = 128.0f;
            brightColors[3].z = 128.0f;
        }
        light++;
        colors += LIGHTING_ROWS;
        bright++;
        brightColors += LIGHTING_ROWS;
        shield++;
    }
    turn.x = 0;
    turn.z = 0;
    place = self->mHolePlaces;
    owner = self->mHoleShields;
    for (i = 0; i < HOLES; i++) {
        if (*owner != -1) {
            if (self->mShields[*owner] == NULL) {
                HoleFree(self, i);
                *owner = -1;
            } else if (self->mShields[*owner]->mFlags & 0x3000) {
                self->mHoles[i]->mFlags |= 0x3000;
            } else {
                self->mHoles[i]->mFlags &= ~0x3000;
                TransformSet(&self->mShields[*owner]->mObject->mMatrix);
                TransformMove(place);
                turn.y = self->mHoleTurns[i];
                TransformTurn(&turn);
                TransformToObject(self->mHoles[i]);
                ObjectUseTextures(self->mHoles[i], gTextureSet);
            }
        }
        if (*owner != -1) {
            self->mHoles[i]->mGroups = self->mShields[*owner]->mObject->mGroups;
        }
        place++;
        owner++;
    }
    turn.x = 0;
    turn.z = 0;
    place = self->mStainPlaces;
    owner = self->mStainShields;
    for (i = 0; i < STAINS; i++) {
        isSeen = 1;
        if (*owner == -1) {
            isSeen = 0;
        } else if (self->mShields[*owner] == NULL) {
            StainFree(self, i);
            *owner = -1;
            isSeen = 0;
        } else if (self->mShields[*owner]->mFlags & 0x3000 || gState->mFlags & 8) {
            self->mStains[i]->mFlags |= 0x3000;
        } else {
            self->mStains[i]->mFlags &= ~0x3000;
        }
        if (isSeen) {
            TransformSet(&self->mShields[*owner]->mObject->mMatrix);
            TransformMove(place);
            turn.y = self->mStainTurns[i];
            TransformTurn(&turn);
            TransformToObject(self->mStains[i]);
            ObjectUseTextures(self->mStains[i], gTextureSet);
        }
        if (*owner != -1) {
            self->mStains[i]->mGroups = self->mShields[*owner]->mObject->mGroups;
        }
        place++;
        owner++;
    }
}

/* Which stain fits there, 3 or 4, -1: none. The place is moved onto the shield. */
static s32 StainPlace(Vec4* place, s16* turn) {
    f32 toEnd, toSide, angle, x;
    s32 found, size;
    s32 i;

    if (place->z < 0.0f) {
        toEnd = HALF_WIDTH + place->z;
    } else {
        toEnd = HALF_WIDTH - place->z;
    }
    if (place->y < 0.0f) {
        toSide = HALF_HEIGHT + place->y;
    } else {
        toSide = HALF_HEIGHT - place->y;
    }
    if (toEnd < 70.0f && toSide < 70.0f) {
        return -1;
    }
    size = Random() & 1;
    found = 0;
    for (i = size; i >= 0; i--) {
        if (sStainSizes[i] < toEnd && sStainSizes[i] < toSide) {
            found = i;
            break;
        }
    }
    if (i <= -1) {
        return -1;
    }
    angle = asinf(place->z / BEND);
    x = BEND * (1.0f - cosf(angle));
    place->x = 37.5f - x;
    *turn = -2048.0f * angle / PI;
    return found + 3;
}

/* Which hole fits there: 0 to 5, or from 100 on a crack that runs to the edge; -1: none. */
static s32 HolePlace(Vec4* place, s16* turn) {
    f32 toEnd, toSide, angle, x;
    s32 found;
    s32 end, side;
    s32 i;

    if (place->z < 0.0f) {
        end = 0;
        toEnd = HALF_WIDTH + place->z;
    } else {
        end = 1;
        toEnd = HALF_WIDTH - place->z;
    }
    if (place->y < 0.0f) {
        side = 0;
        toSide = HALF_HEIGHT + place->y;
    } else {
        side = 1;
        toSide = HALF_HEIGHT - place->y;
    }
    if (toEnd < 70.0f && toSide < 70.0f) {
        return -1;
    }
    sCrackEnd = -1;
    sCrackSide = -1;
    i = (u32)Random() % 6;
    found = 0;
    for (; i >= 0; i--) {
        if (sHoleSizes[i] < toEnd && sHoleSizes[i] < toSide) {
            found = i;
            break;
        }
    }
    if (i <= -1) {
        for (i = 2; i >= 0; i--) {
            if (toEnd < toSide) {
                if (sCrackSizes[i] < toEnd) {
                    sCrackEnd = end;
                    if (end == 0) {
                        place->z = -HALF_WIDTH + sCrackSizes[i];
                        place->z += 2.0f;
                    } else {
                        place->z = HALF_WIDTH - sCrackSizes[i];
                        place->z -= 2.0f;
                    }
                    break;
                }
            } else {
                if (sCrackSizes[i] < toSide) {
                    sCrackSide = side;
                    if (side == 0) {
                        place->y = -HALF_HEIGHT + sCrackSizes[i];
                    } else {
                        place->y = HALF_HEIGHT - sCrackSizes[i];
                    }
                    break;
                }
            }
        }
        found = i + 100;
        if (i <= -1) {
            return -1;
        }
    }
    angle = asinf(place->z / BEND);
    x = BEND * (1.0f - cosf(angle));
    place->x = 67.5f - x;
    *turn = -2048.0f * angle / PI;
    return found;
}


void ShieldMarksClear(Body* shield, s32 isWhole) {
    Vec4 at;
    Angles turn;
    Matrix matrix;
    s32 hole, stain;
    s32* owners;
    s32* owner;
    s32 i;

    if (sMarks == NULL) {
        return;
    }
    owners = sMarks->mHoleShields;
    hole = -1;
    owner = owners;
    for (i = 0; i < HOLES; i++) {
        if (*owner != -1 && sMarks->mShields[*owner] == shield) {
            hole = *owner;
            break;
        }
        owner++;
    }
    if (hole != -1) {
        for (i = 0; i < HOLES; i++) {
            if (*owners == hole) {
                HoleFree(sMarks, i);
            }
            owners++;
        }
    }
    owners = sMarks->mStainShields;
    stain = -1;
    owner = owners;
    for (i = 0; i < STAINS; i++) {
        if (*owner != -1 && sMarks->mShields[*owner] == shield) {
            stain = *owner;
            break;
        }
        owner++;
    }
    if (stain != -1) {
        for (i = 0; i < STAINS; i++) {
            if (*owners == stain) {
                StainFree(sMarks, i);
            }
            owners++;
        }
    }
    if (!isWhole) {
        NewShieldBreak(shield);
        at.x = 54.0f;
        at.y = -100.0f;
        at.z = 203.0f;
        TransformSet(&shield->mObject->mMatrix);
        TransformMove(&at);
        TransformGet2(&matrix);
        at = matrix.mRow[3];
        turn.x = Random() & 0xFFF;
        turn.y = Random() & 0xFFF;
        turn.z = Random() & 0xFFF;
        NewBouncingPiece(&at, &turn, &lbl_7F493220, 0x2B6590, 180, 0.6f);
    }
    if (hole != -1) {
        sMarks->mShields[hole] = NULL;
    }
    if (stain != -1) {
        sMarks->mShields[stain] = NULL;
    }
}

void ShieldStain(Body* shield, s32 part) {
    s32 number, which;
    Vec4* place;
    Body** slot;
    s32 kind;
    s32 i;

    if (sMarks == NULL) {
        return;
    }
    for (i = 0; i < STAINS; i++) {
        if (sMarks->mStainShields[i] == -1) {
            break;
        }
    }
    if (i == STAINS) {
        return;
    }
    number = i;
    which = 0;
    slot = sMarks->mShields;
    for (i = 0; i < SHIELDS; i++) {
        if (*slot == shield) {
            which = i;
            break;
        }
        slot++;
    }
    if (i == SHIELDS) {
        slot = sMarks->mShields;
        for (i = 0; i < SHIELDS; i++) {
            if (*slot == NULL) {
                which = i;
                break;
            }
            slot++;
        }
        if (i == SHIELDS) {
            return;
        }
    }
    place = &sMarks->mStainPlaces[number];
    place->x = 0.0f;
    place->y = 0.0f;
    place->z = 0.0f;
    switch (part) {
    case -1:
        kind = 0;
        break;
    case 17:
    case 18:
    case 19:
    case 20:
        kind = 1;
        break;
    case 13:
    case 14:
    case 15:
    case 16:
        kind = 2;
        break;
    default:
        place->x = 180.0f * Random01() - 90.0f;
        place->y = 800.0f * Random01() - 400.0f;
        place->z = 500.0f * Random01() - 250.0f;
        kind = StainPlace(place, &sMarks->mStainTurns[number]);
        if (kind == -1) {
            return;
        }
        break;
    }
    *slot = shield;
    if (StainMake(sMarks, number, which, kind)) {
        sMarks->mStainShields[number] = which;
    }
}

void ShieldStainAll(Body* shield) {
    s32 i;

    for (i = 0; i < 8; i++) {
        ShieldStain(shield, 0);
    }
}

void ShieldHit(Body* shield, Vec4* at) {
    Matrix matrix;
    s32 number, which;
    Vec4* place;
    Body** slot;
    s32 kind;
    s32 i;

    if (sMarks == NULL) {
        return;
    }
    for (i = 0; i < HOLES; i++) {
        if (sMarks->mHoleShields[i] == -1) {
            break;
        }
    }
    if (i == HOLES) {
        return;
    }
    number = i;
    which = 0;
    slot = sMarks->mShields;
    for (i = 0; i < SHIELDS; i++) {
        if (*slot == shield) {
            which = i;
            break;
        }
        slot++;
    }
    if (i == SHIELDS) {
        slot = sMarks->mShields;
        for (i = 0; i < SHIELDS; i++) {
            if (*slot == NULL) {
                which = i;
                break;
            }
            slot++;
        }
        if (i == SHIELDS) {
            return;
        }
    }
    MatrixInvertTo(&matrix, &shield->mObject->mMatrix);
    TransformSet(&matrix);
    place = &sMarks->mHolePlaces[number];
    TransformPoints(at, place, 1);
    kind = HolePlace(place, &sMarks->mHoleTurns[number]);
    if (kind == -1) {
        return;
    }
    *slot = shield;
    if (HoleMake(sMarks, number, which, kind)) {
        sMarks->mHoleShields[number] = which;
        SoundPlayAt(0x1CA, at, 0);
    }
}

static void ShieldMarksEnd(ShieldMarks* self) {
    s32 i;

    for (i = 0; i < HOLES; i++) {
        HoleFree(self, i);
    }
    for (i = 0; i < STAINS; i++) {
        StainFree(self, i);
    }
    sMarks = NULL;
}

static s32 ShieldMarksInit(ShieldMarks* self) {
    s32 i;

    for (i = 0; i < HOLES; i++) {
        self->mHoleShields[i] = -1;
    }
    for (i = 0; i < STAINS; i++) {
        self->mStainShields[i] = -1;
    }
    for (i = 0; i < SHIELDS; i++) {
        self->mShields[i] = NULL;
    }
    sHoleModels[0] = 0x26948F;
    sHoleModels[1] = 0x269490;
    sHoleModels[2] = 0x269491;
    sHoleModels[3] = 0x269492;
    sHoleModels[4] = 0x269493;
    sHoleModels[5] = 0x269494;
    sHoleSizes[0] = 45;
    sHoleSizes[1] = 47;
    sHoleSizes[2] = 49;
    sHoleSizes[3] = 55;
    sHoleSizes[4] = 67;
    sHoleSizes[5] = 78;
    sCracksRight[0] = 0x267091;
    sCracksRight[1] = 0x267090;
    sCracksRight[2] = 0x26708F;
    sCracksLeft[0] = 0x267151;
    sCracksLeft[1] = 0x267150;
    sCracksLeft[2] = 0x26714F;
    sCracksAbove[0] = 0x2671B1;
    sCracksAbove[1] = 0x2671B0;
    sCracksAbove[2] = 0x2671AF;
    sCracksBelow[0] = 0x266F91;
    sCracksBelow[1] = 0x266F90;
    sCracksBelow[2] = 0x266F8F;
    sCrackSizes[0] = 10;
    sCrackSizes[1] = 17;
    sCrackSizes[2] = 25;
    sStainModels[0] = 0x26E02F;
    sStainModels[1] = 0x26E030;
    sStainModels[2] = 0x26E031;
    sStainModels[3] = 0x26E032;
    sStainModels[4] = 0x26E033;
    sStainSizes[0] = 70;
    sStainSizes[1] = 60;
    return 0;
}

void* NewShieldMarks(void) {
    ShieldMarks* self;

    if (sMarks != NULL) {
        return NULL;
    }
    self = ActorNew(8, kActorNoLowMemory, sizeof(ShieldMarks), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ShieldMarksUpdate, (ActorFunc)ShieldMarksEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (ShieldMarksInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    sMarks = self;
    return self;
}
