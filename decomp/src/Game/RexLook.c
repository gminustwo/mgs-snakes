#include "Engine/Ease.h"
#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Transform.h"
#include "Game/AimTarget.h"
#include "Game/Ground.h"
#include "Game/Rex.h"
#include "Game/Status.h"
#include "Game/Walls.h"
#include "Runtime/String.h"
#include "Runtime/Math.h"
#include "Sound/Voice.h"

/* The big walking tank looks for Snake, and turns its head and its guns to where he is, or was. */

#define PART(n) (&self->mBody.mObject->mParts[n].mMatrix)

#define PI 3.14159265f
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

static void fn_7F072C88(Rex* self);
static void fn_7F07331C(Rex* self, const Vec4* at);
static s32 fn_7F073444(s32 from, s32 to, s32 step);

enum { kLookPoints = 14 };

/* What it looks at while it doesn't know where he is: around the hangar. */
static Vec4 sLookPoints[kLookPoints] = {
    {16500.0f, 0.0f, 27000.0f, 1.0f},   {16500.0f, 0.0f, 18000.0f, 1.0f},   {16500.0f, 0.0f, 7500.0f, 1.0f},
    {16500.0f, 0.0f, -1500.0f, 1.0f},   {16500.0f, 0.0f, -12000.0f, 1.0f},  {16500.0f, 0.0f, -21000.0f, 1.0f},
    {9000.0f, 0.0f, -27000.0f, 1.0f},   {-9000.0f, 0.0f, -27000.0f, 1.0f},  {-16500.0f, 0.0f, -21000.0f, 1.0f},
    {-16500.0f, 0.0f, -12000.0f, 1.0f}, {-16500.0f, 0.0f, -1500.0f, 1.0f},  {-16500.0f, 0.0f, 7500.0f, 1.0f},
    {-16500.0f, 0.0f, 18000.0f, 1.0f},  {-16500.0f, 0.0f, 27000.0f, 1.0f}};
static s32 sCries[4] = {0x1EF, 0x1F0, 0x1F1, 0x1F2};
static s32 sPitch = 20;                 /* degrees */
static f32 sHeadTurn = 500.0f;

static s32 lbl_80558EB0, lbl_80558EB4;  /* where the head goes while it can't see */

void fn_7F071C9C(Rex* self, s32 alert) {
    if (alert == 2 && self->x2adc_ != 2 && fn_80051BB0(self->mCry, 0, 0) == 0 && self->x2a84_ >= 3) {
        s32 sound = sCries[rand() & 3];

        if ((u16)fn_80051BB0(self->mCry, 0, 0) == 0) {
            self->mCry = fn_800501FC((u16)sound, 100, NULL, 0, 0, 0, 0x29, 0, 0, 0);
        }
    }
    self->x2adc_ = alert;
    self->x2ae0_ = 510;
    if (self->x2ae4_ != 0 && self->x2adc_ == 2) {
        self->x2adc_ = 1;
        self->x2ae0_ = 510;
    }
}

/* Whole millimeters, a quarter of them: so that the squares fit. */
#define QUARTER(a, b) ((s32)(((f32)(s32)(a) - (b)) / 4.0f))
#define SQUARE(x) ((x) * (x))

