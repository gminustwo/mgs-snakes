#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Prim.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Cartridges.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/GunShots.h"
#include "Game/GunSpot.h"
#include "Game/HeldGun.h"
#include "Game/Items.h"
#include "Game/MerylAlly.h"
#include "Game/Situation.h"
#include "Game/SnakeActor.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/Target.h"
#include "Game/Walls.h"
#include "Game/WeaponAction.h"
#include "Game/WeaponUse.h"
#include "Runtime/Math.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"
#include "Sound/Playing.h"
#include "Sound/Voice.h"

/* A gun in Snake's hand: its models, the laser with its dot, the shots, and the lamp under one of them. */

/* The names of those without a function of their own are guesses; only three are ever made. */
enum {
    kM9 = 0,
    kPistol = 1,                    /* weapon 2, which has no name in this game */
    kSocom = 2,
    kFamas = 3,
    kNoGun = 4,
    kRifle = 5,                     /* weapon 15, no name either */
    kFamas2 = 6,
    kRifleQuiet = 7,                /* the last three: with a suppressor */
    kSocomQuiet = 8,
    kPistolQuiet = 9,
    kGuns = 10
};

enum { kSocomSuppressor = 29, kRifleSuppressor = 30, kPistolSuppressor = 35, kGasMask = 11 };       /* of gItemNames */
enum { kMagazine = 16 };            /* of gWeaponNames */

/* *mState */
enum { kHolds = 0, kAims = 1, kShoots = 2, kHolds2 = 3 };

enum { kPoints = 2 };               /* of the laser: its two ends */
enum { kDotPoints = 1 };            /* of each dot */
enum { kHide = kPrimHidden | kPrimHidden << 1 };

typedef struct GunModels {
    s32 mModel;                     /* 0x0 */
    s32 mOwnModel;                  /* 0x4  for the first person */
} GunModels;

typedef struct GunMuzzles {
    Vec4 mPlace;                    /* 0x00 */
    Vec4 mOwnPlace;                 /* 0x10  the first person's model has its own */
} GunMuzzles;

typedef struct HeldGun {
    Actor mActor;                   /* 0x000 */
    Body mBody;                     /* 0x030  as the others see it */
    Body mOwnBody;                  /* 0x05C  as the first person does */
    u8 x88_[8];
    Target mTarget;                 /* 0x090  the laser */
    u8 x150_[0x10];
    Vec4 mLaserEnd;                 /* 0x160 */
    Matrix mMatrix;                 /* 0x170  the hand */
    Vec4 mLaserStart;               /* 0x1B0 */
    Control* mControl;              /* 0x1C0  Snake's */
    Body** mHolder;                 /* 0x1C4 */
    Prim* mLine;                    /* 0x1C8 */
    Prim* mDots;                    /* 0x1CC  one at each end */
    WeaponAction mAction;           /* 0x1D0 */
    WeaponAction mOwnAction;        /* 0x1F8 */
    f32 mLength;                    /* 0x220  the laser's, 0: not seen */
    s32* mPart;                     /* 0x224  the part of him that holds it */
    u32* mState;                    /* 0x228 */
    s32 x22c_;                      /* 0x22C */
    Texture* mPicture;              /* 0x230  the line's, */
    f32 mScroll;                    /* 0x234  how far it has moved, 0 to 1, */
    s32 x238_;                      /* 0x238  0x10 while he aims */
    s32 mSpeed;                     /* 0x23C  and how fast: 1 or 2 */
    s32 mIsQuiet;                   /* 0x240 */
    void* mLight;                   /* 0x244  what the lamp shines on (a guess), or NULL */
    s32 mKind;                      /* 0x248 */
    s32 mParts;                     /* 0x24C  what its moving parts do (a guess), */
    s32 mOwnParts;                  /* 0x250  and those of the first person's */
    u8 x254_[4];
    s32 mLampIsOn;                  /* 0x258  -1: the gun is gone */
    s32 mView;                      /* 0x25C  that shows him */
    s32 mHidden;                    /* 0x260  the bit of Object.mFlags for it */
    s32 mIsAttached;                /* 0x264  to Snake's object */
    s32 mVoice;                     /* 0x268  its shots' sound */
    u8 x26c_[4];
} HeldGun;
CHECK_OFFSETOF(HeldGun, mLaserEnd, 0x160);
CHECK_OFFSETOF(HeldGun, mLength, 0x220);
CHECK_SIZEOF(HeldGun, 0x270);

