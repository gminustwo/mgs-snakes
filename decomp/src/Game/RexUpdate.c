#include "Engine/Actor.h"
#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Memory.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Game/Camera.h"
#include "Game/GameTask.h"
#include "Game/Effects.h"
#include "Game/Rex.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/StatusSet.h"
#include "Game/Walls.h"
#include "Runtime/String.h"
#include "Sound/Voice.h"

/* The big walking tank's frame: what goes on in each step of the fight, its parts that can be hit, its sounds and sparks. Part 8 has to
 * be broken first, then part 4. What the parts are is not known here for sure: 8 turns to where it looks, 14 (at one shoulder) and the
 * two ends of 2 can be shot off. */

#define PART(n) (&self->mBody.mObject->mParts[n].mMatrix)
#define PLACE(n) (self->mBody.mObject->mParts[n].mMatrix.mRow[3])

void* fn_7F1D3BDC(const Matrix* at, s32 r4);
s32 fn_7F20EF40(Vec4 at, Angles angles, s32 r5, s32 r6);     /* what a foot does to the ground (a guess) */

static s32 lbl_80558E98, lbl_80558E9C, lbl_80558EA0, lbl_80558EA4, lbl_80558EA8, lbl_80558EAC;

static void fn_7F06F2A4(Rex* self, s32 side);
static void fn_7F06F584(Rex* self);
static void fn_7F06FB20(Rex* self);
static void fn_7F06FB80(Rex* self);
static void fn_7F06FCC8(Rex* self);
static void fn_7F06FDCC(Rex* self);
static void fn_7F06FE0C(Rex* self);
static void fn_7F06FED8(Rex* self);
static void fn_7F06FEDC(Rex* self);
static void fn_7F07046C(Rex* self);
static void fn_7F070624(Rex* self);
static void fn_7F070854(Target* attack, Target* target, void* data);
static void fn_7F070B70(Target* attack, Target* target, void* data);
static void fn_7F070DDC(Target* attack, Target* target, void* data);
static void fn_7F071144(Target* attack, Target* target, void* data);
static s32 fn_7F071354(Rex* self);

/* The box of a gun, from the middle of part 2, and the way to it. */
static Vec4 sGunSize = {687.0f, 700.0f, 500.0f, 0.0f};
static Vec4 sGunRight = {-3179.0f, 188.0f, 620.0f, 0.0f};
static Vec4 sGunLeft = {3179.0f, 188.0f, 620.0f, 0.0f};

void RexUpdate(Rex* self) {
    s32 i;
    Body* body = &self->mBody;
    Control* control = &self->mControl;
    s32 words[12];
    s32 from[4], to[4];
    Vec4 place;
    Vec4 at;
    Message message;
    f32 distance;
    f32 high;

    self->x2a7c_++;
    RexTaskRun(self, &self->mTask);
    fn_7F04291C(body);
    control->mHeight = body->mHeight;
    if (control->mOnGround & 1) {
        control->mStep.y = 0.0f;
    }
    control->mStep.y -= 32.0f;
    fn_7F023170(control);
    fn_7F0429C4(body);
    RexBend(self);
    LightsAt(&self->mControl.mPosition, &self->mLighting, &self->mBody.mObject->mLights);
    self->x2cec_ = self->mControl.mRotation.y;
    if (self->x2cec_ < 0) {
        self->x2cec_ += 0x1000;
    }
    switch (self->x2a84_) {
    case 0:
        fn_7F06FDCC(self);
        break;
    case 1:
        fn_7F06F584(self);
        break;
    case 2:
        fn_7F06FB80(self);
        break;
    case 3:
        fn_7F06FB20(self);
        break;
    case 4:
        fn_7F06FCC8(self);
        break;
    case 5:
        fn_7F06FE0C(self);
        break;
    case 6:
        fn_7F06FED8(self);
        break;
    case 7:
        break;
    }
    fn_7F071354(self);
    fn_7F07046C(self);
    fn_7F072958(self);
    fn_7F070624(self);
    self->x26c_ = 0;
    fn_7F06FEDC(self);
    fn_7F0A23D0(self, self->mBoxes);
    from[3] = 1;
    to[3] = 1;
    for (i = 0; i < 37; i++) {
        from[0] = self->mBoxes[i].mFrom[0];
        from[1] = self->mBoxes[i].mFrom[3];
        from[2] = self->mBoxes[i].mFrom[1];
        to[0] = self->mBoxes[i].mTo[0];
        to[1] = self->mBoxes[i].mTo[3];
        to[2] = self->mBoxes[i].mTo[1];
        fn_7F10BB20(self->mBoxWalls[i], from, to);
    }
    fn_7F0A1F40(self);
    fn_7F0A2190(self);
    fn_7F0A21E8(self);

    if (gSnakePosition.z < self->mControl.mPosition.z && self->x26a8_ != -1) {
        ScriptCall(self->x26a8_, NULL);
        self->mSnakeIsNear = 1;
    } else {
        f32 x = gCameraFollowed[0].x - self->mControl.mPosition.x;
        f32 z = gCameraFollowed[0].z - self->mControl.mPosition.z;

        distance = SqrtAbs(x * x + z * z);
        if (self->mSnakeIsNear == 0) {
            if (distance < 10000.0f || gCameraFollowed[0].z < self->mControl.mPosition.z ||
                (lbl_80558E94 != 0 && self->x26a8_ != -1)) {
                ScriptCall(self->x26a8_, NULL);
                self->mSnakeIsNear = 1;
            }
        } else if (distance > 12000.0f && gCameraFollowed[0].z > 2000.0f + self->mControl.mPosition.z && lbl_80558E94 == 0 &&
                   self->x26ac_ != -1) {
            ScriptCall(self->x26ac_, NULL);
            self->mSnakeIsNear = 0;
        }
    }
    if (lbl_80558E94 != 0) {
        lbl_80558E94--;
    }
    if (self->mLife == self->mLifeShown) {
        self->mLifeWait = 10;
    } else if (--self->mLifeWait < 0) {
        self->mLifeShown = EaseStep(self->mLifeShown, self->mLife, 0x40);
    }

    place.x = PLACE(26).x;
    place.y = PLACE(26).y;
    place.z = PLACE(26).z;
    TargetSetPlace(&self->xf10_, &place, gCurrentMap);
    place.x = PLACE(42).x;
    place.y = PLACE(42).y;
    place.z = PLACE(42).z;
    TargetSetPlace(&self->xfd0_, &place, gCurrentMap);

    /* tells somebody (a spotlight or a shadow, a guess) where it is: from high above it down to it */
    at = self->mBody.mObject->mMatrix.mRow[3];
    at.x += 100.0f;
    high = 50000.0f;
    at.y = high;
    message.mTo = 0x42080C;
    message.mWordCount = 12;
    message.mWords = words;
    message.mWords[0] = 6;
    message.mWords[1] = 0x2EEBAB;
    message.mWords[2] = 2;
    message.mWords[3] = at.x;
    message.mWords[4] = high;
    message.mWords[5] = at.z;
    message.mWords[6] = self->mBody.mObject->mMatrix.mRow[3].x;
    message.mWords[7] = self->mBody.mObject->mMatrix.mRow[3].y;
    message.mWords[8] = self->mBody.mObject->mMatrix.mRow[3].z;
    message.mWords[9] = at.y;
    message.mWords[10] = 0x15F;
    message.mWords[11] = 0x15F;
    MessageSend(&message);
    if (self->x176c_ > 0) {
        self->x176c_--;
    }
}

