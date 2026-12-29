#include "Engine/Actor.h"
#include "Engine/Message.h"
#include "Engine/Prim.h"
#include "Engine/Script.h"
#include "Engine/Transform.h"
#include "Game/Target.h"
#include "Runtime/String.h"

/* A flat picture that flickers: from a stage's script. Its plain picture is always there; from time to time, or when it is hit, a second
   one of light glows and trembles over it. The names of what it shows are guesses. */

enum { kPanelWaits = 0, kPanelGlows = 1, kPanelHidden = 2 };    /* mState, and what messages set: 0: hidden, 1: waits, -1: it ends */

enum {                              /* mFlags, the script's 'F' */
    kPanelNoTarget = 1,
    kPanelStillX = 2,
    kPanelStillY = 4,
    kPanelGlowOnly = 8              /* no plain picture, and it stays as it is */
};

enum { kPanelLayers = 2 };          /* of the glow */

/* In all three loops over a picture's corners the new alpha is made from the old one of the first corner. */
typedef struct FlickerPanel {
    Actor mActor;                   /* 0x000 */
    Prim* mPlain;                   /* 0x030 */
    Prim* mGlow;                    /* 0x034 */
    u8 x38_[8];
    Target mTarget;                 /* 0x040 */
    Matrix mMatrix;                 /* 0x100 */
    u32 mTexture;                   /* 0x140 */
    u32 mGlowTexture;               /* 0x144 */
    s32 mDimmest;                   /* 0x148  the plain picture's alpha while it glows */
    s32 mWaitTime;                  /* 0x14C  frames, and up to 63 more */
    s32 mGlowTime;                  /* 0x150 */
    s32 mTime;                      /* 0x154  frames until it changes */
    s32 mFlags;                     /* 0x158 */
    s32 mName;                      /* 0x15C  for messages */
    s32 mState;                     /* 0x160 */
    f32 mWidth;                     /* 0x164  from the middle to a side */
    f32 mHeight;                    /* 0x168 */
    f32 mDepths[4];                 /* 0x16C  the corners' z */
    f32 mShakeX, mShakeY;           /* 0x17C  how far the glow trembles, */
    f32 mMostX, mMostY;             /* 0x184  the most, */
    f32 mStepX, mStepY;             /* 0x18C  and how fast that changes */
    f32 mPlainShare;                /* 0x194  how much of it the plain picture does as well */
    u8 x198_[8];
} FlickerPanel;
CHECK_OFFSETOF(FlickerPanel, mMatrix, 0x100);
CHECK_SIZEOF(FlickerPanel, 0x1A0);

static Vec4 sTargetOffset;          /* 80573038 */
static Vec4 sTargetSize;            /* 80573048 */