static f32 sRange = 40000.0f;       /* in the first person */
static GunModels sModels[kGuns] = {
    {0x1BB52, 0x5176B7}, {0x1E2D0, 0x31792F}, {0x1D8CD, 0x2F1211}, {0x1A613, 0x617563}, {0x1DA70, 0x3178A9},
    {0x616DA6, 0x9771DC}, {0x417037, 0xA57205}, {0xD4BB86, 0x5D5B56}, {0x680BBC, 0x2F1212}, {0x698BC1, 0x47F3BE}
};
static s32 sWeapons[kGuns] = {1, 2, 3, 18, -1, 15, 18, 15, 3, 2};           /* of gWeaponNames */
static s32 sBullets[kGuns + 1] = {     /* the last is never used */
    0x4002, 0x2022, 0x2022, 0x2022, 0x23, 0x2022, 0x2022, 0x2022, 0x2022, 0x2022, 0x2022
};
static s32 sMagazines[kGuns] = {15, 15, 12, 25, 4, 30, 30, 30, 12, 15};     /* rounds */
static GunMuzzles sMuzzles[kGuns] = {
    {{17.5f, -292.0f, 28.0f, 0.0f}, {17.5f, -370.0f, 69.7f, 0.0f}},
    {{17.5f, -270.5f, -7.0f, 0.0f}, {17.0f, -250.0f, 67.0f, 0.0f}},
    {{17.5f, -260.0f, -10.0f, 0.0f}, {17.5f, -274.0f, 78.7f, 0.0f}},
    {{17.0f, -462.0f, 42.0f, 0.0f}, {17.0f, -500.0f, 17.0f, 0.0f}},
    {{17.5f, -280.0f, 44.7f, 0.0f}, {17.5f, -280.0f, 70.7f, 0.0f}},
    {{20.0f, -538.0f, 57.0f, 0.0f}, {20.0f, -538.0f, 57.0f, 0.0f}},
    {{47.0f, -538.0f, 92.0f, 0.0f}, {47.0f, -538.0f, 92.0f, 0.0f}},
    {{20.0f, -538.0f, 57.0f, 0.0f}, {20.0f, -538.0f, 57.0f, 0.0f}},
    {{26.5f, -260.0f, 34.7f, 0.0f}, {17.5f, -481.0f, 78.7f, 0.0f}},
    {{17.5f, -270.5f, -7.0f, 0.0f}, {17.0f, -250.0f, 67.0f, 0.0f}}
};
static s16 sLampRed = 0xE6;
static s16 sLampGreen = 0xBE;
static s16 sLampBlue = 0x78;

static s8 sSmoke;                   /* 8057FFE8  never set */
static s32 sLampIsOn;               /* 8057FFEC */



static void* NewSuppressorSound(void* owner);

#define IS_LONG(kind) ((kind) == kFamas || (kind) == kRifle || (kind) == kRifleQuiet || (kind) == kFamas2)
#define HAS_ACTION(kind) ((kind) == kPistolQuiet || (kind) == kM9 || (kind) == kPistol || (kind) == kSocom || (kind) == kFamas \
                          || (kind) == kSocomQuiet)
#define SEES_LASER() (gState->mItem == kGasMask && SnakeStatus(0x83, 0) && lbl_80580B64->xf42_ == 0)

/* Another model of the same gun: it gets its suppressor. */
static s32 GunChange(HeldGun* self, s32 kind) {
    Body* body;

    if (SnakeActorPtr != NULL) {
        ObjectDetach(SnakeActorPtr->mObject, self->mBody.mObject);
        ObjectDetach(lbl_80580B5C->mObject, self->mOwnBody.mObject);
    }
    fn_7F042AAC(&self->mBody);
    fn_7F042AAC(&self->mOwnBody);
    body = &self->mBody;
    switch (kind) {
    case kSocomQuiet:
    case kPistolQuiet:
        WeaponActionInit(&self->mAction, body, SnakeActorPtr, 6, sWeapons[self->mKind], sModels[kind].mModel);
        WeaponActionInit(&self->mOwnAction, &self->mOwnBody, lbl_80580B5C, 6, sWeapons[self->mKind], sModels[kind].mOwnModel);
        if (self->mBody.mObject == NULL || self->mOwnBody.mObject == NULL) {
            return -1;
        }
        NewSuppressorSound(self);
        break;
    default:
        fn_7F04272C(body, sModels[kind].mModel, 0x32);
        if (body->mObject == NULL) {
            return -1;
        }
        fn_7F042B74(body, SnakeActorPtr, 6);
        body = &self->mOwnBody;
        fn_7F04272C(body, sModels[kind].mOwnModel, 0x32);
        if (body->mObject == NULL) {
            return -1;
        }
        fn_7F042B74(body, SnakeActorPtr, 6);
        NewSuppressorSound(self);
        break;
    }
    lbl_7F4860E4[0] = sModels[kind].mOwnModel;
    lbl_80580B48 = sModels[kind].mModel;
    lbl_80580B58 = &self->mBody;
    lbl_80580B54 = &self->mOwnBody;
    if (SnakeActorPtr != NULL) {
        ObjectAttach(SnakeActorPtr->mObject, self->mBody.mObject);
        ObjectAttach(lbl_80580B5C->mObject, self->mOwnBody.mObject);
    }
    self->mKind = kind;
    self->mIsQuiet = 1;
    return 0;
}

