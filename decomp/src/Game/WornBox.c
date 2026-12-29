#include "Engine/Actor.h"
#include "Engine/Ease.h"
#include "Engine/Matrix.h"
#include "Engine/NameHash.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/BoxFallen.h"
#include "Game/BoxSpecks.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/Items.h"
#include "Game/LightShaft.h"
#include "Game/Map.h"
#include "Game/MerylAlly.h"
#include "Game/MeshStain.h"
#include "Game/SnakeActor.h"
#include "Game/SoundPlace.h"
#include "Game/StageReset.h"
#include "Game/Status.h"
#include "Game/Target.h"
#include "Game/WeaponUse.h"
#include "Game/WornBox.h"

/* The cardboard box that Snake is in, and the same box in the hand of a guard who takes it off him. Its flaps bend where Snake crouches and
 * where they touch the map. Each hit makes a hole that light falls through, and pieces are torn off until it falls apart. */

#define kPi 3.1415937f

enum { kFlaps = 4, kFlapPart = 13 };                        /* parts 13 to 16 */
enum { kHidden = 0x3000 };                                  /* in both views */
enum { kHeldByNobody, kHeld, kDropped };                    /* sHeld */
enum { kHides = 0x40000 };                                  /* SnakeStatus: he sits still in it (a guess) */
enum { kNextStain = 600, kStains = 256 };                   /* frames; the most */

typedef struct WornBox {
    Actor mActor;                   /* 0x000 */
    s32 mCount;                     /* 0x030  how much of it is left, up to 25 */
    s32 mCountNow;                  /* 0x034 */
    Body mBody;                     /* 0x038  as others see it */
    Body mOwnBody;                  /* 0x064  as he sees it, from inside */
    f32 mShake;                     /* 0x090  after a hit: mm, */
    f32 mTwist;                     /* 0x094  and not used here */
    f32 x98_;                       /* 0x098  1 */
    Vec4 mTurns[kBoxParts];         /* 0x09C  radians */
    Vec4 mPlace;                    /* 0x1CC  where it was a frame ago */
    f32 mBend;                      /* 0x1DC  of its flaps; follows how fast it sinks */
    s32 mState;                     /* 0x1E0  0: whole, up to 4: that many pieces are gone, 5: nothing is left */
    s32 mShown;                     /* 0x1E4  a bit for each part */
    Control* mControl;              /* 0x1E8 */
    Body** mHolder;                 /* 0x1EC */
    s32* mPart;                     /* 0x1F0  the part of him it hangs on */
    s32* mGoalPitch;                /* 0x1F4 */
    s32 mPitch;                     /* 0x1F8 */
    s32 mView;                      /* 0x1FC  the one that shows Snake */
    s32 mFrames;                    /* 0x200 */
    f32 mBack;                      /* 0x204  how far it is moved */
    Vec4 mSize;                     /* 0x208  w: mBack */
    void* mFallen;                  /* 0x218  what is left of it, or NULL */
    s32 mTime;                      /* 0x21C  frames */
    u8 x220_[4];
    s32 mWasHit;                    /* 0x224 */
    Texture* mTexture;              /* 0x228  NULL */
    s32 mPieces[kFlaps];            /* 0x22C  the models of what is torn off */
    s32 mModel;                     /* 0x23C */
    Lighting mLighting;             /* 0x240 */
} WornBox;
CHECK_SIZEOF(WornBox, 0x2C0);
CHECK_OFFSETOF(WornBox, mTurns, 0x9C);

typedef struct HeldBox {
    Actor mActor;                   /* 0x000 */
    Body mBody;                     /* 0x030 */
    Matrix mMatrix;                 /* 0x05C */
    Vec4 mAt;                       /* 0x09C  seen from the hand */
    Vec4 mTurns[kBoxParts];         /* 0x0AC */
    Vec4 mPlace;                    /* 0x1DC */
    f32 mBend;                      /* 0x1EC */
    s32 mItem;                      /* 0x1F0  what Snake had, */
    s32 mCount;                     /* 0x1F4  and how much of it was left */
    Control* mControl;              /* 0x1F8  the guard's */
    Body* mHolder;                  /* 0x1FC */
    s32 mPart;                      /* 0x200 */
    s32* mState;                    /* 0x204  not 0: he throws it away */
    s32 x208_;                      /* 0x208  0 */
    u8 x20c_[4];
    Vec4 mSize;                     /* 0x210 */
} HeldBox;
CHECK_SIZEOF(HeldBox, 0x220);
CHECK_OFFSETOF(HeldBox, mPlace, 0x1DC);

static Body* sBody;                 /* the box, NULL: he isn't in one */
static s32 sModel;
static s32 sHeld;
static s32 sItem;
static s32 sShown;                  /* mShown, for the guard's */
static s32 sHoles;                  /* a bit for each part that light falls through */
static s32 sStains;
Vec4 lbl_8058025C[kBoxParts];
struct MeshStain* lbl_8058038C;     /* the box's own, or NULL */
static f32 sFree[kFlaps];           /* how far each flap bends without touching the map, radians */
static f32 sEased[kFlaps];
static f32 sLimits[kFlaps];