void RexEnd(Rex* self) {
    s32 i;

    fn_7F023E10(&self->mControl);
    fn_7F042AAC(&self->x2738_);
    fn_7F042AAC(&self->x26b4_);
    fn_7F042AAC(&self->x26e0_);
    for (i = 0; i < 3; i++) {
        fn_7F042AAC(&self->mMissiles[i]);
        fn_7F042AAC(&self->mMissiles2[i]);
    }
    fn_7F042AAC(&self->mBody);
    fn_7F27E1C0(&self->mLifeBar);
    RadarRemove(&self->mMark);
    if (self->x1670_ == 1) {
        fn_7F023E10(&self->x10d0_);
    }
    if (self->x1671_ == 1) {
        fn_7F023E10(&self->x1340_);
    }
    fn_7F023E10(&self->x2b40_);
    if (self->x1674_ == 1) {
        TargetEnd(&self->x1680_);
        self->x1674_ = 0;
    }
    gRexKept.x1674_ = self->x1674_;
    if (self->x1810_ == 1) {
        TargetEnd(&self->x18e0_);
        self->x1810_ = 0;
    }
    gRexKept.x1810_ = self->x1810_;
    if (self->x180c_ == 1) {
        TargetEnd(&self->x1820_);
        self->x180c_ = 0;
    }
    gRexKept.x180c_ = self->x180c_;
    if (self->mBoxes != NULL) {
        GV_FreeMemory(self->mBoxes);
    }
    for (i = 0; i < 37; i++) {
        if (self->mBoxWalls[i] != NULL) {
            fn_7F10C3F0(self->mBoxWalls[i]);
        }
    }
    for (i = 0; i < 104; i++) {
        fn_7F10D51C(self->mFloors[i]);
    }
    for (i = 0; i < 8; i++) {
        fn_7F10C3F0(self->mWalls[i]);
    }
    RexLegsEnd(self);
    gRexKept = *self;
}

/* Sparks: from a point of part 14 to one of six pairs of places. */
static Vec4 sSparkAt = {24.0f, 427.0f, -155.0f, 1.0f};
static Vec4 sSparkEnds[6] = {{25.0f, -421.0f, 780.0f, 1.0f}, {25.0f, -421.0f, 1180.0f, 1.0f}, {65.0f, -716.0f, 1326.0f, 1.0f},
                             {65.0f, -616.0f, 279.0f, 1.0f}, {-65.0f, -716.0f, 1326.0f, 1.0f}, {-65.0f, -616.0f, 279.0f, 1.0f}};
static Vec4 sSparkStarts[6] = {{25.0f, 117.0f, 745.0f, 1.0f}, {25.0f, 117.0f, 745.0f, 1.0f}, {458.0f, -136.0f, 926.0f, 1.0f},
                               {488.0f, -468.0f, 27.0f, 1.0f}, {-458.0f, -136.0f, 926.0f, 1.0f}, {-488.0f, -468.0f, 27.0f, 1.0f}};
static Vec4 sSparkColor = {32.0f, 100.0f, 190.0f, 64.0f};
static f32 sSparkSize = 30.0f;
static s32 sSparkFrames = 5;
static s32 sSparkEvery = 5;
static s32 sSmokeEvery = 15;
static Vec4 sSmokeAt = {-150.0f, -600.0f, 1600.0f, 0.0f};
static s32 sSmoke = 0x50;