/* Where the laser meets something. */
static void LaserFindEnd(HeldGun* self, Vec4* from, Vec4* to) {
    Vec4 way;
    PrimPiece* pieces = self->mDots->mPieces[self->mDots->mBuffer];

    if (fn_7F10B744(self->mControl->mMap, from, to, 0xF, 0x44, 0x44)) {
        fn_7F10B7A4(&way);
        fn_7F10B7C4(&self->mLaserEnd);
        pieces[1].mFlags &= ~kPrimHidden;
    } else {
        PSVEC4Subtract(to, from, &way);
        self->mLaserEnd = *to;
        pieces[1].mFlags |= kPrimHidden;
    }
    self->mLength = VecLength(&way);
    if (self->mLength < 610.0f) {
        self->mLength = 0.0f;
    }
}

static void LaserSetColors(HeldGun* self) {
    PrimVertex* vertices = self->mLine->mVertices[self->mLine->mBuffer];
    PrimSprite* sprites = self->mDots->mVertices[self->mDots->mBuffer];
    s32 i;
    f32 v;

    v = 4096.0f * self->mScroll;
    vertices[0].v = v;
    vertices[1].v = v;
    self->mScroll += 0.00390625f * self->mSpeed;
    if (self->mScroll >= 1.0f) {
        self->mScroll = 0.0f;
        self->mSpeed = rand() % 2 + 1;
    }
    for (i = 0; i < kPoints; i++) {
        vertices[i].r = 0x80;
        vertices[i].g = 0x20;
        vertices[i].b = 0x20;
        vertices[i].a = 0x40;
        if (SEES_LASER()) {
            vertices[i].r = 0xFF;
            vertices[i].g = 0x40;
            vertices[i].b = 0x40;
            vertices[i].a = 100;
        }
    }
    for (i = 0; i < kPoints; i++, sprites++) {
        sprites->r = 0x80;
        sprites->g = 0x40;
        sprites->b = 0x40;
        sprites->a = 0x80;
        if (SEES_LASER()) {
            sprites->r = 0xFF;
            sprites->g = 0x40;
            sprites->b = 0x40;
            sprites->a = 100;
        }
    }
}

static void LaserSetPoints(HeldGun* self, Vec4* from, Vec4* to) {
    Vec4 end;
    Vec4 way;
    Vec4* points;
    PrimSprite* sprites;

    if (self->mLength == 0.0f) {
        self->mLine->mFlags |= kHide;
        self->mDots->mFlags |= kHide;
        return;
    }
    PSVEC4Subtract(&self->mLaserEnd, from, &way);
    if (VecLength(&way) > 5.0f) {
        VecSetLength(&way, &way, 0.0f, VecLength(&way) - 5.0f);
    }
    PSVEC4Add(from, &way, &end);
    points = self->mLine->mPoints[self->mLine->mBuffer];
    points[0] = *from;
    points[1] = end;
    points = self->mDots->mPoints[self->mDots->mBuffer];
    sprites = self->mDots->mVertices[self->mDots->mBuffer];
    points[0] = *from;
    points[1] = end;
    sprites[0].mWidth = sprites[0].mHeight = 4;
    sprites[1].mWidth = sprites[1].mHeight = 4.0f + self->mLength / 400.0f;
}

/* The laser has met somebody. */
static void LaserHit(Target* attack, Target* target, void* data) {
    HeldGun* self = data;
    Vec4 way;
    Vec4 middle;

    TargetMiddle(&middle, target);
    if (fn_7F10B744(gShownGrounds, &attack->x80_, &middle, 0xF, 0x44, 0x44)) {
        TargetForgetKind(attack, target);
        return;
    }
    PSVEC4Subtract(&attack->x80_, &attack->mPosition, &way);
    self->mLength = VecLength(&way);
    self->mLaserEnd = attack->x80_;
    if (self->mLength < 610.0f) {
        self->mLine->mFlags |= kHide;
        self->mDots->mFlags |= kHide;
        return;
    }
    self->mDots->mFlags &= ~kPrimHidden;
    LaserSetPoints(self, &self->mLaserStart, &attack->mOffset);
    fn_7F07AA5C(0x1000000000ULL, 0);
}

static void GunUseMap(HeldGun* self) {
    s32 map = gCurrentMap = self->mControl->mMapBit;

    self->mBody.mTextureSet = map;
    ObjectUseTextures(self->mBody.mObject, map);
    self->mOwnBody.mTextureSet = map;
    ObjectUseTextures(self->mOwnBody.mObject, map);
    PrimUseTexture(self->mLine, map);
    PrimUseTexture(self->mDots, map);
}

