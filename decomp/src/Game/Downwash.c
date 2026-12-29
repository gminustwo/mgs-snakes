#include "Engine/System.h"
#include "Game/Downwash.h"
#include "Game/DownwashGust.h"
#include "Engine/Math.h"

#define PI 3.1415927f

static void DownwashStart(Downwash* self) {
    self->mMotions[0].mRadius = 0.0f;
    self->mMotions[0].mSpeed = self->mMotions[0].mStartSpeed = 200.0f;
    self->mMotions[0].mSpeedFactor = 1.0f;
    self->mMotions[0].mWidth = self->mMotions[0].mStartWidth = 4800.0f;
    self->mMotions[0].mWidthFactor = 0.998f;
    self->mMotions[0].mHeight = self->mMotions[0].mStartHeight = 200.0f;
    self->mMotions[0].mHeightFactor = 250.0f;
    self->mMotions[0].mAngle = PI * Random01();
    self->mMotions[1].mRadius = 3000.0f;
    self->mMotions[1].mSpeed = self->mMotions[1].mStartSpeed = 200.0f;
    self->mMotions[1].mSpeedFactor = 1.0f;
    self->mMotions[1].mWidth = self->mMotions[1].mStartWidth = 4800.0f;
    self->mMotions[1].mWidthFactor = 0.998f;
    self->mMotions[1].mHeight = self->mMotions[1].mStartHeight = 200.0f;
    self->mMotions[1].mHeightFactor = 250.0f;
    self->mMotions[1].mAngle = PI * Random01();
    self->mMotions[2].mRadius = 200.0f;
    self->mMotions[2].mSpeed = self->mMotions[2].mStartSpeed = 400.0f;
    self->mMotions[2].mSpeedFactor = 1.0f;
    self->mMotions[2].mWidth = self->mMotions[2].mStartWidth = 2000.0f;
    self->mMotions[2].mWidthFactor = 0.998f;
    self->mMotions[2].mHeight = self->mMotions[2].mStartHeight = 200.0f;
    self->mMotions[2].mHeightFactor = 350.0f;
    self->mMotions[2].mAngle = PI * Random01();
    self->mMotions[3].mRadius = 3400.0f;
    self->mMotions[3].mSpeed = self->mMotions[3].mStartSpeed = 400.0f;
    self->mMotions[3].mSpeedFactor = 1.0f;
    self->mMotions[3].mWidth = self->mMotions[3].mStartWidth = 2000.0f;
    self->mMotions[3].mWidthFactor = 0.998f;
    self->mMotions[3].mHeight = self->mMotions[3].mStartHeight = 200.0f;
    self->mMotions[3].mHeightFactor = 350.0f;
    self->mMotions[3].mAngle = PI * Random01();
}

/* time: the part of a frame that is over; only a full frame's motion is kept. */
static void DownwashMoveRing(DownwashRing* ring, DownwashMotion* motion, s32 alpha, u8 isFrame, f32 time) {
    f32 radius = motion->mRadius;
    f32 speed = motion->mSpeed;
    f32 width = motion->mWidth;
    f32 height;
    f32 part;

    radius += speed * time;
    speed *= motion->mSpeedFactor;
    width *= motion->mWidthFactor;
    part = motion->mHeightFactor * (radius / 3000.0f);
    height = part * (radius / 3000.0f);

    if (radius > 6400.0f) {
        radius = 0.0f;
        speed = motion->mStartSpeed;
        width = motion->mStartWidth;
        height = motion->mStartHeight;
        motion->mAngle = PI * Random01();
    }
    DownwashRingSet(ring, radius, width, height, radius < 3000.0f ? (u8)alpha : (u8)(s32)((6400.0f - radius) / 3400.0f * (u8)alpha), motion->mAngle);
    if (isFrame) {
        motion->mRadius = radius;
        motion->mSpeed = speed;
        motion->mWidth = width;
        motion->mHeight = height;
    }
}