void fn_7F06F120(Rex* self, s32 every) {
    Matrix matrix;
    Vec4 at, from, to;
    s32 which;

    self->x2f40_++;
    if (every != -1) {
        if (sSparkFrames < every) {
            every = sSparkFrames;
        }
        sSparkFrames = every;
        sSparkEvery = every;
        sSmokeEvery = every * 3;
    }
    if (self->x2f40_ % sSparkEvery == 0) {
        which = rand() % 6;
        MatrixApply(PART(14), &sSparkAt, &at);
        MatrixApply(PART(14), &sSparkStarts[which], &from);
        MatrixApply(PART(14), &sSparkEnds[which], &to);
        fn_7F188BE8(&at, &from, &to, sSparkSize, 1.0f, &sSparkColor, lbl_80558E98, sSparkFrames);
    }
    if (self->x2f40_ % sSmokeEvery == 0) {
        TransformSet(PART(14));
        TransformMove(&sSmokeAt);
        TransformGet2(&matrix);
        fn_7F1D3BDC(&matrix, sSmoke);
    }
}

static Vec4 sStumpLeft = {3149.0f, 258.0f, 858.0f, 1.0f};
static Vec4 sStumpRight = {-3149.0f, 258.0f, 858.0f, 1.0f};
static Vec4 sStumpColor = {32.0f, 100.0f, 190.0f, 64.0f};
static f32 sStumpSize = 15.0f;
static s32 sStumpFrames = 5;
static s32 sStumpEvery = 5;

/* 0 up to 1 */
#define RAND_1 (rand() / 32767.0f)

/* The same where a gun was: across its middle, in any direction. */
static void fn_7F06F2A4(Rex* self, s32 side) {
    Vec4 from, at, to;
    Vec4 a, b, none;

    self->x2f44_++;
    if (self->x2f44_ % sStumpEvery == 0) {
        none = lbl_7F493220;
        a = none;
        b = none;
        a.x = 250.0f * RAND_1;
        a.y = 250.0f * RAND_1;
        a.z = 0.0f;
        if (rand() > 32767.0f / 2.0f) {
            a.x *= -1.0f;
        }
        if (rand() > 32767.0f / 2.0f) {
            a.y *= -1.0f;
        }
        b.x = -a.x;
        b.y = -a.y;
        b.z = 0.0f;
        if (side == 0) {
            MatrixApply(PART(2), &sStumpLeft, &at);
            PSVEC4Add(&a, &sGunLeft, &a);
            PSVEC4Add(&b, &sGunLeft, &b);
        } else {
            MatrixApply(PART(2), &sStumpRight, &at);
            PSVEC4Add(&a, &sGunRight, &a);
            PSVEC4Add(&b, &sGunRight, &b);
        }
        MatrixApply(PART(2), &a, &from);
        MatrixApply(PART(2), &b, &to);
        fn_7F188BE8(&from, &at, &to, sStumpSize, 1.0f, &sStumpColor, lbl_80558E9C, sStumpFrames);
    }
}

#define COUNT_DOWN(x)  \
    if (--(x) < 0) {   \
        (x) = 0;       \
    }

/* The fight. */
static void fn_7F06F584(Rex* self) {
    COUNT_DOWN(self->x1b70_[0]);
    COUNT_DOWN(self->x1b70_[1]);
    COUNT_DOWN(self->x1b70_[2]);
    COUNT_DOWN(self->x1b70_[3]);
    COUNT_DOWN(self->x1b80_);
    COUNT_DOWN(self->x1b84_[0]);
    COUNT_DOWN(self->x1b84_[1]);
    COUNT_DOWN(self->x1b84_[2]);
    RexLook(self);
    switch (self->x2adc_) {
    case 0:
        self->x1b10_ = 1;
        fn_7F07173C(self);
        break;
    case 1:
        if (self->x2ae4_ == 0 || gState->mDifficulty <= 20) {
            self->x1b10_ = 1;
            fn_7F07173C(self);
        } else {
            fn_7F069670(self);
            switch (self->x1b10_) {
            case 2:
                fn_7F07173C(self);
                break;
            case 3:
            case 4:
            case 5:
                break;
            case 6:
                fn_7F069C20(self);
                break;
            case 7:
                break;
            default:
                self->x1b10_ = 2;
                break;
            }
        }
        break;
    case 2:
        fn_7F069670(self);
        switch (self->x1b10_) {
        case 2:
            fn_7F07173C(self);
            break;
        case 3:
        case 4:
        case 5:
            break;
        case 6:
            fn_7F069C20(self);
            break;
        case 7:
            break;
        default:
            self->x1b10_ = 2;
            break;
        }
        break;
    }

    if (self->mBroken == 0 && self->x17a4_ > 0 && self->x1670_ == 0) {
        fn_7F07072C(self);
    }
    if (self->mBroken == 0 && self->x17a4_ <= 0 && self->x1670_ == 0 && self->x17ac_ > 0 && self->x1671_ == 0) {
        fn_7F0709BC(self);
    }
    if (self->x1670_ == 1) {
        Vec4 at;

        MatrixApply(PART(8), &lbl_7F493220, &at);
        TargetSetMatrix(&self->x1260_, PART(8), gCurrentMap);
        self->x10d0_.mPosition = at;
        if (self->x2a80_ > 0) {
            self->x1260_.mFlags &= ~0x200;
            self->x2a80_--;
        } else {
            self->x1260_.mFlags |= 0x211;
        }
    }
    if (self->x1671_ == 1) {
        Vec4 at;

        MatrixApply(PART(4), &lbl_7F493220, &at);
        TargetSetMatrix(&self->x14d0_, PART(4), gCurrentMap);
        TargetSetMatrix(&self->x1590_, PART(4), gCurrentMap);
        self->x1340_.mPosition = at;
        if (self->x2a80_ > 0) {
            self->x14d0_.mFlags &= ~0x200;
            self->x2a80_--;
        } else {
            self->x14d0_.mFlags |= 0x211;
        }
    }
    if (self->x1674_ == 0) {
        fn_7F070CDC(self);
    } else if (self->x1674_ == 1) {
        Vec4 at;

        MatrixApply(PART(14), &lbl_7F493220, &at);
        TargetSetMatrix(&self->x1680_, PART(14), gCurrentMap);
        if (self->x176c_ > 0) {
            fn_7F06F120(self, self->x176c_);
        }
    }
    switch (self->x1810_) {
    case 0:
        fn_7F070F30(self);
        break;
    case 1: {
        Vec4 at;

        MatrixApply(PART(2), &lbl_7F493220, &at);
        TargetSetMatrix(&self->x18e0_, PART(2), gCurrentMap);
        break;
    }
    case 2:
        fn_7F06F2A4(self, 1);
        break;
    }
    switch (self->x180c_) {
    case 0:
        fn_7F07102C(self);
        break;
    case 1: {
        Vec4 at;

        MatrixApply(PART(2), &lbl_7F493220, &at);
        TargetSetMatrix(&self->x1820_, PART(2), gCurrentMap);
        break;
    }
    case 2:
        fn_7F06F2A4(self, 0);
        break;
    }
    TargetSetMatrix(&self->xe10_, PART(41), gCurrentMap);
    TargetAdd(&self->xe10_);
    TargetSetMatrix(&self->xd50_, PART(25), gCurrentMap);
    TargetAdd(&self->xd50_);
    if (self->mBroken == 1 || self->mBroken == 2) {
        self->x1b30_ = 0;
        self->x2a84_++;
        self->x2e3c_ = 0;
        fn_7F03C1CC(&self->mMark, 2);
    }
}