#define GUN_STOP_SOUND()                             \
    if (fn_80051BB0(self->mVoice, 0, 0)) {           \
        fn_80051688(self->mVoice, 7, 0, 0);          \
        self->mVoice = 0;                            \
    }

/* The laser of this frame, from the muzzle on. */
#define GUN_SHOW_LASER()                                                     \
    self->mLine->mBuffer ^= 1;                                               \
    self->mDots->mBuffer ^= 1;                                               \
    TransformPoints(&muzzle, &start, 1);                                     \
    TransformPoints(&wallsFrom, &from, 1);                                   \
    TransformPoints(&far, &to, 1);                                           \
    LaserFindEnd(self, &from, &to);                                          \
    self->mLaserStart = start;                                               \
    self->mLine->mFlags &= ~kPrimHidden;                                     \
    self->mDots->mFlags &= ~kPrimHidden;                                     \
    LaserSetPoints(self, &start, &to);                                       \
    LaserSetColors(self);                                                    \
    TargetSetLine(&self->mTarget, &from, &self->mLaserEnd, gTextureSet);     \
    self->mTarget.mFlags = targetFlags;                                      \
    TargetAdd(&self->mTarget);                                               \
    matrix.mRow[3].x = start.x;                                              \
    matrix.mRow[3].y = start.y;                                              \
    matrix.mRow[3].z = start.z

