#include "Engine/Channel.h"
#include "Engine/Matrix.h"
#include "Engine/NameHash.h"
#include "Engine/Resource.h"
#include "Engine/System.h"
#include "Game/Codec.h"
#include "Game/CodecFace.h"
#include "Game/CodecFiles.h"
#include "Game/CodecPlay.h"
#include "Game/CodecTools.h"
#include "Game/Layout.h"
#include "Game/LipSync.h"
#include "Runtime/String.h"
#include "Sdk/OS.h"
#include "Sound/Playing.h"

/* The faces on the codec's screen, see Game/CodecFace.h. */

/* Another picture that a side is to show, set by the codec while the face's own actor may be running. */
typedef struct FaceRequest {
    s16 mIsNew;                     /* 0x0 */
    s16 mTells;                     /* 0x2  the codec waits for it */
    s32 mPerson;                    /* 0x4 */
    s32 mTexture;                   /* 0x8 */
    s32 mFade;                      /* 0xC */
} FaceRequest;
CHECK_SIZEOF(FaceRequest, 0x10);

f64 floor(f64 x);                                           /* 80017EFC */
void fn_80006954(void);

extern CodecFace* lbl_7F47D320[kCodecFaces];
#define gCodecFaces lbl_7F47D320

/* The pictures of the ten whose faces are known here. */
extern FaceEntry lbl_7F47D3B0[8], lbl_7F47D4F0[17], lbl_7F47D7F0[14], lbl_7F47DA20[16], lbl_7F47DCA0[4], lbl_7F47DD40[6], lbl_7F47DED0[7],
    lbl_7F47DFE8[2], lbl_7F47E038[5], lbl_7F47E1C0[10];

static s32 sLineY;                  /* 805746A8  how far down the bright line is */
static f32 sLineAt;                 /* 805746AC */
OSSemaphore gCodecSemaphores[kCodecFaces];                /* 805746B0  for sRequests */
static FaceRequest sRequests[kCodecFaces];                  /* 805746C8 */
static s32 sGroups[2];              /* 805746E8  what the channels had before the codec */
static s32 sCodecGroups[2];         /* 805746F0 */
static s32 sFlags[2];               /* 805746F8 */

INLINE f32 floorf(f32 x) {
    return (f32)floor(x);
}

/* On the screen a face is 80 x 137.6, the pictures' own size is 104 x 178. */
#define FACE_X(side) floorf((side) == 0 ? 62.4f : 370.4f)
#define FACE_Y() floorf(38.4f)
#define kFaceHeight 137             /* when it is open */
#define kScaleX (80.0f / 104.0f)
#define kScaleY (137.6f / 178.0f)

#define FIND_ENTRIES(self, person)              \
    switch (person) {                           \
    case 0x35D30D:                              \
        self->mEntryCount = 8;                  \
        self->mEntries = lbl_7F47D3B0;          \
        break;                                  \
    case 0xB7F564:                              \
        self->mEntryCount = 16;                 \
        self->mEntries = lbl_7F47DA20;          \
        break;                                  \
    case 0x124A10:                              \
        self->mEntryCount = 17;                 \
        self->mEntries = lbl_7F47D4F0;          \
        break;                                  \
    case 0x2B343F:                              \
        self->mEntryCount = 14;                 \
        self->mEntries = lbl_7F47D7F0;          \
        break;                                  \
    case 0x75E28E:                              \
        self->mEntryCount = 4;                  \
        self->mEntries = lbl_7F47DCA0;          \
        break;                                  \
    case 0x721B33:                              \
        self->mEntryCount = 6;                  \
        self->mEntries = lbl_7F47DD40;          \
        break;                                  \
    case 0xB7680D:                              \
        self->mEntryCount = 7;                  \
        self->mEntries = lbl_7F47DED0;          \
        break;                                  \
    case 0x1D464:                               \
        self->mEntryCount = 2;                  \
        self->mEntries = lbl_7F47DFE8;          \
        break;                                  \
    case 0x3D49E6:                              \
        self->mEntryCount = 5;                  \
        self->mEntries = lbl_7F47E038;          \
        break;                                  \
    case 0x45793:                               \
        self->mEntryCount = 10;                 \
        self->mEntries = lbl_7F47E1C0;          \
        break;                                  \
    }

static void CodecFaceTakeRequest(s32 side);
static void FaceStateListen(FaceState* state);
static void CodecFaceSpeak(CodecFace* self, FaceState* state);
static void CodecFacePlaceBack(CodecFace* self, FaceState* state, s32 side);
static void CodecFaceMoveBar(CodecFace* self, s32 x, s32 y);
static void CodecFacePlaceFrame(CodecFace* self, s32 x, s32 y, s32 width, s32 height);
static void CodecFacePlace(CodecFace* self, FaceState* state, s32 side);
static void CodecFaceMakeNoise(CodecFace* self);
static s32 FaceMovieStep(FaceState* state, u32 side, FaceMovie* movie, s32 step);
static void CodecFaceShow(s32 side, s32 person, s32 texture, s32 fade);
static void CodecFaceKeepBefore(CodecFace* self);
static void CodecFaceOpen(CodecFace* self, s32 opens);

