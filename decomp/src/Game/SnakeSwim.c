#include "Engine/Ease.h"
#include "Engine/GameState.h"
#include "Engine/Matrix.h"
#include "Engine/Pad.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/BubbleTrail.h"
#include "Game/Camera.h"
#include "Game/DustSpurt.h"
#include "Game/Ground.h"
#include "Game/Items.h"
#include "Game/LensBubbles.h"
#include "Game/MotionSounds.h"
#include "Game/PadVibration.h"
#include "Game/PartPush.h"
#include "Game/QuickChange.h"
#include "Game/Radar.h"
#include "Game/ScreenShake.h"
#include "Game/Situation.h"
#include "Game/SnakeSwim.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/Walls.h"
#include "Game/Bullet.h"
#include "Sdk/MTX.h"

/* Snake under water, first half: the camera that swims with him, what keeps him off the walls, his bubbles, how the stick turns him, and
 * the first acts: he floats at the surface, dives, and walks on the ground. The other half is Game/SnakeSwimActs.c. */

enum {                                  /* lbl_80580C2C. The low byte lasts a frame */
    kFlag1 = 1,                         /* mEye is left alone */
    kCameraHeld = 2,                    /* the right stick turns the camera: walls don't turn him */
    kFlag4 = 4,                         /* the camera's yaw is lbl_80580C0C.y */
    kFlag8 = 8,                         /* the camera may be near */
    kFlag10 = 0x10,                     /* the camera doesn't roll */
    kSurface = 0x40,                    /* he counts as out of the water */
    kTurnsPitch = 0x100,                /* to xa84_ */
    kFlag800 = 0x800,                   /* walls are looked for along his body */
    kCameraNear = 0x1000
};

enum {                                  /* what fn_7F2BE37C returns */
    kWallFront = 1,
    kWallBack = 2,
    kWall100 = 0x100,                   /* he slides along it, see SwimSlide */
    kWall1000 = 0x1000,                 /* a wall he can sit down against (a guess) */
    kWall10000 = 0x10000                /* a floor */
};

enum {                                  /* fn_7F2BC324 */
    kKindWalks = 2, kKindSwims = 3, kKindBegins = 4, kKindHits = 6
};

enum {                                  /* names of motion files */
    kSwimMotions = 0x2F1DD5,
    kWalkMotions = 0x6891CC
};

#define FREE_HEIGHT -32767.0f           /* the ground doesn't hold him */
#define FAR 1000000.0f

#define IS_DONE(self) ((self)->mBody.mMotion->mLayers->mFlags & 4)      /* his motion has come to its end */

#define GO_ON(self, act, kind)          \
    SnakeBeginAct(self, act);             \
    fn_7F2BC324(kind)

/* An angle within half a turn */
#define FOLD(angle)                     \
    if (angle > 0x800) {                \
        angle -= 0x1000;                \
    } else if (angle < -0x800) {        \
        angle += 0x1000;                \
    }

extern s32 lbl_80580B74;                /* frames without a direction, with option 'f' 1 */
extern s32 lbl_80580B78;                /* 0, nobody asks */
extern s32 lbl_80580B7C;                /* 1: the camera is where it should be at once, for one frame */
extern s32 lbl_80580B8C;                /* where the right stick is pushed, as a pad's directions, */
extern s32 lbl_80580B90;                /* and gFrames when that changed */
extern Vec4 lbl_80580BC4;               /* the mBoxOffset of his control */
extern Vec4 lbl_80580BD4;               /* where his head is, lbl_80580BE4 goes there */
extern f32 lbl_80580C00;                /* lbl_80580BFC follows this */
extern s16 lbl_80580C04;                /* how much higher than his the camera's pitch is */
extern Angles lbl_80580C0C;             /* y: with kFlag4 */
extern Angles lbl_80580C14;             /* the camera's */
extern Vec4 lbl_80580C1C;               /* what it looks at */
extern s32 lbl_80580C74;                /* bits; 1: he dives */

static s32 lbl_7F486110 = 0x360;        /* the pitches up and down that the stick wants */
static s32 lbl_7F486114 = -0x360;
s32 lbl_7F486118 = -1;
s32 lbl_7F48611C = -1;
SnakeAct lbl_7F486120[5] = { SwimStayAct, SwimSlowAct, SwimStrokeAct, SwimFastAct, SwimFastestAct };
static f32 lbl_7F486134 = 300.0f;       /* farther than that his body goes back faster */
f32 lbl_7F486138 = 1000.0f;
static Vec4 lbl_7F48613C = { 150.0f, 150.0f, 150.0f, 0.0f };            /* so far the camera's target gets from his eye */
static Vec4 lbl_7F48614C = { 0.0f, 0.0f, 0.0f, 1.0f };                  /* the way along a wall, */
static Vec4 lbl_7F48615C = { 0.0f, 0.0f, 0.0f, 1.0f };                  /* and what of it he takes in this frame */
static Vec4 lbl_7F48616C = { 0.0f, 0.0f, 0.0f, 1.0f };                  /* the same two away from the wall */
static Vec4 lbl_7F48617C = { 0.0f, 0.0f, 0.0f, 1.0f };

static void SwimShiftBody(SnakeActor* self, const Vec4* by);
static void fn_7F2BF220(s32 item);

void fn_7F2BC324(s32 kind) {
    lbl_80580C78 = kind;
}

void fn_7F2BC330(s32 bits) {
    lbl_80580C74 |= bits;
}

void fn_7F2BC344(void) {
    if (lbl_80580C30->mIsOn != 1) {
        lbl_80580C30->mIsOn = 1;
        ViewChange(0);
        lbl_80580B7C = 1;
        lbl_80580B78 = 0;
        lbl_80580C1C = gSnakePosition;
        lbl_80580C30->mTarget = lbl_80580C1C;
        lbl_80580C14.y = gSnakeControl->mRotation.y;
        lbl_80580C00 = lbl_80580BFC = 2500.0f;
        lbl_80580C14.x = lbl_80580C04 = 0x60;
    }
}

void fn_7F2BC438(void) {
    if (lbl_80580C30->mIsOn) {
        lbl_80580C30->mIsOn = 0;
        ViewChange(0);
        if (!SnakeSharedHas(3)) {
            SnakeActorPtr->mObject->mFlags = (u32)SnakeActorPtr->mObject->mFlags & ~(kObjectNotIn << lbl_80580B64->mView);
        }
    }
}

void fn_7F2BC4CC(SnakeActor* self, f32 height) {
    self->mControl.x38_[0] = height;
    self->mHeight = height;
}

f32 fn_7F2BC4D8(void) {
    return lbl_80580C3C;
}

static void fn_7F2BC4E4(Vec4* eye, const Vec4* to) {
    EaseFAllBy(eye, to, 3, 24.0f);
}

/* The motions take his body away from where he is: it comes back a little, slower while he is still. */
void fn_7F2BC510(SnakeActor* self) {
    Vec4 at;
    Vec4 to;
    Vec4 by;
    f32 step;
    f32 distance;

    if (!(gSnakeStatus & 1)) {
        step = VecLength(&self->mBody.mMotion->mStep);
        MatrixGetPlace(&self->mBody.mObject->mMatrix, &at);
        distance = VecDistance(&self->x510_, &at);
        if (step + 32.0f < distance) {
            to = self->x510_;
            if (VecLength(&self->mControl.mStep) < 4.0f) {
                if (distance > lbl_7F486134) {
                    EaseFAllBy2(&to, &at, 3);
                } else {
                    EaseFAllBy4(&to, &at, 3);
                }
            } else {
                if (distance > lbl_7F486134) {
                    EaseFAllBy4(&to, &at, 3);
                } else {
                    EaseFAllBy8(&to, &at, 3);
                }
            }
            PSVEC4Subtract(&to, &at, &by);
            SwimShiftBody(self, &by);
        }
    }
}

