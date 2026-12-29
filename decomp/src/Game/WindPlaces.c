#include "Engine/Actor.h"
#include "Engine/Transform.h"
#include "Game/SmokePlume.h"
#include "Game/WindPlaces.h"
#include "Sdk/MTX.h"

/* The wind in the boxes of a stage. What made the boxes is not in the game any more: nothing sets the two pointers. */

typedef struct WindBox {
    Vec4 mLow;                      /* 0x00 */
    Vec4 mHigh;                     /* 0x10 */
    u8 x20_[8];
    Angles mWay;                    /* 0x28 */
    u8 x30_[4];
    f32 mStrength;                  /* 0x34 */
} WindBox;
CHECK_SIZEOF(WindBox, 0x38);

typedef struct WindPlaces {
    Actor mActor;                   /* 0x00 */
    u8 x30_[0xC];
    s32 mCount;                     /* 0x3C */
    WindBox mBoxes[1];              /* 0x40 */
} WindPlaces;
CHECK_OFFSETOF(WindPlaces, mBoxes, 0x40);

extern WindPlaces* lbl_8057F510;

s32 WindAt(const Vec4* at, Vec4* wind) {
    WindPlaces* places;
    s32 i;
    WindBox* box;

    if (lbl_8057F518 != NULL) {
        if (WindMovingAt(at, wind)) {
            return 1;
        }
    }
    places = lbl_8057F510;
    if (places != NULL) {
        box = places->mBoxes;
        for (i = 0; i < places->mCount; i++) {
            if (BoxHolds(at, &box->mLow, &box->mHigh)) {
                wind->x = 0.0f;
                wind->y = 0.0f;
                wind->z = 0.5f * (box->mStrength * (1.0f + Random01()));
                TransformMake(&lbl_7F493220, &box->mWay);
                TransformDirections(wind, wind, 1);
                return 1;
            }
            box++;
        }
    }
    wind->x = lbl_7F47ED28.x;
    wind->y = lbl_7F47ED28.y;
    wind->z = lbl_7F47ED28.z;
    return 0;
}

s32 WindStrengthAt(const Vec4* at, Vec4* wind) {
    WindPlaces* places;
    s32 i;
    WindBox* box;
    f32 strength;

    if (lbl_8057F518 != NULL) {
        if (WindMovingAt(at, wind)) {
            return 1;
        }
    }
    places = lbl_8057F510;
    if (places != NULL) {
        box = places->mBoxes;
        for (i = 0; i < places->mCount; i++) {
            if (BoxHolds(at, &box->mLow, &box->mHigh)) {
                wind->x = 0.0f;
                wind->y = 0.0f;
                strength = 0.5f * (box->mStrength * (1.0f + Random01()));
                wind->z = strength;
                TransformMake(&lbl_7F493220, &box->mWay);
                TransformDirections(wind, wind, 1);
                return strength;
            }
            box++;
        }
    }
    wind->x = lbl_7F47ED28.x;
    wind->y = lbl_7F47ED28.y;
    wind->z = lbl_7F47ED28.z;
    return lbl_80575900;
}
