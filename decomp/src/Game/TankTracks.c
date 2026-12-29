#include "Engine/Matrix.h"
#include "Engine/ObjectDraw.h"
#include "Engine/System.h"
#include "Engine/Texture.h"
#include "Engine/Transform.h"
#include "Game/Effects.h"
#include "Game/Ground.h"
#include "Game/Tank.h"
#include "Game/Walls.h"
#include "Runtime/String.h"
#include "Sound/Playing.h"

/* The tank's tracks: how fast they turn, how their links follow the ground, their dust and noise. */


static s32 sFirstLink = 2;
static s32 sLastLink = 16;

/* TextureArchiveTpl, without the archives that are shared */
static TPLFile* OwnArchiveTpl(s32 name) {
    TextureArchive** at = gTextureArchives;
    s32 count = gTextureArchiveCount;
    s32 i;

    for (i = 0; i < count; i++, at++) {
        if (!((*at)->mFile->mFlags & kTextureFileShared) && (s32)(*at)->mName == name) {
            return (*at)->mTpl;
        }
    }
    return NULL;
}

/* Pictures 512 wide repeat sideways: they are the tracks' and move. */
void ObjectWrapTextures(Object** object) {
    Object* it = *object;
    s32 i;
    ModelPart* model;
    s32 k;
    ModelMesh* mesh;
    TPLFile* tpl;
    TPLImage* image;
    u32 second, third, first;

    for (i = 0; i < it->mPartCount; i++) {
        model = it->mParts[i].mModel;
        for (k = 0; k < model->mMeshCount; k++) {
            mesh = &model->mMeshes[k];
            second = mesh->mTextures[1]->mIndex;
            third = mesh->mTextures[2]->mIndex;
            first = mesh->mTextures[0]->mIndex;
            tpl = OwnArchiveTpl(it->mModel->mTextureSet);
            image = TPLGet(tpl, second)->mImage;
            if (image->mWidth == 512) {
                image->mWrapS = 1;
            }
            image = TPLGet(tpl, third)->mImage;
            if (image->mWidth == 512) {
                image->mWrapS = 1;
            }
            image = TPLGet(tpl, first)->mImage;
            if (image->mWidth == 512) {
                image->mWrapS = 1;
            }
        }
    }
}

/* Bends one track: each link goes a quarter of the way to the ground under it. */
static void TankTrackBend(Tank* self, Body* track, Vec* sway, Vec* links) {
    Matrix back;
    Vec4 at, below;
    f32 x, y, z, toX, toY, toZ;
    s32 i;

    MatrixInvert(&track[0].mObject->mMatrix, &back);
    for (i = 2; i < kTankLinks; i++) {
        x = track[0].mObject->mParts[i].x120_.x;
        y = track[0].mObject->mParts[i].x120_.y;
        z = track[0].mObject->mParts[i].x120_.z;
        track[0].mObject->mParts[i].x120_.x -= sway[i].x;
        track[0].mObject->mParts[i].x120_.y -= sway[i].y;
        track[0].mObject->mParts[i].x120_.z -= sway[i].z;
        track[1].mObject->mParts[i].x120_.x -= sway[i].x;
        track[1].mObject->mParts[i].x120_.y -= sway[i].y;
        track[1].mObject->mParts[i].x120_.z -= sway[i].z;
        at = track[0].mObject->mParts[i].x120_;
        TransformSet(&track[0].mObject->mMatrix);
        TransformPoints(&track[0].mObject->mParts[i].x120_, &at, 1);
        below = at;
        at.y += 300.0f;
        below.y -= 300.0f;
        links[i] = *(Vec*)&at;
        if (fn_7F10B744(self->mControl.mMap, &at, &below, 3, 0xF3FFF0, 0x1000000)) {
            fn_7F10B7C4(&below);
            TransformSet(&back);
            below.y += 100.0f;
            links[i] = *(Vec*)&below;
            TransformPoints(&below, &at, 1);
        } else {
            at = track[0].mObject->mParts[i].x120_;
        }
        toX = (at.x - x) / 4.0f + x;
        toY = (at.y - y) / 4.0f + y;
        toZ = (at.z - z) / 4.0f + z;
        sway[i].x = toX - track[0].mObject->mParts[i].x120_.x;
        sway[i].y = toY - track[0].mObject->mParts[i].x120_.y;
        sway[i].z = toZ - track[0].mObject->mParts[i].x120_.z;
        if (sway[i].y > 200.0f) {
            sway[i].y = 200.0f;
        }
        if (sway[i].y < -200.0f) {
            sway[i].y = -200.0f;
        }
        track[1].mObject->mParts[i].x120_.x += sway[i].x;
        track[1].mObject->mParts[i].x120_.y += sway[i].y;
        track[1].mObject->mParts[i].x120_.z += sway[i].z;
        track[0].mObject->mParts[i].x120_.x += sway[i].x;
        track[0].mObject->mParts[i].x120_.y += sway[i].y;
        track[0].mObject->mParts[i].x120_.z += sway[i].z;
    }
}