static void HeldGunUpdate(HeldGun* self) {
    Matrix matrix;
    Matrix turn;
    Vec4 from;
    Vec4 start;
    Vec4 to;
    Vec4 way;
    Vec4 wallsFrom;
    Vec4 muzzle;
    Vec4 near;
    Vec4 far;
    Vec4 place;
    s32 kind = self->mKind;
    s32 hidden = self->mHidden;
    s32 view = self->mView;
    u32 state;
    s32 targetFlags;
    s32 effects;
    u32 color;
    Matrix* hand;

    if (kind == kSocom && SnakeItemInUse() == kSocomSuppressor) {
        if (GunChange(self, kSocomQuiet) >= 0) {
            ItemSet(kSocomSuppressor, 0);
            gState->x138_ |= 0x10;
        }
    } else if (kind == kRifle && SnakeItemInUse() == kRifleSuppressor) {
        if (GunChange(self, kRifleQuiet) >= 0) {
            ItemSet(kRifleSuppressor, 0);
            gState->x138_ |= 0x20;
        }
    } else if (kind == kPistol && SnakeItemInUse() == kPistolSuppressor) {
        if (GunChange(self, kPistolQuiet) >= 0) {
            ItemSet(kPistolSuppressor, 0);
            gState->x138_ |= 0x80;
        }
    }
    SnakeStatusClear(0x1000000000ULL, 0);
    GunUseMap(self);
    PSMTX44Identity(&turn);
    if (SnakeActorPtr->mObject->mFlags & hidden) {
        fn_7F042B74(&self->mOwnBody, *self->mHolder, *self->mPart);
        hand = self->mOwnBody.mObject->mParent;
        self->mBody.mObject->mFlags |= kObjectNotIn << view;
        if ((*self->mHolder)->mObject->mFlags & hidden) {
            self->mOwnBody.mObject->mFlags |= kObjectNotIn << view;
        } else {
            self->mOwnBody.mObject->mFlags = (u32)self->mOwnBody.mObject->mFlags & ~(kObjectNotIn << view);
        }
        muzzle = sMuzzles[kind].mOwnPlace;
        targetFlags = 0x5050010;
        effects = 0x100;
    } else {
        fn_7F042B74(&self->mBody, *self->mHolder, *self->mPart);
        hand = self->mBody.mObject->mParent;
        self->mBody.mObject->mFlags = (u32)self->mBody.mObject->mFlags & ~(kObjectNotIn << view);
        self->mOwnBody.mObject->mFlags |= kObjectNotIn << view;
        muzzle = sMuzzles[kind].mPlace;
        targetFlags = 0x5010010;
        effects = 0;
    }
    wallsFrom = muzzle;
    wallsFrom.y += 620.0f;
    if (kind == kFamas || kind == kRifle || kind == kFamas2) {
        wallsFrom.y += 100.0f;
    }
    near = wallsFrom;
    far = muzzle;
    if ((SnakeActorPtr->mObject->mFlags & hidden) || SnakeStatus(0x40000000000ULL, 0)) {
        far.y -= sRange - 100.0f;
    } else {
        far.y -= 20000.0f - 100.0f;
    }
    PSMTX44Copy(hand, &matrix);
    MatrixGetPlace(hand, &place);
    if (SnakeStatus(0x2000000000ULL, 0)) {
        PSMTX44Concat(&turn, &matrix, &matrix);
        matrix.mRow[3].x = hand->mRow[3].x;
        matrix.mRow[3].y = hand->mRow[3].y;
        matrix.mRow[3].z = hand->mRow[3].z;
    }
    PSMTX44Copy(&matrix, &self->mMatrix);
    TransformSet(&matrix);
    self->mLine->mFlags |= kHide;
    self->mDots->mFlags |= kHide;
    state = *self->mState;
    switch (state) {
    case kHolds:
    case kHolds2:
        if (IS_LONG(kind)) {
            self->mParts = 1;
            self->mOwnParts = 1;
            GUN_STOP_SOUND();
        }
        break;
    case kAims:
        if (IS_LONG(kind)) {
            self->mParts = 1;
            self->mOwnParts = 1;
        }
        GUN_SHOW_LASER();
        self->x238_ = 0x10;
        break;
    case kShoots:
        if (IS_LONG(kind)) {
            self->mParts = 1;
            self->mOwnParts = 1;
            GUN_SHOW_LASER();
        }
        if (self->mLength != 0.0f) {
            self->mLine->mFlags &= ~kPrimHidden;
        }
        if (self->mLength != 0.0f) {
            self->mDots->mFlags &= ~kPrimHidden;
        }
        if (AmmoCount(sWeapons[kind]) == 0) {
            s32 sound = 4;

            switch (kind) {
            case kFamas:
                sound = 0x87B;
                break;
            }
            SnakeSound((u16)sound, &place, 1);
            NoiseMake(4, &self->mControl->mPosition, self->mControl->mMapBit);
            GUN_STOP_SOUND();
            break;
        }
        TransformPoints(&near, &start, 1);
        matrix.mRow[3].x = start.x;
        matrix.mRow[3].y = start.y;
        matrix.mRow[3].z = start.z;
        if ((SnakeActorPtr->mObject->mFlags & hidden) || SnakeStatus(0x40000000000ULL, 0)) {
            s32 bullet = sBullets[kind] | 0x100;

            switch (kind) {
            case kFamas:
                if (lbl_80580938 <= 3) {
                    bullet |= 1;
                }
                break;
            }
            fn_7F27727C(&matrix, bullet, 2, 25, 5, (u32)sRange, 1000, sWeapons[kind]);
        } else {
            s32 bullet = sBullets[kind];

            switch (kind) {
            case kFamas:
                if (lbl_80580938 <= 3) {
                    bullet |= 1;
                }
                break;
            }
            fn_7F27727C(&matrix, bullet, 2, 25, 5, 20000, 1000, sWeapons[kind]);
        }
        if (self->mIsQuiet) {
            NoiseMake(5, &self->mControl->mPosition, self->mControl->mMapBit);
        } else {
            NoiseMake(10, &self->mControl->mPosition, self->mControl->mMapBit);
        }
        switch (kind) {
        case kPistol:
            self->mAction.mFlags = 1;
            self->mOwnAction.mFlags = 1;
            SnakeSound(1, &place, 1);
            fn_7F260494(hand, effects, sSmoke);
            fn_7F26E308(hand, *self->mHolder, &self->mControl->mPosition);
            break;
        case kPistolQuiet:
            self->mAction.mFlags = 1;
            self->mOwnAction.mFlags = 1;
            SnakeSound(0xAA, &place, 1);
            fn_7F260494(hand, 0x40, sSmoke);
            fn_7F26E308(hand, *self->mHolder, &self->mControl->mPosition);
            break;
        case kM9:
            self->mAction.mFlags = 1;
            self->mOwnAction.mFlags = 1;
            SnakeSound(0x52, &place, 1);
            break;
        case kSocom:
            self->mAction.mFlags = 1;
            self->mOwnAction.mFlags = 1;
            fn_7F260850(hand, effects, sSmoke);
            fn_7F26E52C(hand, *self->mHolder, &self->mControl->mPosition);
            SnakeSound(1, &place, 1);
            break;
        case kSocomQuiet:
            self->mAction.mFlags = 1;
            self->mOwnAction.mFlags = 1;
            fn_7F260850(hand, 0x40, 0);
            fn_7F26E52C(hand, *self->mHolder, &self->mControl->mPosition);
            SnakeSound(0xAA, &place, 1);
            break;
        case kFamas:
            self->mAction.mFlags = 1;
            self->mOwnAction.mFlags = 1;
            fn_7F260C78(hand, 0, sSmoke);
            fn_7F26EB38(hand, *self->mHolder, &self->mControl->mPosition);
            if (!fn_80051BB0(self->mVoice, 0, 0)) {
                self->mVoice = SnakeSound(0x86C, &place, 1);
            }
            fn_7F176740(self->mVoice, 1, &place, 5, 100);
            break;
        case kRifle:
            fn_7F263584(hand, effects, sSmoke);
            fn_7F26FCA0(hand, *self->mHolder, &self->mControl->mPosition);
            SnakeSound(0xA7, &place, 1);
            break;
        case kRifleQuiet:
            fn_7F263584(hand, effects | 0x40, 0);
            fn_7F26FCA0(hand, *self->mHolder, &self->mControl->mPosition);
            SnakeSound(0xA8, &place, 1);
            break;
        case kFamas2:
            fn_7F261FB4(hand, effects, sSmoke);
            fn_7F26F494(hand, *self->mHolder, &self->mControl->mPosition);
            SnakeSound(0xA9, &place, 1);
            break;
        case kNoGun:
            SnakeSound(0x52, &place, 1);
            break;
        default:
            if (SnakeStatus(0x800, 0) && self->mLength != 0.0f) {
                self->mLine->mFlags &= ~kPrimHidden;
                self->mDots->mFlags &= ~kPrimHidden;
            }
            break;
        }
        TransformPoints(&muzzle, &start, 1);
        AmmoUse(sWeapons[kind], 1);
        if (++gState->x168_ > 30000) {
            gState->x168_ = 30000;
        }
        if (MagazineUse() == 0) {
            AmmoTake(kMagazine, 1);
        }
        break;
    case 4:
        self->mParts = 4;
        self->mOwnParts = 4;
        break;
    case 5:
        self->mParts = 3;
        self->mOwnParts = 3;
        break;
    case 6:
        self->mParts = 2;
        self->mOwnParts = 2;
        break;
    case 9:
        self->mParts = 6;
        self->mOwnParts = 6;
        break;
    case 7:
        self->mParts = 0;
        self->mOwnParts = 0;
        break;
    case 8:
        self->mParts = 0x42;
        self->mOwnParts = 0x42;
        break;
    }
    if (SnakeStatus(0x40000000, 0)) {
        self->mParts = 0;
        self->mOwnParts = 0;
    }
    if (!(SnakeActorPtr->mObject->mFlags & hidden)) {
        self->mOwnParts = 0;
    }
    self->mLampIsOn = 0;
    if ((kind == kPistol || kind == kPistolQuiet) && lbl_8058095C == 1 && SnakeStatus(0x800, 0)) {
        if (state != kAims) {
            TransformPoints(&muzzle, &start, 1);
            TransformPoints(&wallsFrom, &from, 1);
            TransformPoints(&far, &to, 1);
            LaserFindEnd(self, &from, &to);
        } else {
            start = self->mLaserStart;
        }
        PSVEC4Subtract(&self->mLaserEnd, &start, &way);
        VecLength(&way);
        color = sLampRed | sLampGreen << 8 | sLampBlue << 16 | 0x80000000;
        if (self->mLight == NULL) {
            self->mLight = fn_7F2D0694(&self->mMatrix, color, cosf(0.05f * 3.14159f), cosf(0.1f * 3.14159f), 8000.0f);
        }
        if (!(SnakeActorPtr->mObject->mFlags & hidden)) {
            self->mLampIsOn = 1;
        }
        if (self->mIsAttached == 1) {
            ObjectDetach(SnakeActorPtr->mObject, self->mBody.mObject);
            self->mBody.mObject->mNext = NULL;
            self->mIsAttached = 0;
        }
        sLampIsOn = 1;
    } else {
        if (self->mLight != NULL) {
            ActorEndNowIfAlive(self->mLight);
            self->mLight = NULL;
            if (self->mIsAttached == 0) {
                ObjectAttach(SnakeActorPtr->mObject, self->mBody.mObject);
                self->mIsAttached = 1;
            }
        }
        sLampIsOn = 0;
    }
    if (HAS_ACTION(kind)) {
        WeaponActionUpdate(&self->mAction);
        WeaponActionUpdate(&self->mOwnAction);
    }
    if (SnakeActorPtr->mObject->mFlags & hidden) {
        self->mDots->mPieces[self->mDots->mBuffer][0].mFlags |= kPrimHidden;
    } else {
        self->mDots->mPieces[self->mDots->mBuffer][0].mFlags &= ~kPrimHidden;
    }
}