static void CodecFaceRun(CodecFace* self) {
    FaceState* state;

    if (self != NULL) {
        sLineAt += 0.5f;
        sLineY = sLineAt;
        if (sLineY > 157.6f) {
            sLineAt = 0.0f;
        }
        state = &self->mState;
        CodecFaceTakeRequest(self->mSide);
        switch (state->mMode) {
        case kFaceNone:
            break;
        case kFaceSpeaks:
            if (state->mFade > 0) {
                state->mFade--;
                if (self->mSetBefore == -1) {
                    CodecFaceMakeNoise(self);
                    fn_7F2E4010(self->mBefore, &self->mNoise);
                }
                self->mBefore->mFlags &= ~kPictureUnseen;
            } else {
                if (!(self->mBefore->mFlags & kPictureNoTexture)) {
                    if (self->mSetBefore != -1) {
                        if (self->mSetBefore != self->mSet) {
                            fn_7F2E4330(self->mSetBefore);
                        }
                        self->mSetBefore = -1;
                    }
                    self->mBefore->mFlags |= kPictureNoTexture;
                    self->mBefore->mFlags |= kPictureUnseen;
                }
                if (sRequests[self->mSide].mTells) {
                    sRequests[self->mSide].mTells = 0;
                    fn_7F18E980(0);
                }
                FaceStateListen(state);
                CodecFaceSpeak(self, state);
            }
            CodecFacePlace(self, state, self->mSide);
            break;
        case kFacePlays:
            if (state->mFade > 0) {
                state->mFade--;
                if (self->mSetBefore == -1) {
                    CodecFaceMakeNoise(self);
                    fn_7F2E4010(self->mBefore, &self->mNoise);
                }
                self->mBefore->mFlags &= ~kPictureUnseen;
            } else if (state->mTime <= 0) {
                if (FaceMovieStep(state, self->mSide, state->mShown, state->mStep + 1) == 0) {
                    state->mTime = 0x7000;
                    if (sRequests[self->mSide].mTells) {
                        sRequests[self->mSide].mTells = 0;
                        fn_7F18E980(0);
                    }
                }
            } else {
                state->mTime--;
            }
            self->mMouth->mFlags |= kPictureUnseen;
            self->mEyes->mFlags |= kPictureUnseen;
            CodecFacePlace(self, state, self->mSide);
            break;
        case kFaceNoise:
            CodecFaceMakeNoise(self);
            fn_7F2E4010(self->mNow, &self->mNoise);
            CodecFacePlace(self, state, self->mSide);
            break;
        case kFaceStands:
            CodecFacePlace(self, state, self->mSide);
            break;
        }
        CodecFacePlaceBack(self, state, self->mSide);
        self->mBack->mFlags &= ~kPictureUnseen;
    }
}

void fn_7F19D5AC(s32 side, s32 person, s32 texture, s32 fade, s32 tells) {
    OSWaitSemaphore(&gCodecSemaphores[side]);
    sRequests[side].mIsNew = 1;
    sRequests[side].mPerson = person;
    sRequests[side].mTexture = texture;
    sRequests[side].mFade = fade;
    sRequests[side].mTells = tells;
    OSSignalSemaphore(&gCodecSemaphores[side]);
}

static void CodecFaceTakeRequest(s32 side) {
    OSWaitSemaphore(&gCodecSemaphores[side]);
    if (sRequests[side].mIsNew) {
        CodecFaceShow(side, sRequests[side].mPerson, sRequests[side].mTexture, sRequests[side].mFade);
        if (sRequests[side].mTexture == kFaceNoiseName && sRequests[side].mTells) {
            sRequests[side].mTells = 0;
            sRequests[side].mIsNew = 0;
            fn_7F18E980(0);
        } else {
            sRequests[side].mIsNew = 0;
        }
    }
    OSSignalSemaphore(&gCodecSemaphores[side]);
}

static void FaceStateListen(FaceState* state) {
    s32 voice = LipSyncMouth(state->mPerson);
    s32 blinks = voice >> 8;

    if (state->mTime == 0 && blinks != 0) {
        state->mTime = 1;
    }
    state->mMouth = voice & 0xFF;
}

/* The eyes and the mouth. */
static void CodecFaceSpeak(CodecFace* self, FaceState* state) {
    s32 mouth = 0;
    s32 eyes = 0;

    if (state->mMode == kFaceSpeaks) {
        if (state->mTime > 0) {
            eyes = ((FaceLook*)state->mShown)->mEyes[(state->mTime + 1) / 2 - 1];
            state->mTime++;
            if (state->mTime > 6) {
                state->mTime = 0;
            }
        }
        if (state->mMouth > 0) {
            mouth = ((FaceLook*)state->mShown)->mMouths[state->mMouth - 1];
        }
        if (mouth != 0) {
            fn_7F2E3F94(self->mMouth, mouth, self->mSet);
            fn_7F2E1D24(self->mMouth, 255, 255, 255, 255);
            self->mMouth->mFlags &= ~kPictureUnseen;
        } else {
            self->mMouth->mFlags |= kPictureUnseen;
        }
        if (eyes != 0) {
            fn_7F2E3F94(self->mEyes, eyes, self->mSet);
            fn_7F2E1D24(self->mEyes, 255, 255, 255, 255);
            self->mEyes->mFlags &= ~kPictureUnseen;
        } else {
            self->mEyes->mFlags |= kPictureUnseen;
        }
    }
}