/* each flap's corners */
static Vec4 sCorners[kFlaps][4] = {
    {{350.0f, 0.0f, 450.0f, 1.0f}, {350.0f, 0.0f, -450.0f, 1.0f}, {0.0f, 0.0f, 450.0f, 1.0f}, {0.0f, 0.0f, -450.0f, 1.0f}},
    {{-350.0f, 0.0f, 450.0f, 1.0f}, {-350.0f, 0.0f, -450.0f, 1.0f}, {0.0f, 0.0f, 450.0f, 1.0f}, {0.0f, 0.0f, -450.0f, 1.0f}},
    {{350.0f, 0.0f, 350.0f, 1.0f}, {-350.0f, 0.0f, 350.0f, 1.0f}, {350.0f, 0.0f, 0.0f, 1.0f}, {-350.0f, 0.0f, 0.0f, 1.0f}},
    {{350.0f, 0.0f, -350.0f, 1.0f}, {-350.0f, 0.0f, -350.0f, 1.0f}, {350.0f, 0.0f, 0.0f, 1.0f}, {-350.0f, 0.0f, 0.0f, 1.0f}}
};

/* SnakeActorPtr is the actor's mBody. */
#define SNAKE_ACTOR(body) ((SnakeActor*)((char*)(body) - 0x1D0))

#define BODY_IS_THERE(body) ((body) != NULL && (body)->mObject != NULL)

#define SHOW_PARTS(object, bits)                                                                    \
    part = (object)->mParts;                                                                        \
    shown = bits;                                                                                   \
    count = kBoxParts;                                                                              \
    if ((object)->mPartCount < kBoxParts) {                                                         \
        count = (object)->mPartCount;                                                               \
    }                                                                                               \
    for (i = 0; i < count; i++) {                                                                   \
        if (!(shown & 1)) {                                                                         \
            part->mFlags |= kHidden;                                                                \
        } else {                                                                                    \
            part->mFlags &= ~kHidden;                                                               \
        }                                                                                           \
        shown >>= 1;                                                                                \
        part++;                                                                                     \
    }

static void FlapMatrix(Matrix* to, Matrix* from, s32 flap, f32 angle) {
    PSMTX44Identity(to);
    if (flap == 0 || flap == 3) {
        angle = -angle;
    }
    MatrixTurnZ(to, to, angle);
    PSMTX44Concat(to, from, to);
}

static s32 FlapMeetsMap(Vec4* corners, s32 grounds) {
    s32 hit = fn_7F10B744(grounds, &corners[0], &corners[1], 12, 0x100010, 16);

    if (hit == 0) {
        hit = fn_7F10B744(grounds, &corners[2], &corners[3], 12, 0x100010, 16);
        if (hit == 0) {
            hit = fn_7F10B744(grounds, &corners[2], &corners[0], 12, 0x100010, 16);
            if (hit == 0) {
                hit = fn_7F10B744(grounds, &corners[1], &corners[3], 12, 0x100010, 16);
            }
        }
    }
    return hit;
}

/* How far the flaps can bend now. */
static void FlapsProbe(WornBox* self) {
    Matrix matrix;
    Vec4 corners[4];
    s32 i;
    s32 grounds = MapsGrounds(self->mBody.mTextureSet);
    ObjectPart* parts = &self->mBody.mObject->mParts[kFlapPart];

    for (i = 0; i < kFlaps; i++) {
        TransformSet(&parts[i].mMatrix);
        TransformPoints(sCorners[i], corners, 4);
        if (FlapMeetsMap(corners, grounds)) {
            sLimits[i] -= sFree[i];
            if (sLimits[i] < -0.48f * kPi) {
                sLimits[i] = -0.48f * kPi;
            }
            sFree[i] += kPi / 64.0f;
            if (sFree[i] > 0.48f * kPi) {
                sFree[i] = 0.48f * kPi;
                sLimits[i] = -0.48f * kPi;
            }
        } else {
            FlapMatrix(&matrix, &parts[i].mMatrix, i, sFree[i]);
            TransformSet(&matrix);
            TransformPoints(sCorners[i], corners, 4);
            if (!FlapMeetsMap(corners, grounds)) {
                sLimits[i] += sFree[i];
                sFree[i] *= 0.95f;
                if (sFree[i] < kPi / 64.0f) {
                    sFree[i] = kPi / 64.0f;
                }
                if (sLimits[i] > 0.48f * kPi) {
                    sLimits[i] = 0.48f * kPi;
                }
            } else {
                sFree[i] *= 0.5f;
                if (sFree[i] < kPi / 64.0f) {
                    sFree[i] = kPi / 64.0f;
                }
            }
        }
    }
}

/* Tells two others whether he has the item. */
static void TellItem(s32 item) {
    s32 words[2];

    words[1] = item < 0;
    words[0] = 0;
    SnakeSendMessage(0x8DE89F, words, 2);
    SnakeSendMessage(0x8DE8A0, words, 2);
}

