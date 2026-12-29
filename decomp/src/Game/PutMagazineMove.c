#include "Engine/System.h"
#include "Game/PutMagazine.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Sdk/MTX.h"

/* How magazines (PutMagazine.h), their pages and the paper dust fly, fall and tip over. */

enum { kMostHalvings = 10 };

/* The roll swings around half a right angle, as a sheet that sails down: the farther away, the faster back. */
#define TUMBLE(sheet, n, k)                                                                          \
    n = (sheet)->mRollSpeed + (sheet)->mRoll;                                                        \
    n += 0x400;                                                                                      \
    k = kMostHalvings;                                                                               \
    while (n / 2 != 0 && --k >= 0) {                                                                 \
        n /= 2;                                                                                      \
    }                                                                                                \
    (sheet)->mRollSpeed -= n;                                                                        \
    (sheet)->mRoll = ((sheet)->mRoll + (sheet)->mRollSpeed) & 0xFFF;                                 \
    (sheet)->mRoll = (sheet)->mRoll > 0x800 ? (sheet)->mRoll - 0x1000 : (sheet)->mRoll;              \
    (sheet)->mYaw = ((sheet)->mYaw + (sheet)->mYawSpeed) & 0xFFF;                                    \
    (sheet)->mYaw = (sheet)->mYaw > 0x800 ? (sheet)->mYaw - 0x1000 : (sheet)->mYaw

INLINE void PointTurn(Vec4* to, const Matrix* by, Vec4* point) {
    NormalApply(to, by, point);
}

f32 MagazineBox(Magazine* magazine, const Matrix* matrix, Vec4* size, Vec4* middle) {
    s32 k;
    s32 i;
    ObjectPart* part = magazine->mObject->mParts;
    Vec4 at;
    Vec4 min;
    Vec4 max;

    PSMTX44Copy(matrix, &magazine->mObject->mParts[0].mMatrix);
    MagazinePlaceParts(magazine);
    min.x = min.y = min.z = 60000.0f;
    max.x = max.y = max.z = -60000.0f;
    for (i = 2; --i >= 0; part++) {
        for (k = 8; --k >= 0;) {
            at.x = k & 1 ? part->mModel->mMax.x : part->mModel->mMin.x;
            at.y = k & 2 ? part->mModel->mMax.y : part->mModel->mMin.y;
            at.z = k & 4 ? part->mModel->mMax.z : part->mModel->mMin.z;
            PointTurn(&at, &part->mMatrix, &at);
            BoxExtend(&min, &max, &at);
        }
    }
    PSVEC4Subtract(&max, &min, size);
    PSVEC4Scale(size, size, 0.5f);
    PSVEC4Add(&max, &min, middle);
    PSVEC4Scale(middle, middle, 0.5f);
    return -min.y;
}

/* One frame of a sheet that falls; magazine: or NULL for dust. 1: it has met something. */
static s32 SheetFall(PutMagazines* self, Matrix* matrix, LooseSheet* sheet, Magazine* magazine, f32 fall) {
    Vec4 size = { 5.0f, 5.0f, 5.0f, 0.0f };
    Vec4 push;
    s32 hasHit = 0;
    s32 n, k;

    MatrixTurnZY(matrix, &kIdentity, sheet->mRoll, sheet->mYaw);
    if (magazine != NULL) {
        MagazineBox(magazine, matrix, &size, &push);
    } else {
        PSVEC4Scale(&matrix->mRow[0], &push, ((sheet->mRollSpeed + 0x400) & 0x7FF) / 32.0f);
        if (sheet->mSpeed.y < 0.0f && push.y > 0.0f) {
            push.y = -push.y;
        }
        PSVEC4Add(&sheet->mSpeed, &push, &sheet->mSpeed);
        PSVEC4Scale(&sheet->mSpeed, &sheet->mSpeed, 0.5f);
    }
    sheet->mSpeed.y -= fall;
    PSVEC4Scale(&sheet->mSpeed, &sheet->mSpeed, 0.85f);
    switch (fn_7F32A51C(self->mBoxes, &sheet->mPlace, &sheet->mSpeed, &lbl_7F48A658, &size)) {
    case 2:
        sheet->mSpeed.y = sheet->mSpeed.y >= 0.0f ? -2.0f : sheet->mSpeed.y;
        sheet->mPlace.y += sheet->mSpeed.y;
        break;
    case 1:
    case 3:
        hasHit = 1;
    case 0:
        TUMBLE(sheet, n, k);
        PSVEC4Add(&sheet->mPlace, &sheet->mSpeed, &sheet->mPlace);
        break;
    }
    MatrixMoveBy(matrix, &sheet->mPlace);
    return hasHit;
}

