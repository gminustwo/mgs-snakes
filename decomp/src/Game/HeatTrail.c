#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/DrawCall.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Engine/gcn_dgd.h"
#include "Game/HeatTrail.h"
#include "Game/Particles.h"
#include "Game/RayGlow.h"
#include "Sdk/GXVert.h"
#include "Sdk/MTX.h"

/* Sparks and shimmering air behind something hot that flies. The patches of air show a copy of the screen, made once a frame for all trails. */

#define PI 3.1415927f

enum { kPatches = 20, kStreams = 3, kPictures = 30, kPicturesInRow = 8 };

typedef struct Patch {
    u8 mIsUsed;                     /* 0x00 */
    u8 mAlpha;                      /* 0x01 */
    Vec4 mPlace;                    /* 0x04 */
    f32 mScale;                     /* 0x14 */
    f32 mTurn, mSpin;               /* 0x18  the turn isn't drawn, nor is the sway */
    f32 mSway, mSwaySpeed;          /* 0x20 */
    f32 mTime;                      /* 0x28  frames since it began */
    s32 mPicture;                   /* 0x2C  of the film that is its shape */
    f32 mWait;                      /* 0x30  until the next one */
} Patch;
CHECK_SIZEOF(Patch, 0x34);

typedef struct HeatTrail {
    Actor mActor;                   /* 0x000 */
    u8 r, g, b, a;                  /* 0x030 */
    s32 mLife;                      /* 0x034  frames, 0: no end */
    f32 mColorVary;                 /* 0x038 */
    f32 mSize;                      /* 0x03C  mm */
    f32 mSpeed;                     /* 0x040  the sparks', away from the middle */
    s32 mFrames;                    /* 0x044  how long a spark lasts */
    s32 mPatchFrames;               /* 0x048  half of it */
    s32 mFadeFrames;                /* 0x04C  a fifth of it: a patch's end */
    f32 mSpin;                      /* 0x050 */
    f32 mStep;                      /* 0x054  mm between sparks */
    Matrix mNext;                   /* 0x058  what it was told last */
    Matrix mAt;                     /* 0x098 */
    Matrix mBefore;                 /* 0x0D8  a frame ago */
    f32 mAngle;                     /* 0x118  of the first stream */
    f32 mPatchGone;                 /* 0x11C  its way since the last patch */
    f32 mSparkGone;                 /* 0x120  and since the last sparks */
    u8 mIsShown;                    /* 0x124  the patches */
    Patch mPatches[kPatches];       /* 0x128 */
    u8 mHasCloud;                   /* 0x538 */
    s32 mCount;                     /* 0x53C  sparks at once */
    DrawCall* mDraw;                /* 0x540 */
    GXTexObj mPicture;              /* 0x544 */
    void* mClouds[1];               /* 0x564  the sparks */
    Phases mPhases;                 /* 0x568  0: off, 1: on */
} HeatTrail;
CHECK_SIZEOF(HeatTrail, 0x57C);

static u8 HeatTrailRun(HeatTrail* self);
static u8 HeatTrailMakeCloud(HeatTrail* self);
static void HeatTrailFreeCloud(HeatTrail* self);
static void HeatTrailMovePatches(HeatTrail* self);
static void HeatTrailBegin(void* data);
static u8 HeatTrailFrame(void* data);

static PhaseFuncs sPhases[2] = {{NULL, NULL}, {HeatTrailBegin, HeatTrailFrame}};
static s32 sCount;                  /* trails there are */
static DrawCall* sCopyCall;         /* one for all: CopyScreen */
static GXTexObj sScreen;            /* the copy */

static void HeatTrailUpdate(HeatTrail* self) {
    if (!HeatTrailRun(self)) {
        ActorEnd(self);
    }
}

static void HeatTrailEnd(HeatTrail* self) {
    HeatTrailFreeCloud(self);
    if (self->mDraw != NULL) {
        DrawCallHide(self->mDraw);
        DrawCallFree(self->mDraw);
    }
    if (--sCount == 0) {
        DrawCallHide(sCopyCall);
        DrawCallFree(sCopyCall);
        sCopyCall = NULL;
    }
}

static u8 HeatTrailRun(HeatTrail* self) {
    self->mBefore = self->mAt;
    self->mAt = self->mNext;
    PhasesRun(&self->mPhases);
    HeatTrailMovePatches(self);
    return 1;
}