s32 fn_7F2BC68C(SnakeActor* self) {
    f32 heights[2];
    s32 found;

    found = fn_7F106A30(self->mControl.mMap, &self->mControl.mPosition, 0xF, 0x4010);
    if (found == 0) {
        return 0;
    }
    fn_7F106FC0(heights);
    if (!(found & 1)) {
        heights[0] = -FAR;
    }
    if (!(found & 2)) {
        heights[1] = FAR;
    }
    if (heights[1] - heights[0] < 2000.0f) {
        return 1;
    }
    return 0;
}

/* Something is between the camera and where it wants to go: it takes the way through the map's zones. -1: there is none */
static s32 SwimCameraWay(Camera* camera, Vec4* eye, Vec4* goal, Vec4* target, Vec4* at) {
    Vec4 middle;
    Vec4 there;
    s32 map;
    s32 from;
    s32 to;
    s32 again;
    f32 up;
    f32 y;
    MapZone* zone;

    again = 0;
    up = lbl_7F486138;
    if (lbl_80580B6C & 2) {
        return -1;
    }
    map = lbl_80580B70;
    if ((u32)map == 0) {
        lbl_80580B70 = lbl_80580B64->mControl.mMap;
        map = lbl_80580B70;
    }
    to = ZoneBelow(map, goal);
    if (to < 0) {
        Vec4 above = *goal;

        above.y += 10000.0f;
        to = ZoneBelow(map, &above);
    }
    if (to < 0) {
        fn_7F10E198(goal);
        return -1;
    }
    zone = fn_7F033764(map, to);
    if (zone->mFlags & 0x20) {
        up = 750.0f;
    } else if (lbl_80580B6C & 4) {
        up = gSnakeControl->mPosition.y - zone->y;
    }
    y = zone->y + up;
    there.x = zone->x;
    there.y = y;
    there.z = zone->z;
    for (;;) {
        if (fn_7F10B744(map, eye, &there, 0xF, 0x400, 0)) {
            if (!again) {
                from = ZoneBelow(map, eye);
                if (from < 0) {
                    Vec4 above = *eye;

                    above.y += 10000.0f;
                    from = ZoneBelow(map, &above);
                }
                if (from < 0) {
                    fn_7F10E198(eye);
                    return -1;
                }
                zone = fn_7F033764(map, from);
                if (lbl_80580B6C & 4) {
                    up = gSnakeControl->mPosition.y - zone->z;
                }
                y = zone->y + up;
                middle.x = zone->x;
                middle.y = y;
                middle.z = zone->z;
            } else {
                from = -1;
            }
            if (!again && fn_7F10B744(map, &middle, &there, 0xF, 0x400, 0)) {
                from = PlaceMake(MapNumber(map), from, from);
                to = PlaceMake(MapNumber(map), to, to);
                to = fn_7F1029CC(from, to, eye);
                zone = fn_7F033764(map, (u8)to);
                if (zone->mFlags & 0x20) {
                    y = 750.0f + zone->y;
                } else {
                    y = 1000.0f + zone->y;
                }
                there.x = zone->x;
                there.y = y;
                there.z = zone->z;
                again = 1;
                continue;
            }
            if (lbl_80580B7C == 1) {
                camera->mEye = middle;
            } else {
                fn_7F2BC4E4(eye, &middle);
                camera->mEye = *eye;
            }
            camera->mTarget = *at;
            break;
        }
        if (lbl_80580B7C == 1) {
            camera->mEye = there;
        } else {
            fn_7F2BC4E4(eye, &there);
            camera->mEye = *eye;
        }
        camera->mTarget = *at;
        break;
    }
    return 0;
}

/* The camera would be inside his body: it goes to the side of him that it is on, or the one with more room. */
static void SwimCameraOutside(SnakeActor* self) {
    Vec4 eye;
    Vec4 pushed;
    Vec4 at;
    Vec4 way = { 500.0f, 0.0f, 0.0f, 0.0f };
    Vec4 near;
    Vec4 far;
    Vec4 wall;
    Vec4 toEye;
    Vec4 toNear;
    f32 length;
    f32 farLength;
    Camera* camera;

    camera = lbl_80580C30;
    if (camera == NULL || !camera->mIsOn) {
        return;
    }
    eye = camera->mEye;
    if (!PartsPushSlow(&pushed, &eye, self->mBody.mObject, 1.5f)) {
        return;
    }
    MatrixGetPlace(&self->mBody.mObject->mMatrix, &at);
    TransformSet(&self->mBody.mObject->mMatrix);
    TransformPoints(&way, &near, 1);
    way.x *= -1.0f;
    TransformPoints(&way, &far, 1);
    PSVEC4Subtract(&eye, &self->mBody.mObject->mMatrix.mRow[3], &toEye);
    PSVEC4Subtract(&near, &self->mBody.mObject->mMatrix.mRow[3], &toNear);
    if (PSVECDotProduct(&toNear, &toEye) < 0.0f) {
        wall = near;
        near = far;
        far = wall;
    }
    if (fn_7F10B744(gSnakeControl->mMap, &at, &near, 0xF, 0x410, 0x10)) {
        fn_7F10B7C4(&near);
        fn_7F10B7A4(&wall);
        length = VecLength(&wall);
    } else {
        EaseFAllBy4(&camera->mEye, &near, 3);
        return;
    }
    if (fn_7F10B744(gSnakeControl->mMap, &at, &far, 0xF, 0x410, 0x10)) {
        fn_7F10B7C4(&far);
        fn_7F10B7A4(&wall);
        farLength = VecLength(&wall);
    } else {
        EaseFAllBy4(&camera->mEye, &far, 3);
        return;
    }
    if (length > farLength) {
        EaseFAllBy2(&camera->mEye, &near, 3);
    } else {
        EaseFAllBy2(&camera->mEye, &far, 3);
    }
}

/* What is in the way from the camera to a point 6000 away from it. */
#define PROBE(X, Y, Z, SET)                                 \
    way.x = X;                                              \
    way.y = Y;                                              \
    way.z = Z;                                              \
    PSVEC4Add(&goal, &way, &way);                           \
    if (fn_7F10B744(map, &goal, &way, 0xF, 0x400, 0)) {     \
        fn_7F10B7C4(&way);                                  \
        SET;                                                \
    }