/* The box comes out from the screen's middle. */
static void CodecFacePlaceBack(CodecFace* self, FaceState* state, s32 side) {
    PairBox box;
    f32 width;

    if (state->mOpen < 5) {
        width = 80.0f * state->mOpen / 4.0f;
    } else {
        width = 80.0f;
    }
    box.mFrom.y = FACE_Y();
    box.mTo.y = 137.6f + FACE_Y();
    if (side == 0) {
        box.mFrom.x = 80.0f + FACE_X(side) - width;
        box.mTo.x = 80.0f + (5.0f + FACE_X(side)) - width;
    } else {
        box.mFrom.x = width + (FACE_X(side) - 5.0f);
        box.mTo.x = width + FACE_X(side);
    }
    fn_7F2E1C6C(self->mBack, &box);
}

/* A pale bar that comes in at the top, runs down and goes out at the bottom. */
static void CodecFaceMoveBar(CodecFace* self, s32 x, s32 y) {
    Pair place;
    s32 height;
    s32 time = gFrames / 4 % 175;

    if (time >= 153) {
        self->mBar->mFlags |= kPictureUnseen;
    } else {
        place.x = x - 4;
        if (time <= 16) {
            place.y = y;
            height = time;
        } else {
            height = 153.6f - time;
            place.y = y + time - 16;
        }
        fn_7F2E1CD4(self->mBar, &place);
        fn_7F2E1D00(self->mBar, 88.0f, height < 16 ? height : 16);
        self->mBar->mFlags &= ~kPictureUnseen;
    }
}

#define SET_CORNERS(corners, left, top, right, bottom) \
    corners[0].x = left;                               \
    corners[0].y = top;                                \
    corners[1].x = right;                              \
    corners[1].y = top;                                \
    corners[2].x = right;                              \
    corners[2].y = bottom;                             \
    corners[3].x = left;                               \
    corners[3].y = bottom

static void CodecFacePlaceFrame(CodecFace* self, s32 x, s32 y, s32 width, s32 height) {
    Pair corners[4];
    Pair places[4];
    s32 right, bottom, inner, i;

    if ((width -= 8) >= 0) {
        inner = x + 4;
        right = inner + width;
        bottom = y + 4 + (height - 8);
        places[0].x = places[2].x = inner - 8;
        places[1].x = places[3].x = right;
        places[0].y = places[1].y = y - 5;
        places[2].y = places[3].y = bottom;
        for (i = 0; i < 4; i++) {
            s32 left = places[i].x;
            s32 top = places[i].y;

            SET_CORNERS(corners, left, top, left + 8, top + 8);
            fn_7F2E1E08(self->mFrame[i], corners);
            fn_7F2E20CC(self->mFrame[i], i % 2 * 8, i / 2 * 8, 8.0f, 8.0f);
        }
        SET_CORNERS(corners, inner, y - 5, right, y + 3);
        fn_7F2E1E08(self->mFrame[4], corners);
        fn_7F2E20CC(self->mFrame[4], 7.0f, 0.0f, 2.0f, 8.0f);
        SET_CORNERS(corners, inner, bottom, right, bottom + 8);
        fn_7F2E1E08(self->mFrame[5], corners);
        fn_7F2E20CC(self->mFrame[5], 7.0f, 8.0f, 2.0f, 8.0f);
        SET_CORNERS(corners, inner - 8, y + 3, inner, bottom);
        fn_7F2E1E08(self->mFrame[6], corners);
        fn_7F2E20CC(self->mFrame[6], 0.0f, 7.0f, 8.0f, 2.0f);
        SET_CORNERS(corners, right, y + 3, right + 8, bottom);
        fn_7F2E1E08(self->mFrame[7], corners);
        fn_7F2E20CC(self->mFrame[7], 8.0f, 7.0f, 8.0f, 2.0f);
    }
}