/* The same for the display of what he has at hand (a guess, from the name). */
static void TellDisplay(s32 item) {
    s32 words[3];

    words[0] = 0;
    words[1] = SNAKE_ACTOR(SnakeActorPtr)->mControl.mName;
    if (item < 0) {
        words[2] = 1;
    } else if (ItemCount(item) <= 25) {
        words[2] = 0;
    } else {
        words[2] = 0;
    }
    SnakeSendMessage(NameHash("\xC1\xF5\xC8\xF7\xC9\xCA\xA3\xD3"), words, 3);      /* "equipment S" */
}

/* It gets darker along its lower edge, more so each time. */
static void StainBox(Matrix* matrix, Vec4* size, struct MeshStain* stain, s32 times) {
    Vec4 points[9];
    Vec4 half;
    Vec4 in;
    Vec4 out;
    f32 share = times / 256.0f;
    f32 radius = 180.0f + 40.0f * share;
    s32 i;

    PSVEC4Scale(size, &half, 0.5f);
    PSVEC4Scale(size, &in, share);
    PSVEC4Scale(&in, &out, 0.25f);
    points[0].x = half.x - in.x;
    points[0].y = -200.0f + (size->y - in.y);
    points[0].z = half.z - size->w;
    points[1].x = -half.x;
    points[1].y = -200.0f + (size->y - in.y);
    points[1].z = half.z - in.z - size->w;
    points[2].x = half.x;
    points[2].y = -200.0f + (size->y - in.y);
    points[2].z = -half.z + in.z - size->w;
    points[3].x = -half.x + in.x;
    points[3].y = -200.0f + (size->y - in.y);
    points[3].z = -half.z - size->w;
    points[4].x = half.x + out.x;
    points[4].y = -200.0f;
    points[4].z = half.z - in.z - size->w;
    points[5].x = -half.x + in.x;
    points[5].y = -200.0f;
    points[5].z = half.z + out.z - size->w;
    points[6].x = half.x - in.x;
    points[6].y = -200.0f;
    points[6].z = -half.z - out.z - size->w;
    points[7].x = -half.x - out.x;
    points[7].y = -200.0f;
    points[7].z = -half.z + in.z - size->w;
    points[8].x = 0.0f;
    points[8].y = -200.0f + size->y;
    points[8].z = -half.z + in.z - size->w;
    TransformSet(matrix);
    TransformPoints(points, points, 9);
    for (i = 0; i < 8; i++) {
        MeshStainAdd(stain, 0, &points[i], radius);
    }
    MeshStainAdd(stain, 0, &points[8], 180.0f);
}

/* Light falls through one more of its parts, if there is one without a hole. */
static void MakeHole(WornBox* self) {
    ObjectPart* part;
    ObjectPart* parts;
    s32 count = self->mOwnBody.mObject->mPartCount;
    s32 i, first;
    s32 isFull = 0;

    i = ((u32)Random() >> 8) % (count - 1) + 1;
    parts = self->mOwnBody.mObject->mParts;
    first = i;
    part = &parts[i];

    while (part->mFlags & kHidden) {
        i++;
        if (i >= count) {
            i = 1;
        }
        if (i == first) {
            isFull = 1;
            break;
        }
        part = &parts[i];
    }
    if (!isFull) {
        SoundPlayAt(0x21B, &part->mMatrix.mRow[3], 0);
        ActorLink(self, NewLightShaft(&part->mMatrix));
        part->mFlags |= kHidden;
        sHoles |= 1 << i;
    }
}

/* Moves Snake's body. */
static void MoveBody(Object* object, Vec4* move) {
    Vec4 by;
    s32 i;

    TransformDirections(move, &by, 1);
    object->mMatrix.mRow[3].x += by.x;
    object->mMatrix.mRow[3].y += by.y;
    object->mMatrix.mRow[3].z += by.z;
    for (i = 0; i < 21; i++) {
        object->mParts[i].mMatrix.mRow[3].x += by.x;
        object->mParts[i].mMatrix.mRow[3].y += by.y;
        object->mParts[i].mMatrix.mRow[3].z += by.z;
    }
}

static void TearPiece(WornBox* self, s32 part, s32 model, Vec4* offset) {
    Matrix matrix;

    TransformSet(&self->mBody.mObject->mParts[part].mMatrix);
    TransformMove(offset);
    TransformGet2(&matrix);
    NewBoxPiece(&matrix, &self->mTurns[part], model, self->mBody.mTextureSet, sStains, kStains);
}

void fn_7F273234(s32 count, s32* bits) {
    if (count > 20) {
        *bits = 0x1E003;
    } else if (count > 15) {
        *bits = 0x7C005;
    } else if (count > 10) {
        *bits = 0x78009;
    } else if (count > 5) {
        *bits = 0x71551;
    } else if (count > 0) {
        *bits = 0x21FE1;
    }
}