/* The same through walls and floors. */
static s32 SheetFly(PutMagazines* self, Matrix* matrix, LooseSheet* sheet, Magazine* magazine, f32 fall) {
    s32 n, k;

    TUMBLE(sheet, n, k);
    MatrixTurnZY(matrix, &kIdentity, sheet->mRoll, sheet->mYaw);
    sheet->mSpeed.y -= fall;
    PSVEC4Scale(&sheet->mSpeed, &sheet->mSpeed, 0.85f);
    PSVEC4Add(&sheet->mPlace, &sheet->mSpeed, &sheet->mPlace);
    MatrixMoveBy(matrix, &sheet->mPlace);
    return 0;
}

/* One frame of a sheet that is on the floor and tips over until it lies flat; 1: it does. fall isn't used. */
static s32 SheetTip(PutMagazines* self, Matrix* matrix, LooseSheet* sheet, Magazine* magazine, f32 fall) {
    Vec4 middle;
    Vec4 size = { 5.0f, 5.0f, 5.0f, 0.0f };
    s32 next;
    s32 isFlat;

    next = sheet->mRoll + (sheet->mRollSpeed += (sheet->mRoll > 0 ? 10 : -10) * (sheet->mRoll / 0x400 != 0 ? -1 : 1));
    if ((next / 0x400 == 0 && sheet->mRoll / 0x400 != 0) || (next / 0x400 != 0 && sheet->mRoll / 0x400 == 0)) {
        next = next > 0 ? 0x400 : -0x400;
        isFlat = 1;
    } else {
        isFlat = 0;
    }
    sheet->mRoll = next & 0xFFF;
    sheet->mRoll = sheet->mRoll > 0x800 ? sheet->mRoll - 0x1000 : sheet->mRoll;
    sheet->mSpeed.y = -300.0f;
    MatrixTurnZY(matrix, &kIdentity, sheet->mRoll, sheet->mYaw);
    if (magazine != NULL) {
        MagazineBox(magazine, matrix, &size, &middle);
    }
    if (fn_7F32A51C(self->mBoxes, &sheet->mPlace, &sheet->mSpeed, &lbl_7F48A658, &size) == 0) {
        PSVEC4Add(&sheet->mPlace, &sheet->mSpeed, &sheet->mPlace);
    }
    MatrixMoveBy(matrix, &sheet->mPlace);
    return isFlat;
}

void MagazineDustUpdate(PutMagazines* self) {
    s32 i;
    s32 moving = 0;
    Dust* dust = self->mDust;
    s32 count;

    for (i = kDust; --i >= 0; dust++) {
        switch (dust->mSheet.mState) {
        case kDustFalls:
            if (SheetFall(self, &dust->mInstance->mMatrix, &dust->mSheet, NULL, 2.0f) == 1) {
                dust->mSheet.mState = kDustTips;
            }
            break;
        case kDustTips:
            if (SheetTip(self, &dust->mInstance->mMatrix, &dust->mSheet, NULL, 2.0f) != 0) {
                dust->mSheet.mState = kSheetRests;
            }
            break;
        }
        moving += dust->mSheet.mState;
        fn_7F33C120(&dust->mInstance->mMatrix, 2);
    }
    if (moving == 0) {
        self->mDustNext |= kNothingMoves;
    } else {
        count = self->mCount & 0xFF;
        for (i = 0; i < count; i++) {
            if (self->mMagazines[i].mObject != NULL) {
                ObjectMakeBox(self->mMagazines[i].mObject);
            }
        }
    }
}