void fn_7F2BCDFC(SnakeActor* self) {
    Vec4 eye;
    Vec4 target;
    Vec4 goal;
    Vec4 at;
    Vec4 way;
    Vec4 min;
    Vec4 max;
    Vec4 ahead;
    Angles angles;
    s32 distance;
    s32 range;
    Control* control;
    Camera* camera;
    u32 map;
    s32 turn;
    s16 yaw;
    s32 pitch;

    camera = lbl_80580C30;
    if (!camera->mIsOn) {
        return;
    }
    if (!(lbl_80580C2C & kFlag1)) {
        MatrixGetPlace(&self->mBody.mObject->mParts[0].mMatrix, &self->mEye);
    }
    map = self->mControl.mMap;
    if (lbl_80580C68 != NULL) {
        control = lbl_80580C68;
    } else {
        control = &self->mControl;
    }
    if (control == lbl_80580C68) {
        self->mEye = lbl_80580C68->mPosition;
    }
    eye = camera->mEye;
    target = camera->mTarget;
    if (!(lbl_80580C2C & kFlag10) && lbl_80580B80 == 0) {
        turn = AngleWay(YawTo(&eye, &target), control->mRotation.y);
        if (turn < -0x20 || turn > 0x20) {
            camera->mAngles.z = EaseAngleBy16(camera->mAngles.z, -turn / 5);
        } else {
            camera->mAngles.z = EaseAngleBy16(camera->mAngles.z, 0);
        }
    } else {
        camera->mAngles.z = EaseAngleBy16(camera->mAngles.z, 0);
    }
    if (lbl_80580B80 > 0) {
        lbl_80580B80--;
    }
    range = 0x20;
    if (self->mPad->mButtons & kPadDirections) {
        range = 0x100;
    }
    if (lbl_80580C2C & kFlag4) {
        yaw = lbl_80580C0C.y;
        lbl_80580C14.y = AngleClampAround(AngleNear(lbl_80580C14.y, yaw), yaw, range);
    } else {
        yaw = control->mTurn.y;
        lbl_80580C14.y = AngleClampAround(AngleNear(lbl_80580C14.y, yaw), yaw, range);
    }
    if (!(lbl_80580C2C & kFlag8)) {
        if (camera->mDistance < 1250) {
            lbl_80580C2C |= kCameraNear;
        }
    } else {
        lbl_80580C2C &= ~kCameraNear;
    }
    if ((lbl_80580C2C & kCameraNear) && camera->mDistance > 1850) {
        lbl_80580C2C &= ~kCameraNear;
    }
    if (lbl_80580C2C & kCameraNear) {
        lbl_80580C04 += 0x140;
        if (camera->mDistance > 1250) {
            lbl_80580C04 -= (s32)((camera->mDistance - 1250) / 600.0f) * 0x140;
        }
        if (lbl_80580C68 == NULL && ViewCamera(0) == lbl_80580C30) {
            Vec4 up = { 0.0f, 350.0f, 0.0f, 0.0f };
            Vec4 to;
            f32 length;

            if (camera->mDistance > 1250) {
                up.y = 350.0f - (camera->mDistance - 1250) / 600.0f / 350.0f;
            }
            TransformSet(&self->mBody.mObject->mParts[11].mMatrix);
            TransformPoints(&up, &to, 1);
            if (fn_7F10B744(self->mControl.mMap, &self->mEye, &to, 0xF, 0, 0)) {
                fn_7F10B7C4(&to);
                length = VecDistance(&self->mEye, &to);
                if (length > 10.0f) {
                    fn_7F10B7A4(&to);
                    VecSetLength(&to, &to, 0.0f, length - 10.0f);
                    PSVEC4Add(&self->mEye, &to, &to);
                }
            }
            self->mEye = to;
            lbl_80580C2C |= kCameraNear;
        }
    }
    pitch = (control->mRotation.x + lbl_80580C04) & 0xFFF;
    if (pitch > 0x800) {
        pitch -= 0x1000;
    } else if ((s16)pitch < -0x800) {
        pitch += 0x1000;
    }
    if ((s16)pitch > 0x384) {
        pitch = 0x384;
    }
    if ((s16)pitch < -0x384) {
        pitch = -0x384;
    }
    lbl_80580C14.x = EaseAngleBy8(lbl_80580C14.x, (s16)pitch);
    lbl_80580C14.x &= 0xFFF;
    FOLD(lbl_80580C14.x)
    if (lbl_80580C14.x < -0x384) {
        lbl_80580C14.x = -0x384;
    } else if (lbl_80580C14.x > 0x384) {
        lbl_80580C14.x = 0x384;
    }
    angles.x = lbl_80580C14.x;
    angles.y = lbl_80580C14.y;
    angles.z = 0;
    lbl_80580C04 = 0x60;
    at = target;
    EaseFAllBy8(&lbl_80580C1C, &self->mEye, 3);
    VecClampAround(&at, &lbl_80580C1C, &lbl_7F48613C);
    lbl_80580C00 = EaseFBy16(lbl_80580C00, lbl_80580BFC);
    lbl_80580BFC = 2500.0f;
    distance = lbl_80580C00;
    CameraPlaceEye((Camera*)&goal, &at, &angles, &distance);
    lbl_80580BF8 = EaseFBy16(lbl_80580BF8, lbl_80580BF4);
    lbl_80580BF4 = 1.6f;
    camera->mZoom = lbl_80580BF8;
    min.x = -FAR;
    min.y = -FAR;
    min.z = -FAR;
    max.x = FAR;
    max.y = FAR;
    max.z = FAR;
    if (fn_7F10B744(map, &at, &goal, 0xF, 0x400, 0)) {
        fn_7F10B7A4(&way);
        VecSetLength(&way, &way, 0.0f, VecLength(&way) - 10.0f);
        PSVEC4Add(&at, &way, &goal);
        PROBE(0.0f, -6000.0f, 0.0f, min.y = 250.0f + way.y)
        PROBE(0.0f, 6000.0f, 0.0f, max.y = way.y - 250.0f)
        PROBE(-6000.0f, 0.0f, 0.0f, min.x = 250.0f + way.x)
        PROBE(6000.0f, 0.0f, 0.0f, max.x = way.x - 250.0f)
        PROBE(0.0f, 0.0f, -6000.0f, min.z = 250.0f + way.z)
        PROBE(0.0f, 0.0f, 6000.0f, max.z = way.z - 250.0f)
        PROBE(0.0f, -6000.0f, 0.0f, min.y = 250.0f + way.y)
        PROBE(0.0f, 6000.0f, 0.0f, max.y = way.y - 250.0f)
    }
    if (max.y > lbl_80580C40 && min.y < lbl_80580C40) {
        Vec4 under = goal;
        Vec4 surface = max;

        surface.y = lbl_80580C40;
        VecClamp(&under, &min, &surface);
        if (!fn_7F10B744(map, &under, &at, 0xF, 0x400, 0)) {
            max.y = lbl_80580C40;
        }
    }
    VecClamp(&goal, &min, &max);
    if (lbl_80580B7C == 1) {
        eye = goal;
    }
    if (fn_7F10B744(map, &goal, &eye, 0xF, 0x400, 0)) {
        if (SwimCameraWay(camera, &eye, &goal, &target, &at) < 0) {
            if (lbl_80580B7C == 1) {
                camera->mEye = goal;
            } else {
                fn_7F2BC4E4(&eye, &goal);
                camera->mEye = eye;
            }
            camera->mTarget = at;
        }
    } else {
        if (lbl_80580B7C == 1) {
            camera->mEye = goal;
        } else {
            fn_7F2BC4E4(&eye, &goal);
            camera->mEye = eye;
        }
        camera->mTarget = at;
    }
    SwimCameraOutside(self);
    if (goal.y <= lbl_80556DEC && camera->mEye.y < 100.0f + lbl_80556DEC) {
        camera->mFlags |= 0x1000000 | kCameraEyeBounds;
        camera->mEyeMin.x = -FAR;
        camera->mEyeMin.y = -FAR;
        camera->mEyeMin.z = -FAR;
        camera->mEyeMax.x = FAR;
        camera->mEyeMax.y = lbl_80556DEC;
        camera->mEyeMax.z = FAR;
    } else {
        camera->mFlags &= ~(0x1000000 | kCameraEyeBounds);
    }
    lbl_80580B7C = 0;
}

/* The right stick: at most every 16 frames a push begins an act. */
static void SwimRightStick(SnakeActor* self) {
    f32 x;
    f32 y;
    s32 pushed;
    s32 now;

    if (!(self->mPad->mSticks & 2) || (lbl_80580C2C & kFlag8) || SnakeSharedHas(0x8201) || fn_7F2BC68C(self)) {
        lbl_80580B8C = 0;
        return;
    }
    if (gFrames - lbl_80580B90 >= 16) {
        pushed = 0;
        x = self->mPad->mRightX - 0x80;
        y = self->mPad->mRightY - 0x80;
        if (AbsF(x) > 1.0f) {
            if (x < 0.0f) {
                pushed |= kPadLeft;
            } else {
                pushed |= kPadRight;
            }
        }
        if (AbsF(y) > 1.0f) {
            if (y < 0.0f) {
                pushed |= kPadUp;
            } else {
                pushed |= kPadDown;
            }
        }
        now = pushed & ~lbl_80580B8C;
        if (now & kPadDown) {
            lbl_80580C2C |= kCameraHeld;
            if (self->mAct != fn_7F2C2C10) {
                GO_ON(self, fn_7F2C2D30, kKindHits);
            }
        } else if (now & kPadLeft) {
            lbl_80580C2C |= kCameraHeld;
            if (self->mAct != fn_7F2C2CA0) {
                GO_ON(self, fn_7F2C2CA0, kKindHits);
            }
        } else if (now & kPadRight) {
            lbl_80580C2C |= kCameraHeld;
            if (self->mAct != fn_7F2C2C10) {
                GO_ON(self, fn_7F2C2C10, kKindHits);
            }
        }
        lbl_80580B8C = pushed;
        lbl_80580B90 = gFrames;
    }
}