static void CodecFacePlace(CodecFace* self, FaceState* state, s32 side) {
    s32 x = FACE_X(side);
    s32 y = FACE_Y();
    s32 height = kFaceHeight;
    Pair place;
    s32 bright, now, before;

    if (state->mOpenStep != 0) {
        state->mOpen += state->mOpenStep;
        if (state->mOpen <= 0) {
            state->mOpen = 0;
            state->mOpenStep = 0;
        }
        if (state->mOpen < 5) {
            return;
        }
        height = (state->mOpen - 4) * 15;
        if (height > 137.6f) {
            state->mOpenStep = 0;
            height = kFaceHeight;
        } else {
            y += (137.6f - height) / 2.0f;
        }
    }
    if (height == kFaceHeight) {
        CodecFaceMoveBar(self, x, y);
    }
    CodecFacePlaceFrame(self, x, y, 80, height);
    if (sLineY >= 0 && sLineY < height) {
        Pair from, to;

        bright = 0xC0;
        if (gFrames & 1) {
            bright = 0x88;
        }
        fn_7F2E1B58(self->mLine, 0, bright, bright, bright, 0x20);
        fn_7F2E1B58(self->mLine, 1, bright, bright, bright, 0x20);
        from.x = x;
        from.y = y + sLineY;
        to.x = x + 80;
        to.y = y + sLineY;
        fn_7F2E1B1C(self->mLine, &from, &to);
    }
    place.x = x;
    place.y = y;
    now = 0x80;
    before = 0;
    if (state->mFade > 0) {
        before = ((state->mFade << 7) / state->mFadeLength) & 0xFF;
        now = (0x80 - before) & 0xFF;
    }
    fn_7F2E1CD4(self->mBefore, &place);
    fn_7F2E1D00(self->mBefore, 80.0f, height);
    fn_7F2E1D24(self->mBefore, 255, 255, 255, before);
    fn_7F2E1CD4(self->mNow, &place);
    fn_7F2E1D00(self->mNow, 80.0f, height);
    fn_7F2E1D24(self->mNow, 255, 255, 255, now);
}

/* A picture out of the program's own code, from anywhere in its first 128 KB. */
static void CodecFaceMakeNoise(CodecFace* self) {
    GXInitTexObjCI(&self->mNoise, (void*)(((u32)fn_80006954 + rand() % 0x20000 + 31) & ~31), 80, 137, 9, 0, 0, 0, 0);
}

/* On to a step that has a picture. 0: there is none */
static s32 FaceMovieStep(FaceState* state, u32 side, FaceMovie* movie, s32 step) {
    CodecFace* self;
    FaceStep* at;

    for (;;) {
        if (step >= movie->mCount) {
            return 0;
        }
        at = &movie->mSteps[step];
        if (at->mTexture > 0) {
            break;
        }
        switch (at->mFrames) {
        case 0: {
            u8 volume;
            u16 sound = fn_8004F994(at->mFade, 0, &volume, 0, 0);

            if (sound != 0) {
                fn_8004FF78(sound, volume);
            }
            break;
        }
        case 1:
            if (state->mMouth == 0) {
                state->mMouth = at->mFade;
            }
            if (state->mMouth < 255) {
                if (state->mMouth == 1) {
                    return 0;
                }
                state->mMouth--;
            }
            step = 0;
            continue;
        }
        step++;
    }
    self = gCodecFaces[side];
    if (at->mFade > 0) {
        self->mSetBefore = self->mSet;
        CodecFaceKeepBefore(self);
    }
    self->mTexture = at->mTexture;
    fn_7F2E3F94(self->mNow, at->mTexture, self->mSet);
    state->mTime = at->mFrames;
    state->mFadeLength = state->mFade = at->mFade;
    state->mStep = step;
    return 1;
}

static void CodecFaceShow(s32 side, s32 person, s32 texture, s32 fade) {
    f32 scaleX = kScaleX, scaleY = kScaleY;
    CodecFace* self = gCodecFaces[side];
    FaceState* state = &self->mState;
    FaceEntry* entry;
    s32 found, left;

    if (texture == kFaceNoiseName) {
        state->mMode = kFaceNoise;
        state->mShown = NULL;
        state->mPerson = person;
        if (!(self->mNow->mFlags & kPictureNoTexture)) {
            if (self->mSet != -1) {
                fn_7F2E4330(self->mSet);
                self->mSet = -1;
            }
            self->mNow->mFlags |= kPictureNoTexture;
        }
        return;
    }
    FIND_ENTRIES(self, person)
    entry = self->mEntries;
    found = 0;
    for (left = self->mEntryCount; left > 0 && found == 0; left--) {
        switch (entry->mKind) {
        case kFaceLook: {
            FaceLook* look = &entry->mData.mLook;

            if (look->mTexture == texture) {
                state->mPerson = person;
                if (fade > 0) {
                    self->mSetBefore = self->mSet;
                    CodecFaceKeepBefore(self);
                } else if (!(self->mNow->mFlags & kPictureNoTexture)) {
                    if (self->mSet != -1) {
                        fn_7F2E4330(self->mSet);
                        self->mSet = -1;
                    }
                    self->mNow->mFlags |= kPictureNoTexture;
                }
                self->mTexture = texture;
                self->mSet = fn_7F2E425C(person);
                if (self->mSet >= 0) {
                    fn_7F1A03F4(self->mNow, texture, self->mSet);
                    if (self->mEyes != NULL) {
                        Pair place;

                        place.x = look->mEyesX * scaleX + FACE_X(self->mSide);
                        place.y = look->mEyesY * scaleY + FACE_Y();
                        fn_7F2E1CD4(self->mEyes, &place);
                        fn_7F2E1D00(self->mEyes, look->mEyesWidth * scaleX, look->mEyesHeight * scaleY);
                        fn_7F2E1D24(self->mEyes, 0, 0, 0, 0);
                        self->mEyes->mFlags |= kPictureUnseen;
                    }
                    if (self->mMouth != NULL) {
                        Pair place;

                        place.x = look->mMouthX * scaleX + FACE_X(self->mSide);
                        place.y = look->mMouthY * scaleY + FACE_Y();
                        fn_7F2E1CD4(self->mMouth, &place);
                        fn_7F2E1D00(self->mMouth, look->mMouthWidth * scaleX, look->mMouthHeight * scaleY);
                        fn_7F2E1D24(self->mMouth, 0, 0, 0, 0);
                        self->mMouth->mFlags |= kPictureUnseen;
                    }
                }
                state->mMode = kFaceSpeaks;
                state->mFade = fade;
                state->mFadeLength = fade;
                state->mShown = look;
                state->mMouth = 0;
                state->mTime = 0;
                found = 1;
            }
            break;
        }
        case kFaceMovie: {
            FaceMovie* movie = &entry->mData.mMovie;

            if (movie->mName == texture) {
                state->mStep = 0;
                state->mMouth = 0;
                FaceMovieStep(state, side, movie, state->mStep);
                state->mMode = kFacePlays;
                state->mShown = movie;
                found = 1;
            }
            break;
        }
        }
        entry++;
    }
}