static void HeatTrailStart(HeatTrail* self, const Matrix* at, s32 life, s32 vary, s32 size, s32 speed, s32 frames, s32 spin) {
    if (HeatTrailMakeCloud(self)) {
        self->mAt = *at;
        self->mBefore = *at;
        self->mLife = life * 60 / 300;
        self->mColorVary = vary / 100.0f;
        self->mSize = size;
        self->mSpeed = speed / 100.0f;
        self->mFrames = frames * 60 / 300;
        self->mPatchFrames = 0.5f * self->mFrames;
        self->mFadeFrames = 0.2f * self->mFrames;
        if (self->mFadeFrames == 0) {
            self->mFadeFrames = 1;
        }
        self->mSpin = spin / 100.0f;
        PhasesBegin(&self->mPhases, 1);
    }
}

static void HeatTrailStop(HeatTrail* self) {
    if (self->mClouds[0] != NULL) {
        SpriteCloudClear(self->mClouds[0]);
    }
    PhasesBegin(&self->mPhases, 0);
    HeatTrailFreeCloud(self);
}

static void HeatTrailSetSparks(HeatTrail* self, s32 count, s32 step) {
    self->mCount = count;
    self->mStep = step;
}

static void HeatTrailNothing(HeatTrail* self) {
}

static u8 HeatTrailMakeCloud(HeatTrail* self) {
    if (!self->mHasCloud) {
        self->mClouds[0] = NewSpriteCloud(14, self->mCount, 1);
        if (self->mClouds[0] == NULL) {
            return 0;
        }
        SpriteCloudRun(self->mClouds[0], 1);
        self->mHasCloud = 1;
    }
    return 1;
}

static void HeatTrailFreeCloud(HeatTrail* self) {
    s32 i;

    if (self->mHasCloud) {
        for (i = 0; i < 1; i++) {
            if (self->mClouds[i] != NULL) {
                SpriteCloudFree(self->mClouds[i]);
                self->mClouds[i] = NULL;
            }
        }
        self->mHasCloud = 0;
    }
}

static void CopyScreen(void* data) {
    u8* to = fn_8004C45C(1);

    if (to != NULL) {
        GXInitTexObj(&sScreen, to, 256, 224, kGXRgba8, 0, 0, 0);
    } else {
        to = fn_8004C6F0();
        fn_8004B784(4, 0);
        GXSetTexCopyDst(512, 448, 4, 0);
        GXInitTexObj(&sScreen, to, 512, 448, 4, 0, 0, 0);
    }
    GXSetTexCopySrc(0, 0, 512, 448);
    GXSetTexCopyDst(256, 224, kGXRgba8, 1);
    GXCopyTex(to, 0);
    GXPixModeSync();
}