/* He swims straight at a wall: he slides to the first of four sides where nothing is in the way. 1: there is one */
static s32 SwimSlide(SnakeActor* self, Vec4* hit, ControlWall* wall, Vec4* push, Vec4* at) {
    Vec4 sides[4];
    Vec4 middle;
    Vec4 normal;
    Vec4 way;
    Vec4 to;
    Angles angles;
    s32 i;

    SnakePartPlace(self, 0, &middle);
    WallNormal(&normal, wall);
    VecToAngles(&normal, &angles);
    VecNormalize(&normal, &normal);
    VecNormalize(push, &to);
    if (AbsF(PSVECDotProduct(&normal, &to)) < 0.1f) {
        return 0;
    }
    sides[0].x = -1250.0f;
    sides[0].y = 0.0f;
    sides[0].z = 750.0f;
    sides[1].x = 1250.0f;
    sides[1].y = 0.0f;
    sides[1].z = 750.0f;
    sides[2].x = 0.0f;
    sides[2].y = 1250.0f;
    sides[2].z = 750.0f;
    sides[3].x = 0.0f;
    sides[3].y = -1250.0f;
    sides[3].z = 750.0f;
    TransformMake(hit, &self->mControl.mRotation);
    TransformPoints(sides, sides, 4);
    for (i = 0; i < 4; i++) {
        if (!fn_7F10B744(self->mControl.mMap, &middle, &sides[i], 0xF, 0x410, 0x4010)) {
            PSVEC4Subtract(&sides[i], hit, &way);
            PSVEC4Scale(&normal, &normal, PSVECDotProduct(&normal, &way));
            PSVEC4Subtract(&way, &normal, &way);
            VecSetLength(&way, &way, 0.0f, 96.0f);
            if (!(self->mPad->mButtons & (kPadLeft | kPadRight))) {
                self->mControl.mTurn.y = EaseAngleStep(self->mControl.mTurn.y, VecYaw(&way), 0x20);
            }
            lbl_7F48614C = way;
            return 1;
        }
    }
    return 0;
}

/* Moves his body alone. */
static void SwimShiftBody(SnakeActor* self, const Vec4* by) {
    f32 step[4];
    u32 i;
    Object* object;

    object = self->mBody.mObject;
    *(Vec4*)step = *by;
    object->mMatrix.mRow[3].x += step[0];
    object->mMatrix.mRow[3].y += step[1];
    object->mMatrix.mRow[3].z += step[2];
    for (i = 0; i < object->mModel->mSkeleton; i++) {
        object->mParts[i].mMatrix.mRow[3].x += step[0];
        object->mParts[i].mMatrix.mRow[3].y += step[1];
        object->mParts[i].mMatrix.mRow[3].z += step[2];
    }
}

/* He swims at a wall from the side: he is turned along it. held: the way along it stays as it is */
static void SwimTurnAlong(SnakeActor* self, ControlWall* wall, Vec4* push, Vec4* at, s32 kind, s32 held) {
    Vec4 normal;
    Vec4 back;
    Vec4 along;
    Vec4 to;
    Angles angles;
    s32 length;
    s32 way;
    s32 turn;
    s16 yaw;

    WallNormal(&normal, wall);
    VecNormalize(&normal, &normal);
    back = *push;
    PSVEC4Scale(&back, &back, -1.0f);
    length = PSVECDotProduct(&normal, &back);
    PSVEC4Scale(&normal, &normal, length);
    PSVEC4Subtract(&back, &normal, &along);
    VecToAngles(&along, &angles);
    if (wall->mIsFloor == 1 && AbsF(normal.x) > 0.01f && AbsF(normal.z) > 0.01f
        && AngleBetween(self->mControl.mRotation.y, angles.y) > 0x400) {
        PSVEC4Scale(&back, &back, -1.0f);
        VecNormalize(&normal, &normal);
        length = PSVECDotProduct(&normal, &back);
        PSVEC4Scale(&normal, &normal, length);
        PSVEC4Subtract(&back, &normal, &along);
        VecToAngles(&along, &angles);
    }
    VecSetLength(&along, &along, 0.0f, 12.0f * VecLength(&along));
    if (VecLength(&along) > 256.0f) {
        VecSetLength(&along, &along, 0.0f, 256.0f);
    }
    PSVEC4Add(at, &along, &to);
    if (fn_7F10B744(self->mControl.mMap, at, &to, 0xF, 0x410, 0x4010)) {
        fn_7F10B7A4(&along);
    }
    if (!(lbl_80580C2C & kCameraHeld)) {
        way = AngleWay(self->mControl.mRotation.y, angles.y);
        turn = AngleWay(self->mControl.mRotation.y, self->mControl.mTurn.y);
        if (turn * way >= 0) {
            yaw = EaseAngleBy4(self->mControl.mRotation.y, angles.y);
            way = AngleBetween(self->mControl.mTurn.y, self->mControl.mRotation.y);
            if (AngleBetween(yaw, self->mControl.mRotation.y) > way) {
                self->mControl.mTurn.y = EaseAngleBy4(self->mControl.mTurn.y, yaw);
            }
        }
    }
    if (!held) {
        lbl_7F48614C = along;
    }
}