#define EASE_FLAP(flap, goal)                                                                       \
    if (goal < sLimits[flap]) {                                                                     \
        sLimits[flap] = goal;                                                                       \
        sEased[flap] = goal;                                                                        \
    } else {                                                                                        \
        sEased[flap] = 0.3f * sEased[flap] + 0.7f * sLimits[flap];                                  \
    }

/* Its flaps, and what is torn off. */
static void WornBoxWear(WornBox* self) {
    Vec4 at;
    Vec4 offset;
    f32 own, bend, side, back, front, rise, height;
    Object* object;
    ObjectPart* part;
    s32 shown, count, i;

    self->mShake *= 0.95f;
    self->mTwist *= 0.95f;
    if (self->mCountNow > ItemCount(sItem)) {
        self->mCountNow = ItemCount(sItem);
        self->mWasHit = 1;
        self->mShake = 50.0f * Random01() + 25.0f;
        self->mTwist = 512.0f * RandomBothWays();
        MakeHole(self);
    }
    self->mCount = self->mCountNow;
    at = self->mControl->mPosition;
    rise = self->mPlace.y - at.y;
    height = at.y - self->mControl->mGround - 200.0f;
    front = Atan2F(30.0f, 1.5f * rise) - 0.7f * kPi;
    back = Atan2F(30.0f, rise) - 0.6f * kPi;
    side = 0.25f * back;
    if (height > 350.0f) {
        back += 0.44f * kPi;
        front += 0.44f * kPi;
    }
    if (side > 0.0f) {
        side = 0.0f;
    }
    bend = 0.85f * self->mBend + 0.15f * back;
    self->mBend = bend;
    object = (*self->mHolder)->mObject;
    if (object->mParts[15].mMatrix.mRow[3].y > object->mParts[19].mMatrix.mRow[3].y) {
        own = 60.0f + object->mParts[15].mMatrix.mRow[3].y;
    } else {
        own = 60.0f + object->mParts[19].mMatrix.mRow[3].y;
    }
    own -= self->mBody.mObject->mParts[16].mMatrix.mRow[3].y;
    own = own > 350.0f ? 350.0f : own;
    own = own < -350.0f ? -350.0f : own;
    own = acosf(own / 350.0f) - 0.5f * kPi;
    if (own > bend) {
        own = bend;
    }
    FlapsProbe(self);
    self->mTurns[6].z = side;
    self->mTurns[8].z = -side;
    if (SnakeStatus(kHides, 0)) {
        self->mTurns[13].z = -bend;
        self->mTurns[14].z = bend;
        self->mTurns[15].x = bend;
        self->mTurns[16].x = -own;
    } else {
        sEased[0] = bend < sLimits[0] ? (sLimits[0] = bend) : 0.3f * sEased[0] + 0.7f * sLimits[0];
        self->mTurns[13].z = -sEased[0];
        EASE_FLAP(1, bend);
        self->mTurns[14].z = sEased[1];
        EASE_FLAP(2, bend);
        self->mTurns[15].x = sEased[2];
        EASE_FLAP(3, own);
        self->mTurns[16].x = -sEased[3];
    }
    self->mTurns[17].z = -front;
    self->mTurns[18].z = -front;
    switch (self->mState) {
    case 0:
        self->mShown = 0x1E003;
        if (self->mCount <= 20) {
            self->mState = 1;
            offset.x = 220.0f;
            offset.y = 0.0f;
            offset.z = 0.0f;
            TearPiece(self, 13, self->mPieces[0], &offset);
        }
        break;
    case 1:
        self->mShown = 0x7C005;
        if (self->mCount <= 15) {
            self->mState = 2;
            TearPiece(self, 14, self->mPieces[1], &lbl_7F493220);
        }
        break;
    case 2:
        self->mShown = 0x78009;
        if (self->mCount <= 10) {
            self->mState = 3;
            TearPiece(self, 15, self->mPieces[2], &lbl_7F493220);
        }
        break;
    case 3:
        self->mShown = 0x71551;
        if (self->mCount <= 5) {
            self->mState = 4;
            TearPiece(self, 16, self->mPieces[3], &lbl_7F493220);
        }
        break;
    case 4:
        self->mShown = 0x21FE1;
        if (self->mCount <= 0) {
            self->mState = 5;
            self->mFallen = NewBoxFallen(self->mModel, &self->mBody.mObject->mMatrix, self->mTurns, kBoxParts, 0x21FE0,
                                         self->mBody.mTextureSet);
            self->mShown = 0;
            SoundPlayAt(0x89, &self->mBody.mObject->mMatrix.mRow[3], 1);
        }
        break;
    case 5:
        self->mShown = 0;
        break;
    default:
        self->mShown = 0x1E003;
        break;
    }
    SHOW_PARTS(self->mBody.mObject, self->mShown);
}

/* An object's hidden: so are its parts. */
static void HideParts(Object* object) {
    s32 i;
    s32 hidden;
    ObjectPart* part;

    hidden = object->mFlags & kHidden;
    if (hidden == 0) {
        return;
    }
    part = object->mParts;
    for (i = 0; i < object->mPartCount; i++) {
        part->mFlags |= hidden;
        part++;
    }
}