static void HeldGunEnd(HeldGun* self) {
    GUN_STOP_SOUND();
    if (SnakeActorPtr != NULL) {
        if (self->mIsAttached == 1) {
            ObjectDetach(SnakeActorPtr->mObject, self->mBody.mObject);
        }
        ObjectDetach(lbl_80580B5C->mObject, self->mOwnBody.mObject);
    }
    PrimDelete(self->mLine);
    PrimDelete(self->mDots);
    fn_7F042AAC(&self->mBody);
    fn_7F042AAC(&self->mOwnBody);
    if (gState->mWeapon != 0 && gState->mWeapon != sWeapons[self->mKind]) {
        lbl_80580938 = 0;
    }
    if (self->mLight != NULL) {
        ActorEndNowIfAlive(self->mLight);
        self->mLight = NULL;
    }
    lbl_80580B58 = NULL;
    lbl_80580B54 = NULL;
    SnakeStatusClear(0x1000000000ULL, 0);
    self->mLampIsOn = -1;
    sLampIsOn = 0;
    lbl_7F4860E4[0] = 1;
}

static s32 LaserMakeLine(HeldGun* self) {
    Prim* prim;
    PrimVertex* vertices;
    s32 i;

    prim = self->mLine = PrimNew(kPrimBlended2 | kPrimTextured | 0x10000 | kPrimLines, 1, kPoints, 0);
    if (prim == NULL) {
        return -1;
    }
    PrimSetTexture(prim, self->mPicture);
    prim->mAlpha = 0x48;
    vertices = prim->mVertices[0];
    for (i = 0; i < kPoints; i++) {
        if (i == 0) {
            vertices[i].u = 0;
            vertices[i].v = 0;
        } else {
            vertices[i].u = 4096;
            vertices[i].v = 0;
        }
        vertices[i].r = 0x80;
        vertices[i].g = 0x20;
        vertices[i].b = 0x20;
        vertices[i].a = 0x40;
        vertices[i].q = 0x1000;
        if (i == 0) {
            vertices[i].mFlags = 0x8FFF;
        } else {
            vertices[i].mFlags = 0xFFF;
        }
    }
    memcpy(prim->mVertices[1], prim->mVertices[0], kPoints * sizeof(PrimVertex));
    PSMTX44Copy(&kIdentityMatrix, &prim->mMatrix);
    prim->mFlags |= kHide;
    self->mScroll = 0.0f;
    self->mSpeed = 1;
    return 0;
}