/* The second half begins. */
static void fn_7F06FB20(Rex* self) {
    if (self->x2a7c_ < 10) {
        self->x2cd4_ = gSnakePosition;
    }
    if (self->x2a7c_ >= 75) {
        fn_7F06F584(self);
    }
}

/* Part 8 is broken: this actor ends, and the next scene takes its copy. */
static void fn_7F06FB80(Rex* self) {
    if (self->x2e3c_ == 0) {
        ScriptCall(self->x26a0_, NULL);
    }
    self->x1b30_ = -1;
    if (self->x2a79_ != 0) {
        fn_7F071314(self, 2, 0);
    }
    self->x2ae8_.x = EaseBy8(self->x2ae8_.x, RandomSigned(0x80));
    self->x2ae8_.y = EaseBy8(self->x2ae8_.y, RandomSigned(0x80));
    HudWindowFlags |= 0xF;
    self->x2e3c_++;
    if (self->x2e3c_ >= 90) {
        if (gPlayStopWait != 0) {
            fn_7F071314(self, 0, 0);
        } else {
            fn_7F06E7E4(0x62FE, 0x71F1);
            fn_7F06E7E4(0x7169, 0x3223);
            self->mBroken = 0;
            gRexKept = *self;
            ActorEnd(self);
            gGameStatus &= ~0x80;
        }
    }
}

/* Part 4 is. */
static void fn_7F06FCC8(Rex* self) {
    if (self->x2e3c_ == 0) {
        ScriptCall(self->x26a4_, NULL);
    }
    self->x1b30_ = -1;
    if (self->x2a79_ != 0) {
        fn_7F071314(self, 11, 0);
    }
    HudWindowFlags |= 0xF;
    self->x2e3c_++;
    if (self->x2e3c_ >= 90) {
        if (gPlayStopWait != 0) {
            fn_7F071314(self, 0, 0);
        } else {
            fn_7F06E7E4(0x62FE, 0x71F1);
            fn_7F06E7E4(0x7169, 0x3223);
            self->mBroken = 0;
            gRexKept = *self;
            ActorEnd(self);
        }
    }
}

/* It waits for the fight to begin. */
static void fn_7F06FDCC(Rex* self) {
    if (self->x2a7c_ > 300) {
        self->x2cd4_ = gSnakePosition;
        self->x2a84_ = 1;
    }
}

/* The last blow: only part 4 is there to be hit, until a message comes. */
static void fn_7F06FE0C(Rex* self) {
    Vec4 at;
    Message* message;
    s32 i, count;

    if (self->x1671_ == 0) {
        fn_7F0709BC(self);
    }
    MatrixApply(PART(4), &lbl_7F493220, &at);
    TargetSetMatrix(&self->x14d0_, PART(4), gCurrentMap);
    count = MessagesFor(self->mName, &message);
    for (i = 0; i < count; i++) {
        switch (message->mWords[0]) {
        case 0:
            gGameStatus &= ~0x20000000;
            TargetEnd(&self->x14d0_);
            ActorEnd(self);
            return;
        }
        message++;
    }
}

static void fn_7F06FED8(Rex* self) {
}