static void WornBoxUpdate(WornBox* self) {
    Vec4 move;
    Vec4 at;
    Angles angles;
    Target* target;
    s32 goal;
    f32 stillBack = -200.0f, walkBack = -325.0f;       /* how far back the box is when he sits still, and he when he walks (a guess) */

    if (BODY_IS_THERE(SnakeActorPtr) && BODY_IS_THERE(&self->mBody)) {
        if (lbl_80580B58 != NULL) {
            lbl_80580B58->mObject->mFlags |= kHidden;
        }
        if (lbl_80580B54 != NULL) {
            lbl_80580B54->mObject->mFlags |= kHidden;
        }
        self->mBody.mObject->mGroups = SnakeActorPtr->mObject->mGroups;
        self->mOwnBody.mObject->mGroups = SnakeActorPtr->mObject->mGroups;
        if (!SnakeStatus(0x4000, 0) || sHeld == kDropped) {
            self->mBody.mObject->mFlags |= kObjectNotIn << self->mView;
            self->mOwnBody.mObject->mFlags |= kObjectNotIn << self->mView;
            HideParts(self->mBody.mObject);
            return;
        }
        WornBoxWear(self);
        goal = *self->mGoalPitch;
        angles = self->mControl->mRotation;
        at = self->mControl->mPosition;
        angles.x = self->mPitch = EaseAngleBy2(self->mPitch, goal);
        at.y = SnakeActorPtr->mObject->mMatrix.mRow[3].y;
        TransformMake(&at, &angles);
        if (SnakeStatus(kHides, 0)) {
            Vec4 above = {0.0f, 160.0f, 0.0f, 0.0f};

            self->mBody.mObject->mParent = NULL;
            self->mOwnBody.mObject->mParent = NULL;
            self->mBody.mTextureSet = SnakeActorPtr->mTextureSet;
            self->mOwnBody.mTextureSet = SnakeActorPtr->mTextureSet;
            ObjectUseTextures(self->mBody.mObject, self->mBody.mTextureSet);
            ObjectUseTextures(self->mOwnBody.mObject, self->mOwnBody.mTextureSet);
            above.z = self->mBack + stillBack;
            TransformMake(&self->mControl->mPosition, &self->mControl->mRotation);
            TransformMove(&above);
            TransformToObject(self->mBody.mObject);
            TransformToObject(self->mOwnBody.mObject);
            self->mBend = 0.44f * kPi;
        } else {
            fn_7F042B74(&self->mBody, *self->mHolder, *self->mPart);
            fn_7F042B74(&self->mOwnBody, *self->mHolder, *self->mPart);
            move = lbl_7F493220;
            move.x = 0.0f;
            move.y = self->mShake * (1.0f + self->x98_) * Random01();
            move.z = self->mBack + walkBack;
            MoveBody(SnakeActorPtr->mObject, &move);
            target = lbl_80580B44;
            if (target != NULL) {
                Vec4 size;

                size.x = self->mBody.mObject->mModel->mLevel->mRadius / 2;
                size.y = self->mBody.mObject->mModel->mLevel->mRadius / 2;
                size.z = self->mBody.mObject->mModel->mLevel->mRadius / 2;
                target->mOffset = lbl_7F493220;
                target->mOffset.y = self->mBody.mObject->mModel->mLevel->mCenter[1];
                target->mOffset.z = self->mBody.mObject->mModel->mLevel->mCenter[2];
                TargetSetSize(target, &size);
            }
        }
        self->mPlace = at;
        self->mPlace.y = SnakeActorPtr->mObject->mMatrix.mRow[3].y;
        if (sHeld == kHeld) {
            self->mBody.mObject->mFlags |= kObjectNotIn << self->mView;
            self->mOwnBody.mObject->mFlags |= kObjectNotIn << self->mView;
            HideParts(self->mBody.mObject);
            return;
        }
        if (((*self->mHolder)->mObject->mFlags & (kObjectNotIn << self->mView)) && lbl_80580AF8[0]->mIsOn == 1) {
            self->mBody.mObject->mFlags |= kObjectNotIn << self->mView;
            self->mOwnBody.mObject->mFlags &= ~(kObjectNotIn << self->mView);
            if (!SnakeStatus(kHides, 0)) {
                move.z += 200.0f;
                MoveBody(SnakeActorPtr->mObject, &move);
            }
        } else {
            self->mBody.mObject->mFlags = (u32)self->mBody.mObject->mFlags & ~(kObjectNotIn << self->mView);
            self->mOwnBody.mObject->mFlags |= kObjectNotIn << self->mView;
        }
        if (++self->mFrames < 8) {
            self->mBody.mObject->mFlags |= kObjectNotIn << self->mView;
            self->mOwnBody.mObject->mFlags |= kObjectNotIn << self->mView;
        }
        sShown = self->mShown;
        self->mTime++;
        if (self->mTime % kNextStain == 0 && lbl_80575948 && lbl_8058038C != NULL && sStains < kStains) {
            sStains++;
            StainBox(&self->mBody.mObject->mMatrix, &self->mSize, lbl_8058038C, sStains);
        }
        TellItem(sItem);
        TellDisplay(sItem);
        HideParts(self->mBody.mObject);
        LightsAt(&self->mControl->mPosition, &self->mLighting, &self->mBody.mObject->mLights);
    }
}