static void TankTrackDust(Tank* self, Vec* link) {
    Vec4 at;
    s32 noise = self->mTrackNoise - 4;
    s32 random = rand();

    at.x = link->x;
    at.y = link->y += 300.0f;
    at.z = link->z;
    if (noise > 5 && random % 7 == 0) {
        fn_7F23ADAC(&at, 0, 5000, 7500, 5000, 0, 9, 9);
    } else if (noise > 2 && random % 15 == 0) {
        fn_7F23ADAC(&at, 0, 5000, 7500, 5000, 0, 9, 9);
    } else {
        NewTrackDust(&at, 256.0f);
    }
}

static void TankTrackLittleDust(Tank* self, Vec* link) {
    Vec4 at;

    at.x = link->x;
    at.y = link->y;
    at.z = link->z;
    NewTrackDust(&at, 512.0f);
}

#ifdef __MWERKS__
#define ABS(x) __abs(x)
#else
#define ABS(x) __builtin_abs(x)
#endif

void TankTracksUpdate(Tank* self) {
    s16 way[4];
    Vec4 at;
    Angles d;
    f32 ahead, length;
    s32 steps;
    s32 noise = 2;
    s32 range = self->mSpeedMax - self->mPowerMin;
    f32 volume;

    if (range > 0) {
        noise = (self->mSpeedMax - self->mPower) * 5 / range + 2;
    }
    self->mLeftTurn = -(self->mLeftWay * (self->mSpeed + self->mTurn * 10)) / 5;
    self->mRightTurn = -(self->mRightWay * (self->mSpeed + self->mTurn * 10)) / 5;
    volume = (f32)(self->mSpeed + 10.0 * fn_7F030A40(self->mTurn)) / 75.0f;
    if (volume > 1.0f) {
        volume = 1.0f;
    }
    if (volume < self->mDriveVolume) {
        self->mDriveVolume -= 0.05f;
    } else {
        self->mDriveVolume = volume;
    }
    ObjectScrollTexture(self->mLeft[0].mObject, self->mLeftTurn, 0);
    ObjectScrollTexture(self->mRight[0].mObject, self->mRightTurn, 0);
    TankTrackBend(self, self->mLeft, self->mLeftSway, self->mLeftLinks);
    TankTrackBend(self, self->mRight, self->mRightSway, self->mRightLinks);
    if (gFrames % 2 == 0) {
        if (self->mLeftTurn > 2) {
            TankTrackLittleDust(self, &self->mLeftLinks[sLastLink]);
        }
        if (self->mRightTurn > 2) {
            TankTrackLittleDust(self, &self->mRightLinks[sLastLink]);
        }
        if (self->mLeftTurn < -2) {
            TankTrackLittleDust(self, &self->mLeftLinks[sFirstLink]);
        }
        if (self->mRightTurn < -2) {
            TankTrackLittleDust(self, &self->mRightLinks[sFirstLink]);
        }
    }
    if (gFrames % 4 == 0) {
        TransformMake(&self->mControl.mPosition, &self->mControl.mTurn);
        *(Angles*)way = self->mControl.mTurn;
        while (((Angles*)way)->y < -0x800) {
            way[1] += 0x1000;
        }
        while (way[1] > 0x800) {
            way[1] -= 0x1000;
        }
        if (self->mLeftTurn > 2) {
            self->mLeftDirection = 0x10;
        } else if (self->mLeftTurn < -2) {
            self->mLeftDirection = 0x20;
        }
        if (self->mRightTurn > 2) {
            self->mRightDirection = 0x10;
        } else if (self->mRightTurn < -2) {
            self->mRightDirection = 0x20;
        }
        at = lbl_7F493220;
        at.x = (self->mLeft[0].mObject->mParts[0].mModel->mMax.x - self->mLeft[0].mObject->mParts[0].mModel->mMin.x) / 2.0f
            + self->mLeft[0].mObject->mParts[0].mModel->mMin.x;
        TransformPoints(&at, &at, 1);
        if (self->mIsFirst == 1) {
            self->mLeftPlace = at;
        }
        d.x = at.x - self->mLeftPlace.x;
        d.y = at.y - self->mLeftPlace.y;
        d.z = at.z - self->mLeftPlace.z;
        ahead = 0x400 - ABS(YawOf(d.x, d.z) - way[1]);
        length = SqrtAbs(d.x * d.x + d.y * d.y + d.z * d.z);
        steps = length * ahead / 1024.0f;
        if (ABS(steps) >= self->mLinkLength) {
            *(Angles*)way = self->mControl.mRotation;
            if (steps > 0) {
                if (self->mLeftWay != 1 && self->mLeftTime == 0) {
                    self->mLeftTime = 6;
                }
                self->mLeftWay = 1;
            } else {
                if (self->mLeftWay != -1 && self->mLeftTime == 0) {
                    self->mLeftTime = 6;
                }
                self->mLeftWay = -1;
            }
            TankTrackDust(self, &self->mLeftLinks[rand() % 7 * 2 + 2]);
            self->mLeftFrame += self->mLeftWay;
            if (self->mLeftFrame < 0) {
                self->mLeftFrame = 1;
            }
            if (self->mLeftFrame > 1) {
                self->mLeftFrame = 0;
            }
            self->mLeftPlace = at;
        }
    } else {
        at = lbl_7F493220;
        at.x = (self->mRight[0].mObject->mParts[0].mModel->mMax.x - self->mRight[0].mObject->mParts[0].mModel->mMin.x) / 2.0f
            + self->mRight[0].mObject->mParts[0].mModel->mMin.x;
        TransformMake(&self->mControl.mPosition, &self->mControl.mTurn);
        TransformPoints(&at, &at, 1);
        if (self->mIsFirst == 1) {
            self->mRightPlace = at;
        }
        d.x = at.x - self->mRightPlace.x;
        d.y = at.y - self->mRightPlace.y;
        d.z = at.z - self->mRightPlace.z;
        ahead = 0x400 - ABS(YawOf(d.x, d.z));
        length = SqrtAbs(d.x * d.x + d.y * d.y + d.z * d.z);
        steps = length * ahead / 1024.0f;
        if (ABS(steps) >= self->mLinkLength) {
            *(Angles*)way = self->mControl.mRotation;
            if (steps > 0) {
                if (self->mRightWay != 1 && self->mRightTime == 0) {
                    self->mRightTime = 6;
                }
                self->mRightWay = 1;
            } else {
                if (self->mRightWay != -1 && self->mRightTime == 0) {
                    self->mRightTime = 6;
                }
                self->mRightWay = -1;
            }
            TankTrackDust(self, &self->mRightLinks[rand() % 7 * 2 + 2]);
            self->mRightFrame += self->mLeftWay;        /* sic */
            if (self->mRightFrame < 0) {
                self->mRightFrame = 1;
            }
            if (self->mRightFrame > 1) {
                self->mRightFrame = 0;
            }
            self->mRightPlace = at;
        }
    }
    if (noise > 2 && (self->mLeftTurn != 0 || self->mRightTurn != 0)) {
        self->mTrackNoise = noise + 4;
    } else if (self->mTrackNoise != 0) {
        self->mTrackNoise--;
        if (self->mTrackNoise == 0) {
            fn_80051688(self->mTrackSound, 7, 0, 0);
            self->mTrackSound = 0;
        }
    }
}

