#include "Game/WaterFoam.h"

#include "Engine/Actor.h"
#include "Engine/Memory.h"
#include "Engine/Scratchpad.h"
#include "Engine/Message.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Game/Effects.h"
#include "Game/PrimTools.h"
#include "Game/Situation.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Foam under water, where the pieces of a stream are (guesses): each piece has two sprites that stay behind it and rise to the surface.
 * The first six stay with their pieces. */

enum { kFoamPoints = 2, kFoamStill = 6, kFoamAdded = 16 };

typedef struct WaterFoam {
    Actor mActor;                   /* 0x00 */
    s32 mName;                      /* 0x30 */
    u8 x34_[0x4];
    Message* mMessages;             /* 0x38 */
    s32 mIsHidden;                  /* 0x3C  by messages 0 and 1; it stands still then, but is drawn */
    s32 mCount;                     /* 0x40 */
    s16* mLengths;                  /* 0x44  how many sprites of each are there */
    Vec4* mLast;                    /* 0x48  mPlaces of the last frame */
    s16* mStates;                   /* 0x4C  the owner's: 0: not there, 1: it begins, 2 */
    Vec4* mPlaces;                  /* 0x50  the owner's */
    Prim* mPrim;                    /* 0x54 */
} WaterFoam;
CHECK_SIZEOF(WaterFoam, 0x58);

static void WaterFoamMessages(WaterFoam* self) {
    Message* message;
    s32 i, count;

    count = MessagesFor(self->mName, &self->mMessages);
    message = self->mMessages;
    for (i = 0; i < count; i++) {
        switch (message->mWords[0]) {
        case 0:
            self->mIsHidden = 0;
            break;
        case 1:
            self->mIsHidden = 1;
            break;
        }
        message++;
    }
}

static void WaterFoamUpdate(WaterFoam* self) {
    f32* step;
    s32 done, added;
    f32* steps;
    s32 i;
    PrimSprite* shown;
    s32 k;
    s16* length;
    Vec4* last;
    s16* state;
    Prim* prim;
    Vec4* place;
    Vec4* before;
    Vec4* points;
    Vec4* point;
    PrimSprite* sprite;
    s32 old;
    PrimSprite* sprites;
    Vec4* to;
    s32 n, buffer;

    WaterFoamMessages(self);
    if (self->mIsHidden) {
        return;
    }
    prim = self->mPrim;
    PrimUseTexture(prim, gTextureSet);
    prim->mBuffer ^= 1;
    steps = (f32*)&gScratchpad[0x3000];
    buffer = prim->mBuffer;
    length = self->mLengths;
    last = self->mLast;
    state = self->mStates;
    place = self->mPlaces;
    before = prim->mPoints[(buffer + 1) % 2];
    points = prim->mPoints[buffer];
    sprites = prim->mVertices[buffer];
    fn_7F1C77B0(steps, 0x400);
    for (i = 0; i < self->mCount; i++) {
        if (*state > 0 || (i < kFoamStill && *state == 2)) {
            Vec4 way;

            old = *length;
            step = steps;
            done = 0;
            *length = old + kFoamAdded;
            if (*length > kFoamPoints) {
                *length = kFoamPoints;
                added = kFoamPoints - old;
            } else {
                added = kFoamAdded;
            }
            PSVEC4Subtract(place, last, &way);
            if (old < kFoamPoints) {
                point = points + old;
                sprite = sprites + old;
                memcpy(points, before, *length * sizeof(Vec4));
                for (k = 0; k < added; k++) {
                    f32 part = Random01();

                    if (i < kFoamStill) {
                        point->x = 20.0f * RandomBothWays() + place->x;
                        point->y = place->y - 600.0f;
                        point->z = 20.0f * RandomBothWays() + place->z;
                    } else {
                        point->x = way.x * part + last->x + 200.0f * RandomBothWays();
                        point->y = 200.0f + (way.y * part + last->y - 600.0f);
                        point->z = way.z * part + last->z + 200.0f * RandomBothWays();
                    }
                    sprite->a = 0;
                    sprite++;
                    point++;
                }
            } else if (*length != 0) {
                memcpy(points, before, *length * sizeof(Vec4));
            }
            to = points;
            shown = sprites;
            for (n = 0; n < *length; n++) {
                if (i >= kFoamStill) {
                    to->x += step[0];
                    to->y += -kGravity / 96.0f * to->w;
                    to->z += step[1];
                    step += 2;
                }
                if (to->y >= lbl_80556DEC - 600.0f) {
                    if (i < kFoamStill) {
                        shown->a = 16;
                    } else if (shown->a != 0) {
                        shown->a--;
                    } else {
                        done++;
                    }
                } else if (shown->a < 8) {
                    shown->a++;
                }
                to++;
                shown++;
            }
            if (done == kFoamPoints) {
                *state = 0;
                *length = 0;
            }
            *last = *place;
            if (*state == 1) {
                *length = 0;
            }
        }
        length++;
        last++;
        state++;
        place++;
        before += kFoamPoints;
        points += kFoamPoints;
        sprites += kFoamPoints;
    }
}