static void WornBoxEnd(WornBox* self) {
    if (SnakeActorPtr != NULL) {
        ObjectDetach((*self->mHolder)->mObject, self->mBody.mObject);
    }
    fn_7F042AAC(&self->mBody);
    fn_7F042AAC(&self->mOwnBody);
    if (lbl_8058038C != NULL && self->mFallen == NULL && !ActorIsEndedByLevel(self)) {
        ActorEndNow(lbl_8058038C);
    }
    if (lbl_80580B58 != NULL) {
        lbl_80580B58->mObject->mFlags &= ~kHidden;
    }
    if (lbl_80580B54 != NULL) {
        lbl_80580B54->mObject->mFlags &= ~kHidden;
    }
    TellItem(-1);
    TellDisplay(-1);
    lbl_80580B4C = NULL;
    sBody = NULL;
    sHoles = 0;
    if (self->mTexture != NULL) {
        TextureUnlink(self->mTexture);
        fn_7F3B6AEC(self->mTexture);
    }
}

static void FlapsReset(void) {
    sEased[0] = sLimits[0] = -0.48f * kPi;
    sEased[1] = sLimits[1] = -0.48f * kPi;
    sEased[2] = sLimits[2] = -0.48f * kPi;
    sEased[3] = sLimits[3] = -0.48f * kPi;
    sFree[0] = 0.48f * kPi;
    sFree[1] = 0.48f * kPi;
    sFree[2] = 0.48f * kPi;
    sFree[3] = 0.48f * kPi;
}

static s32 WornBoxInit(WornBox* self, Control* control, Body** holder, s32* part, s32 name) {
    Body* body;
    ObjectPart* hole;
    ModelPart* shape;
    f32 width, height, depth;
    s32 model, i, holes;

    FlapsReset();
    self->mTexture = NULL;
    model = 0x253B8A;
    if (name == NameHash("cbx_a")) {
        self->mPieces[0] = NameHash("cbx_a_futa1_mt");
        self->mPieces[1] = NameHash("cbx_a_futa2_mt");
        self->mPieces[2] = NameHash("cbx_a_futa3_mt");
        self->mPieces[3] = NameHash("cbx_a_futa4_mt");
        model = 0x253B8A;
    } else if (name == NameHash("cbx_b")) {
        self->mPieces[0] = NameHash("cbx_b_futa1_mt");
        self->mPieces[1] = NameHash("cbx_b_futa2_mt");
        self->mPieces[2] = NameHash("cbx_b_futa3_mt");
        self->mPieces[3] = NameHash("cbx_b_futa4_mt");
        model = 0x25BB8A;
    } else if (name == NameHash("cbx_c")) {
        self->mPieces[0] = NameHash("cbx_c_futa1_mt");
        self->mPieces[1] = NameHash("cbx_c_futa2_mt");
        self->mPieces[2] = NameHash("cbx_c_futa3_mt");
        self->mPieces[3] = NameHash("cbx_c_futa4_mt");
        model = 0x263B8A;
    } else if (name == NameHash("cbx_d")) {
        self->mPieces[0] = NameHash("cbx_d_futa1_mt");
        self->mPieces[1] = NameHash("cbx_d_futa2_mt");
        self->mPieces[2] = NameHash("cbx_d_futa3_mt");
        self->mPieces[3] = NameHash("cbx_d_futa4_mt");
        model = 0x26BB8A;
    } else if (name == NameHash("cbx_e")) {
        self->mPieces[0] = NameHash("cbx_e_futa1_mt");
        self->mPieces[1] = NameHash("cbx_e_futa2_mt");
        self->mPieces[2] = NameHash("cbx_e_futa3_mt");
        self->mPieces[3] = NameHash("cbx_e_futa4_mt");
        model = 0x273B8A;
    }
    self->mModel = model;
    self->mWasHit = 0;
    sStains = 0;
    self->mTime = 0;
    self->mCountNow = self->mCount = ItemCount(sItem);
    self->x98_ = 1.0f;
    if (self->mCountNow <= 0) {
        self->mState = 5;
    } else if (self->mCountNow <= 5) {
        self->mState = 4;
    } else if (self->mCountNow <= 10) {
        self->mState = 3;
    } else if (self->mCountNow <= 15) {
        self->mState = 2;
    } else if (self->mCountNow <= 20) {
        self->mState = 1;
    } else {
        self->mState = 0;
    }
    self->mShake = 0.0f;
    self->mTwist = 0.0f;
    body = sBody = &self->mBody;
    sModel = model;
    fn_7F04272C(body, model, 0x1000002);
    if (body->mObject == NULL) {
        return -1;
    }
    body->mObject->mShadowGroup = 1;
    fn_7F042C1C(body, self->mTurns);
    TransformMake(&control->mPosition, &control->mRotation);
    self->mPlace = control->mPosition;
    fn_7F042B74(body, *holder, *part);
    ObjectAttach((*holder)->mObject, body->mObject);
    fn_7F042B20(body, (*holder)->mObject->mLight);
    self->mPitch = 0;
    shape = body->mObject->mModel->mLevel->mParts;
    self->mBack = -(shape[1].mMax.z - (shape[1].mMax.z - shape[1].mMin.z) / 2.0f);
    body = &self->mOwnBody;
    fn_7F04272C(body, 0xB1748D, 6);
    if (body->mObject == NULL) {
        return -1;
    }
    fn_7F042C1C(body, self->mTurns);
    fn_7F042B74(body, *holder, *part);
    body->mObject->mFlags |= kHidden;
    lbl_8058038C = NULL;
    self->mFallen = NULL;
    if (lbl_80575948) {
        shape = self->mBody.mObject->mModel->mLevel->mParts;
        width = shape[1].mMax.x - shape[1].mMin.x;
        height = shape[1].mMax.y - shape[1].mMin.y;
        depth = shape[1].mMax.z - shape[1].mMin.z;
        ActorLink(self, NewBoxSpecks(&self->mBody.mObject->mMatrix, (s32*)&control->mFound, 0, width, depth, height, self->mBack));
        self->mSize.x = width;
        self->mSize.y = height;
        self->mSize.z = depth;
        self->mSize.w = self->mBack;
        lbl_8058038C = NewMeshStain(self->mBody.mObject, 0x253B8A);
    }
    holes = sHoles;
    hole = &self->mOwnBody.mObject->mParts[1];
    for (i = 1; i < self->mOwnBody.mObject->mPartCount; i++) {
        holes >>= 1;
        if (holes & 1) {
            ActorLink(self, NewLightShaft(&hole->mMatrix));
            hole->mFlags |= kHidden;
        }
        hole++;
    }
    lbl_80580B4C = &self->mBody;
    TellItem(sItem);
    TellDisplay(sItem);
    if (!(lbl_80580B64->mStatus2 & 0x800)) {
        SoundPlayAt(0x872, &gSnakePosition, 0);
    }
    return 0;
}

