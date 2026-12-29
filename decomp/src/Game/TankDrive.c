#include "Engine/Ease.h"
#include "Engine/Transform.h"
#include "Engine/Vector.h"
#include "Game/Camera.h"
#include "Game/Control.h"
#include "Game/Ground.h"
#include "Game/Tank.h"
#include "Game/TankCamera.h"
#include "Game/Walls.h"
#include "Runtime/String.h"
#include "Sdk/MTX.h"
#include "Sound/Playing.h"

/* The tank's driving: which way it speeds up, that it stays in the zones it knows, how it turns, and what it sounds like. */

#ifdef __MWERKS__
#define ABS(x) __abs(x)
#else
#define ABS(x) __builtin_abs(x)
#endif
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))


static void ControlFall(Control* control);

/* Between most and least, by how far the camera or Snake is, whoever is nearer; nothing beyond far. */
u8 VolumeByDistance(Vec4* at, s32 least, s32 most, s32 near, s32 far) {
    Vec4 way;
    Vec4* eye;
    s32 distance, other;
    u8 volume = 0;

    PSVEC4Subtract(at, &gSnakePosition, &way);
    distance = VecLength(&way);
    eye = &ViewGet(0)->mEye;
    PSVEC4Subtract(at, eye, &way);
    other = VecLength(&way);
    if (other < distance) {
        distance = other;
    }
    if (distance < far) {
        distance -= near;
        if (distance < 0) {
            volume = most;
        } else {
            other = most * (far - near - distance) / (far - near);
            if (other < 0) {
                other = 0;
            }
            volume = other;
        }
    }
    return MAX(least, volume);
}

/* Half a turn at most. */
#define WRAP(angle)            \
    if ((angle) < -0x800) {    \
        (angle) += 0x1000;     \
    }                          \
    if ((angle) > 0x800) {     \
        (angle) -= 0x1000;     \
    }