s32 fn_7F2BE37C(SnakeActor* self) {
    ControlWall wall;
    ControlWall behind;
    Vec4 front;
    Vec4 back;
    Vec4 at;
    Vec4 push;
    Vec4 backPush;
    Vec4 hit;
    Vec4 backHit;
    Vec4 normal;
    Vec4 along;
    s32 walls;
    s32 slides;

    if (lbl_80580B94 != gFrames - 1) {
        lbl_7F48616C = lbl_7F48614C = lbl_7F493220;
    }
    lbl_7F48617C = lbl_7F48615C = lbl_7F493220;
    front.x = 0.0f;
    front.y = 0.0f;
    front.z = 1000.0f;
    back.x = 0.0f;
    back.y = 0.0f;
    back.z = -1000.0f;
    if (lbl_80580C2C & kFlag800) {
        TransformSet(&self->mBody.mObject->mParts[0].mMatrix);
    } else {
        TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
    }
    lbl_80580C2C &= ~kFlag800;
    TransformPoints(&front, &front, 1);
    TransformPoints(&back, &back, 1);
    walls = 0;
    if (fn_7F10B744(self->mControl.mMap, &self->mControl.mPosition, &front, 0xF, 0x410, 0x4010)) {
        fn_7F10B784(&wall, &wall.mFlags);
        fn_7F10B7C4(&hit);
        PSVEC4Subtract(&hit, &front, &push);
        VecSetLength(&push, &push, 0.0f, 10.0f + VecLength(&push));
        walls = kWallFront;
    }
    if (fn_7F10B744(self->mControl.mMap, &self->mControl.mPosition, &back, 0xF, 0x410, 0x4010)) {
        fn_7F10B784(&behind, &behind.mFlags);
        fn_7F10B7C4(&backHit);
        PSVEC4Subtract(&backHit, &back, &backPush);
        VecSetLength(&backPush, &backPush, 0.0f, 10.0f + VecLength(&backPush));
        walls |= kWallBack;
    }
    if (walls & kWallFront) {
        SnakeOwnSet(0x2040000);
        lbl_7F48616C = push;
        EaseFAllBy8(&lbl_7F48617C, &lbl_7F48616C, 3);
        push = lbl_7F48617C;
        PSVEC4Add(&front, &push, &at);
        slides = SwimSlide(self, &hit, &wall, &push, &at);
        if (!slides) {
            SwimTurnAlong(self, &wall, &push, &at, 1, slides);
        }
        walls |= slides ? kWall100 : 0;
        if (!wall.mIsFloor && !(wall.mFlags & 0x100)) {
            walls |= kWall1000;
        } else if (wall.mIsFloor == 1) {
            walls |= kWall10000;
        }
        PSVEC4Scale(&push, &push, -1.0f);
        WallNormal(&normal, &wall);
        VecNormalize(&normal, &normal);
        PSVEC4Scale(&normal, &along, PSVECDotProduct(&normal, &push));
        lbl_80580B9C = VecYaw(&along);
        PSVEC4Subtract(&push, &along, &along);
        PSVEC4Scale(&along, &along, -1.0f);
        lbl_80580B98 = VecPitch(&along);
    } else if (walls & kWallBack) {
        SnakeOwnSet(0x2040000);
        lbl_7F48616C = backPush;
        EaseFAllBy8(&lbl_7F48617C, &lbl_7F48616C, 3);
        backPush = lbl_7F48617C;
    }
    if ((walls & (kWallFront | kWallBack)) == (kWallFront | kWallBack)) {
        Vec4 aside = { 24.0f, 0.0f, 0.0f, 0.0f };

        TransformMake(&self->mControl.mPosition, &self->mControl.mRotation);
        TransformDirections(&aside, &aside, 1);
        PSVEC4Add(&lbl_7F48614C, &aside, &lbl_7F48614C);
    }
    EaseFAllBy8(&lbl_7F48615C, &lbl_7F48614C, 3);
    PSVEC4Subtract(&lbl_7F48614C, &lbl_7F48615C, &lbl_7F48614C);
    PSVEC4Add(&self->mControl.mStep, &lbl_7F48615C, &self->mControl.mStep);
    if (!walls) {
        EaseFAllBy8(&lbl_7F48617C, &lbl_7F48616C, 3);
    }
    PSVEC4Add(&self->mControl.mStep, &lbl_7F48617C, &self->mControl.mStep);
    SwimShiftBody(self, &lbl_7F48617C);
    PSVEC4Subtract(&lbl_7F48616C, &lbl_7F48617C, &lbl_7F48616C);
    lbl_80580B94 = gFrames;
    return walls;
}

/* Keeps all of his body between the ground and the ceiling. */
void SwimKeepInside(SnakeActor* self) {
    Matrix matrix;
    Vec4 at;
    Vec4 way;
    f32 heights[2];
    ObjectPart* part;
    s32 found;
    s32 i;
    f32 top;
    f32 bottom;
    f32 y;
    f32 low;
    f32 high;

    SnakePartPlace(self, 11, &at);
    if (fn_7F10B744(self->mControl.mMap, &self->mControl.mPosition, &at, 0xF, 0x410, 0x4010)) {
        fn_7F10B7A4(&way);
        y = VecLength(&way);
        if (y > 8.0f) {
            VecSetLength(&way, &way, 0.0f, y - 8.0f);
            PSVEC4Add(&self->mControl.mPosition, &way, &at);
        }
    }
    found = fn_7F106A30(self->mControl.mMap, &at, 0xF, 0x4010);
    fn_7F106FC0(heights);
    if (!(found & 1)) {
        heights[0] = -FAR;
    }
    if (!(found & 2)) {
        heights[1] = FAR;
    }
    heights[0] = self->mControl.mGround > heights[0] ? self->mControl.mGround : heights[0];
    heights[1] = self->mControl.mAbove < heights[1] ? self->mControl.mAbove : heights[1];
    top = -FAR;
    bottom = FAR;
    part = self->mBody.mObject->mParts;
    for (i = 0; i <= 12; i++, part++) {
        y = part->mMatrix.mRow[3].y;
        if (y > top) {
            top = y;
        }
        if (y < bottom) {
            bottom = y;
        }
        {
            Vec4 end = { 0.0f, 0.0f, -250.0f, 0.0f };

            matrix = self->mBody.mObject->mParts[2].mMatrix;
            MatrixSetPlace(&part->mMatrix.mRow[3], &matrix);
            TransformSet(&matrix);
            TransformPoints(&end, &end, 1);
            y = end.y;
            if (y > top) {
                top = y;
            }
            if (y < bottom) {
                bottom = y;
            }
        }
    }
    low = 100.0f + (self->mControl.mPosition.y - bottom);
    high = 100.0f + (top - self->mControl.mPosition.y);
    if (low < self->mControl.mHeight) {
        low = self->mControl.mHeight;
    }
    high = heights[1] - high;
    if (high < self->mControl.mPosition.y) {
        self->mControl.mStep.y -= EaseFBy2(0.0f, self->mControl.mPosition.y - high);
    } else {
        low = heights[0] + low;
        if (low > self->mControl.mPosition.y) {
            self->mControl.mStep.y += EaseFBy2(0.0f, low - self->mControl.mPosition.y);
        }
    }
}

void fn_7F2BEBA0(SnakeActor* self) {
    Vec4 step;

    fn_7F2C5604(&step, &self->mControl.mPosition, NULL, 3000.0f, 24.0f);
    self->mControl.mStep.x += step.x;
    self->mControl.mStep.y += step.y;
    self->mControl.mStep.z += step.z;
}

void fn_7F2BEC18(SnakeActor* self) {
    if (self->mPad->mPressed & 0x20) {
        if (gFrames - self->xf9c_ < 32) {
            self->xa90_++;
        }
        self->xf9c_ = gFrames;
    }
    if (self->xa90_ < 0) {
        self->xa90_ = 0;
    } else if (self->xa90_ > 4) {
        self->xa90_ = 4;
    }
}

void fn_7F2BEC84(SnakeActor* self, s32 part) {
    Vec4* from;

    if (SnakeSharedHas(1)) {
        return;
    }
    if (!lbl_80580C30->mIsOn && (part == 11 || part == 12)) {
        part = (u32)Random() % 7 + 13;
    }
    if ((lbl_80580B6C & 4) && part == 12) {
        return;
    }
    if (part == 12) {
        from = &lbl_80580BA4;
    } else {
        from = &self->mBody.mObject->mParts[part].mMatrix.mRow[3];
    }
    NewBubbleTrail(from, 60, 0);
}