static void* NewWornBox(Control* control, Body** holder, s32* part, s32* pitch, s32 name) {
    WornBox* self;

    sItem = gState->mItem;
    self = ActorNew(5, 0x2000, sizeof(WornBox), 0x20);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)WornBoxUpdate, (ActorFunc)WornBoxEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (WornBoxInit(self, control, holder, part, name) < 0) {
            ActorEnd(self);
            return NULL;
        }
        self->mControl = control;
        self->mHolder = holder;
        self->mPart = part;
        self->mGoalPitch = pitch;
        self->mView = lbl_80580AA4;
    }
    return self;
}

void* NewWornBoxA(Control* control, Body** holder, s32* part, s32* pitch) {
    return NewWornBox(control, holder, part, pitch, NameHash("cbx_a"));
}

void* NewWornBoxB(Control* control, Body** holder, s32* part, s32* pitch) {
    return NewWornBox(control, holder, part, pitch, NameHash("cbx_b"));
}

void* NewWornBoxC(Control* control, Body** holder, s32* part, s32* pitch) {
    return NewWornBox(control, holder, part, pitch, NameHash("cbx_c"));
}

void fn_7F274A3C(Object* object, s32 bits) {
    s32 count, i;
    ObjectPart* part = object->mParts;

    count = kBoxParts;
    if (object->mPartCount < kBoxParts) {
        count = object->mPartCount;
    }
    for (i = 0; i < count; i++) {
        if (!(bits & 1)) {
            part->mFlags |= kHidden;
        } else {
            part->mFlags &= ~kHidden;
        }
        bits >>= 1;
        part++;
    }
}

/* The guard throws it away: it lies there to be taken, and Snake has it no more. */
static void HeldBoxThrow(HeldBox* self) {
    Vec4 at;
    Vec4 way;

    if (self->mCount > 0) {
        TransformMake(&self->mControl->mPosition, &self->mControl->mRotation);
        at.x = 0.0f;
        at.y = 0.0f;
        at.z = 500.0f;
        TransformPoints(&at, &at, 1);
        way.x = 0.0f;
        way.y = 500.0f;
        way.z = 1000.0f;
        TransformDirections(&way, &way, 1);
        fn_7F1C62E0(0, gTextureSet, 0, NameHash("box2_ibox"), NameHash("box2_ibox_sh"), NameHash("cbx_label"), &at, 0, 300.0f,
                    self->mItem, self->mCount, 2, &way, 0);
        if (SnakeStatus(0x4000, 0)) {
            gState->mItem = 0;
        }
        ItemSet(self->mItem, 0);
    }
}

