#include "Engine/Prim.h"
#include "Engine/Scratchpad.h"
#include "Engine/Transform.h"
#include "Game/HeadMarks.h"
#include "Game/Watcher.h"

/* The letters that rise from a sleeper ("zzz"): four sprites that take turns, winding upwards, growing and fading in and out. */

enum { kLetters = 4, kLetterFrames = 160, kFadeIn = 50 };

static s32 SleepMarksMessage(SleepMarks* self, s32 message, s32 value) {
    switch (message) {
    case 0:
        self->mPeriod = 160 / (value + 1);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

/* Where a letter is at an age. */
static void SleepMarkPlace(Matrix* matrix, Vec4* to, s32 age, Vec4* offset) {
    Vec4* from = (Vec4*)(gScratchpad + 0x2000);
    Vec4* place = from + 1;
    Vec4* wound = place + 1;
    Angles turn;

    from->x = 1.2f * age;
    from->y = 0.0f;
    from->z = 0.0f;
    from->w = 1.0f;
    turn.x = 0;
    turn.y = age * 64 % 4096;
    turn.z = 0;
    TransformMake(&lbl_7F493220, &turn);
    TransformPoints(from, wound, 1);
    from->x = offset->x;
    from->y = offset->y;
    from->z = offset->z;
    from->w = offset->w;
    TransformSet(matrix);
    TransformDirections(from, from, 1);
    place->x = from->x + matrix->mRow[3].x;
    place->y = 200.0f + 2.5f * age + matrix->mRow[3].y;
    place->z = from->z + matrix->mRow[3].z;
    turn.x = 0;
    turn.y = 0;
    turn.z = 0;
    TransformMake(place, &turn);
    TransformPoints(wound, to, 1);
}

static u16 ClampByte(s16 value) {
    if (value > 0xFF) {
        value = 0xFF;
    }
    if (value < 0) {
        value = 0;
    }
    return value;
}

static void SleepMarkGrow(PrimSprite* sprite, s32 age, s16* color) {
    sprite->r = ClampByte(sprite->r + color[0]);
    sprite->g = ClampByte(sprite->g + color[1]);
    sprite->b = ClampByte(sprite->b + color[2]);
    sprite->mWidth = 0.5f * age;
    sprite->mHeight = 0.5f * age;
}

static void SleepMarksUpdate(SleepMarks* self) {
    s32 i;
    s32 age;
    Prim* prim = self->mPrim;
    Vec4* point;
    PrimSprite* sprite;
    s16 color[3];

    PrimUseTexture(prim, *self->mMaps);
    prim->mBuffer ^= 1;
    point = prim->mPoints[prim->mBuffer];
    sprite = prim->mVertices[prim->mBuffer];
    for (i = 0; i < kLetters; i++) {
        *sprite = ((PrimSprite*)prim->mVertices[1 - prim->mBuffer])[i];
        age = self->mAges[i];
        if (age > kLetterFrames) {
            sprite->r = 0;
            sprite->g = 0;
            sprite->b = 0;
            *point = lbl_7F493220;
            self->mAges[i] = -1;
        } else if (age > kFadeIn) {
            color[0] = 0;
            color[1] = 0;
            color[2] = 0;
            SleepMarkPlace(self->mMatrix, point, age, &self->mOffset);
            SleepMarkGrow(sprite, age, color);
            self->mAges[i]++;
        } else if (age >= 0) {
            color[0] = 2;
            color[1] = 3;
            color[2] = 3;
            SleepMarkPlace(self->mMatrix, point, age, &self->mOffset);
            SleepMarkGrow(sprite, age, color);
            self->mAges[i]++;
        }
        point++;
        sprite++;
    }
    if (self->mTime++ >= self->mPeriod) {
        u16 next = self->mNext % kLetters;

        if (self->mAges[next] < 0) {
            self->mAges[next] = 0;
            sprite = (PrimSprite*)prim->mVertices[prim->mBuffer] + next;
            point = prim->mPoints[prim->mBuffer] + next;
            color[0] = 0;
            color[1] = 1;
            color[2] = 15;
            SleepMarkPlace(self->mMatrix, point, age, &self->mOffset);      /* with the last letter's age, for this one frame */
            SleepMarkGrow(sprite, age, color);
            self->mNext++;
            self->mTime = 0;
        }
    }
}

static void SleepMarksEnd(SleepMarks* self) {
    WatcherHush(5);
    if (self->mPrim != NULL) {
        PrimDelete(self->mPrim);
    }
}

static s32 SleepMarksFill(SleepMarks* self, Texture* texture) {
    Vec4* point = self->mPrim->mPoints[0];
    Vec4* point2 = self->mPrim->mPoints[1];
    PrimSprite* sprite = self->mPrim->mVertices[0];
    PrimSprite* sprite2 = self->mPrim->mVertices[1];
    s32 i;

    for (i = 0; i < kLetters; i++) {
        self->mAges[i] = -1;
        *point = lbl_7F493220;
        point++;
        *point2 = lbl_7F493220;
        point2++;
        sprite->u0 = 0;
        sprite->v0 = 0;
        sprite->u1 = 0x1000;
        sprite->v1 = 0x1000;
        sprite->mWidth = 0;
        sprite->mHeight = 0;
        sprite->r = 0;
        sprite->g = 0;
        sprite->b = 0;
        sprite->a = 0x80;
        *sprite2 = *sprite;
        sprite++;
        sprite2++;
    }
    return 0;
}

static s32 SleepMarksInit(SleepMarks* self, s32* maps) {
    Texture* texture;
    Prim* prim;

    if (self->mMatrix == NULL) {
        return -1;
    }
    if ((prim = self->mPrim = PrimNew(0xA0004, 1, kLetters, 0)) == NULL) {
        return -1;
    }
    texture = TextureFind(0xD16246);        /* "zzz_msk" */
    if (texture == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    SleepMarksFill(self, texture);
    ActorSetMessage(self, (ActorMessageFunc)SleepMarksMessage);
    self->mPeriod = 40;
    self->mTime = 40;
    self->mNext = 0;
    self->mMaps = maps;
    self->mOffset.x = 0.0f;
    self->mOffset.y = 120.0f;
    self->mOffset.z = 300.0f;
    self->mOffset.w = 1.0f;
    return 0;
}

SleepMarks* NewSleepMarks(Matrix* matrix, s32* maps) {
    SleepMarks* self = ActorNew(6, kActorNoLowMemory, sizeof(SleepMarks), 0);

    if (self != NULL) {
        self->mMatrix = matrix;
        ActorSetFuncs(self, (ActorFunc)SleepMarksUpdate, (ActorFunc)SleepMarksEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SleepMarksInit(self, maps) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

/* The game doesn't look whether there is one. */
SleepMarks* NewSleepMarksAbove(Matrix* matrix, s32* maps) {
    SleepMarks* self = NewSleepMarks(matrix, maps);

    self->mOffset.x = 0.0f;
    self->mOffset.y = 120.0f;
    self->mOffset.z = 0.0f;
    self->mOffset.w = 1.0f;
    return self;
}
