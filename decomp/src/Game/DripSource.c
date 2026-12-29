#include "Game/DripSource.h"
#include "Engine/Script.h"
#include "Engine/Texture.h"
#include "Game/Control.h"
#include "Game/PointTools.h"
#include "Game/PrimTools.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"

/* Boxes in which drops of water begin, each a random time after the last one. The drops are actors (Game/Drip.c); this one draws them all,
   twice: light, and darkening what is behind. It doesn't drip where Snake is. */

/* The first box Snake is in, -1: none. */
static s32 DripSourceFindSnake(DripSource* self) {
    s32 i;

    for (i = 0; i < self->mBoxCount; i++) {
        if (BoxHasPoint(&gSnakePosition, &self->mLow[i], &self->mHigh[i])) {
            return i;
        }
    }
    return -1;
}

static void DripSourceMessages(DripSource* self) {
    Message* message;
    s32 i, count;

    count = MessagesFor(self->mName, &self->mMessages);
    message = self->mMessages;
    for (i = 0; i < count; i++, message++) {
        switch (message->mWords[0]) {
        case 0:
            self->mIsStopped = 0;
            break;
        case 1:
            self->mIsStopped = 1;
            break;
        }
    }
}

static void DripSourceUpdate(DripSource* self) {
    s32 now, own;
    Vec4 way, at;
    Vec4* points;
    s32 k;
    s32 i;
    Vec4* shadePoints;
    Vec4** drips;
    PrimSprite* light;
    PrimSprite* shade;

    self->mSnakeBox = DripSourceFindSnake(self);
    now = (s32)CurrentTexture(gTextureSet);
    own = (s32)CurrentTexture(self->mMaps);
    if (own & now) {
        self->mLight->mHidden &= ~0x3000;
        self->mShade->mHidden &= ~0x3000;
    } else {
        self->mLight->mHidden |= 0x3000;
        self->mShade->mHidden |= 0x3000;
    }
    PrimUseTexture(self->mLight, self->mMaps);
    PrimUseTexture(self->mShade, self->mMaps);
    for (i = 0; i < self->mBoxCount; i++) {
        if (i != self->mSnakeBox) {
            DripSourceMessages(self);
            self->mAges[i]++;
            if (self->mAges[i] >= self->mWaits[i]) {
                PSVEC4Subtract(&self->mHigh[i], &self->mLow[i], &way);
                at.x = way.x * Random01() + self->mLow[i].x;
                at.y = way.y * Random01() + self->mLow[i].y;
                at.z = way.z * Random01() + self->mLow[i].z;
                at.w = 1.0f;
                if (self->mIsStopped == 0) {
                    ActorLink(self, NewDrip(self, &at));
                }
                self->mAges[i] = 0;
                self->mWaits[i] = self->mWaitLeast[i] + rand() % (self->mWaitMost[i] - self->mWaitLeast[i] + 1);
            }
        }
    }
    points = self->mLight->mPoints[self->mLight->mBuffer];
    shadePoints = self->mShade->mPoints[self->mShade->mBuffer];
    light = self->mLight->mVertices[self->mLight->mBuffer];
    shade = self->mShade->mVertices[self->mShade->mBuffer];
    drips = self->mDrips;
    for (i = 0; i < self->mDripCount; i++) {
        *points++ = *drips[i];
        *shadePoints++ = *drips[i];
    }
    for (k = 0; k < kDrips; k++) {
        if (k < self->mDripCount) {
            light->a = 0x50;
            shade->a = 0x45;
        } else {
            shade->a = light->a = 0;
        }
        light++;
        shade++;
    }
    self->mDripCount = 0;
}

static void DripSourceEnd(DripSource* self) {
    self->mLight = PrimEnd(self->mLight);
    self->mShade = PrimEnd(self->mShade);
}