void TankDrive(Tank* self) {
    Vec4 push;
    Vec4 v;
    Vec4 at;
    Vec4 brake;
    Vec4 ahead;
    f32 heights[2];
    Angles angles;
    Angles way;
    s32 power;
    s32 change;
    u8 volume;
    s32 limit;
    s32 turn;
    s32 slow;
    s32 speed, length, share, i;
    MapZone* zone;
    MapZone* next;
    s32 found, level, sound;
    u32 count;
    u8 engine, drive;

    turn = 0;
    change = 0;
    self->mControl.mStep.x = 0.0f;
    self->mControl.mStep.z = 0.0f;
    limit = self->mSpeedLimit / 2;
    power = self->mPower;
    push.y = 0.0f;
    if (TankCameraIsBusy()) {
        return;
    }
    if (self->mMove == 7) {
        push.x = -(self->mControl.mPosition.x - self->mZoneGoal[0]) / 4.0f;
        push.z = -(self->mControl.mPosition.z - self->mZoneGoal[2]) / 4.0f;
    } else if (self->mMove == 8 || self->mMove == 9 || self->mMove == 10) {
        push.x = -(self->mControl.mPosition.x - self->mGoal[0]) / 4.0f;
        push.z = -(self->mControl.mPosition.z - self->mGoal[2]) / 4.0f;
    } else if (self->mMove == 11 || self->mMove == 12 || self->mMove == 13 || self->mMove == 14) {
        push.x = -(self->mControl.mPosition.x - self->mGoal[0]) / 4.0f;
        push.z = -(self->mControl.mPosition.z - self->mGoal[2]) / 4.0f;
    } else {
        push.x = -(self->mControl.mPosition.x - self->mSnake.x) / 4.0f;
        push.z = -(self->mControl.mPosition.z - self->mSnake.z) / 4.0f;
    }
    slow = power >> 2;
    speed = SqrtAbs(self->mVelocity.x / 4.0f * (self->mVelocity.x / 4.0f) + self->mVelocity.y / 4.0f * (self->mVelocity.y / 4.0f)
                    + self->mVelocity.z / 4.0f * (self->mVelocity.z / 4.0f));
    if (speed == 0) {
        memset(&brake, 0, sizeof(brake));
    } else {
        share = self->mBrake * 256 / (speed * 4);
        brake.x = self->mVelocity.x * share / 256.0f;
        brake.y = self->mVelocity.y * share / 256.0f;
        brake.z = self->mVelocity.z * share / 256.0f;
    }
    memset(&ahead, 0, sizeof(ahead));
    if (ABS((s32)self->mVelocity.x) + ABS((s32)self->mVelocity.z) != 0 && ABS((s32)brake.x) + ABS((s32)brake.z) != 0) {
        v = self->mVelocity;
        for (i = (ABS((s32)self->mVelocity.x) + ABS((s32)self->mVelocity.z)) / (ABS((s32)brake.x) + ABS((s32)brake.z)); i > 0; i--) {
            ahead.x += v.x / 256.0f;
            v.x -= brake.x;
            ahead.z += v.z / 256.0f;
            v.z -= brake.z;
        }
    }
    length = SqrtAbs(push.x * push.x + push.y * push.y + push.z * push.z);
    if (length != 0) {
        s32 scale = power * 256 / length;
        push.x = push.x * scale / 256.0f;
        push.y = push.y * scale / 256.0f;
        push.z = push.z * scale / 256.0f;
    }
    switch (self->mState) {
    case 6:
        self->mMove = 0;
        return;
    case 1:
    case 3:
    case 4:
    case 5:
        self->mMove = 0;
        break;
    case 2:
        if (self->mMove == 5) {
            if (self->mSpeed != 0) {
                self->mMove = 0;
            } else {                    /* turns one of its sides to Snake, the nearer one */
                memset(&push, 0, sizeof(push));
                memset(&self->mVelocity, 0, sizeof(self->mVelocity));
                angles.x = (self->mSnake.x - self->mControl.mPosition.x) / 4.0f;
                angles.y = (self->mSnake.y - self->mControl.mPosition.y) / 4.0f;
                angles.z = (self->mSnake.z - self->mControl.mPosition.z) / 4.0f;
                v.y = YawOf(angles.x, angles.z);
                angles.y = self->mControl.mRotation.y + 0x400;
                way.y = -(v.y - angles.y);
                WRAP(way.y)
                angles.y = self->mControl.mRotation.y - 0x400;
                angles.y = -(v.y - angles.y);
                WRAP(angles.y)
                if (ABS(angles.y) < ABS(way.y)) {
                    way.y = angles.y;
                }
                way.y = MAX(way.y, -power >> 4);
                way.y = MIN(way.y, power >> 4);
                turn = way.y;
                self->mControl.mTurn.y -= way.y;
                WRAP(self->mControl.mTurn.y)
            }
        } else if (self->mMove == 6) {
            if (self->mSpeed != 0) {
                self->mMove = 0;
            } else {
                memset(&push, 0, sizeof(push));
                memset(&self->mVelocity, 0, sizeof(self->mVelocity));
                angles.x = (self->mSnake.x - self->mControl.mPosition.x) / 4.0f;
                angles.y = (self->mSnake.y - self->mControl.mPosition.y) / 4.0f;
                angles.z = (self->mSnake.z - self->mControl.mPosition.z) / 4.0f;
                v.y = YawOf(angles.x, angles.z);
                angles.y = self->mControl.mRotation.y + self->mTurretYaw + 682;
                way.y = -(v.y - angles.y);
                WRAP(way.y)
                way.y = MAX(way.y, -power >> 4);
                way.y = MIN(way.y, power >> 4);
                way.y >>= 1;
                turn = way.y;
                self->mControl.mTurn.y -= way.y;
                WRAP(self->mControl.mTurn.y)
            }
        } else if (self->mMove == 8 || self->mMove == 9 || self->mMove == 10 || self->mMove == 12 || self->mMove == 13
                   || self->mMove == 14) {
            if (length * 4 < 2000) {
                self->mMove = 0;
            }
        } else if (self->mMove == 11) {
            if (length * 4 < 2000) {
                memset(&push, 0, sizeof(push));
                memset(&self->mVelocity, 0, sizeof(self->mVelocity));
                angles.x = (self->mSnake.x - self->mControl.mPosition.x) / 4.0f;
                angles.y = (self->mSnake.y - self->mControl.mPosition.y) / 4.0f;
                angles.z = (self->mSnake.z - self->mControl.mPosition.z) / 4.0f;
                v.y = YawOf(angles.x, angles.z);
                angles.y = self->mControl.mRotation.y;
                way.y = -(v.y - 1024.0f - angles.y);
                WRAP(way.y)
                way.y = MAX(way.y, -power >> 4);
                way.y = MIN(way.y, power >> 4);
                way.y >>= 1;
                turn = way.y;
                self->mControl.mTurn.y -= way.y;
                WRAP(self->mControl.mTurn.y)
            }
        } else if (self->mMove == 1) {
            self->mMove = 0;
        } else if (self->mMove == 2) {
            if (self->mSpeed > slow
                && push.x * self->mVelocity.x + push.y * self->mVelocity.y + push.z * self->mVelocity.z <= 0.0f) {
                self->mMove = 0;
            }
        }
        break;
    case 7:
        self->mMove = 2;
        memset(&angles, 0, sizeof(angles));
        angles.y = self->mControl.mTurn.y;
        TransformMake(&lbl_7F493220, &angles);
        at = lbl_7F493220;
        at.z = 0.0f;
        TransformPoints(&at, &at, 1);
        push.x = at.x;
        push.y = at.y;
        push.z = at.z;
        at.y = self->mControl.mTurn.y - YawOf(self->mVelocity.x / 10.0f, self->mVelocity.z / 10.0f);
        while (at.y < -2048.0f) {
            at.y += 4096.0f;
        }
        while (at.y > 2048.0f) {
            at.y -= 4096.0f;
        }
        fn_80011520(at.y);              /* not used */
        if (self->mMove != 0 && self->mSpeed > 0) {
            self->mMove = 0;
        }
        if (self->mMove != 0) {
            at = lbl_7F493220;
            at.z = SqrtAbs(self->mVelocity.x / 8.0f * (self->mVelocity.x / 8.0f) + self->mVelocity.y / 8.0f * (self->mVelocity.y / 8.0f)
                           + self->mVelocity.z / 8.0f * (self->mVelocity.z / 8.0f));
            TransformPoints(&at, &at, 1);
            self->mVelocity.x = 8.0f * at.x;
            self->mVelocity.y = 8.0f * at.y;
            self->mVelocity.z = 8.0f * at.z;
        }
        break;
    }
    if (self->mMove == 0) {
        if (self->mSpeed <= slow) {
            memset(&push, 0, sizeof(push));
            memset(&self->mVelocity, 0, sizeof(self->mVelocity));
        } else {
            push.x = -brake.x;
            push.y = -brake.y;
            push.z = -brake.z;
        }
    } else {
        if (self->mMove == 3) {
            push.x *= -1.0f;
            push.y *= -1.0f;
            push.z *= -1.0f;
        }
        at = self->mControl.mPosition;
        at.x += ahead.x;
        at.z += ahead.z;
        found = fn_7F106A30(self->mControl.mMap, &at, 1, 0);
        fn_7F106FC0(heights);
        if (found & 1) {
            at.y = (s16)heights[0];
        } else if (found & 2) {
            at.y = (s16)heights[1];
        } else {
            at.y = 0.0f;
        }
        at.y += 750.0f;
        zone = fn_7F033764(self->mControl.mMap,
                           PlaceZone(fn_7F1025F8(self->mControl.mMap, &at, fn_7F0337D4(self->mControl.mMap, 0xFF, 0xFF))));
        if (self->mMove != 7 && self->mMove != 8 && self->mMove != 9 && self->mMove != 10 && self->mMove != 11 && self->mMove != 12
            && self->mMove != 13 && self->mMove != 14) {
            memset(&way, 0, sizeof(way));
            if (self->mControl.mPosition.x <= zone->x + zone->mHalfX && self->mControl.mPosition.x >= zone->x - zone->mHalfX
                && (at.x > zone->x + zone->mHalfX || at.x < zone->x - zone->mHalfX)) {
                way.x = push.x;
                push.x = -brake.x;
            }
            if (self->mControl.mPosition.z <= zone->z + zone->mHalfZ && self->mControl.mPosition.z >= zone->z - zone->mHalfZ
                && (at.z > zone->z + zone->mHalfZ || at.z < zone->z - zone->mHalfZ)) {
                way.z = push.z;
                push.z = -brake.z;
            }
            push.x += way.z;
            push.z += way.x;
        }
    }
    self->mVelocity.x += push.x;
    self->mVelocity.y += push.y;
    self->mVelocity.z += push.z;
    speed = SqrtAbs(self->mVelocity.x / 4.0f * (self->mVelocity.x / 4.0f) + self->mVelocity.y / 4.0f * (self->mVelocity.y / 4.0f)
                    + self->mVelocity.z / 4.0f * (self->mVelocity.z / 4.0f));
    if (speed == 0) {
        speed = 1;
    }
    share = limit * 256 / (speed * 4);
    if (share < 256) {
        self->mVelocity.x = self->mVelocity.x * share / 256.0f;
        self->mVelocity.y = self->mVelocity.y * share / 256.0f;
        self->mVelocity.z = self->mVelocity.z * share / 256.0f;
    }
    at = self->mControl.mPosition;
    at.x += self->mVelocity.x / 256.0f;
    at.y += 500.0f;
    at.z += self->mVelocity.z / 256.0f;
    zone = fn_7F033764(self->mControl.mMap,
                       PlaceZone(fn_7F1025F8(self->mControl.mMap, &at, fn_7F0337D4(self->mControl.mMap, 0xFF, 0xFF))));
    if (self->mMove == 3) {
        if (self->mControl.mPosition.x <= zone->x + zone->mHalfX && self->mControl.mPosition.x >= zone->x - zone->mHalfX
            && (at.x > zone->x + zone->mHalfX || at.x < zone->x - zone->mHalfX)
            && self->mControl.mPosition.z <= zone->z + zone->mHalfZ && self->mControl.mPosition.z >= zone->z - zone->mHalfZ
            && (at.z > zone->z + zone->mHalfZ || at.z < zone->z - zone->mHalfZ)) {
            self->mMove = 7;
            for (count = 0; count < 6 && zone->mNext[count] != 0xFF; count++) {
            }
            next = fn_7F033764(self->mControl.mMap, zone->mNext[RandomUnsigned(0x1000) % (s32)count]);
            self->mZoneGoal[0] = next->x;
            self->mZoneGoal[1] = next->y;
            self->mZoneGoal[2] = next->z;
        }
    } else if (self->mMove == 7) {
        if (self->mControl.mPosition.x >= self->mZoneGoal[0] - 500 && self->mControl.mPosition.x <= self->mZoneGoal[0] + 500
            && self->mControl.mPosition.z >= self->mZoneGoal[2] - 500 && self->mControl.mPosition.z <= self->mZoneGoal[2] + 500) {
            self->mMove = 0;
        }
    }
    way.x = MIN(at.x, zone->x + zone->mHalfX);
    way.x = MAX(way.x, zone->x - zone->mHalfX);
    way.z = MIN(at.z, zone->z + zone->mHalfZ);
    way.z = MAX(way.z, zone->z - zone->mHalfZ);
    if (way.x != (s16)at.x) {
        self->mVelocity.x = 0.0f;
    }
    if (way.z != (s16)at.z) {
        self->mVelocity.z = 0.0f;
    }
    if (self->mState == 2) {
        if (way.x - self->mControl.mPosition.x != 0.0f || way.z - self->mControl.mPosition.z != 0.0f) {
            found = YawOf(way.x - self->mControl.mPosition.x, way.z - self->mControl.mPosition.z);
            self->mControl.mTurn.y = EaseStep(AngleNear(self->mControl.mTurn.y, found), found, power >> 5);
        }
    }
    way.x = way.x - self->mControl.mPosition.x;
    way.z = way.z - self->mControl.mPosition.z;
    self->mControl.mStep.x = way.x / 2;
    self->mControl.mStep.z = way.z / 2;
    speed = SqrtAbs(way.x * way.x + way.z * way.z);
    if ((self->mSpeed <= 0 && speed > 0) || (self->mSpeed > 0 && speed <= 0) || (self->mMove == 0 && self->mMoveBefore != 0)) {
        self->mTiltTime = 15;
    }
    if (self->mTurn == 0 && turn != 0) {
        change = 1;
    } else if (self->mTurn != 0 && turn == 0) {
        change = 2;
    }
    self->mTurn = turn;
    if (self->mSpeed == 0 && speed != 0) {
        change = 1;
    } else if (self->mSpeed != 0 && speed == 0) {
        change = 2;
    }
    self->mSpeed = speed;
    if (self->mSpeed > 0 || self->mMove != self->mMoveBefore) {
        self->mStillTime = 0;
    } else {
        self->mStillTime++;
    }
    if (self->mTrackSound != 0) {
        drive = VolumeByDistance(&self->mControl.mPosition, 50, 90, 9000, 14000);
        level = fn_80052050(drive);
        fn_800510DC(self->mTrackSound, &self->mControl.mPosition);
        fn_800506B8(self->mTrackSound, level, 2);
        if (self->mTrackNoise != 0) {
            if (self->mTrackNoise - 4 > 5) {
                self->mTrackSound = fn_80050158(fn_8004F994(0x5F8, 0, 0, 0, 0), 0, &self->mControl.mPosition, 1, 0, 0);
            } else {
                self->mTrackSound = fn_80050158(fn_8004F994(0x5F9, 0, 0, 0, 0), 0, &self->mControl.mPosition, 1, 0, 0);
            }
        }
    }
    if (self->mEngineSound != 0) {
        drive = VolumeByDistance(&self->mControl.mPosition, 30, 99, 6000, 42000);
        engine = VolumeByDistance(&self->mControl.mPosition, 50, 99, 6000, 28000);
        if (self->mDriveVolume < 0.25f) {
            self->mDriveVolume = 0.25f;
        }
        if (self->mDriveSound != 0) {
            volume = drive * self->mDriveVolume;
        }
        sound = fn_80052050(engine);
        fn_800510DC(self->mEngineSound, &self->mControl.mPosition);
        fn_800506B8(self->mEngineSound, sound, 2);
        level = fn_80052050(volume);
        fn_800510DC(self->mDriveSound, &self->mControl.mPosition);
        fn_800506B8(self->mDriveSound, level, 2);
    }
    switch (change) {
    case 0:
        if (self->xeb0_ <= 1 && (self->mSpeed != 0 || self->mTurn != 0)) {
            /* Not used: only the second sum is left in the game, without its result. The first one and the limits are guesses. */
            if (self->mTurn != 0) {
                level = self->mTurn * 2;
                level = MIN(level, 63);
            } else {
                level = 2.0f * (power - SqrtAbs(push.x * push.x + push.z * push.z));
                level = MIN(level, 63);
            }
        }
        break;
    case 1:
    case 2:
        self->xeb0_ = 6;
        break;
    }
    ControlFall(&self->mControl);
}

static void ControlFall(Control* control) {
    if (control->mOnGround & 1) {
        control->mStep.y = 0.0f;
    }
    control->mStep.y -= 16.0f;
}

/* Three small ones of Game/Ground.h's header, as functions of whichever file came first: they serve the whole module. */
MapZone* fn_7F033764(s32 bit, s32 zone) {
    return &fn_7F03379C(bit)->mZones[zone];
}

Ground* fn_7F03379C(s32 bit) {
    s32 map = fn_7F024358(bit);

    return &gMaps->mGrounds[map];
}

s32 fn_7F0337D4(s32 bit, s32 zone1, s32 zone2) {
    s32 map = fn_7F024358(bit);

    if (zone2 < zone1) {
        s32 other = zone1;

        zone1 = zone2;
        zone2 = other;
    }
    return (zone1 & 0xFF) | (zone2 & 0xFF) << 8 | map << 16;
}