static s32 sSteps[9] = {0x85C, 0x85D, 0x85E, 0x85F, 0x860, 0x861, 0x862, 0x863, 0x864};
static s32 sBrokenSteps[4] = {0x857, 0x858, 0x859, 0x85A};

/* Its sounds, by the frames of its motions. */
static void fn_7F06FEDC(Rex* self) {
    Vec4 at;
    Vec4* to = &at;
    Matrix* part;
    s32 found;

    if (self->mBody.mMotion->mLayers[0].mNumber == 12 && (self->mBody.mMotion->mLayers[0].mFlags & 4) &&
        !(self->mBody.mMotion->mLayers[0].mFlags & 2)) {
        s32 foot[4];

        if (self->mBody.mMotion->mFlags & 0x200) {
            *(Vec4*)foot = PLACE(26);
        } else {
            *(Vec4*)foot = PLACE(42);
        }
        SoundPlay(0x20, 0x3F, 0x6E4);
    }
    if (self->mBody.mMotion->mLayers[0].mNumber == 2) {
        if (MotionPassed(&self->mBody.mMotion->mLayers[0], 100) == 1) {
            if (self->mBody.mMotion->mFlags & 0x200) {
                *to = PLACE(15);
            } else {
                *to = PLACE(31);
            }
            SoundPlayAt(0x83A, &at, 1);
        } else if (MotionPassed(&self->mBody.mMotion->mLayers[0], 300) == 1) {
            if (self->mBody.mMotion->mFlags & 0x200) {
                *to = PLACE(15);
            } else {
                *to = PLACE(31);
            }
            SoundPlay(0x20, 0x3F, 0x839);
        }
    }
    part = NULL;
    found = 0;
    if (self->mBody.mMotion->mLayers[1].mNumber == 15) {
        if (MotionPassed(&self->mBody.mMotion->mLayers[1], 10) == 1) {
            if (self->mBody.mMotion->mFlags & 0x200) {
                part = PART(30);
                found = 1;
            } else {
                part = PART(44);
                found = 1;
            }
        } else if (MotionPassed(&self->mBody.mMotion->mLayers[1], 55) == 1) {
            if (self->mBody.mMotion->mFlags & 0x200) {
                part = PART(28);
                found = 1;
            } else {
                part = PART(46);
                found = 1;
            }
        }
    }
    if (found) {
        at.x = part->mRow[3].x;
        at.y = part->mRow[3].y;
        at.z = part->mRow[3].z;
        SoundPlayAt(0x6F2, &at, 1);
    }
    if (self->x2a84_ <= 2 && (self->mHeadFlags & 4) && self->x2adc_ != 2) {
        self->mHeadFlags &= ~4;
        if (++lbl_80558EA0 >= 12) {
            lbl_80558EA0 = 0;
            *to = PLACE(8);
            if (fn_80051BB0(self->mTurnVoice, 0, 0) == 0) {
                self->mTurnVoice = SoundStartWith(0x83D, 0x3F, &at, 0x29, 0);
            }
        }
    }
    if (self->mBody.mMotion->mLayers[0].mNumber == 6 && MotionPassed(&self->mBody.mMotion->mLayers[0], 10)) {
        SoundPlayScaled(0x890, &self->mBody.mObject->mMatrix.mRow[3], 1, 1.0f);
    }
    if (self->mBody.mMotion->mLayers[0].mNumber == 8 && MotionPassed(&self->mBody.mMotion->mLayers[0], 10)) {
        SoundPlayScaled(0x892, &self->mBody.mObject->mMatrix.mRow[3], 1, 1.0f);
    }
    if (self->mBody.mMotion->mLayers[0].mNumber == 3 && MotionPassed(&self->mBody.mMotion->mLayers[0], 10)) {
        SoundPlayScaled(0x891, &self->mBody.mObject->mMatrix.mRow[3], 1, 1.0f);
    }
    if (self->mBody.mMotion->mLayers[0].mNumber == 5 && MotionPassed(&self->mBody.mMotion->mLayers[0], 10)) {
        SoundPlayScaled(0x893, &self->mBody.mObject->mMatrix.mRow[3], 1, 1.0f);
    }
    if (self->mBody.mMotion->mLayers[0].mNumber == 12 && MotionPassed(&self->mBody.mMotion->mLayers[0], 10)) {
        s32 sound = -1;

        if (self->x2a84_ == 3) {        /* the less life it has, the more often */
            f32 life = (f32)self->x17ac_ / (f32)self->mFullLife;

            if (RAND_1 >= life) {
                sound = sBrokenSteps[rand() % 4];
            }
        }
        if (sound == -1) {
            sound = sSteps[rand() % 9];
        }
        SoundPlayScaled(sound, &self->mBody.mObject->mMatrix.mRow[3], 1, 2.0f);
    }
}

static Vec4 sToe = {-575.0f, -1200.0f, 1760.0f, 0.0f};
static Angles sToeTurn = {-0x100, 0x32, 0, 0};

/* A foot comes down hard in two of its motions: something at both sides. */
static void fn_7F07046C(Rex* self) {
    Vec4 at;

    if ((self->mBody.mMotion->mLayers[0].mNumber == 5 && self->mBody.mMotion->mLayers[0].mFrame == 0x24) ||
        (self->mBody.mMotion->mLayers[0].mNumber == 8 && self->mBody.mMotion->mLayers[0].mFrame == 0x30)) {
        Angles turn;

        at = sToe;
        TransformSet(PART(39));
        TransformPoints(&at, &at, 1);
        fn_7F20EF40(at, sToeTurn, 0x1C, 0);
        at = sToe;
        at.x *= -1.0f;
        TransformSet(PART(23));
        TransformPoints(&at, &at, 1);
        turn = gNoAngles;
        turn.x = sToeTurn.x;
        turn.y = -sToeTurn.y;
        fn_7F20EF40(at, turn, 0x1C, 0);
    }
}