static void HeatTrailDraw(void* data) {
    HeatTrail* self = data;
    Mtx same, view;
    Matrix projection;
    Vec4 corners[4];
    Matrix camera;
    f32 project[7];
    f32 window[6];
    f32 left, top, right, bottom, depth;
    s32 i;
    Patch* patch;
    s32 alpha;
    f32 x, y, z, size, u, v;

    PSMTXIdentity(same);
    MatrixToMtx(&gChannels[0].mView, view);
    MTX44Transpose(&gChannels[0].mProjection, &projection);
    GXSetProjection((f32(*)[4])&projection, 0);
    GXGetProjectionv(project);
    GXGetViewportv(window);
    GXLoadPosMtxImm(view, 0);
    GXLoadNrmMtxImm(same, 0);
    GXSetNumChans(1);
    GXSetNumTexGens(2);
    GXSetNumTevStages(2);
    GXSetTevDirect(0);
    GXSetTevDirect(1);
    GXSetTevDirect(2);
    GXSetTevDirect(3);
    GXSetTevDirect(4);
    GXSetTevDirect(5);
    GXSetTevDirect(6);
    GXSetTevDirect(7);
    GXSetTevDirect(8);
    GXSetTevDirect(9);
    GXSetTevDirect(10);
    GXSetTevDirect(11);
    GXSetTevDirect(12);
    GXSetTevDirect(13);
    GXSetTevDirect(14);
    GXSetTevDirect(15);

    /* the film's alpha */
    GXLoadTexMtxImm(same, kGXTexMtx0, 1);
    GXSetTevColorIn(0, 15, 15, 15, 8);
    GXSetTevAlphaIn(0, 4, 7, 7, 7);
    GXSetTexCoordGen(0, 1, 4, kGXTexMtx0);
    GXSetTevOrder(0, 0, 0, 4);
    GXSetTevColorOp(0, 0, 0, 0, 1, 1);
    GXSetTevAlphaOp(0, 0, 0, 0, 1, 1);
    GXLoadTexObj(&self->mPicture, 0);

    /* the screen's color */
    GXLoadTexMtxImm(same, kGXTexMtx0 + 3, 1);
    GXSetTevColorIn(1, 15, 10, 8, 15);
    GXSetTevAlphaIn(1, 7, 5, 1, 7);
    GXSetTexCoordGen(1, 1, 5, kGXTexMtx0 + 3);
    GXSetTevOrder(1, 1, 1, 4);
    GXSetTevColorOp(1, 0, 0, 0, 1, 0);
    GXSetTevAlphaOp(1, 0, 0, 0, 1, 0);
    GXLoadTexObj(&sScreen, 1);

    GXSetZMode(1, 3, 0);
    GXSetAlphaUpdate(1);
    GXSetColorUpdate(1);
    GXSetCullMode(0);
    GXSetAlphaCompare(7, 0, 0, 7, 0);
    GXSetNumIndStages(0);
    GXClearVtxDesc();
    GXSetVtxDesc(9, 1);
    GXSetVtxDesc(11, 1);
    GXSetVtxDesc(13, 1);
    GXSetVtxDesc(14, 1);
    FrameTime();
    camera = gChannels[0].mCamera;
    camera.mRow[3] = lbl_7F493220;
    patch = self->mPatches;
    for (i = 0; i < kPatches; i++, patch++) {
        if (patch->mIsUsed) {
            GXBegin(kGXTriangleStrip, 2, 4);
            alpha = patch->mAlpha * 255 / 255;
            size = 6.0f * self->mSize * patch->mScale;
            x = patch->mPlace.x;
            y = patch->mPlace.y;
            z = patch->mPlace.z;
            corners[0].x = -size;
            corners[0].y = size;
            corners[0].z = 0.0f;
            MatrixApply(&camera, &corners[0], &corners[0]);
            corners[0].x += x;
            corners[0].y += y;
            corners[0].z += z;
            corners[1].x = size;
            corners[1].y = size;
            corners[1].z = 0.0f;
            MatrixApply(&camera, &corners[1], &corners[1]);
            corners[1].x += x;
            corners[1].y += y;
            corners[1].z += z;
            corners[2].x = -size;
            corners[2].y = -size;
            corners[2].z = 0.0f;
            MatrixApply(&camera, &corners[2], &corners[2]);
            corners[2].x += x;
            corners[2].y += y;
            corners[2].z += z;
            corners[3].x = size;
            corners[3].y = -size;
            corners[3].z = 0.0f;
            MatrixApply(&camera, &corners[3], &corners[3]);
            corners[3].x += x;
            corners[3].y += y;
            corners[3].z += z;
            GXProject(corners[0].x, corners[0].y, corners[0].z, view, project, window, &left, &top, &depth);
            GXProject(corners[3].x, corners[3].y, corners[3].z, view, project, window, &right, &bottom, &depth);
            left /= 512.0f;
            top /= 448.0f;
            right /= 512.0f;
            bottom /= 448.0f;
            u = 0.125f * (patch->mPicture % kPicturesInRow);
            v = 0.25f * (patch->mPicture / kPicturesInRow);
            GXPosition3f32(corners[0].x, corners[0].y, corners[0].z);
            GXColor4u8(255, 255, 255, alpha);
            GXTexCoord2f32(u, v);
            GXTexCoord2f32(left - 0.05f, top - 0.05f);
            TurnWithin(2.0f * PI / 9.0f + patch->mSway);        /* perhaps the shift once swayed */
            GXPosition3f32(corners[1].x, corners[1].y, corners[1].z);
            GXColor4u8(255, 255, 255, alpha);
            GXTexCoord2f32(0.125f + u, v);
            GXTexCoord2f32(0.05f + right, top - 0.05f);
            TurnWithin(4.0f * PI / 9.0f + patch->mSway);
            GXPosition3f32(corners[2].x, corners[2].y, corners[2].z);
            GXColor4u8(255, 255, 255, alpha);
            GXTexCoord2f32(u, 0.25f + v);
            GXTexCoord2f32(left - 0.05f, 0.05f + bottom);
            TurnWithin(2.0f * PI / 3.0f + patch->mSway);
            GXPosition3f32(corners[3].x, corners[3].y, corners[3].z);
            GXColor4u8(255, 255, 255, alpha);
            GXTexCoord2f32(0.125f + u, 0.25f + v);
            GXTexCoord2f32(0.05f + right, 0.05f + bottom);
            GXEnd();
        }
    }
}