static void CodecFaceKeepBefore(CodecFace* self) {
    if (!(self->mNow->mFlags & kPictureNoTexture)) {
        fn_7F1A03F4(self->mBefore, self->mTexture, self->mSet);
    }
}

static void CodecFaceOpen(CodecFace* self, s32 opens) {
    self->mState.mIsOn = 1;
    if (opens) {
        self->mState.mOpenStep = 1;
    } else {
        self->mState.mOpenStep = 10;
    }
}

void fn_7F19ED94(s32 side, s32 on) {
    CodecFace* self = gCodecFaces[side];

    if (self != NULL) {
        self->mFlag02 = on;
    }
}

void fn_7F19EDC0(s32 side, s32 r4) {
    CodecFace* self = gCodecFaces[side];
    s32 differs = 1;

    if (self != NULL) {
        if (r4 == self->x08d4_) {
            differs = 0;
        }
        self->mFlag80 = differs;
    }
}

void fn_7F19EE00(s32 side, s32 on) {
    CodecFace* self = gCodecFaces[side];

    if (self != NULL) {
        self->mFlag04 = on;
    }
}

/* The beginning of a file of the kind 'r'. The offsets count from there on. */
typedef struct FaceMotionFile {
    u8 x00_[4];
    s32 x04_, x08_;
    u8 x0c_[4];
    s32 mSecond, mThird;            /* 0x10 */
    u8 x18_[0x28];
} FaceMotionFile;
CHECK_SIZEOF(FaceMotionFile, 0x40);

void fn_7F19EE2C(s32 side, s32 name) {
    CodecFace* self = gCodecFaces[side];
    FaceMotionFile* motion;

    if (self != NULL) {
        motion = ResourceGet(ResourceId(name, 'r'));
        if (motion == NULL) {
            motion = CodecFileFind(name, 'r');
        }
        self->x0938_ = motion->x04_;
        self->x093c_ = motion->x08_;
        self->x0940_ = motion + 1;
        self->x0944_ = (u8*)(motion + 1) + motion->mSecond;
        self->x0948_ = (u8*)(motion + 1) + motion->mThird;
        self->x0934_ = 1;
        self->mMotion = motion;
        self->x094c_ = 0;
        self->x0950_ = 0;
        self->x0954_ = 0.0f;
        self->x0958_ = 0;
    }
}

s32 fn_7F19EEF0(s32 side) {
    CodecFace* self = gCodecFaces[side];

    if (self == NULL) {
        return -1;
    }
    self->mFlag08 = 1;
    self->x0928_ = 0;
    return 0;
}

s32 fn_7F19EF30(s32 side, s32 on) {
    CodecFace* self = gCodecFaces[side];

    if (self == NULL) {
        return -1;
    }
    self->mFlag01 = on;
    return 0;
}

s32 fn_7F19EF68(s32 side, f32 f1, f32 f2, f32 f3, f32 f4, f32 f5, f32 f6) {
    CodecFace* self = gCodecFaces[side];

    if (self == NULL) {
        return -1;
    }
    self->x087c_ = f3;
    self->x0880_ = f4;
    self->x0884_ = f5;
    self->x0888_ = f6;
    self->mRadius = f1;
    self->x0878_ = f2;
    self->x08bc_ = f2;
    self->x08b4_ = f3;
    self->x08b8_ = f5;
    self->x089c_ = 0.0f;
    self->x08a0_ = 0.0f;
    self->x08a4_ = 0.0f;
    self->x08a8_ = 0.0f;
    self->x08ac_ = f3;
    self->x08b0_ = f5;
    self->x0894_ = 0.0f;
    self->x0898_ = 0.0f;
    return 0;
}

s32 fn_7F19EFE0(s32 side, f32 f1, f32 f2, f32 f3, f32 f4, f32 f5) {
    CodecFace* self = gCodecFaces[side];

    self->x08d0_ = f1;
    self->x08c0_ = f2;
    self->x08c4_ = f3;
    self->x08c8_ = f4;
    self->x08cc_ = f5;
    return 0;
}