static s32 DownwashFadeAlpha(s32 alpha, DownwashFade* fade) {
    s32 isDone = 0;

    if (fade->mLength <= 0) {
        return alpha;
    }
    fade->mTime += 5;
    if (fade->mTime >= fade->mLength) {
        fade->mTime = fade->mLength;
        isDone = 1;
    }
    alpha = (f32)fade->mTime / fade->mLength * (fade->mTo - fade->mFrom) + fade->mFrom;
    if (isDone) {
        fade->mLength = 0;
        fade->mTime = 0;
    }
    return alpha;
}

s32 DownwashMessage(void* p, s32 message, s32 value) {
    Downwash* self = p;

    switch (message) {
    case 0: {
        Vec4 place;

        place.x = self->mMatrix.mRow[3].x;
        place.y = self->mMatrix.mRow[3].y;
        place.z = self->mMatrix.mRow[3].z;
        if (self->mFog == NULL) {
            if ((self->mFog = NewDownwashFog(0, &place, self->mFogAlpha)) != NULL) {
                ActorLink(self, self->mFog);
            }
        }
        if (self->mSnow == NULL) {
            if ((self->mSnow = NewDownwashGust(&place)) != NULL) {
                ActorLink(self, self->mSnow);
            }
        }
        if (self->mRings[0] == NULL) {
            s16 alphas[3] = {128, 128, 128};
            s32 i;

            for (i = 0; i < kDownwashRings; i++) {      /* the game's mistake: there are only 3 alphas */
                self->mRings[i] = NewDownwashRing(NULL, 0, &place, alphas[i]);
                if (self->mRings[i] != NULL) {
                    ActorLink(self, self->mRings[i]);
                }
            }
        }
        break;
    }
    case 4:
        if (self->mFog != NULL) {
            ActorSend(self->mFog, message, value);
        }
        break;
    case 1:
        if (self->mFog != NULL) {
            ActorSend(self->mFog, 2, value);
        } else {
            s32 alpha = ((s32*)value)[1];

            if (alpha > 255) {
                alpha = 255;
            }
            self->mFogAlpha = alpha;
        }
        break;
    case 2: {
        s32 alpha = ((s32*)value)[1];
        s32 length = ((s32*)value)[2];

        if (alpha > 255) {
            alpha = 255;
        } else if (alpha < 0) {
            alpha = 0;
        }
        self->mFade.mFrom = self->mAlpha;
        self->mFade.mTo = alpha;
        self->mFade.mTime = 0;
        self->mFade.mLength = length;
        if (length == 0) {
            self->mAlpha = alpha;
        }
        break;
    }
    case 3:
        if (self->mSnow != NULL) {
            ActorSend(self->mSnow, 0, value);
        }
        break;
    case 5:
        if (self->mSnow != NULL) {
            ActorSend(self->mSnow, 1, value);
        }
        break;
    case 0x8000:
        self->mMatrix = *(Matrix*)value;
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

void DownwashUpdate(Downwash* self) {
    u8 isFrame = 0;
    f32 time;
    s32 i;

    self->mTime += lbl_7F47E5D0;
    time = self->mTime;
    if (self->mTime >= 1.0f) {
        self->mTime -= 1.0f;
        isFrame = 1;
    }
    if (isFrame) {
        self->mAlpha = DownwashFadeAlpha(self->mAlpha, &self->mFade);
    }
    if (self->mRings[0] != NULL) {
        for (i = 0; i < kDownwashRings; i++) {
            DownwashMoveRing(self->mRings[i], &self->mMotions[i], self->mAlpha, isFrame, time);
        }
    }
}

void DownwashEnd(Downwash* self) {
}

Downwash* NewDownwash(const Matrix* at) {
    Downwash* self = ActorNew(9, kActorNoLowMemory, sizeof(Downwash), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)DownwashUpdate, (ActorFunc)DownwashEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mAlpha = 0;
        self->mFogAlpha = 20;
        self->mTime = 0.0f;
        DownwashStart(self);
        self->mMatrix = *at;
        ActorSetMessage(self, DownwashMessage);
    }
    return self;
}