/* Ten points under the tracks, as the tank sees them: 0 to 4 the left one's from front to back, 5 to 9 the right one's. inMiddle: under
 * the middle of the track, not under its inner edge. */
void TankTrackPoints(Body* left, Body* right, Vec4* points, u8 inMiddle) {
    s32 x;

    x = left->mObject->mParts[0].mModel->mMin.x;
    if (inMiddle == 1) {
        x = x + (left->mObject->mParts[0].mModel->mMax.x - left->mObject->mParts[0].mModel->mMin.x) / 2.0f;
    }
    points[0].x = x;
    points[0].y = left->mObject->mParts[0].mModel->mMin.y;
    points[0].z = 2.0f * left->mObject->mParts[0].mModel->mMax.z / 3.0f;
    points[1].x = x;
    points[1].y = left->mObject->mParts[0].mModel->mMin.y;
    points[1].z = left->mObject->mParts[0].mModel->mMax.z / 3.0f;
    points[2].x = x;
    points[2].y = left->mObject->mParts[0].mModel->mMin.y;
    points[2].z = 0.0f;
    points[3].x = x;
    points[3].y = left->mObject->mParts[0].mModel->mMin.y;
    points[3].z = left->mObject->mParts[0].mModel->mMin.z / 3.0f;
    points[4].x = x;
    points[4].y = left->mObject->mParts[0].mModel->mMin.y;
    points[4].z = 2.0f * left->mObject->mParts[0].mModel->mMin.z / 3.0f;
    x = right->mObject->mParts[0].mModel->mMax.x;
    if (inMiddle == 1) {
        x = x + (right->mObject->mParts[0].mModel->mMin.x - right->mObject->mParts[0].mModel->mMax.x) / 2.0f;
    }
    points[5].x = x;
    points[5].y = right->mObject->mParts[0].mModel->mMin.y;
    points[5].z = 2.0f * right->mObject->mParts[0].mModel->mMax.z / 3.0f;
    points[6].x = x;
    points[6].y = right->mObject->mParts[0].mModel->mMin.y;
    points[6].z = right->mObject->mParts[0].mModel->mMax.z / 3.0f;
    points[7].x = x;
    points[7].y = right->mObject->mParts[0].mModel->mMin.y;
    points[7].z = 0.0f;
    points[8].x = x;
    points[8].y = right->mObject->mParts[0].mModel->mMin.y;
    points[8].z = right->mObject->mParts[0].mModel->mMin.z / 3.0f;
    points[9].x = x;
    points[9].y = right->mObject->mParts[0].mModel->mMin.y;
    points[9].z = 2.0f * right->mObject->mParts[0].mModel->mMin.z / 3.0f;
}

/* fabs: a function of the compiler's math.h; this copy serves the whole module */
f64 fn_7F030A40(f64 x) {
#ifdef __MWERKS__
    return __fabs(x);
#else
    return __builtin_fabs(x);
#endif
}