static Vec4 sMissilePlaces[3] = {{1003.0f, -510.0f, 5150.0f, 0.0f}, {6.0f, -880.0f, 5442.0f, 0.0f}, {6.0f, -135.0f, 4854.0f, 0.0f}};

/* Its missiles that aren't gone yet go along. */
static void fn_7F070624(Rex* self) {
    s32 i;

    for (i = self->mShots[0]; i < 3; i++) {
        TransformSet(PART(15));
        TransformMove(&sMissilePlaces[i]);
        TransformGet(&self->x286c_[i]);
    }
    for (i = self->mShots[1]; i < 3; i++) {
        Vec4 at;

        TransformSet(PART(31));
        at = sMissilePlaces[i];
        at.x *= -1.0f;
        TransformMove(&at);
        TransformGet(&self->x292c_[i]);
    }
}

void fn_7F07072C(Rex* self) {
    Vec4 size, middle;

    PSVEC4Subtract(&self->x2738_.mObject->mParts[0].mMax, &self->x2738_.mObject->mParts[0].mMin, &size);
    PSVEC4Scale(&size, &size, 0.5f);
    PSVEC4Add(&self->x2738_.mObject->mParts[0].mMax, &self->x2738_.mObject->mParts[0].mMin, &middle);
    PSVEC4Scale(&middle, &middle, 0.5f);
    TargetInit(&self->x1260_, 0x2004001, self->mMap, 2, &size, &middle);
    TargetSetDamage(&self->x1260_, &self->x1320_, 1, self->x17a4_, 0, 0, &middle);
    self->x1260_.mFlags |= 0x200200;
    TargetSetFunc(&self->x1260_, fn_7F070854, self);
    TargetAdd(&self->x1260_);
    TargetSetKind(&self->x1260_, 0x80);
    fn_7F022FB4(&self->x10d0_, self->mName, self->mMap, 0);
    fn_7F024060(&self->x10d0_, 1);
    self->x1670_ = 1;
    self->mLifeBar.mLife = self->x17a4_;
}

/* Part 8 is hit. */
static void fn_7F070854(Target* attack, Target* target, void* data) {
    Rex* self = data;
    if (attack->mKind == 0x80) {
        Vec4 at;
        s32 life, hurt;
        Vec4* place = &PLACE(8);

        TransformSet(PART(8));
        TransformPoints(place, &at, 1);
        if (self->x2a80_ <= 0) {
            life = target->mDamage->mLife;
            hurt = life - TargetHurt(attack, target);
            if (hurt > 0) {
                self->x1b84_[0] = self->x17a8_;
                fn_7F071C9C(self, 2);
                self->x2cd4_ = gSnakeControl->mPosition;
                SoundPlay(0x20, 0x3F, 0x6DC);
                self->x2a80_ = 120;
            }
            self->mLife = life - hurt;
            self->x17a4_ = self->mLife;
            target->mDamage->mLife = self->mLife;
            self->mLifeBar.mLife = self->mLife;
            if (life > 0 && self->mLife <= 0) {
                fn_7F27E648(&self->mLifeBar);
            }
        }
        if (self->mLife < 0) {
            self->mLife = 0;
        }
        if (self->x17a4_ <= 0) {
            fn_7F023E10(&self->x10d0_);
            TargetEnd(&self->x1260_);
            self->mBroken = 2;
        }
    }
}

static Vec4 sFrontSize = {600.0f, 450.0f, 1300.0f, 0.0f};
static Vec4 sFrontAt = {0.0f, -750.0f, 2500.0f, 0.0f};

void fn_7F0709BC(Rex* self) {
    Object* object = self->x26e0_.mObject;
    Vec4 size, middle;

    PSVEC4Subtract(&object->mParts[0].mMax, &object->mParts[0].mMin, &size);
    PSVEC4Scale(&size, &size, 0.5f);
    PSVEC4Scale(&size, &size, 0.65f);
    PSVEC4Add(&object->mParts[0].mMax, &object->mParts[0].mMin, &middle);
    PSVEC4Scale(&middle, &middle, 0.5f);
    TargetInit(&self->x14d0_, 0x2004081, self->mMap, 2, &size, &middle);
    TargetSetDamage(&self->x14d0_, &self->x1650_, 1, self->x17ac_, 0, 0, &middle);
    TargetInit(&self->x1590_, 0x2005001, self->mMap, 2, &sFrontSize, &sFrontAt);
    TargetSetDamage(&self->x1590_, &self->x1650_, 1, self->x17ac_, 0, 0, &sFrontAt);
    self->x14d0_.mFlags |= 0x200200;
    TargetSetFunc(&self->x14d0_, fn_7F070B70, self);
    TargetAdd(&self->x14d0_);
    TargetSetKind(&self->x14d0_, 0x80);
    TargetSetFunc(&self->x1590_, fn_7F070B70, self);
    TargetAdd(&self->x1590_);
    TargetSetKind(&self->x14d0_, 0x80);     /* the first one again: a mistake of the game's */
    fn_7F022FB4(&self->x1340_, self->mName, self->mMap, 0);
    fn_7F024060(&self->x1340_, 1);
    self->x1671_ = 1;
    self->mLifeBar.mLife = self->x17ac_;
}