static void MagazineDustStart(PutMagazines* self, s32 count, Vec4* at, Vec4* speed, f32 spread, f32 up) {
    Vec4 way;                       /* its w is never set */
    Dust* dust;

    self->mDustNext &= ~kNothingMoves;
    dust = &self->mDust[self->mDustNext];
    while (--count >= 0) {
        way.x = spread * RandomBothWays();
        way.y = spread * Random01() + up;
        way.z = spread * RandomBothWays();
        dust->mSheet.mRoll = Random() & 0xFFF;
        dust->mSheet.mYaw = Random() & 0xFFF;
        dust->mSheet.mRollSpeed = (Random() & 0xFF) - 0x80;
        dust->mSheet.mYawSpeed = (Random() & 0x40) - 0x20;
        dust->mSheet.mState = kDustFalls;
        PSVEC4Add(at, &way, &dust->mSheet.mPlace);
        PSVEC4Add(speed, &way, &dust->mSheet.mSpeed);
        if (++self->mDustNext >= kDust) {
            self->mDustNext = 0;
            dust -= kDust;
        }
        dust++;
    }
}

/* A page is one of two shapes when the cover is far open: it bends to the other one when it stands upright. */
#define BEND_START(page)                                                                \
    (page)->mMorph->mGoals[0] = 1.0f;                                                   \
    (page)->mMorph->mGoals[1] = 0.0f;                                                   \
    if ((page)->mMagazine->mOpenSpeed == 0.0f) {                                        \
        (page)->mMagazine->mOpenSpeed = 0.0000001f;                                     \
    }                                                                                   \
    (page)->mMorph->mFrames = 1 - (s32)(PI / 12.0f / (page)->mMagazine->mOpenSpeed)

#define BEND_BACK(page)               \
    (page)->mMorph->mGoals[0] = 0.0f; \
    (page)->mMorph->mGoals[1] = 1.0f; \
    (page)->mMorph->mFrames = 3

#define CLAMP(x, low, high) ((x) < (low) ? (low) : (x) > (high) ? ((high) > (low) ? (high) : (low)) : (x))

void MagazinePagesUpdate(PutMagazines* self) {
    s32 isMoving = 0;
    s32 i;
    MagazinePage* page = self->mPages;
    f32 most;

    for (i = kPages; --i >= 0; page++) {
        if (page->mTime < -10) {
            continue;
        }
        if (page->mTime == -10) {
            MagazinePageFree(page);
        } else if (page->mTime > 0) {
            if (page->mMorph->mFrames != 0) {
                MeshMorphUpdate(page->mMorph);
            }
            if (page->mTime == 5) {
                BEND_START(page);
                page->mMorph->mFrames = page->mMorph->mFrames > 4 ? 4 : page->mMorph->mFrames;
            } else if (page->mTime == 1) {
                page->mObject->mFlags |= 0x3000;
            } else if (page->mTime > 5) {
                if (page->mMagazine->mOpen >= PI / 6.0f && page->mMagazine->mOpen + page->mMagazine->mOpenSpeed < PI / 6.0f) {
                    BEND_START(page);
                } else if (page->mMagazine->mOpen < PI / 6.0f && page->mMagazine->mOpen + page->mMagazine->mOpenSpeed >= PI / 6.0f) {
                    BEND_BACK(page);
                }
            }
            page->mAngle += (page->mStep = (page->mMagazine->mOpen - page->mAngle) / page->mTime);
            most = page->mMagazine->mOpen - PI / 18.0f;
            page->mAngle = CLAMP(page->mAngle, 0.0f, most);
            MatrixTurnY(&kIdentity, &page->mObject->mMatrix, page->mAngle);
            PSMTX44Concat(&page->mObject->mMatrix, &page->mMagazine->mObject->mMatrix, &page->mObject->mMatrix);
        }
        page->mTime--;
        isMoving = 1;
    }
    if (isMoving == 0) {
        self->mPageFlags |= kNothingMoves;
    }
}