void RexLook(Rex* self) {
    Matrix* eye;
    s32 isSeen = 0;
    Matrix matrix;
    Vec4 at;
    f32 x;
    f32 yaw;
    f32 z;
    s32 angle;
    f32 y;

    if (self->x2ae4_ != 0) {
        self->x2ae4_--;
        self->x2adc_ = 1;
        self->x2ae0_ = 510;
    }
    eye = self->mEye;
    at.x = matrix.mRow[3].x = eye->mRow[3].x;
    at.y = matrix.mRow[3].y = eye->mRow[3].y;
    at.z = matrix.mRow[3].z = eye->mRow[3].z;
    if (self->x2a84_ <= 2) {
        PSMTX44Copy(&kIdentity, &matrix);
        if (gGameStatus & 0x10) {
            self->x2ae4_ = 1;
        }
    } else {
        PSMTX44Copy(&kIdentity, &matrix);
        if (gGameStatus & 0x20) {
            self->x2ae4_ = 180;
        }
    }
    PSMTX44Concat(&matrix, eye, &matrix);
    x = matrix.mRow[0].z;
    y = matrix.mRow[1].z;
    z = matrix.mRow[2].z;
    yaw = -fn_7F06B69C(x, z);
    fn_7F06B69C(-y, SqrtAbs(x * x + z * z));

    if (self->x2ae4_ == 0) {
        Vec4 to, way;
        s32 pitch;
        f32 yy;
        s32 distance;
        f32 xx;
        f32 zz;

        fn_7F06E70C(&matrix, &gSnakeControl->mPosition, &to);
        FloatKind(to.x);
        xx = to.x * to.x;
        zz = to.z * to.z;
        yy = to.y * to.y;
        fn_7F06B69C(to.x, to.z);
        pitch = fn_7F06B69C(-to.y, SqrtAbs(xx + zz)) & 0xFFF;
        distance = SqrtAbs(zz + (xx + yy));
        if (pitch > 0x7FF) {
            pitch -= 0x1000;
        }
        PSVEC4Subtract(&gSnakePosition, &self->mEye->mRow[3], &way);
        SqrtAbs(way.x * way.x + way.z * way.z);
        angle = YawOf(way.x, way.z) & 0xFFF;
        angle = (angle - self->x2cec_) & 0xFFF;
        if (angle > 0x7FF) {
            angle -= 0x1000;
        }
        self->mIsNear = 0;
        if (AbsF(angle) < self->mSeesAcross / 2 && AbsF(pitch) < self->mSeesUp / 2 && distance < 30000) {
            if (fn_7F0A1994(fn_7F039A44(), &at, &gSnakeControl->mPosition, 0x20, 12, 3) == 0) {
                self->x2cd4_ = gSnakeControl->mPosition;
                fn_7F071C9C(self, 2);
                isSeen = 1;
            } else if (self->x2a84_ <= 2) {
                Vec4 wall;
                s32 dx, dy, dz;

                fn_7F10B7C4(&wall);
                dx = QUARTER(gSnakeControl->mPosition.x, wall.x);
                dy = QUARTER(gSnakeControl->mPosition.y, wall.y);
                dz = QUARTER(gSnakeControl->mPosition.z, wall.z);
                if (dx * dx + dy * dy + dz * dz < SQUARE(1500 / 4)) {
                    self->x2cd4_ = gSnakeControl->mPosition;
                    fn_7F071C9C(self, 2);
                    isSeen = 1;
                    self->mIsNear = 1;
                }
            }
        }
        fn_7F03C1BC(&self->mMark, 3);
        fn_7F041A9C(&self->mMark, yaw, self->mSeesAcross, 30000.0f, 1);
        self->x2b40_.mPosition = at;
        self->x2b40_.mPosition.y = gSnakeControl->mPosition.y;
    } else {
        fn_7F03C1CC(&self->mMark, 3);
        fn_7F041A9C(&self->mMark, yaw, self->mSeesAcross, 1000.0f, 1);
        self->x2b40_.mPosition = at;
        self->x2b40_.mPosition.y = gSnakeControl->mPosition.y;
    }

    {
        s32 distance;
        s32 way = self->x2cec_;
        f32 xx, zz, x, z;

        x = ((f32)(s32)self->x2cd4_.x - self->mBody.mObject->mParts[0].mMatrix.mRow[3].x) / 4.0f;
        z = ((f32)(s32)self->x2cd4_.z - self->mBody.mObject->mParts[0].mMatrix.mRow[3].z) / 4.0f;
        xx = x * x;
        zz = z * z;
        distance = 4.0f * SqrtAbs(xx + zz);
        angle = YawOf(x, z) & 0xFFF;
        angle = (angle - way) & 0xFFF;
        if (angle > 0x7FF) {
            angle -= 0x1000;
        }
        self->x2ce8_ = angle;
        self->x2ce4_ = distance;
    }

    switch (self->x2adc_) {
    case 0:
        if (self->mTaskKept == 0 || self->mTaskKept == 1 || self->mTaskKept == 14) {
            s32 dx, dy, dz;

            self->mLookY = EaseStep(self->mLookY, (self->mLookFrames & 0x1FE) > 0xFF ? self->x2cec_ + 300 : self->x2cec_ - 300, 5);
            dx = QUARTER(self->x2cd4_.x, at.x);
            dy = QUARTER(self->x2cd4_.y, at.y);
            dz = QUARTER(self->x2cd4_.z, at.z);
            self->mLookX = YawOf(-dy, SqrtAbs(dx * dx + dz * dz));
            self->mLookZ = 0.0f;
            if (--self->mLookFrames <= 0) {
                if (self->mLookPoint == -1) {
                    fn_7F07331C(self, &self->x2cd4_);
                    self->x2cd4_ = sLookPoints[self->mLookPoint];
                } else {
                    self->mLookPoint = self->mLookPoint + self->mLookStep;
                    if (self->mLookPoint < 0) {
                        self->mLookPoint = kLookPoints - 1;
                    } else if (self->mLookPoint >= kLookPoints) {
                        self->mLookPoint = 0;
                    }
                    self->x2cd4_ = sLookPoints[self->mLookPoint];
                }
                self->mLookFrames = 511;
            }
        } else {
            self->mLookY = self->x2cec_;
        }
        break;
    case 1:
        if (self->mTaskKept == 0) {
            f32 wanted;

            if ((self->mLookFrames & 0x1FE) > 0xFF) {
                wanted = self->x2cec_ + 300;
            } else {
                wanted = self->x2cec_ - 300;
            }
            self->mLookY = EaseStep(self->mLookY, wanted, 5);
            self->mLookX = 300.0f;
            if (--self->mLookFrames <= 0) {
                self->mLookFrames = 510;
            }
        } else {
            self->mLookY = self->x2cec_;
        }
        if (--self->x2ae0_ < 0) {
            self->x2adc_ = 0;
            self->x2ae0_ = 0;
        }
        self->mLookPoint = -1;
        break;
    case 2: {
        f32 x, y, z;
        s32 pitch;

        x = self->x2cd4_.x - at.x;
        y = self->x2cd4_.y - at.y;
        z = self->x2cd4_.z - at.z;
        angle = YawOf(x, z);
        pitch = YawOf(-y, SqrtAbs(x * x + z * z));
        self->mLookY = angle;
        self->mLookX = pitch;
        self->mLookZ = 0.0f;
        self->mMark.xa_ = 2;
        self->x2cd4_ = gSnakeControl->mPosition;
        if (!isSeen) {
            self->x2ae0_--;
        }
        if (--self->x2ae0_ < 0 && (u32)self->x1b10_ == 2) {
            fn_7F071C9C(self, 1);
        }
        self->mLookPoint = -1;
        break;
    }
    }
    fn_7F072C88(self);
}

