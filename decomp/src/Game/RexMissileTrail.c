#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Math.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Scratchpad.h"
#include "Engine/System.h"
#include "Game/AxisTurn.h"
#include "Game/Control.h"
#include "Game/RexMissileTrail.h"
#include "Runtime/String.h"

enum { kPieces = 16, kPuffs = 16, kAll = kPieces * kPuffs, kNew = 4, kFlames = 32 };

/* 0 to n - 1; rand gives 15 bits */
#define RANDOM(n) ((u32)(rand() * (n)) >> 15)

typedef struct RexMissileTrail {
    Actor mActor;                   /* 0x0000 */
    s32 mMap;                       /* 0x0030 */
    Prim* mSmoke;                   /* 0x0034  the oldest puffs first, four new ones a frame */
    Matrix* mAt;                    /* 0x0038  the missile's */
    s32 mState;                     /* 0x003C  kBurns ... */
    s32 mFrames;                    /* 0x0040  since it is out */
    Matrix mBefore;                 /* 0x0044  *mAt a frame ago */
    Prim* mFlame;                   /* 0x0084 */
    Vec4 mWays[kAll];               /* 0x0088  how far off the missile's middle each puff started, w 0: kept, never used */
    Vec4 mOffset;                   /* 0x1088  the last puff's, from the missile */
    s16 mWiden[2][kAll];            /* 0x1098  a frame, for each of the prim's buffers */
    s16 mHeighten[2][kAll];         /* 0x1498 */
} RexMissileTrail;
CHECK_OFFSETOF(RexMissileTrail, mOffset, 0x1088);
CHECK_SIZEOF(RexMissileTrail, 0x1898);

enum { kBurns, kOut };

