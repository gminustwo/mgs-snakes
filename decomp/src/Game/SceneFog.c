#include "Engine/System.h"
#include "Engine/View.h"
#include "Game/SceneTasks.h"

/* Lets a cutscene change the fog's color and its range little by little. There is only one. */

typedef struct SceneFog {
    Actor mActor;                   /* 0x00 */
    u32 mFrom;                      /* 0x30  colors: red in the lowest byte */
    u32 mTo;                        /* 0x34 */
    s32 mColorTime;                 /* 0x38  300 a second */
    s32 mColorLength;               /* 0x3C */
    f32 mStartFrom, mStartTo;       /* 0x40 */
    f32 mEndFrom, mEndTo;           /* 0x48 */
    s32 mRangeTime;                 /* 0x50 */
    s32 mRangeLength;               /* 0x54 */
    s32 mFlags;                     /* 0x58  kFog... */
} SceneFog;
CHECK_SIZEOF(SceneFog, 0x5C);

enum { kFogColorMoves = 1, kFogRangeMoves = 2 };

static SceneFog* sFog;                                  /* 8057F870 */
static f32 sFogStart;                                   /* 8057F874  these: what it set last */
static u8 sFogColor[3] = {0x80, 0x80, 0x80};            /* 7F482B20 */
static f32 sFogEnd = 1000.0f;                           /* 7F482B24 */

static f32 Between(f32 from, f32 to, f32 time, f32 length);
static u32 ColorMix(u32 from, u32 goal, f32 time, f32 length);

/* The times: 0 is taken for 1, -1 leaves the color or the range as it is. */
static void SceneFogStart(SceneFog* self, u32 from, u32 to, s32 colorLength, f32 startFrom, f32 startTo, f32 endFrom, f32 endTo,
                          s32 rangeLength) {
    if (colorLength == 0) {
        colorLength = 1;
    }
    if (colorLength > 0) {
        self->mColorLength = colorLength;
        self->mColorTime = 0;
        self->mFrom = from;
        self->mTo = to;
        self->mFlags |= kFogColorMoves;
    }
    if (rangeLength == 0) {
        rangeLength = 1;
    }
    if (rangeLength > 0) {
        self->mRangeLength = rangeLength;
        self->mRangeTime = 0;
        self->mStartFrom = startFrom;
        self->mStartTo = startTo;
        self->mEndFrom = endFrom;
        self->mEndTo = endTo;
        self->mFlags |= kFogRangeMoves;
    }
}

static void SceneFogUpdate(SceneFog* self) {
    if (self->mFlags & kFogColorMoves) {
        u32 color;

        self->mColorTime += (gFrameTicks + 1) * 5;
        if (self->mColorTime > self->mColorLength) {
            self->mColorTime = self->mColorLength;
            self->mFlags &= ~kFogColorMoves;
        }
        color = ColorMix(self->mFrom, self->mTo, self->mColorTime, self->mColorLength);
        sFogColor[0] = color;
        sFogColor[1] = color >> 8;
        sFogColor[2] = color >> 16;
        FogSetColor(sFogColor[0], sFogColor[1], sFogColor[2]);
        gFogIsOn = 0;
    }
    if (self->mFlags & kFogRangeMoves) {
        f32 start, end;

        self->mRangeTime += (gFrameTicks + 1) * 5;
        if (self->mRangeTime > self->mRangeLength) {
            self->mRangeTime = self->mRangeLength;
            self->mFlags &= ~kFogRangeMoves;
        }
        start = Between(self->mStartFrom, self->mStartTo, self->mRangeTime, self->mRangeLength);
        end = Between(self->mEndFrom, self->mEndTo, self->mRangeTime, self->mRangeLength);
        sFogStart = start;
        sFogEnd = end;
        FogSetRange(start, end);
        gFogIsOn = 0;
    }
}

static f32 Between(f32 from, f32 to, f32 time, f32 length) {
    return from + (to - from) * (time / length);
}

#define BYTE(color, n) ((color) >> (n) * 8 & 0xFF)

static u32 ColorMix(u32 from, u32 goal, f32 time, f32 length) {
    u8 r = BYTE(from, 0) + (s32)((s32)(BYTE(goal, 0) - BYTE(from, 0)) * (time / length));
    u8 g = BYTE(from, 1) + (s32)((s32)(BYTE(goal, 1) - BYTE(from, 1)) * (time / length));
    u8 b = BYTE(from, 2) + (s32)((s32)(BYTE(goal, 2) - BYTE(from, 2)) * (time / length));

    return b << 16 | g << 8 | r;
}

static s32 SceneFogInit(SceneFog* self) {
    self->mFlags = 0;
    return 0;
}

#define COLOR(r, g, b) (((b) & 0xFF) << 16 | ((g) & 0xFF) << 8 | ((r) & 0xFF))

/* 2: the range, the color, the time; 3: the range and its time; 4: the color and its time */
static s32 SceneFogMessage(SceneFog* self, s32 message, s32 value) {
    s32* words = (s32*)value;

    switch (message) {
    case 2:
        SceneFogStart(self, COLOR(sFogColor[0], sFogColor[1], sFogColor[2]), COLOR(words[3], words[4], words[5]), words[6], sFogStart,
                      words[1], sFogEnd, words[2], words[6]);
        break;
    case 4:
        SceneFogStart(self, COLOR(sFogColor[0], sFogColor[1], sFogColor[2]), COLOR(words[1], words[2], words[3]), words[4], 0.0f, 0.0f,
                      0.0f, 0.0f, -1);
        break;
    case 3:
        SceneFogStart(self, 0, 0, -1, sFogStart, words[1], sFogEnd, words[2], words[3]);
        break;
    default:
        return ActorDefaultMessage(self, message, value);
    }
    return 0;
}

static void SceneFogEnd(SceneFog* self);

void* NewSceneFog(void) {
    SceneFog* self;

    if (sFog != NULL) {
        return NULL;
    }
    self = ActorNew(8, 0x2000, sizeof(SceneFog), 0);
    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)SceneFogUpdate, (ActorFunc)SceneFogEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (SceneFogInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
        ActorSetMessage(self, (ActorMessageFunc)SceneFogMessage);
        sFog = self;
    }
    return self;
}

static void SceneFogEnd(SceneFog* self) {
    sFog = NULL;
}