void fn_7F2BED80(void) {
    Vec4 mouth = { 0.0f, 0.0f, 100.0f, 0.0f };
    Vec4 at;
    Vec4 way;
    Camera* view;

    TransformSet(&lbl_80580B64->mBody.mObject->mParts[12].mMatrix);
    TransformPoints(&mouth, &lbl_80580BA4, 1);
    if (gFrames % 90 == 0) {
        fn_7F2BEC84(lbl_80580B64, (u32)Random() % 21);
    }
    if (gFrames % 110 == 0) {
        fn_7F2BEC84(lbl_80580B64, (u32)Random() % 21);
    }
    if (gFrames % 120 == 0) {
        fn_7F2BEC84(lbl_80580B64, 12);
    }
    SnakeSharedSet(0x200000000000ULL);
    SnakeOwnSet(0x300020);
    gSnakeControl->mTurn.z = 0;
    fn_7F2BCDFC(lbl_80580B64);
    if (gSnakeControl->mFlags & 2) {
        SnakeFindGround(lbl_80580B64);
    }
    if (lbl_80580C30->mIsOn) {
        fn_7F03C1BC(&lbl_80580B64->mMark, 2);
        SwimRightStick(lbl_80580B64);
    } else if (SnakeSharedHas(1)) {
        fn_7F03C1BC(&lbl_80580B64->mMark, 2);
    } else {
        fn_7F03C1CC(&lbl_80580B64->mMark, 2);
    }
    view = ViewGet(0);
    if ((lbl_80580C2C & kSurface) || view->mEye.y > lbl_80580C40) {
        SnakeSharedSet(0x1000000000000000ULL);
        SnakePartPlace(lbl_80580B64, 12, &lbl_80580A90);
        fn_7F290C50(12);
        SnakePartPlace(lbl_80580B64, 12, &lbl_80580BD4);
        EaseFAllBy4(&lbl_80580BE4, &lbl_80580BD4, 3);
        PSVEC4Subtract(&lbl_80580BE4, &gSnakeControl->mPosition, &lbl_80580BC4);
        lbl_80580B64->mControl.mBoxOffset = &lbl_80580BC4;
    } else {
        SnakePartPlace(lbl_80580B64, 0, &lbl_80580A90);
        PSVEC4Add(&gSnakeControl->mPosition, &lbl_80580B64->x4e0_, &lbl_80580BE4);
    }
    lbl_80580C2C &= ~0xFF;
    gSnakeControl->mFlags &= ~4;
    if (SnakePartHeight(lbl_80580B64, 12) < lbl_80580C40 - 100.0f) {
        SnakeSharedSet(0x2000000000000000ULL);
    }
    fn_7F2BF220(17);
    if (SnakeSharedHas(0x1000000) && gFrames % 4 == 0) {
        SnakePartPlace(lbl_80580B64, (Random() & 3) + 13, &at);
        way.x = RandomBothWays();
        way.y = RandomBothWays();
        way.z = RandomBothWays();
        way.w = 0.0f;
        NewDustSpurt(&at, &way, 4, 50.0f);
    }
}

static void fn_7F2BF220(s32 item) {
    gItemsBarred |= 1LL << item;
}

void fn_7F2BF26C(SnakeActor* self, s32 motion, s32 frames) {
    if (frames < 0) {
        frames = 24;
    }
    SnakeOwnSet(0x10000040000ULL);
    SnakeSetMotion(self, motion, 0, frames);
}

void fn_7F2BF2C4(SnakeActor* self) {
    if (self->mControl.mPosition.y > lbl_80580C3C) {
        self->mControl.mPosition.y = EaseFStep(self->mControl.mPosition.y, lbl_80580C3C, 16.0f);
    }
}

#define NEAREST(angle)                  \
    way = AngleBetween(yaw, angle);     \
    if (way < nearest) {                \
        goal = angle;                   \
        nearest = way;                  \
    }

void fn_7F2BF310(SnakeActor* self) {
    s32 yaw = self->mControl.mTurn.y;
    s32 nearest = 0x400;
    s32 goal = 0;
    s32 turn;
    s32 way;
    f32 push;

    if (lbl_80580B6C & 1) {
        NEAREST(0)
        NEAREST(0x400)
        NEAREST(0x800)
        NEAREST(0xC00)
    }
    turn = 0;
    if (self->mPad->mButtons & kPadLeft) {
        turn = 0x20;
    } else if (self->mPad->mButtons & kPadRight) {
        turn = -0x20;
    }
    if (self->mPad->mSticks & 4) {
        push = self->mPad->mLeftX - 0x80;
        if (push < 0.0f) {
            push = -push;
        }
        push *= 2.0f;
    } else {
        push = self->mPad->mPressures[1];
        if ((f32)self->mPad->mPressures[1] < (f32)self->mPad->mPressures[0]) {
            push = self->mPad->mPressures[0];
        }
        push *= 2.4f;
    }
    if (push < 0.1f) {
        if (lbl_80580B6C & 1) {
            lbl_80580B74++;
            if (lbl_80580B74 > 32) {
                push = 128.0f;
                turn = AngleWay(yaw, goal) * 2;
            }
        }
    } else {
        lbl_80580B74 = 0;
    }
    if (push > 256.0f) {
        push = 256.0f;
    }
    if (self->mControl.mRotation.x < -0x200 || self->mControl.mRotation.x > 0x200) {
        push /= 3.0f;
    }
    self->mControl.mTurn.y = EaseStep(yaw, yaw + (s32)(turn * push / 256.0f), 24.0f * push / 256.0f);
}

void fn_7F2BF5C0(SnakeActor* self) {
    s32 pitch = self->mControl.mTurn.x;
    s32 max = lbl_7F486110;
    s32 min = lbl_7F486114;
    s32 to;
    s32 step;
    f32 push;
    f32 speed;

    lbl_7F486110 = 0x360;
    lbl_7F486114 = -0x360;
    if (self->mPad->mPressed & (kPadUp | kPadDown)) {
        lbl_80580C2C &= ~kTurnsPitch;
    }
    if (fn_7F2BC68C(self)) {
        goto level;
    }
    if (self->mPad->mButtons & kPadDown) {
        if (lbl_80580C2C & kTurnsPitch) {
            goto level;
        }
        to = max;
        if (self->mPad->mSticks & 4) {
            push = self->mPad->mLeftY - 0x80;
            if (push < 0.0f) {
                push = -push;
            }
            push *= 1.5f;
        } else {
            push = self->mPad->mPressures[3];
            push *= 2.4f;
        }
        lbl_80580C04 = 0x80;
    } else if (self->mPad->mButtons & kPadUp) {
        to = min;
        if (self->mPad->mSticks & 4) {
            push = self->mPad->mLeftY - 0x80;
            if (push < 0.0f) {
                push = -push;
            }
            push *= 1.5f;
        } else {
            push = self->mPad->mPressures[2];
            push *= 2.4f;
        }
        lbl_80580C04 = -0xA0;
    } else {
level:
        to = 0;
        push = 196.0f;
    }
    if ((self->mPad->mButtons & (kPadLeft | kPadRight)) && push < 128.0f) {
        to = 0;
        push = 196.0f;
    }
    if (push > 256.0f) {
        push = 256.0f;
    }
    to = to * push / 256.0f;
    pitch = AngleNear(pitch, to);
    speed = 32.0f;
    if (push >= 200.0f) {
        speed = 160.0f;
    }
    if (AngleBetween(pitch, 0) > 0x140) {
        speed *= 2.5f;
    }
    step = speed * push / 256.0f;
    if (gState->mFlags & 0x40) {
        to = -to;
    }
    self->mControl.mTurn.x = EaseStep(pitch, to, step);
}

void fn_7F2BF8E0(SnakeActor* self) {
    fn_7F110BF4(self->mBody.mMotion, 8.75f);
}

void fn_7F2BF90C(SnakeActor* self) {
    if (self->mControl.mFlags & 2) {
        if (self->mControl.mAbove - self->mControl.mPosition.y < self->mControl.mHeight) {
            SnakeOwnSet(0x40000);
            self->mControl.mStep.y = EaseFBy4(0.0f, self->mControl.mAbove - self->mControl.mPosition.y - self->mControl.mHeight);
        } else if (self->mControl.mPosition.y - self->mControl.mGround < self->mControl.mHeight) {
            SnakeOwnSet(0x40000);
            self->mControl.mStep.y = EaseFBy4(0.0f, self->mControl.mHeight - (self->mControl.mPosition.y - self->mControl.mGround));
        }
    }
}

/* The camera looks where his body points. */
void SwimCameraAhead(SnakeActor* self) {
    Vec4 way = { 0.0f, 0.0f, 10.0f, 0.0f };

    lbl_80580C2C |= kFlag4;
    TransformSet(&self->mBody.mObject->mParts[0].mMatrix);
    TransformDirections(&way, &way, 1);
    lbl_80580C0C.y = VecYaw(&way);
}