static s32 LaserMakeDots(HeldGun* self) {
    Prim* prim;
    Texture* texture = TextureFind(0x6676D0);
    PrimSprite* sprite;
    s32 i, k;

    prim = self->mDots = PrimNew(kPrimBlended | 0x60000 | kPrimSprites, kPoints, kDotPoints, 0);
    if (prim == NULL) {
        return -1;
    }
    PrimSetTexture(prim, texture);
    prim->mAlpha = 0x48;
    sprite = prim->mVertices[0];
    for (i = 0; i < kPoints; i++, sprite++) {
        for (k = 0; k < kDotPoints; k++) {
            sprite->u0 = 0;
            sprite->v0 = 0;
            sprite->u1 = 4096;
            sprite->v1 = 4096;
            sprite->r = 0x80;
            sprite->g = 0x40;
            sprite->b = 0x40;
            sprite->a = 0x80;
        }
    }
    memcpy(prim->mVertices[1], prim->mVertices[0], kPoints * sizeof(PrimSprite));
    PSMTX44Copy(&kIdentityMatrix, &prim->mMatrix);
    prim->mFlags |= kHide;
    return 0;
}

static void LaserInitTarget(HeldGun* self) {
    Target* target = &self->mTarget;

    TargetInit(target, 0x5050010, 0, 2, &lbl_7F493220, &lbl_7F493220);
    TargetSetKind(target, 0x40000000000ULL);
    TargetSetFunc(target, LaserHit, self);
}

#define GUN_LINK_PARTS(what)                                                                        \
    ActorLink(self, fn_7F275D10(&self->mParts, SnakeActorPtr, &self->mBody, what));                 \
    ActorLink(self, fn_7F275D10(&self->mOwnParts, lbl_80580B5C, &self->mOwnBody, what))