#define CLAMP_BYTE(x)     \
    if (x < 0) {          \
        x = 0;            \
    } else if (x > 255) { \
        x = 255;          \
    }

/* One for each stream. */
static void HeatTrailAddSparks(HeatTrail* self, Matrix* at) {
    Matrix turn;
    Vec4 place, size, growth, speed;
    s32 number, r, i, g, b;
    f32 frame = FrameTime();
    f32 backX = -5.0f * at->mRow[2].x;
    f32 backY = -5.0f * at->mRow[2].y;
    f32 backZ = -5.0f * at->mRow[2].z;
    f32 grow = 0.5f * frame;
    f32 radius = self->mSize;
    f32 angle, away, fade;

    for (i = 0; i < kStreams; i++) {
        angle = TurnWithin(2.0f * PI / 3.0f * i + self->mAngle);
        turn = *at;
        turn.mRow[3].x = 0.0f;
        turn.mRow[3].y = 0.0f;
        turn.mRow[3].z = 0.0f;
        TransformSet(&turn);
        Random01();
        place.x = radius * cosf(angle) + backX;
        place.y = radius * sinf(angle) + backY;
        place.z = backZ;
        place.w = 1.0f;
        TransformPoints(&place, &place, 1);
        place.x += at->mRow[3].x;
        place.y += at->mRow[3].y;
        place.z += at->mRow[3].z;
        size.y = size.x = (50.0f - 30.0f) * Random01() + 30.0f;
        number = SpriteCloudAdd(self->mClouds[0], &place, &size, self->a * 255 / 255);
        if (number >= 0) {
            away = frame * (self->mSpeed * ((1.8f - 0.8f) * Random01() + 0.8f));
            speed.x = away * cosf(angle);
            speed.y = away * sinf(angle);
            speed.z = 0.0f;
            TransformPoints(&speed, &speed, 1);
            SpriteCloudSetSpeed(self->mClouds[0], number, &speed);
            growth.y = growth.x = grow;
            SpriteCloudSetGrowth(self->mClouds[0], number, &growth);
            r = self->r + (s32)(self->mColorVary * (255.0f * Random01() - 127.0f));
            g = self->g + (s32)(self->mColorVary * (255.0f * Random01() - 127.0f));
            b = self->b + (s32)(self->mColorVary * (255.0f * Random01() - 127.0f));
            CLAMP_BYTE(r);
            CLAMP_BYTE(g);
            CLAMP_BYTE(b);
            SpriteCloudSetColor(self->mClouds[0], number, r, g, b);
            fade = frame * ((f32)(self->a * 255) / (f32)(self->mFrames * 255));
            fade *= -1.0f;
            SpriteCloudSetFade(self->mClouds[0], number, fade);
            SpriteCloudSetTurn(self->mClouds[0], number, 2.0f * PI * Random01());
        }
    }
    self->mAngle = TurnWithin(PI / 12.0f * self->mSpin * frame + self->mAngle);
}

static void HeatTrailClearPatches(HeatTrail* self) {
    s32 i;
    Patch* patch = self->mPatches;

    for (i = 0; i < kPatches; i++) {
        patch->mIsUsed = 0;
        patch->mAlpha = 255;
        patch->mPlace = lbl_7F493220;
        patch->mScale = 1.0f;
        patch->mTurn = 0.0f;
        patch->mSpin = 0.0f;
        patch->mSway = 0.0f;
        patch->mSwaySpeed = 0.0f;
        patch->mTime = 0.0f;
        patch->mPicture = 0;
        patch->mWait = 0.0f;
        patch++;
    }
}