static void WaterFoamEnd(WaterFoam* self) {
    self->mPrim = PrimEnd(self->mPrim);
    if (self->mLast != NULL) {
        GV_FreeMemory(self->mLast);
    }
    if (self->mLengths != NULL) {
        GV_FreeMemory(self->mLengths);
    }
}

static s32 WaterFoamMakePrim(WaterFoam* self, Prim* prim, Texture* texture, s32 color) {
    s32 r, g, b, a;
    Vec4* point;
    Vec4* points0;
    Vec4* points1;
    PrimSprite* sprites0;
    PrimSprite* sprites1;
    s32 i;
    s32 k;
    Vec4* from;
    PrimSprite* sprite;

    prim->mPriority = -10000;
    PrimSetTexture(prim, texture);
    points0 = prim->mPoints[0];
    points1 = prim->mPoints[1];
    sprites0 = prim->mVertices[0];
    sprites1 = prim->mVertices[1];
    r = (u32)color >> 24;
    g = color >> 16 & 0xFF;
    b = color >> 8 & 0xFF;
    a = color & 0xFF;
    for (i = 0; i < self->mCount; i++) {
        point = points0;
        for (k = 0; k < kFoamPoints; k++) {
            point->w = 500.0f * Random01() + 1200.0f;
            point++;
        }
        memcpy(points1, points0, kFoamPoints * sizeof(Vec4));
        sprite = sprites0;
        from = points0;
        for (k = 0; k < kFoamPoints; k++) {
            sprite->mHeight = sprite->mWidth = from->w;
            sprite->u0 = 0;
            sprite->v0 = 0;
            sprite->u1 = 0x1000;
            sprite->v1 = 0x1000;
            sprite->r = r;
            sprite->g = g;
            sprite->b = b;
            sprite->a = a;
            from++;
            sprite++;
        }
        memcpy(sprites1, sprites0, kFoamPoints * sizeof(PrimSprite));
        points0 += kFoamPoints;
        points1 += kFoamPoints;
        sprites0 += kFoamPoints;
        sprites1 += kFoamPoints;
    }
    return 1;
}

static s32 WaterFoamInit(WaterFoam* self, s32 name, Vec4* places, s16* states, s32 count, s32 color) {
    Prim* prim;
    Texture* texture;
    s32 i;
    s16* length;
    Vec4* last;
    Vec4* place;

    self->mName = name;
    self->mCount = count;
    self->mPlaces = places;
    self->mStates = states;
    self->mIsHidden = 0;
    if ((self->mLast = GV_AllocMemory(self->mCount * sizeof(Vec4))) == NULL) {
        return -1;
    }
    MemClear(self->mLast, self->mCount * sizeof(Vec4));
    if ((self->mLengths = GV_AllocMemory(self->mCount * sizeof(s16))) == NULL) {
        return -1;
    }
    MemClear(self->mLengths, self->mCount * sizeof(s16));
    length = self->mLengths;
    last = self->mLast;
    place = self->mPlaces;
    for (i = 0; i < self->mCount; i++) {
        *last++ = *place++;
        *length++ = 0;
    }
    prim = self->mPrim = PrimNew(0xA0004, self->mCount, kFoamPoints, 0);
    if (prim == NULL) {
        return -1;
    }
    texture = TextureFind(0x36D73B);
    if (color != 0) {
        WaterFoamMakePrim(self, prim, texture, ColorPack((u32)color >> 24, (u32)color >> 16, (u32)color >> 8, color));
    } else {
        WaterFoamMakePrim(self, prim, texture, ColorPack(0x80, 0x7A, 0x80, 8));
    }
    prim->mAlpha = 0x48;
    return 0;
}

void* NewWaterFoam(s32 name, Vec4* places, s16* states, s32 count, s32 color) {
    WaterFoam* self = ActorNew(9, kActorNoLowMemory, sizeof(WaterFoam), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)WaterFoamUpdate, (ActorFunc)WaterFoamEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (WaterFoamInit(self, name, places, states, count, color) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