static void RexMissileTrailUpdate(RexMissileTrail* self) {
    Prim* prim;
    Vec4* newPoints;
    Vec4* points;
    Vec4 offsets[kNew + 1];         /* the newest first, the last frame's at the end */
    Vec4* oldPoints;
    Vec4* newWays;
    PrimSprite* sprites;
    s32 old;
    s16* oldWiden;
    s16* oldHeighten;
    PrimSprite* oldSprites;
    s32 j;
    PrimSprite* newSprites;
    Matrix at;
    Vec4 offset;
    u8* pad = (u8*)gScratchpad;
    s32 k, n;
    s16* newWiden;
    s16* newHeighten;

    gCurrentMap = self->mMap;
    fn_7F2D2EE0();
    prim = self->mSmoke;
    prim->mFlags &= ~0x3000;
    old = prim->mBuffer;
    oldPoints = prim->mPoints[old];
    oldSprites = prim->mVertices[old];
    oldWiden = self->mWiden[old];
    oldHeighten = self->mHeighten[old];
    prim->mBuffer ^= 1;
    points = prim->mPoints[prim->mBuffer];
    sprites = prim->mVertices[prim->mBuffer];
    for (n = 0; n < gFrameTicks + 1; n++) {
    newPoints = (Vec4*)(pad + 0xFC0);
    newWays = (Vec4*)(pad + 0x1FC0);
    newSprites = (PrimSprite*)(pad + 0x2FC0);
    newWiden = (s16*)(pad + 0x35F8);
    newHeighten = (s16*)(pad + 0x37F8);
        at = *self->mAt;
        fn_7F1156C8(&at.mRow[3], &self->mAt->mRow[3], &self->mBefore.mRow[3], (f32)(n + 1) / (f32)(gFrameTicks + 1));
        memcpy(pad, oldPoints + kNew, (kAll - kNew) * sizeof(Vec4));
        memcpy(pad + 0x1000, self->mWays + kNew, (kAll - kNew) * sizeof(Vec4));
        memcpy(pad + 0x2000, oldSprites + kNew, (kAll - kNew) * sizeof(PrimSprite));
        memcpy(pad + 0x3400, oldWiden + kNew, (kAll - kNew) * sizeof(s16));
        memcpy(pad + 0x3600, oldHeighten + kNew, (kAll - kNew) * sizeof(s16));
        switch (self->mState) {
        case kBurns:
            offset.z = (s32)(RANDOM(80) - 900);
            offset.x = (s32)(RANDOM(80) - 40);
            offset.y = (s32)(RANDOM(80) - 40);
            offset.w = 0.0f;
            offsets[4] = self->mOffset;
            offsets[0] = offset;
            PSVEC4Add(&offsets[0], &offsets[4], &offsets[2]);
            PSVEC4Scale(&offsets[2], &offsets[2], 0.5f);
            offsets[2].z += (s32)RANDOM(40);
            offsets[2].x += (s32)(RANDOM(40) - 20);
            offsets[2].y += (s32)(RANDOM(40) - 20);
            PSVEC4Add(&offsets[0], &offsets[2], &offsets[1]);
            PSVEC4Scale(&offsets[1], &offsets[1], 0.5f);
            offsets[1].z += (s32)RANDOM(20);
            offsets[1].x += (s32)(RANDOM(20) - 10);
            offsets[1].y += (s32)(RANDOM(20) - 10);
            PSVEC4Add(&offsets[2], &offsets[4], &offsets[3]);
            PSVEC4Scale(&offsets[3], &offsets[3], 0.5f);
            offsets[3].z += (s32)RANDOM(20);
            offsets[3].x += (s32)(RANDOM(20) - 10);
            offsets[3].y += (s32)(RANDOM(20) - 10);
            self->mOffset = offset;
            for (k = 0; k < kNew; k++) {
                Vec4 turn, size, growth;

                fn_7F1156C8(&newPoints[k], &newPoints[-1], &at.mRow[3], (k + 1) / 4.0f);
                newSprites[k] = newSprites[-1];
                newSprites[k].r = 0x80;
                newSprites[k].g = 0x80;
                newSprites[k].b = 0x80;
                newSprites[k].a = 0x40;
                AngleToCircle(&turn.x, TurnToRadians(RANDOM(4096)));
                PSVEC4Scale(&turn, &size, 250.0f);
                PSVEC4Scale(&turn, &growth, 34.0f);
                newSprites[k].mWidth = (s32)size.x;
                newSprites[k].mHeight = (s32)size.y;
                newWiden[k] = (s32)growth.x;
                newHeighten[k] = (s32)growth.y;
                MatrixApply(&at, &offsets[k], &newWays[k]);
                newWays[k].w = 0.0f;
            }
            break;
        case kOut:
            for (j = 0; j < kNew; j++) {
                newPoints[j].x = 0.0f;
                newPoints[j].y = 0.0f;
                newPoints[j].z = 0.0f;
                newPoints[j].w = 1.0f;
                newSprites[j].a = 0;
                newSprites[j].mWidth = 0;
                newSprites[j].mHeight = 0;
            }
            self->mFrames++;
            break;
        }
        {
            PrimSprite* sprite = (PrimSprite*)(pad + 0x2000);
            s16* widen = (s16*)(pad + 0x3400);
            s16* heighten = (s16*)(pad + 0x3600);
            s32 i;

            for (i = 0; i < kAll; i++) {
                if (sprite->a != 0) {
                    sprite->mWidth += *widen;
                    sprite->mHeight += *heighten;
                    sprite->r = (i + 1) * 0x80 / kAll;
                    sprite->g = (i + 1) * 0x80 / kAll;
                    sprite->b = (i + 1) * 0x80 / kAll;
                    sprite->a = (i + 1) * 0x40 / kAll;
                }
                sprite++;
                widen++;
                heighten++;
            }
        }
        memcpy(points, pad, kAll * sizeof(Vec4));
        memcpy(self->mWays, pad + 0x1000, kAll * sizeof(Vec4));
        memcpy(sprites, pad + 0x2000, kAll * sizeof(PrimSprite));
        memcpy(self->mWiden[prim->mBuffer], pad + 0x3400, kAll * sizeof(s16));
        memcpy(self->mHeighten[prim->mBuffer], pad + 0x3600, kAll * sizeof(s16));
    }
    self->mBefore = *self->mAt;
    self->mFlame->mBuffer ^= 1;
    if (self->mState != kBurns) {
        self->mFlame->mFlags |= 0x3000;
    }
    if (self->mFrames > 0x40) {
        ActorEnd(self);
    }
}