/* 0 up to 1 */
#define RAND_1 (rand() / 32767.0f)

void fn_7F072958(Rex* self) {
    self->x2af0_ = self->x1bbc_;
    self->x1e88_ = self->x2af0_;
    self->x1e88_.x -= (sPitch << 12) / 360;
    BodyTurnBone(&self->mBody, &self->x1e88_, 14);
    if (self->x1768_ > 0) {                 /* it was hit: it shakes, less and less */
        Vec4 by;

        if (self->x2f4c_ < 0) {
            self->x2f4c_ = 0;
        }
        by.x = (f32)self->x1768_ * RAND_1;
        by.y = (f32)self->x1768_ * RAND_1;
        by.z = (f32)self->x1768_ * RAND_1;
        if (self->x2f4c_ % 2 == 0) {
            by.x *= -1.0f;
        }
        if (self->x2f4c_ % 3 == 0) {
            by.y *= -1.0f;
        }
        if (self->x2f4c_ % 4 == 0) {
            by.z *= -1.0f;
        }
        TransformSet(PART(14));
        TransformMove(&by);
        TransformGet2(PART(14));
        self->x1768_--;
        self->x2f4c_++;
    } else {
        self->x2f4c_ = -1;
    }
    if (self->x2a84_ == 3) {
        Angles angles = gNoAngles;

        angles.x = 350;
        BodyTurnBone(&self->mBody, &angles, 4);
    }
    self->x1ea0_.x = (s32)self->mGunPitch;
    if (self->mBody.mMotion->mFlags & 0x100) {
        self->x1ea0_.y = (s32)-self->mGunYaw;
    } else {
        self->x1ea0_.y = (s32)self->mGunYaw;
    }
    BodyTurnBone(&self->mBody, &self->x1ea0_, 2);
    if (self->x2a84_ <= 2) {
        self->x1e70_ = self->x2ae8_;
        BodyTurnBone(&self->mBody, &self->x1e70_, 8);
    }
}