/* The glow goes. */
static void FlickerPanelWait(FlickerPanel* self) {
    s32 i, k;
    Vec4* point;
    PrimVertex* vertex;
    PrimVertex* before;
    f32 x, y;

    self->mPlain->mBuffer ^= 1;
    self->mGlow->mBuffer ^= 1;
    self->mPlain->mHidden &= ~0x3000;
    if (self->mShakeX <= 0.0f && self->mShakeY < -0.0f) {
        self->mShakeX = self->mShakeY = 0.0f;
        self->mGlow->mHidden |= 0x3000;
    } else if (!(self->mFlags & kPanelGlowOnly)) {
        self->mShakeX -= self->mStepX;
        self->mShakeY -= self->mStepY;
        point = self->mGlow->mPoints[self->mGlow->mBuffer];
        vertex = self->mGlow->mVertices[self->mGlow->mBuffer];
        before = self->mGlow->mVertices[1 - self->mGlow->mBuffer];
        for (i = 0; i < kPanelLayers; i++) {
            x = self->mFlags & kPanelStillX ? 0.0f : self->mShakeX * RandomBothWays();
            y = self->mFlags & kPanelStillY ? 0.0f : self->mShakeY * RandomBothWays();
            point[0].x = self->mWidth + x;
            point[0].y = self->mHeight + y;
            point[0].z = self->mDepths[0];
            point[1].x = -self->mWidth + x;
            point[1].y = self->mHeight + y;
            point[1].z = self->mDepths[1];
            point[2].x = self->mWidth + x;
            point[2].y = y;
            point[2].z = self->mDepths[2];
            point[3].x = -self->mWidth + x;
            point[3].y = y;
            point[3].z = self->mDepths[3];
            point += 4;
            for (k = 0; k < 4; k++) {
                if (before->a != 0) {
                    vertex->a = before->a - 12 >= 0 ? before->a - 12 : 0;
                } else {
                    vertex->a = 0;
                }
                vertex++;
            }
        }
    }
    before = self->mPlain->mVertices[1 - self->mPlain->mBuffer];
    vertex = self->mPlain->mVertices[self->mPlain->mBuffer];
    point = self->mPlain->mPoints[self->mPlain->mBuffer];
    point[0] = lbl_7F493220;
    point[0].x = self->mWidth;
    point[0].y = self->mHeight;
    point[0].z = self->mDepths[0];
    point[1] = lbl_7F493220;
    point[1].x = -self->mWidth;
    point[1].y = self->mHeight;
    point[1].z = self->mDepths[1];
    point[2] = lbl_7F493220;
    point[2].x = self->mWidth;
    point[2].y = 0.0f;
    point[2].z = self->mDepths[2];
    point[3] = lbl_7F493220;
    point[3].x = -self->mWidth;
    point[3].y = 0.0f;
    point[3].z = self->mDepths[3];
    for (k = 0; k < 4; k++) {
        if (before->a < 0x80) {
            vertex->a = before->a + 12 > 0x80 ? 0x80 : before->a + 12;
        } else {
            vertex->a = 0x80;
        }
        vertex++;
    }
}

/* The glow comes. */
static void FlickerPanelGlow(FlickerPanel* self) {
    Vec4* point;
    PrimVertex* before2;
    s32 i;
    PrimVertex* vertex;
    s32 k;
    PrimVertex* before;
    PrimVertex* vertex2;
    Vec4* point2;
    f32 x, y;

    self->mPlain->mBuffer ^= 1;
    self->mGlow->mBuffer ^= 1;
    self->mPlain->mHidden &= ~0x3000;
    self->mGlow->mHidden &= ~0x3000;
    point = self->mGlow->mPoints[self->mGlow->mBuffer];
    vertex = self->mGlow->mVertices[self->mGlow->mBuffer];
    before = self->mGlow->mVertices[1 - self->mGlow->mBuffer];
    if (self->mShakeX < self->mMostX) {
        self->mShakeX += self->mStepX;
    }
    if (self->mShakeY < self->mMostY) {
        self->mShakeY += self->mStepY;
    }
    for (i = 0; i < kPanelLayers; i++) {
        x = self->mFlags & kPanelStillX ? 0.0f : self->mShakeX * RandomBothWays();
        y = self->mFlags & kPanelStillY ? 0.0f : self->mShakeY * RandomBothWays();
        point[0].x = self->mWidth + x;
        point[0].y = self->mHeight + y;
        point[0].z = self->mDepths[0];
        point[1].x = -self->mWidth + x;
        point[1].y = self->mHeight + y;
        point[1].z = self->mDepths[1];
        point[2].x = self->mWidth + x;
        point[2].y = y;
        point[2].z = self->mDepths[2];
        point[3].x = -self->mWidth + x;
        point[3].y = y;
        point[3].z = self->mDepths[3];
        point += 4;
        for (k = 0; k < 4; k++) {
            if (before->a < 0x80) {
                vertex->a = before->a + 12 < 0x80 ? before->a + 12 : 0x80;
            } else {
                vertex->a = 0x80;
            }
            vertex++;
        }
    }
    before2 = self->mPlain->mVertices[1 - self->mPlain->mBuffer];
    vertex2 = self->mPlain->mVertices[self->mPlain->mBuffer];
    point2 = self->mPlain->mPoints[self->mPlain->mBuffer];
    x *= self->mPlainShare;
    y *= self->mPlainShare;
    point2[0].x = self->mWidth + x;
    point2[0].y = self->mHeight + y;
    point2[0].z = self->mDepths[0];
    point2[1].x = -self->mWidth + x;
    point2[1].y = self->mHeight + y;
    point2[1].z = self->mDepths[1];
    point2[2].x = self->mWidth + x;
    point2[2].y = y;
    point2[2].z = self->mDepths[2];
    point2[3].x = -self->mWidth + x;
    point2[3].y = y;
    point2[3].z = self->mDepths[3];
    for (k = 0; k < 4; k++) {
        if (before2->a > self->mDimmest) {
            vertex2->a = self->mDimmest >= before2->a - 12 ? self->mDimmest : before2->a - 12;
        } else {
            vertex2->a = self->mDimmest;
        }
        vertex2++;
    }
}