static s32 DripSourceMakePrim(DripSource* self, Prim* prim, Texture* texture, u64 alpha, u32 color, s32 priority) {
    s32 i;
    u32 b, g, r;
    Vec4* points;
    Vec4* points1;
    PrimSprite* sprite;
    PrimSprite* sprite1;

    prim->mPriority = priority;
    PrimSetTexture(prim, texture);
    prim->mAlpha = alpha;
    points = prim->mPoints[0];
    points1 = prim->mPoints[1];
    sprite = prim->mVertices[0];
    sprite1 = prim->mVertices[1];
    r = color >> 24;
    g = (color & 0xFF0000) >> 16;
    b = (color & 0xFF00) >> 8;
    for (i = 0; i < kDrips; i++) {
        *points++ = lbl_7F493220;
        *points1++ = lbl_7F493220;
        sprite1->mWidth = sprite->mWidth = 40;
        sprite1->mHeight = sprite->mHeight = 60;
        sprite1->u0 = sprite->u0 = 0;
        sprite1->v0 = sprite->v0 = 0;
        sprite1->u1 = sprite->u1 = 0x1000;
        sprite1->v1 = sprite->v1 = 0x1000;
        sprite1->r = sprite->r = r;
        sprite1->g = sprite->g = g;
        sprite1->b = sprite->b = b;
        sprite1->a = sprite->a = 0;
        sprite++;
        sprite1++;
    }
    return 1;
}

static s32 DripSourceInit(DripSource* self, s32 name, s32 maps) {
    char* at;
    Texture* texture;
    s32 i, waits, boxes;

    waits = 0;
    boxes = 0;
    self->mName = name;
    self->mMaps = maps;
    self->mBoxCount = 0;
    self->mIsStopped = 0;
    at = ScriptFind('i');
    if (at == NULL) {
        for (i = 0; i < kDripBoxes; i++) {
            self->mWaitLeast[i] = 1000000;
            self->mWaitMost[i] = 1000001;
        }
    } else {
        for (i = 0; i < kDripBoxes; i++) {
            if (at == NULL) {
                break;
            }
            ScriptGoOnAt(at);
            self->mWaitLeast[i] = ScriptNextNumber();
            at = ScriptMore();
            if (at == NULL) {
                break;
            }
            ScriptGoOnAt(at);
            self->mWaitMost[i] = ScriptNextNumber();
            at = ScriptMore();
            waits++;
        }
    }
    at = ScriptFind('b');
    if (at == NULL) {
        for (i = 0; i < kDripBoxes; i++) {
            self->mLow[i] = lbl_7F493220;
            self->mHigh[i] = lbl_7F493220;
        }
    } else {
        for (i = 0; i < kDripBoxes; i++) {
            if (ScriptVector(at, &self->mLow[i])) {
                break;
            }
            if (ScriptVector(at, &self->mHigh[i])) {
                break;
            }
            boxes++;
        }
    }
    if (waits != boxes && waits >= boxes) {
        boxes = waits;
    }
    self->mBoxCount = boxes;
    self->mSnakeBox = DripSourceFindSnake(self);
    for (i = 0; i < self->mBoxCount; i++) {
        self->mAges[i] = 0;
        self->mWaits[i] = self->mWaitLeast[i] + rand() % (self->mWaitMost[i] - self->mWaitLeast[i] + 1);
    }
    self->mLight = PrimNew(0xA0004, 1, kDrips, 0);
    if (self->mLight == NULL) {
        return -1;
    }
    self->mShade = PrimNew(0xA0004, 1, kDrips, 0);
    if (self->mShade == NULL) {
        return -1;
    }
    texture = TextureFind(0x46D73B);
    DripSourceMakePrim(self, self->mLight, texture, 0x48, 0x30303050, 1000);
    DripSourceMakePrim(self, self->mShade, texture, 0x42, 0x20202045, -1000);
    self->mShade->mMatrix.mRow[0].w = 5.0f;
    self->mDripCount = 0;
    return 0;
}

void* NewDripSource(s32 name, s32 maps) {
    DripSource* self = ActorNew(6, kActorNoLowMemory, sizeof(DripSource), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DripSourceUpdate, (ActorFunc)DripSourceEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (DripSourceInit(self, name, maps) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