#define BEGIN_FLOAT(self, motion)               \
    lbl_80580C38 = kSwimLeft;                   \
    fn_7F2BF26C(self, motion, -1);              \
    fn_7F2BC4CC(self, FREE_HEIGHT);             \
    (self)->mControl.mFlags |= 2;               \
    (self)->mControl.x9c_ &= ~0x400

/* He floats at the surface, */
void SwimFloatAct(SnakeActor* self, s32 time) {
    if (time == 0) {
        BEGIN_FLOAT(self, 0);
        self->mControl.mTurn.x = 0;
        fn_7F2BC438();
    }
    fn_7F2BED80();
    self->mControl.mPosition.y = EaseFStep(self->mControl.mPosition.y, lbl_80580C3C, 16.0f);
    fn_7F02407C(&self->mControl, 1650.0f);
    self->mControl.mStep.y = 0.0f;
    if (SnakeSharedHas(1)) {
        fn_7F29E0A8(self);
    } else if (self->mPad->mPressed & 0x20) {
        GO_ON(self, SwimDiveAct, kKindBegins);
    } else if (self->mPad->mButtons & kPadDirections) {
        GO_ON(self, SwimSurfaceAct, kKindWalks);
    }
    fn_7F2BC510(self);
}

/* swims there, */
void SwimSurfaceAct(SnakeActor* self, s32 time) {
    s32 yaw;
    s32 push;
    f32 speed;

    if (time == 0) {
        BEGIN_FLOAT(self, 1);
        self->mControl.mTurn.x = 0;
        fn_7F2BC438();
    }
    fn_7F2BED80();
    self->mControl.mPosition.y = EaseFStep(self->mControl.mPosition.y, lbl_80580C3C, 16.0f);
    fn_7F02407C(&self->mControl, 1650.0f);
    self->mControl.mStep.y = 0.0f;
    if (SnakeSharedHas(1)) {
        GO_ON(self, SwimFloatAct, kKindWalks);
        fn_7F110BF4(self->mBody.mMotion, 5.0f);
    } else if (self->mPad->mPressed & 0x20) {
        GO_ON(self, SwimDiveAct, kKindBegins);
        fn_7F110BF4(self->mBody.mMotion, 5.0f);
    } else if (!(self->mPad->mButtons & kPadDirections)) {
        GO_ON(self, SwimFloatAct, kKindWalks);
        fn_7F110BF4(self->mBody.mMotion, 5.0f);
    } else {
        yaw = self->mPad->mDirection;
        if ((s16)yaw >= 0) {
            self->mControl.mTurn.y = EaseStep(AngleNear(self->mControl.mTurn.y, yaw), yaw, 0x30);
        }
        push = PadPush(self->mPad);
        speed = 5.0f;
        if (push > 160 && push <= 196) {
            speed *= 1.5f;
        } else if (push > 224) {
            speed *= 2.0f;
        }
        fn_7F110BF4(self->mBody.mMotion, speed);
    }
    fn_7F2BC510(self);
}

#define LEVEL_OUT(self)                                                                                 \
    if ((self)->mControl.mPosition.y < 1200.0f + (self)->mFallFrom) {                                   \
        (self)->mControl.mTurn.x = EaseAngleStep((self)->mControl.mTurn.x, 0, 0x30);                    \
    } else {                                                                                            \
        (self)->mControl.mTurn.x = EaseAngleStep((self)->mControl.mTurn.x, 0, 12);                      \
    }

/* and dives. mFallFrom: how high the ground is */
void SwimDiveAct(SnakeActor* self, s32 time) {
    f32 heights[2];

    if (time == 0) {
        lbl_80580C38 = kSwimSwims;
        fn_7F2BF26C(self, 2, -1);
        fn_7F2BC4CC(self, FREE_HEIGHT);
        self->mControl.mFlags |= 2;
        self->mControl.x9c_ |= 0x400;
        fn_7F2BC344();
        self->xa90_ = 0;
        self->xf9c_ = 0;
        fn_7F2BF8E0(self);
    }
    if (time == 80) {
        NewPadVibrationTimed(0x2015DF, 0);
    }
    fn_7F2BED80();
    lbl_80580C2C |= kFlag8;
    self->mControl.mStep.y = 0.0f;
    fn_7F026B44(0);
    fn_7F2BF310(self);
    fn_7F2BE37C(self);
    fn_7F2BEC18(self);
    switch (self->xa70_) {
    case 0:
        self->mControl.mTurn.x = 0x384;
        if (SnakeFramePassed(self, 42)) {
            SoundPlayAt(0x30B, &self->mControl.mPosition, 1);
        }
        if (SnakeFrame(self) > 84) {
            fn_7F2BC330(1);
        }
        if (IS_DONE(self)) {
            fn_7F2BF26C(self, 36, -1);
            fn_7F2BC324(kKindSwims);
            self->mFallFrom = -FAR;
            if (fn_7F106A30(self->mControl.mMap, &self->mControl.mPosition, 0xF, 0x4010) & 1) {
                fn_7F106FC0(heights);
                self->mFallFrom = heights[0];
            }
            self->xa70_++;
        }
        break;
    case 1:
        fn_7F2BC330(1);
        SnakeOwnSet(0x40000);
        self->mControl.mStep.y = self->mBody.mMotion->mStep.y;
        LEVEL_OUT(self)
        if (IS_DONE(self)) {
            fn_7F2BF26C(self, 20, -1);
            fn_7F110BF4(self->mBody.mMotion, 2.5f);
            self->xa70_++;
        }
        break;
    case 2:
        if (SnakeFrame(self) < 24) {
            fn_7F2BC330(1);
        }
        SnakeOwnSet(0x40000);
        self->mControl.mStep.y = self->mBody.mMotion->mStep.y;
        LEVEL_OUT(self)
        if (IS_DONE(self) || self->mControl.mPosition.y < 850.0f + self->mFallFrom) {
            if (self->xa90_ >= 3) {
                self->xa90_ = 4;
            }
            fn_7F110BF4(self->mBody.mMotion, 5.0f);
            SnakeBeginAct(self, lbl_7F486120[self->xa90_]);
            fn_7F2C1220(self);
            fn_7F2BC324(kKindSwims);
        }
        break;
    }
    fn_7F2BC510(self);
}

/* He comes up out of the water, seen through his eyes at first. */
void SwimComeUpAct(SnakeActor* self, s32 time) {
    if (time == 0) {
        BEGIN_FLOAT(self, 4);
        fn_7F2BC438();
        SnakeEyesOn(self);
        self->mLook.x = -0x320;
        fn_7F2BC324(kKindWalks);
        fn_7F110BF4(self->mBody.mMotion, 8.75f);
    }
    fn_7F2BED80();
    SnakeOwnSet(2);
    lbl_80580C2C |= kFlag8;
    fn_7F2BF2C4(self);
    fn_7F02407C(&self->mControl, 1650.0f);
    self->mControl.mTurn.x = EaseStep(self->mControl.mTurn.x, 0, 0x10);
    self->mControl.mStep.y = 0.0f;
    fn_7F2BC510(self);
    if (self->xa70_ == 0) {
        if (SnakeMotionPart(self) > 0.9f) {
            self->xa70_ = 1;
            SnakeEyesOff(self);
            SnakeSetUnhurt(self, 0);
            ViewSetBlendTarget(0, BlendCut, 0);
            CameraSetZoom(self->mEyeCameras[0], 2.0f);
        } else {
            SnakeMotionPart(self);
            if (self->mLook.x > 0) {
                self->mLook.x = 0;
            }
            {
                Vec4 way = { 0.0f, -128.0f, -200.0f, 0.0f };
                Angles angles;

                angles.x = angles.z = 0;
                angles.y = self->mControl.mRotation.y;
                TransformMake(&lbl_7F493220, &angles);
                way.y += self->xa4c_;
                TransformDirections(&way, &way, 1);
                PSVEC4Add(&self->mEye, &way, &self->mEye);
            }
            CameraSetZoom(self->mEyeCameras[0], 1.5f);
        }
    } else {
        lbl_80580C2C |= kSurface;
    }
    if (self->xa74_ == 0 && ViewGet(0)->mEye.y > lbl_80556DEC) {
        self->xa74_ = 1;
        if (!SnakeStatus(0, 0x8000000000010000ULL)) {
            if (gState->mAir < gState->mMaxAir / 3) {
                SoundPlay(32, 63, 0x310);
            } else {
                SoundPlay(32, 63, 0x311);
            }
        } else {
            SoundPlay(32, 63, 0xA2);
        }
        fn_7F27FAF4(24, 16, 16, 1);
        lbl_80580BA0 = NewLensBubbles(0);
        NewPadVibrationTimed(0xD652D5, 0);
    }
    if (IS_DONE(self)) {
        SnakeSetUnhurt(self, 4);
        SnakeEyesOff(self);
        GO_ON(self, SwimFloatAct, kKindWalks);
    }
}