/* Part 4 is hit. */
static void fn_7F070B70(Target* attack, Target* target, void* data) {
    Rex* self = data;
    if (attack->mKind == 0x80 && self->x2a80_ <= 0) {
        s32 life = target->mDamage->mLife;
        s32 hurt = life - TargetHurt(attack, target);

        if (hurt > 0) {
            self->x1b84_[1] = self->x17b0_;
            fn_7F071C9C(self, 2);
            self->x2cd4_ = gSnakeControl->mPosition;
            if (fn_80051BB0(self->mCry, 0, 0)) {
                fn_80050B54(self->mCry, 3);
            }
            self->mCry = fn_800501FC(0x156A, 100, NULL, 0, 0, 0, 0x29, 0, 0, 0);
            self->x2a80_ = 120;
        }
        self->mLife = life - hurt;
        self->x17ac_ = self->mLife;
        target->mDamage->mLife = self->mLife;
        self->mLifeBar.mLife = self->mLife;
        if (self->mLife < 0) {
            self->mLife = 0;
        }
        if (self->x17ac_ <= 0) {
            fn_7F023E10(&self->x1340_);
            TargetEnd(&self->x14d0_);
            TargetEnd(&self->x1590_);
            self->mBroken = 1;
        }
    }
}

void fn_7F070CDC(Rex* self) {
    Vec4 size, middle;

    PSVEC4Subtract(&self->mBody.mObject->mParts[14].mMax, &self->mBody.mObject->mParts[14].mMin, &size);
    PSVEC4Scale(&size, &size, 0.5f);
    PSVEC4Add(&self->mBody.mObject->mParts[14].mMax, &self->mBody.mObject->mParts[14].mMin, &middle);
    PSVEC4Scale(&middle, &middle, 0.5f);
    TargetInit(&self->x1680_, 0x2004001, self->mMap, 2, &size, &middle);
    TargetSetDamage(&self->x1680_, &self->x1740_, 1, self->x1678_, 0, 0, &middle);
    self->x1680_.mFlags |= 0x200200;
    TargetSetFunc(&self->x1680_, fn_7F070DDC, self);
    TargetAdd(&self->x1680_);
    TargetSetKind(&self->x1680_, 0x80);
    self->x1674_ = 1;
}

/* Part 14 is hit: at most once a frame. */
static void fn_7F070DDC(Target* attack, Target* target, void* data) {
    Rex* self = data;
    s32 life, now;

    if (attack->mKind == 0x80) {
        if (gFrames - lbl_80558EA4 > 0) {
            lbl_80558EA4 = gFrames;
        } else {
            return;
        }
        self->x1768_ = 45;
        self->x176c_ = 150;
        self->x2f40_ = 0;
        if (self->x2a84_ >= 3) {
            life = target->mDamage->mLife;
            now = TargetHurt(attack, target);
            if (life - now > 0) {
                fn_7F071C9C(self, 2);
                self->x2cd4_ = gSnakeControl->mPosition;
            }
            self->x1678_ = now;
            target->mDamage->mLife = now;
            if (self->x1678_ <= 0) {
                TargetEnd(&self->x1680_);
                if (self->x1674_ == 1) {
                    TargetEnd(&self->x1680_);
                    self->x1674_ = 2;
                }
                fn_7F205744(&PLACE(14), 0);
                self->x1760_.x = 650;
                self->x1760_.y = self->x1e88_.y;
                self->x1760_.z = 0;
                SoundPlay(0x20, 0x3F, 0x86F);
            }
        }
    }
}

void fn_7F070F30(Rex* self) {
    Vec4 size = sGunSize;
    Vec4 middle = sGunRight;

    TargetInit(&self->x18e0_, 0x2004001, self->mMap, 2, &size, &middle);
    TargetSetDamage(&self->x18e0_, &self->x19c0_, 1, self->x1818_, 0, 0, &middle);
    self->x18e0_.mFlags |= 0x200200;
    TargetSetFunc(&self->x18e0_, fn_7F071144, self);
    TargetAdd(&self->x18e0_);
    TargetSetKind(&self->x18e0_, 0x80);
    self->x1810_ = 1;
}

void fn_7F07102C(Rex* self) {
    Vec4 size = sGunSize;
    Vec4 middle = sGunRight;

    middle.x *= -1.0f;
    TargetInit(&self->x1820_, 0x2004001, self->mMap, 2, &size, &middle);
    TargetSetDamage(&self->x1820_, &self->x19a0_, 1, self->x1814_, 0, 0, &middle);
    self->x1820_.mFlags |= 0x200200;
    TargetSetFunc(&self->x1820_, fn_7F071144, self);
    TargetAdd(&self->x1820_);
    TargetSetKind(&self->x1820_, 0x80);
    self->x180c_ = 1;
}