static void HeldBoxUpdate(HeldBox* self) {
    Vec4 place;
    Vec4 at;
    Vec4 hand;
    f32 rise, front, back, side, bend;

    fn_7F07AA5C(0x0008000040000000LL, 0);
    if (*self->mState != 0) {
        HeldBoxThrow(self);
        sHeld = kDropped;
        ActorEnd(self);
        return;
    }
    MapSetCurrent(self->mHolder->mTextureSet);
    MatrixGetPlace(&self->mHolder->mObject->mParts[self->mPart].mMatrix, &hand);
    TransformMake(&hand, &self->mControl->mRotation);
    TransformPoints(&self->mAt, &at, 1);
    MatrixSetPlace(&at, &self->mMatrix);
    TransformSet(&self->mMatrix);
    fn_7F0427FC(&self->mBody);
    MatrixGetPlace(&self->mBody.mObject->mMatrix, &place);
    rise = self->mPlace.y - place.y;
    front = Atan2F(30.0f, 1.5f * rise) - 0.7f * kPi;
    back = Atan2F(30.0f, rise) - 0.6f * kPi;
    side = 0.25f * back;
    if (side > 0.0f) {
        side = 0.0f;
    }
    bend = 0.85f * self->mBend + 0.15f * back;
    self->mBend = bend;
    self->mTurns[6].z = side;
    self->mTurns[8].z = -side;
    self->mTurns[13].z = -bend;
    self->mTurns[14].z = bend;
    self->mTurns[15].x = bend;
    self->mTurns[16].x = -bend;
    self->mTurns[17].z = -front;
    self->mTurns[18].z = -front;
    TellItem(-1);
    TellDisplay(-1);
}

static void HeldBoxEnd(HeldBox* self) {
    ObjectDetach(self->mHolder->mObject, self->mBody.mObject);
    fn_7F042AAC(&self->mBody);
    SnakeStatusClear(0x0008000000000000LL, 0);
    sHeld = kHeldByNobody;
    TellItem(-1);
    TellDisplay(-1);
}

static s32 HeldBoxInit(HeldBox* self, Control* control, Body* holder, s32 part, Vec4* from) {
    Matrix matrix;
    Vec4 at;
    Vec4 hand;
    Angles angles;
    Body* body;
    ModelPart* shape;
    f32 width, height, depth;

    FlapsReset();
    self->mItem = SnakeItemInUse();
    if (SnakeActorPtr == NULL || sBody == NULL || !(gItemFlags[self->mItem] & 8)) {
        return -1;
    }
    self->mCount = ItemCount(self->mItem);
    body = &self->mBody;
    fn_7F04272C(body, sModel, 0x1000002);
    if (body->mObject == NULL) {
        return -1;
    }
    body->mObject->mShadowGroup = 1;
    if (lbl_8058038C != NULL) {
        MeshStainSetObject(lbl_8058038C, body->mObject);
    }
    ObjectAttach(holder->mObject, body->mObject);
    fn_7F042C1C(body, self->mTurns);
    fn_7F042B20(body, holder->mObject->mLight);
    angles = control->mRotation;
    angles.y += 0x800;
    MatrixGetPlace(&SnakeActorPtr->mObject->mMatrix, &at);
    TransformMake(&at, &angles);
    TransformGet2(&matrix);
    self->mMatrix = matrix;
    MatrixGetPlace(&holder->mObject->mParts[part].mMatrix, &hand);
    TransformMake(&hand, &control->mRotation);
    TransformPoints(from, &at, 1);
    MatrixSetPlace(&at, &matrix);
    TransformSet(&matrix);
    TransformToObject(body->mObject);
    MatrixGetPlace(&body->mObject->mMatrix, &self->mPlace);
    self->x208_ = 0;
    sHeld = kHeld;
    if (sBody != NULL) {
        sBody->mObject->mFlags |= kHidden;
    }
    fn_7F274A3C(body->mObject, sShown);
    if (lbl_80575948) {
        shape = body->mObject->mModel->mLevel->mParts;
        width = shape[1].mMax.x - shape[1].mMin.x;
        height = shape[1].mMax.y - shape[1].mMin.y;
        depth = shape[1].mMax.z - shape[1].mMin.z;
        self->mSize.x = width;
        self->mSize.y = height;
        self->mSize.z = depth;
        self->mSize.w = -350.0f;
        ActorLink(self, NewBoxSpecks(&body->mObject->mMatrix, (s32*)&control->mFound, 1, width, depth, height, -350.0f));
    }
    TellItem(-1);
    TellDisplay(-1);
    return 0;
}

void* fn_7F275108(Control* control, Body* body, s32 part, Vec4* at, s32* state) {
    HeldBox* self = ActorNew(5, 0x2000, sizeof(HeldBox), 0x20);

    if (self != NULL) {
        self->mAt = *at;
        self->mControl = control;
        self->mHolder = body;
        self->mPart = part;
        self->mState = state;
        ActorSetFuncs(self, (ActorFunc)HeldBoxUpdate, (ActorFunc)HeldBoxEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (HeldBoxInit(self, control, body, part, at) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    fn_7F07AA5C(0x0008000000000000LL, 0);
    return self;
}