static s32 HeldGunInit(HeldGun* self, Body** holder, s32* part, s32 kind) {
    lbl_7F4860E4[0] = sModels[kind].mOwnModel;
    if (HAS_ACTION(kind)) {
        s32 gun = kind == kPistolQuiet ? kPistol : kind;

        WeaponActionInit(&self->mAction, &self->mBody, *holder, *part, sWeapons[gun], sModels[kind].mModel);
        WeaponActionInit(&self->mOwnAction, &self->mOwnBody, *holder, *part, sWeapons[gun], sModels[kind].mOwnModel);
        if (self->mBody.mObject == NULL || self->mOwnBody.mObject == NULL) {
            return -1;
        }
    } else {
        Body* body = &self->mBody;

        fn_7F04272C(body, sModels[kind].mModel, 0x32);
        if (body->mObject == NULL) {
            return -1;
        }
        fn_7F042B74(body, *holder, *part);
        body = &self->mOwnBody;
        fn_7F04272C(body, sModels[kind].mOwnModel, 2);
        if (body->mObject == NULL) {
            return -1;
        }
        fn_7F042B74(body, *holder, *part);
    }
    lbl_80580B48 = sModels[kind].mModel;
    lbl_80580B58 = &self->mBody;
    lbl_80580B54 = &self->mOwnBody;
    ObjectAttach(SnakeActorPtr->mObject, self->mBody.mObject);
    ObjectAttach(lbl_80580B5C->mObject, self->mOwnBody.mObject);
    self->mIsAttached = 1;
    if (SnakeActorPtr->mObject->mFlags & kObjectNotIn) {
        fn_7F07AA5C(0x40000000, 0);
    }
    self->mOwnBody.mObject->mFlags |= 3 * kObjectNotIn;
    self->mPicture = TextureFind(0x67A570);
    if (LaserMakeLine(self) < 0) {
        return -1;
    }
    if (LaserMakeDots(self) < 0) {
        return -1;
    }
    LaserInitTarget(self);
    self->mLight = NULL;
    self->mLampIsOn = 0;
    if ((kind == kPistolQuiet || kind == kPistol || kind == kSocom || kind == kSocomQuiet) && lbl_8058095C == 1) {
        ActorLink(self, fn_7F207F3C(&self->mBody.mObject->mMatrix, &self->mLampIsOn, 3, &gSnakeControl->mMapBit));
    }
    self->mParts = 1;
    self->mOwnParts = 1;
    switch (kind) {
    case kM9:
    case kPistol:
    case kPistolQuiet:
        GUN_LINK_PARTS(2);
        self->mParts = 0;
        self->mOwnParts = 0;
        break;
    case kSocom:
    case kSocomQuiet:
        GUN_LINK_PARTS(8);
        self->mParts = 0;
        self->mOwnParts = 0;
        break;
    case kFamas2:
        GUN_LINK_PARTS(4);
        break;
    case kFamas:
        GUN_LINK_PARTS(1);
        break;
    case kRifle:
    case kRifleQuiet:
        GUN_LINK_PARTS(7);
        break;
    }
    return 0;
}

static void* HeldGunNew(Control* control, Body** holder, s32* part, u32* state, s32 r7, s32 kind, s32 isQuiet) {
    HeldGun* self = ActorNew(5, 0x2000, sizeof(HeldGun), 0x18);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)HeldGunUpdate, (ActorFunc)HeldGunEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mControl = control;
        self->mHolder = holder;
        self->mPart = part;
        self->mState = state;
        self->x22c_ = r7;
        self->mKind = kind;
        self->mView = lbl_80580AA4;
        self->mHidden = kObjectNotIn << self->mView;
        if (HeldGunInit(self, holder, part, kind) < 0) {
            ActorEnd(self);
            return NULL;
        }
        MagazineFill(sWeapons[kind], sMagazines[kind]);
        self->mIsQuiet = isQuiet;
        sLampIsOn = 0;
    }
    return self;
}

void* NewHeldM9(Control* control, Body** holder, s32* part, u32* state, s32 r7) {
    return HeldGunNew(control, holder, part, state, r7, kM9, 1);
}

void* NewHeldSocom(Control* control, Body** holder, s32* part, u32* state, s32 r7) {
    s32 kind, isQuiet;
    s32 isNew = 0;
    void* self;

    kind = kSocom;
    isQuiet = 0;
    if (SnakeItemInUse() == kSocomSuppressor) {
        ItemSet(kSocomSuppressor, 0);
        kind = kSocomQuiet;
        isQuiet = 1;
        isNew = 1;
        gState->x138_ |= 0x10;
    } else if (gState->x138_ & 0x10) {
        kind = kSocomQuiet;
        isQuiet = 1;
    }
    self = HeldGunNew(control, holder, part, state, r7, kind, isQuiet);
    if (self != NULL && isNew == 1) {
        NewSuppressorSound(self);
    }
    return self;
}

void* NewHeldFamas(Control* control, Body** holder, s32* part, u32* state, s32 r7) {
    return HeldGunNew(control, holder, part, state, r7, kFamas, 0);
}

s32 fn_7F24BF10(void) {
    return sLampIsOn;
}

/* The click of the suppressor, a little later. */
typedef struct SuppressorSound {
    Actor mActor;                   /* 0x00 */
    s32 mTime;                      /* 0x30  frames */
} SuppressorSound;
CHECK_SIZEOF(SuppressorSound, 0x34);

static void SuppressorSoundUpdate(SuppressorSound* self) {
    if (--self->mTime <= 0) {
        SoundPlay(32, 63, 220);
        ActorEnd(self);
    }
}

static void* NewSuppressorSound(void* owner) {
    SuppressorSound* self = ActorNew(8, 0x2000, sizeof(SuppressorSound), 0);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)SuppressorSoundUpdate, NULL);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    ActorLink(owner, self);
    self->mTime = 15;
    return self;
}