/* A gun is hit. */
static void fn_7F071144(Target* attack, Target* target, void* data) {
    Rex* self = data;
    s32 life, now;

    if (attack->mKind == 0x80) {
        if (target == &self->x18e0_) {
            if (gFrames - lbl_80558EAC > 0) {
                lbl_80558EAC = gFrames;
            } else {
                return;
            }
        } else if (target == &self->x1820_) {
            if (gFrames - lbl_80558EA8 > 0) {
                lbl_80558EA8 = gFrames;
            } else {
                return;
            }
        }
        life = target->mDamage->mLife;
        now = TargetHurt(attack, target);
        if (life - now > 0) {
            fn_7F071C9C(self, 2);
            self->x2cd4_ = gSnakeControl->mPosition;
        }
        target->mDamage->mLife = now;
        if (target == &self->x18e0_) {
            self->x1818_ = now;
            if (self->x1818_ <= 0) {
                TargetEnd(&self->x18e0_);
                if (self->x1810_ == 1) {
                    TargetEnd(&self->x18e0_);
                    self->x1810_ = 2;
                }
            }
        } else if (target == &self->x1820_) {
            self->x1814_ = now;
            if (self->x1814_ <= 0) {
                TargetEnd(&self->x1820_);
                if (self->x180c_ == 1) {
                    TargetEnd(&self->x1820_);
                    self->x180c_ = 2;
                }
            }
        }
    }
}

u8 fn_7F071314(Rex* self, s32 task, s32 value) {
    if (self->x2a79_ == 1 && self->mWanted != task) {
        self->mWanted = task;
        self->x2a74_ = value;
        self->x2a79_ = 0;
        return 1;
    }
    return 0;
}

static void fn_7F07134C(Rex* self) {
}

static void fn_7F071350(Rex* self) {
}

/* On to what is wanted next. */
#define NEXT_TASK()                         \
    self->mTaskKept = self->mWanted;        \
    self->x2a78_ = 0;                       \
    self->x2a79_ = 0

/* What it does goes on: x2a78_ is 1 after its first frame, x2a79_ 1 when something else may follow. Always returns 0. */
static s32 fn_7F071354(Rex* self) {
    MotionLayer* layer = self->mBody.mMotion->mLayers;

    if (layer->mNumber == 1 || layer->mNumber == 10) {
    } else if (layer->mNumber == -1) {
        if (layer->mFrame != 0x18 && !(layer->mFlags & 4)) {
            return 0;
        }
    } else if (layer->mNumber == -1) {      /* never: the same number again */
        if (layer->mFrame != 0x17 && !(layer->mFlags & 4)) {
            return 0;
        }
    } else if (!(layer->mFlags & 4)) {
        return 0;
    }
    switch (self->mTaskKept) {
    case 0:
        if (self->mWanted != 0) {
            NEXT_TASK();
        } else {
            self->x2a78_ = 1;
            if (self->x2ae4_ == 0) {
                self->x2a79_ = 1;
            }
        }
        break;
    case 1:
        if (self->mWanted != 1) {
            NEXT_TASK();
        }
        if (self->x2a78_ != 1) {
            self->x2a78_ = 1;
            self->x2a79_ = 1;
        }
        break;
    case 2:
        if (self->mWanted != 2) {
            NEXT_TASK();
        }
        if (self->x2a78_ != 1) {
            self->x2a78_ = 1;
            self->x2a79_ = 1;
        }
        break;
    case 3:                                 /* it turns by one step */
        if (self->x2a78_ != 1) {
            SoundPlayAt(0x6E8, &self->mControl.mPosition, 1);
            self->x2a78_ = 1;
            self->x2a79_ = 0;
        } else {
            self->mControl.mRotation.y += self->mTurnStep;
            self->mControl.mTurn.y += self->mTurnStep;
            if (self->mControl.mRotation.y < -0x800) {
                self->mControl.mRotation.y += 0x1000;
            }
            if (self->mControl.mRotation.y > 0x800) {
                self->mControl.mRotation.y -= 0x1000;
            }
            if (self->mControl.mTurn.y < -0x800) {
                self->mControl.mTurn.y += 0x1000;
            }
            if (self->mControl.mTurn.y > 0x800) {
                self->mControl.mTurn.y -= 0x1000;
            }
            self->mWanted = 1;
            self->mTaskKept = self->mWanted;
            self->x2a78_ = 0;
        }
        break;
    case 4:
        if (self->mWanted != 4) {
            NEXT_TASK();
        }
        self->x2a78_ = 1;
        self->x2a79_ = 1;
        break;
    case 5:
        if (self->mWanted != 5) {
            NEXT_TASK();
        } else if (self->x2a78_ != 1) {
            self->x2a78_ = 1;
        } else {
            self->x2a79_ = 1;
        }
        break;
    case 6:
        if (self->mWanted != 6) {
            NEXT_TASK();
        } else if (self->x2a78_ != 1) {
            self->x2a78_ = 1;
        } else {
            self->x2a79_ = 1;
        }
        break;
    case 7:
        if (self->mWanted != 7) {
            fn_7F071350(self);
            NEXT_TASK();
        } else if (self->x2a78_ != 1) {
            self->x2a78_ = 1;
        } else {
            fn_7F07134C(self);
            self->x2a79_ = 1;
        }
        break;
    case 8:
        if (self->mWanted != 8) {
            fn_7F071350(self);
            NEXT_TASK();
        } else if (self->x2a78_ != 1) {
            self->x2a78_ = 1;
        } else {
            fn_7F07134C(self);
            self->x2a79_ = 1;
        }
        break;
    case 12:
        if (self->mWanted != 12) {
            SoundPlayAt(0x6EB, &self->mControl.mPosition, 1);
            NEXT_TASK();
        } else {
            if (self->x2a78_ != 1) {
                self->x2a78_ = 1;
            }
            self->x2a79_ = 1;
        }
        break;
    case 9:
    case 10:
    case 11:
    case 13:
        break;
    }
    return 0;
}