s32 fn_7F19F00C(s32 side, s32 r4, s32 r5) {
    CodecFace* self = gCodecFaces[side];

    self->x088c_ = r4 / 5.0f;
    self->x0890_ = r5 / 5.0f;
    return 0;
}

static void fn_7F19F07C(CodecFace* self, s32 r4) {
}

static void fn_7F19F080(CodecFace* self) {
    f32 radius, angle;

    self->x0914_ = self->x090c_ / 0.8f;
    self->x0918_ = 0;
    if (self->x0914_ != 0) {
        radius = self->mRadius;
        angle = 1.0f + (3.1415927f - 1.0f) * self->x0918_ / self->x0914_;
        self->x091c_ = radius * ((SinFolded(angle) + SinFolded(2.0f * angle)) / 2.5f) + radius;
        fn_7F19F07C(self, self->x091c_);
    }
}

static s32 fn_7F19F1CC(CodecFace* self) {
    return 0;
}

void fn_7F19F1D4(s32 side, s32 r4, s32 r5, s32 r6, s32 r7, s32 r8, s32 r9) {
}

void fn_7F19F1D8(void) {
    s32 i;

    for (i = 0; i < 2; i++) {
        sFlags[i] = gChannels[i].mFlags;
        sGroups[i] = gChannels[i].x3a8_;
    }
    gChannels[0].mFlags = 0;
    gChannels[1].mFlags = 0;
    for (i = 0; i < 2; i++) {
        gChannels[i + 2].mFlags = 0;
        gChannels[i + 2].x3a8_ = 1;
        sCodecGroups[i] = gChannels[i + 2].mGroups;
        gChannels[i + 2].mGroups = -1;
    }
}

void fn_7F19F27C(void) {
    s32 i;

    for (i = 2; i < 4; i++) {
        gChannels[i].mFlags = 0;
    }
    for (i = 0; i < 2; i++) {
        gChannels[i].mFlags = sFlags[i];
        gChannels[i].x3a8_ = sGroups[i];
        gChannels[i + 2].mGroups = sCodecGroups[i];
    }
}

void fn_7F19F300(CodecFace* self) {
    if (self != NULL) {
        fn_7F19F080(self);
        self->x08e0_ = 4;
    }
}

s32 fn_7F19F338(CodecFace* self) {
    if (self == NULL) {
        return 1;
    }
    return self->x08e0_ == 0 ? 1 : 1;
}

static void CodecFaceUpdate(CodecFace* self) {
    CodecFaceOpen(self, 1);
    CodecFaceRun(self);
}

static void CodecFaceEnd(CodecFace* self) {
    s32 i;

    if (gCodecFaces[self->mSide] == self) {
        gCodecFaces[self->mSide] = NULL;
    }
    if (self->x05c0_ != NULL) {
        fn_7F2E18D4(self->x05c0_);
    }
    if (self->mDrawCall != NULL) {
        DrawCallHide(self->mDrawCall);
        DrawCallFree(self->mDrawCall);
        CodecFreeLater(self->mMemory);
    }
    for (i = 0; i < 2; i++) {
        gChannels[i + 2].mFlags = 0;
    }
    fn_7F2E4330(self->mSetBefore);
    fn_7F2E4330(self->mSet);
    fn_7F2E4330(self->mFrameSet);
    fn_7F2E18D4(self->mBack);
    for (i = 0; i < 8; i++) {
        fn_7F2E18D4(self->mFrame[i]);
    }
    fn_7F2E18D4(self->mNow);
    fn_7F2E18D4(self->mBefore);
    fn_7F2E18D4(self->mEyes);
    fn_7F2E18D4(self->mMouth);
    fn_7F2E18D4(self->mLine);
    fn_7F2E18D4(self->mBar);
}

s32 fn_7F19F4A8(s32 side, f32 x, f32 y, f32 z) {
    CodecFace* self = gCodecFaces[side];
    Vec way;

    way.x = x;
    way.y = y;
    way.z = z;
    VecNormalize((Vec4*)&way, (Vec4*)&way);
    self->mLighting.mX[0] = way.x;
    self->mLighting.mY[0] = way.y;
    self->mLighting.mZ[0] = way.z;
    return 0;
}

s32 fn_7F19F510(s32 side, s32 r, s32 g, s32 b) {
    CodecFace* self = gCodecFaces[side];

    self->mLighting.mColors[0].x = r;
    self->mLighting.mColors[0].y = g;
    self->mLighting.mColors[0].z = b;
    return 0;
}

s32 fn_7F19F588(s32 side, s32 r, s32 g, s32 b) {
    CodecFace* self = gCodecFaces[side];

    self->mLighting.mColors[3].x = r;
    self->mLighting.mColors[3].y = g;
    self->mLighting.mColors[3].z = b;
    return 0;
}

void fn_7F19F600(s32 side, s32 r4, s32 r5) {
    if (gCodecFaces[side] != NULL) {
        gCodecFaces[side]->x05b0_ = r4;
        gCodecFaces[side]->x05b4_ = r5;
    }
}