static void RexMissileTrailEnd(RexMissileTrail* self) {
    PrimDelete(self->mSmoke);
    PrimDelete(self->mFlame);
}

static s32 RexMissileTrailMessage(void* actor, s32 message, s32 value) {
    RexMissileTrail* self = actor;

    switch (message) {
    case 0x4665DC01:
        self->mState = kOut;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

static s32 RexMissileTrailInit(RexMissileTrail* self, Matrix* at) {
    void* texture;
    f32 step;
    u8* pad = gScratchpad;
    PrimSprite* fire;
    Vec4* place;
    Prim* prim;
    void* flameTexture;
    s32 k;
    Vec4* point;
    PrimSprite* sprite;
    s16* widen;
    s16* heighten;
    s32 n, i;
    Prim* flame;
    s32 buffer, blue;

    self->mMap = gCurrentMap;
    self->mAt = at;
    self->mBefore = *at;
    texture = TextureFind(0x9695E3);
    prim = self->mSmoke = PrimNew(0xA0005, kPieces, kPuffs, 0);
    if (prim == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mFlags |= 0x3000;
    point = (Vec4*)pad;
    for (i = 0; i < kPieces; i++) {
        for (k = 0; k < kPuffs; k++) {
            *point = at->mRow[3];
            point++;
        }
    }
    memcpy(prim->mPoints[0], pad, kAll * sizeof(Vec4));
    memcpy(prim->mPoints[1], pad, kAll * sizeof(Vec4));
    sprite = (PrimSprite*)(pad + 0x2000);
    widen = (s16*)(pad + 0x3400);
    heighten = (s16*)(pad + 0x3600);
    for (i = 0; i < kPieces; i++) {
        for (k = 0; k < kPuffs; k++) {
            sprite->u0 = 0;
            sprite->v0 = 0;
            sprite->u1 = 0x1000;
            sprite->v1 = 0x1000;
            sprite->r = 0;
            sprite->g = 0;
            sprite->b = 0;
            sprite->a = 0;
            sprite->mWidth = 0;
            sprite->mHeight = 0;
            *widen = 0;
            *heighten = 0;
            sprite++;
            widen++;
            heighten++;
        }
    }
    memcpy(prim->mVertices[0], pad + 0x2000, kAll * sizeof(PrimSprite));
    memcpy(prim->mVertices[1], pad + 0x2000, kAll * sizeof(PrimSprite));
    memcpy(self->mWiden[0], pad + 0x3400, kAll * sizeof(s16));
    memcpy(self->mWiden[1], pad + 0x3400, kAll * sizeof(s16));
    memcpy(self->mHeighten[0], pad + 0x3600, kAll * sizeof(s16));
    memcpy(self->mHeighten[1], pad + 0x3600, kAll * sizeof(s16));
    flameTexture = TextureFind(0xBBA1ED);
    flame = PrimNew(0xA0004, 1, kFlames, 0);
    self->mFlame = flame;
    PrimSetTexture(flame, flameTexture);
    flame->mAlpha = 0x48;
    flame->mParent = self->mAt;
    for (buffer = 0; buffer < 2; buffer++) {
        place = flame->mPoints[buffer];
        fire = flame->mVertices[buffer];
        blue = buffer * 8 + 64;
        step = buffer * 5 + 70;
        for (n = 0; n < kFlames; n++) {
            place->x = 0.0f;
            place->y = 0.0f;
            place->z = -n * step + -400.0f;
            place->w = 1.0f;
            place++;
            fire->mWidth = n * 20 + 50;
            fire->mHeight = n * 20 + 50;
            fire->r = buffer * 8 + 32;
            fire->g = buffer * 8 + 32;
            fire->b = blue;
            fire->a = 0x80 - n * 4;
            fire->u0 = 0;
            fire->v0 = 0;
            fire->u1 = 0x1000;
            fire->v1 = 0x1000;
            fire++;
        }
    }
    return 0;
}

void* NewRexMissileTrail(Matrix* at) {
    RexMissileTrail* self = ActorNew(9, 0x2000, sizeof(RexMissileTrail), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)RexMissileTrailUpdate, (ActorFunc)RexMissileTrailEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (RexMissileTrailInit(self, at) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, RexMissileTrailMessage);
    }
    return self;
}