/* A page is turned with the cover. */
static void MagazinePageStart(PutMagazines* self, Magazine* magazine, s32 time) {
    s32 i = kPages;
    MagazinePage* page = self->mPages;

    while (page->mTime > 0 && --i > 0) {
        page++;
    }
    if (page->mObject == NULL) {
        if ((page->mObject = ObjectNew(self->mPageModel, 0x12, 0)) != NULL) {
            if ((page->mMorph = NewMeshMorph(page->mObject->mParts, &self->mPageShapes->mShapes[0].mShape, 3, self->mPageShapes->mCount,
                                             page->mObject->mModel, page->mObject)) != NULL) {
                ObjectSetLighting(page->mObject, &magazine->mLighting);
                ObjectShow(page->mObject);
                page->mObject->x14c_ |= 8;
                for (i = self->mPageShapes->mCount; --i >= 0;) {
                    page->mMorph->mShapes[i] = &self->mPageShapes->mShapes[i].mShape;
                    page->mMorph->mGoals[i] = 0.0f;
                }
            } else {
                ObjectFree(page->mObject);
                page->mObject = NULL;
            }
        }
    }
    if (page->mObject != NULL) {
        self->mPageFlags &= ~kNothingMoves;
        page->mObject->mFlags &= ~0x3000;
        page->mAngle = 0.0f;
        page->mStep = magazine->mOpen / time;
        page->mMagazine = magazine;
        page->mTime = time;
        page->mMorph->mGoals[0] = 1.0f;
        page->mMorph->mGoals[1] = 0.0f;
        page->mMorph->mFrames = 0;
        MeshMorphUpdate(page->mMorph);
        if (magazine->mOpen >= PI / 6.0f) {
            BEND_BACK(page);
        }
    }
}

void MagazinePlaceParts(Magazine* magazine) {
    Matrix matrix;
    f32 tilt = 0.0f;

    if (magazine->mSheet.mRoll > 0 && magazine->mOpen > PI / 2.0f) {
        tilt = PI / 72.0f;
    }
    MatrixTurnY(&kIdentity, &matrix, tilt);
    PSMTX44Concat(&matrix, &magazine->mObject->mMatrix, &matrix);
    PSMTX44Copy(&matrix, &magazine->mObject->mParts[0].mMatrix);
    MatrixTurnY(&kIdentity, &magazine->mObject->mParts[1].mMatrix, magazine->mOpen);
    PSMTX44Concat(&magazine->mObject->mParts[1].mMatrix, &matrix, &magazine->mObject->mParts[1].mMatrix);
}

/* The cover goes on, and comes back from both ends; every eighth frame a page is turned. */
#define COVER_SWING(self, magazine)                                          \
    if ((magazine->mOpen += magazine->mOpenSpeed) > PI / 6.0f && (gFrames & 7) == 0) {                 \
        MagazinePageStart(self, magazine, 20);                               \
    }                                                                        \
    if (magazine->mOpen > 160.0f * PI / 180.0f) {                            \
        magazine->mOpenSpeed *= -0.8f;                                       \
        magazine->mOpen = 160.0f * PI / 180.0f;                              \
    } else if (magazine->mOpen < PI / 12.0f) {                               \
        magazine->mOpenSpeed *= -0.8f;                                       \
        magazine->mOpen = PI / 12.0f;                                        \
    }

static Vec4 sDustSpeed = { 0.0f, 30.0f, 0.0f, 0.0f };