static s32 CodecFaceInit(CodecFace* self, s32 r4, s32 r5, s32 texture, s32 person) {
    FaceLook* look;
    FaceEntry* entry;
    s32 i, k;

    self->mFlag08 = 0;
    self->mFlag04 = 1;
    self->x089c_ = 0.0f;
    self->x08a0_ = 0.0f;
    self->x08ac_ = 0.0f;
    self->x08b0_ = 0.0f;
    self->x08a4_ = self->x089c_;
    self->x08a8_ = self->x08a0_;
    for (i = 0; i < 5; i++) {
        self->x095c_[i] = 0;
    }
    self->x0970_ = 0;
    self->x08dc_ = r5;
    for (k = 0; k < 4; k++) {
        for (i = 0; i < 4; i++) {
            self->x0070_[i][k] = k == i;
        }
    }
    self->x088c_ = 15.0f;
    self->x0890_ = 60.0f;
    self->mRadius = 1000.0f;
    self->x0878_ = 11.0f;
    self->x087c_ = 0.0f;
    self->x0884_ = 0.0f;
    self->x0880_ = 0.0f;
    self->x0888_ = 0.0f;
    self->x08c0_ = 3.1415927f / 8.0f;
    self->x08c4_ = 3.1415927f / 8.0f;
    self->x08cc_ = 3.1415927f / 180.0f;
    self->x08c8_ = 3.1415927f / 8.0f;
    self->x08d0_ = 40.0f;
    self->x08b4_ = self->x087c_;
    self->x08b8_ = self->x0884_;
    self->x08bc_ = self->x0878_;
    self->x08e0_ = 0;
    self->x0928_ = 0;
    for (i = 0; i < 64; i++) {
        self->mTurns[i].x = 0.0f;
        self->mTurns[i].y = 0.0f;
        self->mTurns[i].z = 0.0f;
        self->mTurns[i].w = 1.0f;
    }
    fn_7F19F1CC(self);
    self->x05a4_ = 0;
    ActorLink(self, self->x0870_ = NewCodecSway());
    self->x0920_ = 0;
    self->x0924_ = 0;
    FIND_ENTRIES(self, person)
    self->mSetBefore = -1;
    self->mSet = fn_7F2E425C(person);
    if (self->mSet >= 0) {
        self->mLine = fn_7F2E17D4(kPictureLine, 4, NULL);
        if (self->mLine != NULL) {
            fn_7F2E1B1C(self->mLine, (Pair*)&lbl_7F493220, (Pair*)&lbl_7F493220);
            self->mLine->mAlpha = 0x44;
            self->mLine->mFlags |= 0x2001;
            fn_7F2E1578(self->mLine, 2);
            fn_7F2E1B58(self->mLine, 0, 0, 0, 0, 0x80);
            fn_7F2E1B58(self->mLine, 1, 0, 0, 0, 0x80);
            self->mLine->mFlags &= ~kPictureUnseen;
        }
        self->mBar = fn_7F2E17D4(kPictureTexture, 4, NULL);
        if (self->mBar != NULL) {
            Pair place;

            place.x = FACE_X(self->mSide) - 4.0f;
            place.y = FACE_Y();
            fn_7F2E1CD4(self->mBar, &place);
            fn_7F2E1D00(self->mBar, 88.0f, 16.0f);
            self->mBar->mAlpha = 0x44;
            self->mBar->mFlags |= 0x2001;
            fn_7F2E1578(self->mBar, 2);
            fn_7F2E1D24(self->mBar, 180, 255, 180, 12);
            self->mBar->mFlags |= kPictureUnseen;
        }
    }
    self->mFrameSet = fn_7F2E425C(0x573DE0);
    for (i = 0; i < 8; i++) {
        Pair corners[4] = {0};

        self->mFrame[i] = fn_7F2E17D4(kPictureCorners, 4, NULL);
        fn_7F2E1E08(self->mFrame[i], corners);
        for (k = 0; k < 4; k++) {
            fn_7F2E1E54(self->mFrame[i], k, 0x80, 0x80, 0x80, 0x80);
        }
        fn_7F2E1578(self->mFrame[i], 2);
        self->mFrame[i]->mAlpha = 0x48;
        self->mFrame[i]->mFlags |= 0x2001;
        self->mFrame[i]->mFlags &= ~kPictureUnseen;
        if (self->mFrameSet >= 0) {
            fn_7F2E3F94(self->mFrame[i], NameHash("CodecFaceFrame"), self->mFrameSet);
            GXInitTexObjWrapMode(&self->mFrame[i]->mTexture, 2, 2);
        }
    }
    if (self->mSet >= 0) {
        look = NULL;
        entry = self->mEntries;
        for (i = 0; i < self->mEntryCount; i++) {
            if (entry->mData.mLook.mTexture == texture) {
                look = &entry->mData.mLook;
                break;
            }
            entry++;
        }
        self->mEyes = fn_7F2E17D4(kPictureTexture, 4, NULL);
        if (self->mEyes != NULL) {
            Pair place;
            f32 scaleX = kScaleX, scaleY = kScaleY;

            place.x = look->mEyesX * scaleX + FACE_X(self->mSide);
            place.y = look->mEyesY * scaleY + FACE_Y();
            fn_7F2E1CD4(self->mEyes, &place);
            fn_7F2E1D00(self->mEyes, look->mEyesWidth * scaleX, look->mEyesHeight * scaleY);
            self->mEyes->mAlpha = 0x44;
            self->mEyes->mFlags |= 0x2001;
            fn_7F2E1578(self->mEyes, 2);
            fn_7F2E1D24(self->mEyes, 0, 0, 0, 0);
            self->mEyes->mFlags |= kPictureUnseen;
        }
        self->mMouth = fn_7F2E17D4(kPictureTexture, 4, NULL);
        if (self->mMouth != NULL) {
            Pair place;
            f32 scaleX = kScaleX, scaleY = kScaleY;

            place.x = look->mMouthX * scaleX + FACE_X(self->mSide);
            place.y = look->mMouthY * scaleY + FACE_Y();
            fn_7F2E1CD4(self->mMouth, &place);
            fn_7F2E1D00(self->mMouth, look->mMouthWidth * scaleX, look->mMouthHeight * scaleY);
            self->mMouth->mAlpha = 0x44;
            self->mMouth->mFlags |= 0x2001;
            fn_7F2E1578(self->mMouth, 2);
            fn_7F2E1D24(self->mMouth, 0, 0, 0, 0);
            self->mMouth->mFlags |= kPictureUnseen;
        }
        self->mBefore = fn_7F2E17D4(kPictureTexture, 4, NULL);
        if (self->mBefore != NULL) {
            fn_7F2E1CD4(self->mBefore, (Pair*)&lbl_7F493220);
            fn_7F2E1D00(self->mBefore, 0.0f, 0.0f);
            self->mBefore->mAlpha = 0x48;
            self->mBefore->mFlags |= 0x2001;
            fn_7F2E1578(self->mBefore, 2);
            fn_7F2E1D24(self->mBefore, 0, 0, 0, 0);
            self->mBefore->mFlags |= kPictureUnseen;
        }
        self->mNow = fn_7F2E17D4(kPictureTexture, 4, NULL);
        if (self->mNow != NULL) {
            self->mTexture = texture;
            fn_7F1A03F4(self->mNow, texture, self->mSet);
            fn_7F2E1CD4(self->mNow, (Pair*)&lbl_7F493220);
            fn_7F2E1D00(self->mNow, 0.0f, 0.0f);
            self->mNow->mAlpha = 0x88;
            self->mNow->mFlags |= 0x2001;
            fn_7F2E1578(self->mNow, 2);
            fn_7F2E1D24(self->mNow, 0, 0, 0, 0);
            self->mNow->mFlags &= ~kPictureUnseen;
        }
    }
    self->x05c0_ = fn_7F2E17D4(kPictureTexture, 4, NULL);
    self->x05c0_->x15_ = 0;
    self->x05c0_->mAlpha = 0x44;
    self->x05c0_->mFlags |= 0x2001;
    self->x05c0_->r = 40;
    self->x05c0_->g = 110;
    self->x05c0_->b = 90;
    self->x05c0_->a = 100;
    fn_7F2E1578(self->x05c0_, 2);
    self->x05c0_->mFlags |= kPictureUnseen;
    for (i = 0; i < 2; i++) {
        self->x05c4_[i] = fn_7F2E17D4(kPictureBox, 4, self->x05c0_);
        fn_7F2E1578(self->x05c4_[i], 2);
        fn_7F2E1CA8(self->x05c4_[i], 40, 110, 90, 0x80);
        self->x05c4_[i]->mFlags |= 0x2000;
        self->x05c4_[i]->mFlags |= kPictureUnseen;
    }
    self->mBack = fn_7F2E17D4(kPictureBox, 4, NULL);
    fn_7F2E1CA8(self->mBack, 19, 31, 26, 0x80);
    self->mBack->mFlags |= 0x2000;
    self->mBack->mFlags |= kPictureUnseen;
    for (i = 0; i < 256; i++) {
        s32 shade = i % 6 * 4 + 2;

        self->mNoiseColors[i] = shade << 11 | (shade * 5 / 2 + 4) << 5 | shade;
    }
    GXInitTlutObj(&self->mNoisePalette, self->mNoiseColors, 1, 256);
    GXInitTexObjLOD(&self->mNoise, 1, 1, 0.0f, 0.0f, 0.0f, 0, 0, 0);
    return 0;
}

void* fn_7F1A02F4(s32 r3, s32 r4, s32 side, s32 texture, s32 person) {
    CodecFace* self;

    if (gCodecFaces[side] != NULL) {
        return gCodecFaces[side];
    }
    self = CodecActorNew(1, sizeof(CodecFace), 0xF0);
    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)CodecFaceUpdate, (ActorFunc)CodecFaceEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    self->mSide = side;
    if (CodecFaceInit(self, r3, r4, texture, person) < 0) {
        ActorEnd(self);
        return NULL;
    }
    self->x05ac_ = 0;
    self->x05b0_ = 0;
    self->x05b4_ = 0;
    self->mState.mMode = kFaceNone;
    gCodecFaces[side] = self;
    return self;
}