static void FlickerPanelHide(FlickerPanel* self) {
    self->mPlain->mHidden |= 0x3000;
    self->mGlow->mHidden |= 0x3000;
}

static void FlickerPanelReadMessages(FlickerPanel* self) {
    Message* message;
    s32 count = MessagesFor(self->mName, &message);

    while (count-- > 0) {
        switch (message->mWords[0]) {
        case 0:
            self->mState = kPanelHidden;
            break;
        case 1:
            self->mState = kPanelWaits;
            break;
        case -1:
            ActorEnd(self);
            break;
        }
        message++;
    }
}

static void FlickerPanelUpdate(FlickerPanel* self) {
    FlickerPanelReadMessages(self);
    if (self->mState != kPanelHidden && --self->mTime <= 0 && !(self->mFlags & kPanelGlowOnly)) {
        if (self->mState == kPanelWaits) {
            self->mState = kPanelGlows;
            /* the number that is compared isn't the one that is taken */
            self->mTime = self->mGlowTime + ((u32)Random() % 32 <= 10 ? 10 : (u32)Random() % 32);
        } else {
            self->mState = kPanelWaits;
            self->mTime = self->mWaitTime + (u32)Random() % 64;
        }
    }
    if (!(self->mFlags & kPanelNoTarget)) {
        TargetSetMatrix(&self->mTarget, &self->mMatrix, gCurrentMap);
    }
    switch (self->mState) {
    case kPanelWaits:
        FlickerPanelWait(self);
        break;
    case kPanelGlows:
        FlickerPanelGlow(self);
        break;
    case kPanelHidden:
        FlickerPanelHide(self);
        break;
    }
}

/* The target stays on its list: the game's mistake, if nobody else removes it. */
static void FlickerPanelEnd(FlickerPanel* self) {
    if (self->mPlain != NULL) {
        self->mPlain = fn_7F1C6BB4(self->mPlain);
    }
    if (self->mGlow != NULL) {
        self->mGlow = fn_7F1C6BB4(self->mGlow);
    }
}