#define BEGIN_GROUND(self)                      \
    fn_7F2BC4CC(self, 748.0f);                  \
    (self)->mControl.mFlags &= ~2;              \
    (self)->mControl.x9c_ &= ~0x400;            \
    (self)->mControl.mTurn.x = 0

/* He is pushed against a wall that he can lean on. */
#define IS_AT_WALL                                                              \
    (!SnakeSharedHas(0x400000000000ULL) && lbl_80580B64->x3fc_ == 0                \
     && AngleBetween(lbl_80580B64->mLeanYaw, lbl_80580B64->mGoalYaw) < 0x100)

/* He stands on the ground, */
void SwimStandAct(SnakeActor* self, s32 time) {
    s32 yaw;
    s32 leans;
    f32 way;

    if (time == 0) {
        lbl_80580C38 = kSwimWalks;
        if (gState->mWeapon == 1) {
            SnakeSetMotionFile(self, kWalkMotions);
            SnakeSetMotion(self, 1, 0, 12);
        } else {
            SnakeSetMotionFile(self, kSwimMotions);
            SnakeSetMotion(self, 2, 0, 12);
        }
        BEGIN_GROUND(self);
        SnakePartPlace(self, 12, &self->mHoldAt);
        SnakeOwnSet(0x10000040000ULL);
    }
    fn_7F02407C(&self->mControl, 248.0f);
    fn_7F2BED80();
    SnakeOwnClear(0x20);
    SnakeOwnClear(0x100000);
    lbl_80580C2C |= kFlag1 | kFlag10;
    if (self->mPad->mReleased & 8) {
        lbl_80580B88 = 0;
    } else if (lbl_80580B88 == 1 && SnakeSharedHas(1)) {
        SnakeOwnSet(8);
    }
    self->mControl.mStep.y = -32.0f;
    if (fn_7F2BC68C(self) || (lbl_80580B6C & 4)) {
        GO_ON(self, SwimLeaveGroundAct, kKindBegins);
        return;
    }
    if (SnakeSharedHas(1)) {
        fn_7F29E0A8(self);
    } else if ((self->mPad->mButtons & kPadDirections) && (s32)(self->mPad->mButtons & kPadDirections) != 0) {
        if (IS_AT_WALL && self->mControl.mOnGround == 1) {
            leans = 0;
            if (AngleBetween(lbl_80580B64->mLeanYaw, self->mControl.mRotation.y + 0x800) < 0x100) {
                leans = 1;
            } else if (++self->xa74_ >= 6 && lbl_80580B64->mStickPush > 190) {
                leans = 1;
            }
            if (leans) {
                self->xb50_ = self->mPad->mButtons & kPadDirections;
                SnakeBeginAct(self, fn_7F2A4F34);
                return;
            }
        } else {
            self->xa74_ = 0;
        }
        if (self->xa70_) {
            self->xa70_--;
            return;
        }
        if (self->mUpperAct != NULL) {
            if ((self->mPad->mButtons & 0x60)
                || ((gWeaponFlags[self->mWeapon] & 0x2000) && self->mControl.mOnGround == 1)) {
                SnakeBeginActNamed(self, SwimWalkAct, "SeabedWalk");
            } else {
                if (lbl_80580B64->mGoalYaw < 0) {
                    return;
                }
                yaw = self->mControl.mTurn.y;
                if (AngleWay(yaw, lbl_80580B64->mGoalYaw) != 0) {
                    yaw = AngleNear(yaw, lbl_80580B64->mGoalYaw);
                    self->mControl.mTurn.y = EaseStep(yaw, lbl_80580B64->mGoalYaw, 0x20);
                }
            }
        } else {
            way = AngleBetween(self->mControl.mTurn.y, lbl_80580B64->mGoalYaw);
            if (way > 256.0f) {
                self->xa70_ = way / 1024.0f + 1.0f;
            } else if (self->mControl.mOnGround == 1) {
                SnakeBeginActNamed(self, SwimWalkAct, "SeabedWalk");
                return;
            }
            if (lbl_80580B64->mGoalYaw >= 0) {
                self->mControl.mTurn.y = lbl_80580B64->mGoalYaw;
            }
        }
    }
    fn_7F2BC510(self);
    SnakeSetMotionFile(self, kWalkMotions);
    if (gState->mWeapon != 0) {
        SnakeTakeButtons(self);
    }
}

/* and walks. */
void SwimWalkAct(SnakeActor* self, s32 time) {
    s32 yaw;

    if (time == 0) {
        lbl_80580C38 = kSwimWalks;
        SnakeSetMotionFile(self, kSwimMotions);
        SnakeSetMotion(self, 3, 0, 12);
        BEGIN_GROUND(self);
        self->xa90_ = 0;
    }
    if (gState->mWeapon == 1 && self->mBody.mMotion->mLayers[1].mNumber == -1) {
        SnakeSetMotionFile(self, kWalkMotions);
        SnakeSetHighMotion(self, 1, 12, 0x1FFE);
    }
    fn_7F02407C(&self->mControl, 248.0f);
    fn_7F2BED80();
    SnakeSharedSet(0x100000000000000ULL);
    SnakeOwnClear(0x20);
    SnakeOwnClear(0x10000100000ULL);
    lbl_80580C2C |= kFlag10;
    fn_7F2BC510(self);
    fn_7F110BF4(self->mBody.mMotion, 10.0f);
    self->mControl.mStep.y = -32.0f;
    if (time != 0 && !(self->mControl.mOnGround & 1)) {
        self->xa74_++;
    } else if (self->xa74_ > 0) {
        self->xa74_--;
    }
    if (SnakeSharedHas(1)) {
        GO_ON(self, SwimStandAct, kKindWalks);
    } else {
        fn_7F2BC4D8();
        if (self->mControl.mOnGround == 1 && (self->mPad->mButtons & kPadDirections)) {
            if (IS_AT_WALL) {
                self->xb68_ = -1;
                if (lbl_80580B64->mStickPush > 190) {
                    self->xa70_ += 2;
                } else {
                    self->xa70_++;
                }
                if (self->xa70_ >= 12) {
                    self->xb50_ = self->mPad->mButtons & kPadDirections;
                    SnakeBeginAct(self, fn_7F2A4F34);
                    return;
                }
            } else {
                if (lbl_80580B64->mGoalYaw < 0) {
                    return;
                }
                yaw = self->mControl.mTurn.y;
                if (AngleWay(yaw, lbl_80580B64->mGoalYaw) != 0) {
                    yaw = AngleNear(yaw, lbl_80580B64->mGoalYaw);
                    self->mControl.mTurn.y = EaseStep(yaw, lbl_80580B64->mGoalYaw, 0x20);
                }
            }
        } else {
            SnakeBeginAct(self, SwimStandAct);
        }
    }
    SnakeSetMotionFile(self, kWalkMotions);
    if (gState->mWeapon != 0) {
        SnakeTakeButtons(self);
    }
}