/* Its number, or -1: all are in use. */
static s32 HeatTrailAddPatch(HeatTrail* self, const Matrix* at) {
    Patch* patch = self->mPatches;
    s32 i;

    for (i = 0; i < kPatches; i++) {
        if (!patch->mIsUsed) {
            patch->mIsUsed = 1;
            patch->mAlpha = 255;
            patch->mPlace = at->mRow[3];
            patch->mScale = 1.0f;
            patch->mTurn = 2.0f * PI * Random01();
            patch->mSpin = PI / 30.0f * RandomBothWays();
            patch->mSway = 0.0f;
            patch->mSwaySpeed = 2.0f * PI / 45.0f * RandomBothWays();
            patch->mTime = 0.0f;
            patch->mPicture = 0;
            patch->mWait = 1.0f;
            return i;
        }
        patch++;
    }
    return -1;
}

static void HeatTrailRemovePatch(HeatTrail* self, s32 number) {
    self->mPatches[number].mIsUsed = 0;
}

static void HeatTrailShowPatches(HeatTrail* self, u8 isShown) {
    self->mIsShown = isShown;
}

static void HeatTrailMovePatches(HeatTrail* self) {
    f32 frame = FrameTime();
    Patch* patch = self->mPatches;
    s32 i;
    f32 swell;

    for (i = 0; i < kPatches; i++) {
        if (patch->mIsUsed) {
            if (patch->mTime < 10.0f) {
                patch->mAlpha = (s32)patch->mTime * 255 / 10;
            } else {
                s32 fadeFrames = self->mFadeFrames;
                s32 start = self->mPatchFrames - fadeFrames;

                if (start < 0) {
                    start = 0;
                }
                if (fadeFrames > 0 && patch->mTime >= start) {
                    patch->mAlpha = 255 - ((s32)patch->mTime - start) * 255 / fadeFrames;
                }
            }
            if (patch->mTime < 1.0f) {
                swell = 2.5f;
            } else {
                swell = 2.5f / (0.2f * (patch->mTime - 1.0f) + 1.0f);
            }
            patch->mScale = swell * (0.5f * sinf(TurnWithin(60.0f * (0.25f * patch->mTime) / 60.0f)) + 0.5f) + 1.0f;
            patch->mTurn = TurnWithin(patch->mTurn + patch->mSpin);
            patch->mSway = TurnWithin(patch->mSway + patch->mSwaySpeed);
            patch->mWait -= frame;
            if (patch->mWait <= 0.0f) {
                patch->mPicture = (patch->mPicture + 1) % kPictures;
                patch->mWait += 1.0f;
            }
            if (self->mIsShown) {
                self->mDraw->mFlags &= ~kDrawCallNotIn;
            } else {
                self->mDraw->mFlags |= kDrawCallNotIn;
            }
            if (patch->mTime >= self->mPatchFrames - 1) {
                HeatTrailRemovePatch(self, i);
                continue;           /* the game's mistake: the next numbers all look at the patch before their own */
            }
            patch->mTime += frame;
        }
        patch++;
    }
}

static void HeatTrailBegin(void* data) {
    HeatTrailNothing(data);
}

#define ABS(x) ((x) >= 0.0f ? (x) : -(x))