static s32 FlickerPanelMakePlain(FlickerPanel* self) {
    Prim* prim;
    Texture* texture;
    Vec4* point;
    PrimVertex* vertex;
    s32 i;

    if (!(self->mFlags & kPanelGlowOnly)) {
        prim = self->mPlain = PrimNew(0xB0002, 1, 4, 0);
        if (prim == NULL) {
            return 0;
        }
        self->mPlain->mParent = &self->mMatrix;
        texture = TextureFind(self->mTexture);
        PrimSetTexture(prim, texture);
        prim->mAlpha = 0x44;
        point = prim->mPoints[0];
        vertex = prim->mVertices[0];
        for (i = 0; i < 1; i++) {
            point[0].x = self->mWidth;
            point[0].y = self->mHeight;
            point[0].z = self->mDepths[0];
            point[1].x = -self->mWidth;
            point[1].y = self->mHeight;
            point[1].z = self->mDepths[1];
            point[2].x = self->mWidth;
            point[2].y = 0.0f;
            point[2].z = self->mDepths[2];
            point[3].x = -self->mWidth;
            point[3].y = 0.0f;
            point[3].z = self->mDepths[3];
            vertex[0].u = 0;
            vertex[0].v = 0;
            vertex[0].q = 0x1000;
            vertex[0].mFlags = 0x8FFF;
            vertex[0].r = 0x80;
            vertex[0].g = 0x80;
            vertex[0].b = 0x80;
            vertex[0].a = 0x80;
            vertex[1].u = 0x1000;
            vertex[1].v = 0;
            vertex[1].q = 0x1000;
            vertex[1].mFlags = 0x8FFF;
            vertex[1].r = 0x80;
            vertex[1].g = 0x80;
            vertex[1].b = 0x80;
            vertex[1].a = 0x80;
            vertex[2].u = 0;
            vertex[2].v = 0x1000;
            vertex[2].q = 0x1000;
            vertex[2].mFlags = 0xFFF;
            vertex[2].r = 0x80;
            vertex[2].g = 0x80;
            vertex[2].b = 0x80;
            vertex[2].a = 0x80;
            vertex[3].u = 0x1000;
            vertex[3].v = 0x1000;
            vertex[3].q = 0x1000;
            vertex[3].mFlags = 0xFFF;
            vertex[3].r = 0x80;
            vertex[3].g = 0x80;
            vertex[3].b = 0x80;
            vertex[3].a = 0x80;
            point += 4;
            vertex += 4;
        }
        memcpy(prim->mPoints[1], prim->mPoints[0], 4 * sizeof(Vec4));
        memcpy(prim->mVertices[1], prim->mVertices[0], 4 * sizeof(PrimVertex));
    }
    return 1;
}

static s32 FlickerPanelMakeGlow(FlickerPanel* self) {
    Prim* prim;
    Texture* texture;
    Vec4* point;
    PrimVertex* vertex;
    s32 i;

    prim = self->mGlow = PrimNew(0xB0002, kPanelLayers, 4, 0);
    if (prim == NULL) {
        return 0;
    }
    self->mGlow->mParent = &self->mMatrix;
    texture = TextureFind(self->mGlowTexture);
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x44;
    point = prim->mPoints[0];
    vertex = prim->mVertices[0];
    for (i = 0; i < kPanelLayers; i++) {
        point[0].x = self->mWidth;
        point[0].y = self->mHeight;
        point[0].z = self->mDepths[0];
        point[1].x = -self->mWidth;
        point[1].y = self->mHeight;
        point[1].z = self->mDepths[1];
        point[2].x = self->mWidth;
        point[2].y = 0.0f;
        point[2].z = self->mDepths[2];
        point[3].x = -self->mWidth;
        point[3].y = 0.0f;
        point[3].z = self->mDepths[3];
        point += 4;
        vertex[0].u = 0;
        vertex[0].v = 0;
        vertex[0].q = 0x1000;
        vertex[0].mFlags = 0x8FFF;
        vertex[0].r = 0x80;
        vertex[0].g = 0x80;
        vertex[0].b = 0x80;
        vertex[0].a = 0;
        vertex[1].u = 0x1000;
        vertex[1].v = 0;
        vertex[1].q = 0x1000;
        vertex[1].mFlags = 0x8FFF;
        vertex[1].r = 0x80;
        vertex[1].g = 0x80;
        vertex[1].b = 0x80;
        vertex[1].a = 0;
        vertex[2].u = 0;
        vertex[2].v = 0x1000;
        vertex[2].q = 0x1000;
        vertex[2].mFlags = 0xFFF;
        vertex[2].r = 0x80;
        vertex[2].g = 0x80;
        vertex[2].b = 0x80;
        vertex[2].a = 0;
        vertex[3].u = 0x1000;
        vertex[3].v = 0x1000;
        vertex[3].q = 0x1000;
        vertex[3].mFlags = 0xFFF;
        vertex[3].r = 0x80;
        vertex[3].g = 0x80;
        vertex[3].b = 0x80;
        vertex[3].a = 0;
        vertex += 4;
    }
    memcpy(prim->mPoints[1], prim->mPoints[0], kPanelLayers * 4 * sizeof(Vec4));
    memcpy(prim->mVertices[1], prim->mVertices[0], kPanelLayers * 4 * sizeof(PrimVertex));
    return 1;
}