void MagazinesUpdate(PutMagazines* self) {
    Magazine* magazine = self->mMagazines;
    s32 left = self->mCount;
    s32 isMoving = 0;

    for (; --left >= 0; magazine++) {
        switch (magazine->mSheet.mState) {
        case kSheetRests:
        case kMagazineNew:
            continue;
        case kMagazineOpens:
            if (MagazineOpen(magazine) < 0) {
                magazine->mSheet.mState = kMagazineNew;
                continue;
            }
            if (self->mBoxesNumber == 1) {
                magazine->mSheet.mSpeed.z = 100.0f;
            } else {
                magazine->mSheet.mSpeed.x = 100.0f * self->mWay.x;
                magazine->mSheet.mSpeed.y = 100.0f * self->mWay.y;
                magazine->mSheet.mSpeed.z = 100.0f * self->mWay.z;
            }
            magazine->mSheet.mSpeed.y = 30.0f;
            magazine->mSheet.mRollSpeed = (Random() & 0xE0) - 0x80;
            magazine->mSheet.mYawSpeed = (Random() & 0xE0) - 0x80;
            magazine->mOpen = 0.0f;
            magazine->mOpenSpeed = PI / 9.0f;
            magazine->mSheet.mState = kMagazineFlies;
            break;
        case kMagazineDust:
            MagazineDustStart(magazine->mOwner, 10, &magazine->mSheet.mPlace, &sDustSpeed, 50.0f, 40.0f);
        default:
            magazine->mSheet.mState--;
            SheetFly(self, &magazine->mObject->mMatrix, &magazine->mSheet, magazine, 6.0f);
            COVER_SWING(self, magazine);
            break;
        case kMagazineFalls:
            if (SheetFall(self, &magazine->mObject->mMatrix, &magazine->mSheet, magazine, 6.0f) == 1) {
                if (self->mSpot.mValue & kSpotCalls) {
                    NoiseMake(6, &magazine->mSheet.mPlace, self->mMap);
                    self->mSpot.mPosition = magazine->mSheet.mPlace;
                    self->mSpot.mValue = 4;
                }
                magazine->mSheet.mState = kMagazineTips;
            }
            COVER_SWING(self, magazine);
            break;
        case kMagazineTips:
            if (SheetTip(self, &magazine->mObject->mMatrix, &magazine->mSheet, magazine, 6.0f) != 0) {
                if (magazine->mOpen + magazine->mOpenSpeed > PI / 2.0f) {
                    SoundPlayAt(0x234, &magazine->mSheet.mPlace, 1);
                } else {
                    SoundPlayAt(0x235, &magazine->mSheet.mPlace, 1);
                }
                magazine->mSheet.mState = kMagazineSettles;
                magazine->mObject->mMatrix.mRow[3].y += magazine->mHeight;
            }
        case kMagazineSettles:
            if (magazine->mSheet.mRoll > 0) {
                magazine->mOpen += (magazine->mOpenSpeed = (magazine->mOpen + magazine->mOpenSpeed > PI / 2.0f ? 175.0f * PI / 180.0f : 0.0f) - magazine->mOpen);
            } else {
                magazine->mOpen += (magazine->mOpenSpeed = 0.125f * ((magazine->mOpen + magazine->mOpenSpeed > PI / 2.0f ? PI : 0.0f) - magazine->mOpen));
            }
            if ((s32)(magazine->mOpenSpeed / (PI / 1800.0f)) == 0) {
                magazine->mSheet.mState = magazine->mSheet.mState - 1 == 0 ? 0 : 2;
            }
            break;
        }
        MagazinePlaceParts(magazine);
        fn_7F33BF50(&magazine->mSheet.mPlace, &magazine->mLighting, 0.6f, self->mMap);
        LightsAt(&magazine->mSheet.mPlace, &magazine->mLighting, &magazine->mObject->mLights);
        TargetSetMatrix(&magazine->mTargets[0], &magazine->mObject->mParts[0].mMatrix, self->mMap);
        TargetSetMatrix(&magazine->mTargets[1], &magazine->mObject->mParts[1].mMatrix, self->mMap);
        magazine->mObject->x14c_ |= 8;
        if (magazine->mWait > 0) {
            magazine->mWait--;
        }
        isMoving = 1;
    }
    if (isMoving == 0) {
        self->mCount |= kNothingMoves;
    }
}