/* The head goes to mLookX, mLookY and the guns to x2cd4_, as fast as they can. */
static void fn_7F072C88(Rex* self) {
    Matrix turned;
    Matrix body;
    Vec4 look, to;
    f32 x, y, xx, zz, random;
    s32 way, yaw, pitch;

    look = lbl_7F493220;
    look.x = PI * self->mLookX / 2048.0f;
    look.y = PI * self->mLookY / 2048.0f;
    look.z = PI * self->mLookZ / 2048.0f;
    MatrixTurnZ(&kIdentity, &turned, look.z);
    MatrixTurnY(&turned, &turned, look.y);
    MatrixTurnX(&turned, &turned, look.x);
    if (gGameStatus & 0x10) {
        if (self->x2f48_ < 0) {
            self->x2f48_ = 0;
        }
        if (self->x2f48_ % 60 == 0) {
            random = (2.0f * rand() / 32767.0f - 1.0f);
lbl_80558EB0 = random * (sHeadTurn / 2.0f);
            random = (2.0f * rand() / 32767.0f - 1.0f);
lbl_80558EB4 = random * sHeadTurn;
        }
        x = lbl_80558EB0;
        y = lbl_80558EB4;
        self->x2f48_++;
    } else {
        way = self->mLookY - (f32)self->x2cec_;
        if (way < -0x800) {
            way += 0x1000;
        } else if (way > 0x800) {
            way -= 0x1000;
        }
        y = (s32)MIN(MAX((f32)way, -sHeadTurn), sHeadTurn);
        way = self->mLookX;
        x = (s32)MIN(MAX((f32)way, -sHeadTurn), sHeadTurn);
        self->x2f48_ = -1;
    }
    if ((f32)self->x2ae8_.y != y) {
        self->mHeadFlags |= 4;
    }
    self->x2ae8_.x = fn_7F073444(self->x2ae8_.x, x, 30);
    self->x2ae8_.y = fn_7F073444(self->x2ae8_.y, y, 30);
    self->x2ae8_.z = fn_7F073444(self->x2ae8_.z, 0, 30);

    MatrixTurnY(&kIdentity, &body, PI * (f32)self->x2cec_ / 2048.0f);
    body.mRow[3].x = PART(2)->mRow[3].x;
    body.mRow[3].y = PART(2)->mRow[3].y;
    body.mRow[3].z = PART(2)->mRow[3].z;
    fn_7F06E70C(&body, &self->x2cd4_, &to);
    xx = to.x * to.x;
    zz = to.z * to.z;
    yaw = YawOf(to.x, to.z) & 0xFFF;
    pitch = YawOf(-to.y, SqrtAbs(xx + zz)) & 0xFFF;
    if (pitch > 0x800) {
        pitch -= 0x1000;
    }
    if (yaw > 0x800) {
        yaw -= 0x1000;
    }
    if (yaw < -300) {
        yaw = -300;
    } else if (yaw > 300) {
        yaw = 300;
    }
    if (pitch < self->mGunUp) {
        pitch = self->mGunUp;
    } else if (pitch > self->mGunDown) {
        pitch = self->mGunDown;
    }
    self->mGunPitch = fn_7F073444(self->mGunPitch, pitch, 30);
    self->mGunYaw = fn_7F073444(self->mGunYaw, yaw, 30);
}

/* The point nearest to a place, and from there on either way round. */
static void fn_7F07331C(Rex* self, const Vec4* at) {
    s32 best = 0x7FFFFFFF;
    s32 nearest = 0;
    s32 i, distance, dx, dz;
const Vec4* point = sLookPoints;
s32 x = at->x, z = at->z;


    for (i = 0; i < kLookPoints; point++, i++) {
        dx = ((f32)x - point->x) / 4.0f;dz = ((f32)z - point->z) / 4.0f;distance = dx * dx + dz * dz;
        if (best >= distance) {
            best = distance;
            nearest = i;
        }
    }
    self->mLookPoint = nearest;
    self->mLookStep = RandomUnsigned(2) & 1 ? 1 : -1;
}

/* An angle goes to another one by a step, the short way. */
static s32 fn_7F073444(s32 from, s32 to, s32 step) {
    s32 way = (to - from) & 0xFFF;

    if (way > 0x7FF) {
        way -= 0x1000;
    }
to = from + way;
if (from < to) {
from += step;
return from >= to ? to : from;
}
from -= step;
return from <= to ? to : from;
}