/* A hit makes it glow at once. */
static void FlickerPanelHit(Target* attack, Target* target, void* data) {
    FlickerPanel* self = data;

    if ((target->mHit & 0x81) && (attack->mFlags & 0x81) && self->mState == kPanelWaits) {
        self->mTime = 1;
    }
}

static s32 FlickerPanelMakeTarget(FlickerPanel* self, s32 name, u32 map) {
    Target* target = &self->mTarget;

    sTargetSize.x = self->mWidth;
    sTargetSize.y = self->mHeight / 2.0f;
    sTargetSize.z = 10.0f;
    sTargetOffset.x = sTargetOffset.z = 0.0f;
    sTargetOffset.y = self->mHeight / 2.0f;
    TargetInit(target, 0x2005081, map, 3, &sTargetSize, &sTargetOffset);
    TargetSetFunc(target, FlickerPanelHit, self);
    TargetAdd(target);
    return 0;
}

static s32 FlickerPanelInit(FlickerPanel* self, s32 name, u32 map) {
    Vec4 place;
    s32 numbers[3];
    Angles angles;

    if (ScriptFind('p')) {
        ScriptInts(ScriptMore(), numbers);
        place.x = numbers[0];
        place.y = numbers[1];
        place.z = numbers[2];
    }
    if (ScriptFind('r')) {
        ScriptInts(ScriptMore(), numbers);
        angles.x = numbers[0];
        angles.y = numbers[1];
        angles.z = numbers[2];
    } else {
        angles.x = angles.y = angles.z = 0;
    }
    if (ScriptFind('b')) {
        self->mTexture = ScriptValue(ScriptMore());
    }
    if (ScriptFind('X')) {
        self->mGlowTexture = ScriptValue(ScriptMore());
    }
    if (ScriptFind('Z')) {
        self->mDepths[0] = ScriptValue(ScriptMore());
        self->mDepths[1] = ScriptValue(ScriptMore());
        self->mDepths[2] = ScriptValue(ScriptMore());
        self->mDepths[3] = ScriptValue(ScriptMore());
    }
    self->mShakeX = 0.0f;
    self->mShakeY = 0.0f;
    self->mTime = 200;
    self->mState = kPanelWaits;
    self->mWidth = ScriptNumber('I', 738) / 2.0f;
    self->mHeight = ScriptNumber('E', 500);
    self->mWaitTime = ScriptNumber('f', 500);
    self->mGlowTime = ScriptNumber('n', 30);
    self->mDimmest = ScriptNumber('a', 48);
    self->mMostY = ScriptNumber('W', 100);
    self->mMostX = ScriptNumber('H', 160);
    self->mStepX = ScriptNumber('D', 10);
    self->mStepY = ScriptNumber('h', 10);
    self->mPlainShare = ScriptNumber('s', 8);
    self->mPlainShare = 1.0f / self->mPlainShare;
    self->mFlags = ScriptNumber('F', 0);
    TransformMake(&place, &angles);
    TransformGet2(&self->mMatrix);
    if (!FlickerPanelMakePlain(self)) {
        return -1;
    }
    if (!FlickerPanelMakeGlow(self)) {
        return -1;
    }
    if (!(self->mFlags & kPanelNoTarget)) {
        FlickerPanelMakeTarget(self, name, map);
    }
    return 0;
}

void* NewFlickerPanel(s32 name, u32 map) {
    FlickerPanel* self = ActorNew(9, kActorNoLowMemory, sizeof(FlickerPanel), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)FlickerPanelUpdate, (ActorFunc)FlickerPanelEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        if (FlickerPanelInit(self, name, map) != 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
