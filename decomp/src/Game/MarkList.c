#include "Game/MarkList.h"
#include "Sdk/MTX.h"

enum { kMarks = 16, kBoxes = 8 };

typedef struct Mark {
    void* mMark;                    /* 0x0 */
    void* mKey;                     /* 0x4 */
} Mark;

typedef struct MarkBox {
    Vec4 mLow;                      /* 0x00 */
    Vec4 mHigh;                     /* 0x10 */
} MarkBox;

static s32 sMarkCount;
static s32 sBoxCount;
static MarkBox sBoxes[kBoxes];
static Mark sMarks[kMarks];

void MarksClear(void) {
    sMarkCount = 0;
    sBoxCount = 0;
}

s32 MarkRemove(void* key) {
    s32 i;

    for (i = 0; i < sMarkCount; i++) {
        if (sMarks[i].mKey == key) {
            s32 left = --sMarkCount;

            for (; i < left; i++) {
                sMarks[i].mMark = sMarks[i + 1].mMark;
                sMarks[i].mKey = sMarks[i + 1].mKey;
            }
            sMarks[i].mMark = NULL;
            sMarks[i].mKey = NULL;
            return left;
        }
    }
    return -1;
}

s32 MarkAdd(void* mark, void* key) {
    s32 i;

    if (sMarkCount >= kMarks) {
        return -1;
    }
    i = sMarkCount;
    while (--i >= 0) {
        if (sMarks[i].mKey == key) {
            return -1;
        }
    }
    sMarks[sMarkCount].mMark = mark;
    sMarks[sMarkCount].mKey = key;
    return ++sMarkCount;
}

s32 MarkBoxAt(const Vec4* at) {
    s32 i = sBoxCount;

    while (--i >= 0) {
        if (BoxHolds(at, &sBoxes[i].mLow, &sBoxes[i].mHigh)) {
            break;
        }
    }
    return i;
}