static u8 HeatTrailFrame(void* data) {
    HeatTrail* self = data;
    Matrix at;
    Vec4 way;
    f32 step;

    FrameTime();
    way.x = self->mAt.mRow[3].x - self->mBefore.mRow[3].x;
    way.y = self->mAt.mRow[3].y - self->mBefore.mRow[3].y;
    way.z = self->mAt.mRow[3].z - self->mBefore.mRow[3].z;
    way.w = 1.0f;
    self->mSparkGone += LengthOf(&way);
    at = self->mBefore;
    VecNormalize(&way, &way);
    way.x *= self->mStep;
    way.y *= self->mStep;
    way.z *= self->mStep;
    if (!(ABS(self->mStep) < 0.0001f)) {
        if ((s32)(self->mSparkGone / self->mStep) < 10) {
            while (self->mSparkGone >= self->mStep) {
                HeatTrailAddSparks(self, &at);
                at.mRow[3].x += way.x;
                at.mRow[3].y += way.y;
                at.mRow[3].z += way.z;
                self->mSparkGone -= self->mStep;
            }
        } else {
            HeatTrailAddSparks(self, &self->mAt);
            self->mSparkGone = 0.0f;
        }
    } else {
        HeatTrailAddSparks(self, &self->mAt);
    }

    way.x = self->mAt.mRow[3].x - self->mBefore.mRow[3].x;
    way.y = self->mAt.mRow[3].y - self->mBefore.mRow[3].y;
    way.z = self->mAt.mRow[3].z - self->mBefore.mRow[3].z;
    way.w = 1.0f;
    self->mPatchGone += LengthOf(&way);
    at = self->mBefore;
    VecNormalize(&way, &way);
    step = 1.2f * (6.0f * self->mSize);
    if (step < 50.0f) {
        step = 50.0f;
    }
    if ((s32)(self->mPatchGone / step) < 10) {
        way.x *= step;
        way.y *= step;
        way.z *= step;
        while (self->mPatchGone >= step) {
            HeatTrailAddPatch(self, &at);
            at.mRow[3].x += way.x;
            at.mRow[3].y += way.y;
            at.mRow[3].z += way.z;
            self->mPatchGone -= step;
        }
    } else {
        self->mPatchGone = 0.0f;
    }
    if (self->mLife > 0 && PhasesTime(&self->mPhases) >= self->mLife - 1) {
        PhasesBegin(&self->mPhases, 0);
        return 0;
    }
    return 1;
}

static s32 HeatTrailInit(HeatTrail* self, const Matrix* at, u32 color) {
    Texture* texture;
    GXTlutObj palette;

    self->r = color;
    self->g = color >> 8;
    self->b = color >> 16;
    self->a = (s32)((color >> 24) * 255) / 128;
    self->mLife = 0;
    self->mColorVary = 1.0f;
    self->mSize = 0.0f;
    self->mSpeed = 1.0f;
    self->mFrames = 0;
    self->mPatchFrames = 0;
    self->mFadeFrames = 0;
    self->mSpin = 1.0f;
    self->mStep = 50.0f;
    self->mNext = *at;
    self->mAt = *at;
    self->mBefore = *at;
    self->mAngle = 0.0f;
    self->mPatchGone = 0.0f;
    self->mSparkGone = 0.0f;
    self->mIsShown = 1;
    self->mDraw = NULL;
    self->mClouds[0] = NULL;
    self->mHasCloud = 0;
    self->mCount = 400;
    PhasesInit(&self->mPhases, self, sPhases, 2);
    if (sCount == 0) {
        sCopyCall = DrawCallNew(kDrawCallWorld, 4, 0x82);
        if (sCopyCall == NULL) {
            return -1;
        }
        DrawCallShow(sCopyCall);
        DrawCallSet(sCopyCall, CopyScreen, self);
    }
    self->mDraw = DrawCallNew(kDrawCallWorld, 4, 0x83);
    if (self->mDraw == NULL) {
        return -1;
    }
    DrawCallShow(self->mDraw);
    DrawCallSet(self->mDraw, HeatTrailDraw, self);
    texture = TextureFind(0xF7C767);
    if (texture == NULL) {
        return -1;
    }
    DrawGetTexture(gFoundTpl, texture->mIndex, &self->mPicture, &palette, 0);
    HeatTrailNothing(self);
    HeatTrailClearPatches(self);
    sCount++;
    return 0;
}

static s32 HeatTrailMessage(HeatTrail* self, s32 message, s32 value) {
    s32* values = (s32*)value;

    switch (message) {
    case kHeatStart:
        HeatTrailStart(self, &self->mAt, values[1], values[2], values[3], values[4], values[5], values[6]);
        break;
    case kHeatStop:
        HeatTrailStop(self);
        break;
    case kHeatShowPatches:
        HeatTrailShowPatches(self, 1);
        break;
    case kHeatHidePatches:
        HeatTrailShowPatches(self, 0);
        break;
    case kHeatSparks:
        HeatTrailSetSparks(self, values[1], values[2]);
        break;
    case kHeatPlace:
        self->mNext = *(Matrix*)value;
        HeatTrailNothing(self);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void* NewHeatTrail(const Matrix* at, u32 color) {
    HeatTrail* self = ActorNew(6, kActorNoLowMemory, sizeof(HeatTrail), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)HeatTrailUpdate, (ActorFunc)HeatTrailEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (HeatTrailInit(self, at, color) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)HeatTrailMessage);
    } else {
        return NULL;
    }
    return self;
}
