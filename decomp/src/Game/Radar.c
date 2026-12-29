#include "Game/Radar.h"
#include "Engine/Actor.h"
#include "Engine/DisplayLists.h"
#include "Engine/DrawCall.h"
#include "Engine/GameState.h"
#include "Engine/gcn_dgd.h"
#include "Engine/Message.h"
#include "Engine/Script.h"
#include "Engine/System.h"
#include "Engine/Transform.h"
#include "Game/BigExplosion.h"
#include "Game/Ground.h"
#include "Game/HudFlags.h"
#include "Game/Items.h"
#include "Game/Layout.h"
#include "Game/Map.h"
#include "Game/MapLoad.h"
#include "Game/Picture.h"
#include "Game/Situation.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Game/Watcher.h"
#include "Runtime/Math.h"
#include "Runtime/String.h"
#include "Sdk/GXVert.h"
#include "Sdk/MTX.h"

/* The radar in the upper right corner: the walls around Snake and who is there, or a panel with the state of the alarm. */

enum {                              /* Radar.mShown */
    kShowsAny = 1,
    kShowsWalls = 2,
    kShowsMarks = 4,
    kShowsWatchers = 8,             /* marks with a color */
    kShowsSpecial = 0x10,           /* marks with the flag 0x100 */
    kShowsNoise = 0x4000,           /* it opens or closes */
    kShowsPanelOnly = 0x8000,       /* it stays as high as it is */
    kShowsUsual = 0x10000,          /* these three: why it is shown */
    kShowsByItem = 0x20000,
    kShowsByWalls = 0x40000,
    kShowsMap = kShowsByWalls | kShowsByItem | kShowsUsual | kShowsNoise | 0x1E
};

enum { kAlarmNone, kAlarmFull, kAlarmSearch, kAlarmCaution, kAlarmJammed };     /* gState->x13e_ (a guess); jammed: by chaff */

enum { kMarkShown = 1, kMarkSees = 2, kMarkPulses = 4, kMarkHasLength = 8, kMarkIsArrow = 0x10, kMarkSpecial = 0x100, kMarkAlways = 0x200 };

enum { kLeft = 377 * 16, kRight = 494 * 16, kTop = 30 * 16, kBottom = 132 * 16, kEdge = 80 };       /* where marks are, in 1/16 pixels */

#define LINES(y) ((y) * 6.0f / 7.0f)         /* 448 lines on 384 */
#define TO_RADIANS (2.0f * 3.1415937f / 4096.0f)

typedef struct Radar {
    Actor mActor;                   /* 0x00 */
    DisplayLists mLists;            /* 0x30 */
    Vec4 mScale;                    /* 0x4C  pixels per millimeter */
    Picture* mRoot;                 /* 0x5C  the others hang on it */
    Picture* mPanel;                /* 0x60  the alarm's state */
    Picture* mTitle;                /* 0x64 */
    Picture* mDigits;               /* 0x68  a guess */
    Picture* mNoise;                /* 0x6C  while it opens and closes */
    Picture* mBar;                  /* 0x70  how long the alarm lasts */
    Picture* mLamp;                 /* 0x74 */
    Picture* mShade;                /* 0x78 */
    Pair mPlace;                    /* 0x7C */
    s32 mName;                      /* 0x84 */
    s32 mShown;                     /* 0x88 */
    s32 mHadMap;                    /* 0x8C */
    s32 mShownBefore;               /* 0x90  the bits of kShowsMap */
    DrawCall* mDraw;                /* 0x94 */
    u16 mTime;                      /* 0x98 */
    u8 mAlarmBefore;                /* 0x9A */
    u8 mNoiseNow;                   /* 0x9B  which of the three */
    f32 mHeight;                    /* 0x9C  how far it is open */
    s32 mIsOff;                     /* 0xA0  1: by a message */
    s32 mAlarm;                     /* 0xA4 */
    u16 xa8_;                       /* 0xA8  60 down to 0 after the alarm; nobody reads it */
    s16 mYaw;                       /* 0xAA  the map is turned by it */
    s32 mSet;                       /* 0xAC  of textures */
    f32 mZoom;                      /* 0xB0 */
    Mtx mMatrix;                    /* 0xB4  from millimeters to 1/16 pixels */
    s32 mIsQuiet;                   /* 0xE4  1: no sound when it opens the first time */
} Radar;
CHECK_OFFSETOF(Radar, mScale, 0x4C);
CHECK_OFFSETOF(Radar, mMatrix, 0xB4);
CHECK_SIZEOF(Radar, 0xE8);

static Radar* sRadar;

static void PictureCutToSize(Picture* picture);
static s32 RadarHasMap(void);

/* on Snake's height, above or below it, and the same for those that move */
static const u32 kWallColors[4] = {0x00A048FF, 0x0A3228FF, 0xF02040FF, 0x781020FF};
/* what somebody sees, by the mark's color: on Snake's height and not, and at its start and its end */
static const u32 kSightColors[6][2][2] = {
    {{0x00A04880, 0x00000080}, {0x00A04880, 0x00000080}},
    {{0x00808080, 0x00001080}, {0x00202080, 0x00001080}},
    {{0xA0000080, 0x10000080}, {0x28000080, 0x10000080}},
    {{0xA0A00080, 0x08080080}, {0x28280080, 0x08080080}},
    {{0x00C80080, 0x00C80080}, {0x00C80080, 0x00C80080}},
    {{0x00C80080, 0x00140080}, {0x00C80080, 0x00140080}}
};
static s32 sNoises[3] = {0xCE0182, 0xCE0183, 0xCE0184};
static Pair sArrow[3] = {{0.0f, 1000.0f}, {500.0f, -1000.0f}, {-500.0f, -1000.0f}};
/* the marks themselves: on Snake's height and not */
static u32 sPlainColors[2] = {0xC8C8C8FF, 0x323232FF};
static u32 sWatcherColors[2] = {0xFF1E00FF, 0x782000FF};
static u32 sSpecialColors[2] = {0xA0A000FF, 0x282800FF};
static u32 sAlwaysColors[2] = {0x5050FAFF, 0x5050FAFF};
static u32 sFriendColors[2] = {0x00C800FF, 0x323232FF};

#define SHOW(picture) ((picture)->mFlags &= ~kPictureUnseen)
#define HIDE(picture) ((picture)->mFlags |= kPictureUnseen)
#define IS_UNSEEN(picture) ((picture)->mFlags & kPictureUnseen)
#define SET_COLOR(picture, red, green, blue, alpha) \
    (picture)->r = red;                             \
    (picture)->g = green;                           \
    (picture)->b = blue;                            \
    (picture)->a = alpha

static void RadarTurn(Vec4* from, Vec4* to, s32 yaw) {
    Vec4 at = *from;
    Angles turn;

    at.y = 0.0f;
    at.w = 1.0f;
    turn.x = 0;
    turn.y = yaw & 0xFFF;
    turn.z = 0;
    TransformMake(&lbl_7F493220, &turn);
    TransformPoints(&at, &at, 1);
    to->x = at.x;
    to->y = from->y;
    to->z = at.z;
}

static void RadarDrawWalls(GroundCell* cell, GroundPart* walls, s32 count) {
    s16 cellX, cellY, cellZ;
    s32 i, k, centerY, pointCount;
    GroundPoint* point;

    centerY = RadarCenter()->y;
    cellX = cell->mX;
    cellZ = cell->mZ;
    cellY = cell->mY;
    for (i = 0; i < count; i++, walls++) {
        if (walls->mFlags & 0x800) {
            continue;
        }
        pointCount = walls->mPointCount;
        point = walls->mPoints;
        GXBegin(kGXLineStrip, 3, pointCount);
        for (k = 0; k < pointCount; k++, point++) {
            s16 x = point->x + cellX;
            s16 z = point->z + cellZ;
            s16 y = point->y + cellY - centerY;

            if (y > 500.0f || y + point->w < -1250.0f) {
                GXPosition3s16(x, z, -0x7FFA);
                GXColor1u32(kWallColors[1]);
            } else {
                GXPosition3s16(x, z, -0x7FF7);
                GXColor1u32(kWallColors[0]);
            }
            GXTexCoord2s16(0, 0);
        }
        GXEnd();
    }
}

static void RadarDrawMovingWalls(MovingWall* walls) {
    MovingWall* wall;
    s32 centerY = RadarCenter()->y;

    for (wall = walls; wall != NULL; wall = wall->mNext) {
        if (!(wall->mFlags & 0x808)) {
            s32 color;
            s16 x1 = wall->mFrom[0];
            s16 z1 = wall->mFrom[2];
            s16 y = wall->mFrom[1] - centerY;
            s16 x2 = wall->mTo[0];
            s16 z2 = wall->mTo[2];
            s32 depth;

            if (wall->mFlags & 0x2000000) {
                color = 2;
                depth = -0x7FF5;
            } else {
                color = 0;
                depth = -0x7FF6;
            }
            if (y > 500.0f || y + wall->mFrom[3] < -1250.0f) {
                color++;
                depth -= 3;
            }
            GXBegin(kGXLines, 3, 2);
            GXPosition3s16(x1, z1, (s32)(s16)depth);
            GXColor1u32(kWallColors[color]);
            GXTexCoord2s16(0, 0);
            GXPosition3s16(x2, z2, (s32)(s16)depth);
            GXColor1u32(kWallColors[color]);
            GXTexCoord2s16(0, 0);
            GXEnd();
        }
    }
}

static void RadarDrawGrounds(void) {
    Maps* maps;
    s32 grounds;
    Vec4* center;
    s32 bit, number, i, count;
    s32* cells;
    Ground* ground;
    GroundCell* cell;

    center = RadarCenter();
    maps = fn_7F039A44();
    grounds = MapsJoined(gShownGrounds);
    while (grounds != 0) {
        number = MapNumber(grounds);
        bit = MapBit(number);
        if (number >= 0 && number < maps->mWays->mGroundCount) {
            ground = &maps->mWays->mGrounds[number];
            cells = fn_7F10876C(ground, center, 20000, &count);
            for (i = 0; i < count; i++) {
                cell = &ground->mCells[*cells++];
                if (cell->mWallCount != 0) {
                    RadarDrawWalls(cell, cell->mWalls, cell->mWallCount);
                }
            }
            if (ground->mMoving->mWallCount != 0) {
                RadarDrawMovingWalls(ground->mMoving->mWalls);
            }
        }
        grounds &= ~bit;
    }
}

/* As big as its texture. */
static void PictureSetWhole(Picture* picture) {
    fn_7F2E1D00(picture, (picture->mPart.mWidth >> 4) + 1, (picture->mPart.mHeight >> 4) + 1);
}

/* What is to be shown now, 0: nothing. */
static s32 RadarChoose(Radar* self) {
    s32 shown = 0;
    s32 item;

    if (HudFlagsGet(0x704) || gPause || (self->mIsOff & 1)) {
        return 0;
    }
    shown |= kShowsAny;
    if (!(gState->mFlags & 4) && !(gSnakeStatus & 0x8000000) && HudFlagsGet(0x4000) && !HudFlagsGet(0x2000)
        && (!(gState->mFlags & 0x20) || !(gSnakeStatus & 0x82))) {
        shown |= kShowsUsual | kShowsWatchers | kShowsMarks | kShowsWalls;
    }
    if (HudFlagsGet(0x2000)) {
        return shown | kShowsPanelOnly;
    }
    item = SnakeItemInUse();
    if (item == 9) {
        shown |= kShowsSpecial | kShowsMarks;
    }
    if (item == 10) {
        shown |= kShowsByItem | kShowsMarks;
    }
    if (shown & kShowsWalls) {
        shown |= kShowsByWalls | kShowsMarks;
    }
    return shown;
}

static s32 RadarAlarm(void) {
    if (GameStatus(0x10) || GameStatus(0x80)) {
        return kAlarmJammed;
    }
    return gState->x13e_;
}

/* The dark box behind it all. */
static void RadarPlaceShade(Radar* self) {
    PairBox box;

    box.mFrom.x = 0.0f;
    box.mFrom.y = 0.0f;
    if (!(self->mShown & kShowsMap) && (IS_UNSEEN(self->mPanel) || IS_UNSEEN(self->mRoot))) {
        HIDE(self->mShade);
        return;
    }
    if (IS_UNSEEN(self->mPanel)) {
        box.mFrom.y += 14.0f;
    }
    box.mTo.x = 120.0f + box.mFrom.x;
    box.mTo.y = LINES(1.0f) + box.mFrom.y;
    if ((self->mShown & kShowsMap) || (gGameStatus & 2)) {
        box.mTo.y += self->mHeight;
    }
    if (!IS_UNSEEN(self->mTitle) && !IS_UNSEEN(self->mPanel)) {
        box.mTo.y += LINES(13.0f);
    }
    if (!IS_UNSEEN(self->mPanel)) {
        box.mTo.y += 14.0f;
    }
    SHOW(self->mShade);
    box.mFrom.x -= 1.0f;
    fn_7F2E1C6C(self->mShade, &box);
}

/* panel, title: textures, -1: as before. shown: 1 the title, 2 the root, 4 the panel, 8 the noise */
static void RadarSetPanel(Radar* self, s32 panel, s32 title, s32 r, s32 g, s32 b, s32 a, s32 shown) {
    fn_7F2E1D00(self->mBar, 120.0f, LINES(13.0f));
    if (panel >= 0) {
        fn_7F2E3F94(self->mPanel, panel, self->mSet);
    }
    if (title >= 0) {
        fn_7F2E3F94(self->mTitle, title, self->mSet);
    }
    SET_COLOR(self->mTitle, r, g, b, 0x80);
    SET_COLOR(self->mLamp, r, g, b, 0x80);
    SET_COLOR(self->mBar, r, g, b, a);
    HIDE(self->mTitle);
    HIDE(self->mRoot);
    HIDE(self->mPanel);
    HIDE(self->mNoise);
    if (shown & 1) {
        SHOW(self->mTitle);
    }
    if (shown & 2) {
        SHOW(self->mRoot);
    }
    if (shown & 4) {
        SHOW(self->mPanel);
    }
    if (shown & 8) {
        SHOW(self->mNoise);
    }
}

static s32 RadarMarkIsKnown(RadarMark* mark) {
    return 1;
}

/* All vertices of the marks lie on one plane. */
#define VERTEX(x, z, color)          \
    GXPosition3f32(x, z, -32756.0f); \
    GXColor1u32(color);              \
    GXTexCoord2s16(0, 0)

static void RadarDrawMarks(Radar* self) {
    Vec4 at, center;
    s32 i;
    u32 color;
    RadarMark* mark;
    f32 scaleX, scaleZ;
    u8 lastSize = 0;

    if (gFrames % 16 < 3) {
        return;
    }
    if (self->mYaw != 0) {
        RadarTurn(RadarCenter(), &center, self->mYaw);
    } else {
        center = *RadarCenter();
    }
    scaleX = AbsF(self->mScale.x);
    scaleZ = AbsF(self->mScale.z);
    for (mark = RadarFirst(); mark != NULL; mark = mark->mNext) {
        if (!(mark->mFlags & kMarkShown)) {
            continue;
        }
        if (mark->xa_ != 0) {
            if (mark->mFlags & kMarkSpecial) {
                if (!(self->mShown & kShowsSpecial)) {
                    continue;
                }
            } else if (!(mark->mFlags & kMarkAlways) && !(self->mShown & kShowsWatchers)) {
                continue;
            }
        }
        if (mark->mFlags & kMarkIsArrow) {
            if (RadarMarkIsKnown(mark)) {
                f32 x, z;

                RadarTurn((Vec4*)mark->mPosition, &at, self->mYaw);
                x = scaleX * (at.x - center.x) + 436.0f;
                z = scaleZ * (at.z - center.z) + 81.0f;
                if (376.0f < x && 496.0f > x && 29.0f < z && 134.0f > z) {
                    f32 angle, sine, cosine;
                    Pair* corner;

                    angle = TO_RADIANS * mark->mAngle;
                    sine = sin(angle);
                    cosine = cos(angle);

                    GXBegin(kGXTriangles, 5, 3);
                    for (corner = sArrow; corner < sArrow + 3; corner++) {
                        VERTEX(corner->x * cosine + mark->mPosition->x + corner->y * sine,
                               corner->y * cosine + mark->mPosition->z - corner->x * sine, 0xF00000FF);
                    }
                    GXEnd();
                    continue;
                }
            }
            {
                /* it is outside: a piece of the edge shows where */
                s32 x, z, left, right, top, bottom, lengthX, lengthZ;
                s32 isTop, isBottom, isLeft, isRight;

                RadarTurn((Vec4*)mark->mPosition, &at, self->mYaw);
                x = 16.0f * (scaleX * (at.x - center.x) + 436.0f);
                z = 16.0f * (scaleZ * (at.z - center.z) + 81.0f);
                if (x > kLeft && x < kRight && z > kTop && z < kBottom) {
                    continue;
                }
                left = x - 160;
                right = x + 160;
                top = z - 160;
                bottom = z + 160;
                isTop = 1;
                isBottom = 1;
                isLeft = 1;
                isRight = 1;
                fn_7F2EA688(&self->mLists, NULL);
                fn_7F2EA4A0(&self->mLists);
                fn_7F2EA5A4(&self->mLists, 0);
                GXSetLineWidth(0x18, 0);
                lengthX = kLeft - left;
                if (lengthX <= 0) {
                    isLeft = 0;
                    lengthX = right - kRight;
                    if (lengthX <= 0) {
                        isRight = 0;
                        lengthX = 0;
                    }
                }
                lengthZ = kTop - top;
                if (lengthZ <= 0) {
                    isTop = 0;
                    lengthZ = bottom - kBottom;
                    if (lengthZ <= 0) {
                        isBottom = 0;
                        lengthZ = 0;
                    }
                }
                if (lengthZ != 0 && (lengthZ < lengthX || lengthX == 0)) {
                    if (lengthZ > kEdge) {
                        lengthZ = kEdge;
                        if (isTop) {
                            top = kTop;
                            bottom = kTop + kEdge;
                        } else {
                            top = kBottom - kEdge;
                            bottom = kBottom;
                        }
                    }
                    if (isLeft) {
                        lengthX = lengthZ;
                        right = lengthZ + kLeft;
                        left = kLeft;
                    } else if (isRight) {
                        lengthX = lengthZ;
                        left = kRight - lengthZ;
                        right = kRight;
                    }
                } else if (lengthX != 0) {
                    if (lengthX > kEdge) {
                        lengthX = kEdge;
                        if (isLeft) {
                            left = kLeft;
                            right = kLeft + kEdge;
                        } else {
                            left = kRight - kEdge;
                            right = kRight;
                        }
                    }
                    if (isTop) {
                        lengthZ = lengthX;
                        bottom = lengthX + kTop;
                        top = kTop;
                    } else if (isBottom) {
                        lengthZ = lengthX;
                        top = kBottom - lengthX;
                        bottom = kBottom;
                    }
                }
                if (lengthZ != 0) {
                    s32 edge = isTop ? kTop : kBottom;

                    GXBegin(kGXLines, 5, 2);
                    VERTEX(left, edge, 0xF00000FF);
                    VERTEX(right, edge, 0xF00000FF);
                    GXEnd();
                }
                if (lengthX != 0) {
                    s32 edge = isLeft ? kLeft : kRight;

                    GXBegin(kGXLines, 5, 2);
                    VERTEX(edge, top, 0xF00000FF);
                    VERTEX(edge, bottom, 0xF00000FF);
                    GXEnd();
                }
                fn_7F2EA688(&self->mLists, NULL);
                fn_7F2EA4A0(&self->mLists);
                fn_7F2EA5A4(&self->mLists, 3);
            }
        } else {
            const u32* sight;
            u8 size;
            u32* colors;
            f32 above;

            if (RadarMarkIsKnown(mark) && (mark->mFlags & kMarkPulses)) {
                s32 time = self->mTime % 32;

                if (time > 7) {
                    f32 x1, z1, x2, z2;
                    f32 reach = 6.0f / 31.0f * time;

                    x1 = x2 = mark->mPosition->x;
                    z1 = z2 = mark->mPosition->z;
                    x1 -= reach / scaleX;
                    z1 -= reach / scaleZ;
                    x2 += reach / scaleX;
                    z2 += reach / scaleZ;
                    color = 0x7F7F7FFF;
                    if (gVBlankTotal & 2) {
                        color = 0xFFFF7FFF;
                    }
                    GXBegin(kGXLines, 5, 8);
                    VERTEX(x1, z1, color);
                    VERTEX(x2, z1, color);
                    VERTEX(x2, z1, color);
                    VERTEX(x2, z2, color);
                    VERTEX(x2, z2, color);
                    VERTEX(x1, z2, color);
                    VERTEX(x1, z2, color);
                    VERTEX(x1, z1, color);
                    GXEnd();
                }
            }
            size = 12;
            if (mark->xa_ == 0) {
                colors = sPlainColors;
            } else if (mark->mFlags & kMarkSpecial) {
                colors = sSpecialColors;
            } else if (mark->mFlags & kMarkAlways) {
                colors = sAlwaysColors;
            } else if (mark->xa_ == 4) {
                size = 30;
                colors = sFriendColors;
            } else if (mark->xa_ == 5) {
                colors = sFriendColors;
            } else {
                colors = sWatcherColors;
            }
            above = mark->mPosition->y;
            above -= center.y;
            sight = kSightColors[mark->xa_][0];
            if (mark->x10_ * AbsF(above * mark->x1c_ + mark->x18_) >= 1.0f) {
                sight += 2;
                colors++;
            }
            if (lastSize != size) {
                GXSetPointSize(size, 5);
                lastSize = size;
            }
            GXBegin(kGXPoints, 5, 1);
            VERTEX(mark->mPosition->x, mark->mPosition->z, colors[0]);
            GXEnd();
            if (mark->mFlags & kMarkSees) {
                s32 direction = mark->mAngle;
                s32 width = mark->mWidth;
                f32 length;

                if (mark->mFlags & kMarkHasLength) {
                    length = mark->mLength;
                } else {
                    length = 6000.0f;
                }
                GXBegin(0xA0, 5, 6);
                GXPosition3f32(mark->mPosition->x, mark->mPosition->z, -32768.0f);
                GXColor1u32(sight[0]);
                GXTexCoord2s16(0, 0);
                for (i = 0; i < 5; i++) {
                    f32 angle, sine, cosine;

                    angle = TO_RADIANS * (direction + width * (i - 2) / 4);
                    sine = sin(angle);
                    cosine = cos(angle);
                    GXPosition3f32(length * sine + mark->mPosition->x, length * cosine + mark->mPosition->z, -32763.0f);
                    GXColor1u32(sight[1]);
                    GXTexCoord2s16(0, 0);
                }
                GXEnd();
            }
        }
    }
}

/* The panel's colors, up to 255 for each; alpha blinks. */
static void RadarColorPanel(Radar* self, s32 alpha, s32 r, s32 g, s32 b, s32 shown) {
    if (gGameStatus & 2) {
        fn_7F2E3F94(self->mTitle, 0x7CC41F, self->mSet);
        SET_COLOR(self->mTitle, 0, 0, 0, 0x7F);
    } else {
        if (self->mAlarm == kAlarmCaution) {
            fn_7F2E3F94(self->mTitle, 0x7D758B, self->mSet);
        } else {
            fn_7F2E3F94(self->mTitle, 0x7CA427, self->mSet);
        }
        SET_COLOR(self->mTitle, alpha * r / 255, alpha * g / 255, alpha * b / 255, 0x80);
    }
    if (GameStatus(0x10) || GameStatus(0x80)) {
        SET_COLOR(self->mDigits, 0xA0, 0xC8, 0xA0, alpha);
    } else {
        SET_COLOR(self->mDigits, 0xC8, 0xC8, 0xC8, alpha);
    }
    SHOW(self->mRoot);
    SHOW(self->mBar);
    HIDE(self->mTitle);
    if (shown & 4) {
        SHOW(self->mPanel);
    }
    if (shown & 1) {
        SHOW(self->mTitle);
    }
}

static void RadarUpdatePanel(Radar* self) {
    s32 alpha;

    if ((self->mTime & 0x7F) > 63) {
        SHOW(self->mLamp);
    } else if ((self->mTime & 0xF) < 7) {
        HIDE(self->mLamp);
    } else {
        SHOW(self->mLamp);
    }
    alpha = (63 - (self->mTime & 0x3F)) * 4;
    switch (self->mAlarm) {
    case kAlarmFull:
        RadarColorPanel(self, alpha, 0x8C, 5, 10, 1);
        fn_7F2E1D00(self->mBar, 120.0f * (gState->x4ec_ / 1024.0f), LINES(13.0f));
        break;
    case kAlarmSearch:
        RadarColorPanel(self, alpha, 0x9B, 0x2E, 0, 1);
        break;
    case kAlarmJammed:
        RadarColorPanel(self, alpha, 9, 0x67, 0x2C, 1);
        fn_7F2E1D00(self->mBar, 120.0f * (lbl_80556E24 / 1024.0f), LINES(13.0f));
        break;
    case kAlarmCaution:
        RadarColorPanel(self, alpha, 0x3A, 0x5A, 4, 5);
        fn_7F2E1D00(self->mBar, 120.0f * ((f32)lbl_80556E28 / (f32)lbl_80571120), LINES(13.0f));
        break;
    case kAlarmNone:
        HIDE(self->mPanel);
        HIDE(self->mTitle);
        break;
    }
}

static void RadarSetAlarm(Radar* self, s32 alarm) {
    switch (alarm) {
    case kAlarmNone:
        if (self->mAlarmBefore == kAlarmCaution) {
            SoundPlay(0x20, 0x3F, 14);
            self->xa8_ = 60;
        }
        RadarSetPanel(self, -1, 0x7D758B, 0x47, 0x44, 0x40, 0x80, 10);
        break;
    case kAlarmFull:
        RadarSetPanel(self, 0x285DDD, 0x7CA427, 0x8C, 5, 10, 0x80, 15);
        break;
    case kAlarmSearch:
        RadarSetPanel(self, 0x555DEE, 0x7CA427, 0x9B, 0x2E, 0, 0x60, 15);
        break;
    case kAlarmCaution:
        RadarSetPanel(self, 0xC95DE3, 0x7D758B, 0x3A, 0x5A, 4, 0x80, 15);
        break;
    case kAlarmJammed:
        RadarSetPanel(self, 0xC15DFF, 0x7CA427, 9, 0x67, 0x2C, 0x80, 14);
        break;
    }
}

/* It opens and closes. Returns whether it is on the way. */
static s32 RadarMove(Radar* self) {
    s32 isMoving = 0;
    s32 isNew = 0;
    s32 shown = self->mShown & kShowsMap;
    s32 hasMap;
    Pair place;

    HIDE(self->mTitle);
    if (self->mAlarmBefore == self->mAlarm) {
        RadarUpdatePanel(self);
    } else {
        RadarSetAlarm(self, self->mAlarm);
        isNew = 1;
        self->mAlarmBefore = self->mAlarm;
    }
    if (gGameStatus & 2) {
        SHOW(self->mDigits);
    } else {
        HIDE(self->mDigits);
    }
    if (self->mShown & kShowsPanelOnly) {
        self->mHeight = LINES(104.0f);
    } else {
        hasMap = RadarHasMap();
        if (hasMap & ~self->mHadMap) {
            isNew = 1;
            self->mHeight = 0.0f;
        }
        self->mHadMap = hasMap;
        if (gState->x13e_ == kAlarmFull || gState->x13e_ == kAlarmSearch || GameStatus(0x10) || GameStatus(0x80)) {
            self->mShown &= ~kShowsMap;
            if (shown != 0 && self->mHeight > 0.0f) {
                isMoving = 1;
                self->mHeight -= LINES(3.0f);
                self->mShown |= kShowsNoise;
            } else {
                self->mHeight = 0.0f;
            }
            if (self->mHeight < 0.0f) {
                self->mHeight = 0.0f;
            }
        } else if (shown == 0) {
            self->mHeight = 0.0f;
        } else {
            if (self->mHeight == 0.0f && !isNew || self->mHeight > LINES(104.0f)) {
                self->mHeight = LINES(104.0f);
                if (self->mShownBefore != 0) {
                    if (self->mIsQuiet) {
                        self->mIsQuiet = 0;
                    } else {
                        SoundPlay(0x20, 0x3F, 14);
                    }
                }
            }
            if (self->mHeight < LINES(104.0f)) {
                isMoving = 1;
                self->mHeight += LINES(3.0f);
                self->mShown &= ~kShowsMap;
                self->mShown |= kShowsNoise;
            }
        }
        if (isMoving) {
            if (self->mNoiseNow >= 3) {
                self->mNoiseNow = 0;
            }
            fn_7F2E3F94(self->mNoise, sNoises[self->mNoiseNow], self->mSet);
            self->mNoiseNow++;
        }
        fn_7F2E1D00(self->mNoise, 120.0f, self->mHeight);
        PictureCutToSize(self->mNoise);
    }
    self->mShownBefore = shown;
    place.x = 0.0f;
    place.y = 14.0f + self->mHeight;
    fn_7F2E1CD4(self->mTitle, &place);
    place.x += 16.0;
    place.y += 2.2f;
    fn_7F2E1CD4(self->mDigits, &place);
    return isMoving;
}

/* As much of its texture as it is big. */
static void PictureCutToSize(Picture* picture) {
    s32 width = 16.0f * picture->mWidth;
    s32 height = 16.0f * picture->mHeight;

    picture->mPart.mWidth = width;
    picture->mPart.mHeight = height;
}

static s32 RadarHasMap(void) {
    return HudFlagsGet(0x4000) != 0;
}

static void RadarReadMessages(Radar* self) {
    Message* message;
    s32 i, count;

    count = MessagesFor(self->mName, &message);
    for (i = 0; i < count; i++) {
        switch (message->mWords[0]) {
        case 0:
            self->mIsOff |= 1;
            break;
        case 1:
            self->mIsOff &= ~1;
            break;
        }
        message++;
    }
}

static void RadarDraw(void* data) {
    Radar* self = data;
    u32 x, y, width, height;

    if (self != NULL) {
        GXGetScissor(&x, &y, &width, &height);
        GXSetScissor(376, 29, 120, 104);
        GXLoadPosMtxImm(self->mMatrix, 3);
        fn_7F2EA6CC(&sRadar->mLists);
        GXSetScissor(x, y, width, height);
    }
}

static void RadarUpdate(Radar* self) {
    Vec4* center = RadarCenter();
    f32 angle = 3.1415937f * self->mYaw / 2048.0f;
    Mtx matrix, turn;
    DisplayLists* before;
    s32 isMoving;

    PSMTXTrans(matrix, -center->x, -center->z, 0.0f);       /* this one moves: the library's names of PSMTXTrans and PSMTXScale are mixed up */
    PSMTXScaleApply(matrix, matrix, AbsF(self->mScale.x), AbsF(self->mScale.z), 1.0f);
    PSMTXRotRad(turn, 'Z', angle);
    PSMTXConcat(matrix, turn, self->mMatrix);
    PSMTXTransApply(self->mMatrix, self->mMatrix, 436.0f, 81.0f, 0.0f);
    PSMTXScaleApply(self->mMatrix, self->mMatrix, 16.0f, 16.0f, 1.0f);
    fn_7F2EA428(&self->mLists);
    self->mAlarm = RadarAlarm();
    RadarReadMessages(self);
    HudFlagsClear(0x800);
    self->mTime++;
    if (self->xa8_ != 0) {
        self->xa8_--;
    }
    self->mShown = RadarChoose(self);
    if (self->mShown == 0) {
        HIDE(self->mRoot);
        self->mDraw->mFlags |= 0x100;
        RadarPlaceShade(self);
        return;
    }
    SHOW(self->mRoot);
    HudFlagsSet(0x800);
    isMoving = RadarMove(self);
    if (isMoving || !(self->mShown & kShowsMap)) {
        if (isMoving) {
            SHOW(self->mNoise);
        }
        self->mDraw->mFlags |= 0x100;
        RadarPlaceShade(self);
        return;
    }
    HIDE(self->mNoise);
    before = fn_7F2EA4A0(&self->mLists);
    fn_7F2EA87C();
    fn_7F2EA990();
    GXSetZMode(1, 7, 1);
    GXSetBlendMode(1, 4, 5, 0);
    GXBegin(kGXQuads, 3, 4);
    GXPosition3s16(376 * 16, 29 * 16, -0x7FFF);
    GXColor1u32(0x001C1C80);
    GXTexCoord2s16(0, 0);
    GXPosition3s16(496 * 16, 29 * 16, -0x7FFF);
    GXColor1u32(0x001C1C80);
    GXTexCoord2s16(0, 0);
    GXPosition3s16(496 * 16, 133 * 16, -0x7FFF);
    GXColor1u32(0x001C1C80);
    GXTexCoord2s16(0, 0);
    GXPosition3s16(376 * 16, 133 * 16, -0x7FFF);
    GXColor1u32(0x001C1C80);
    GXTexCoord2s16(0, 0);
    GXEnd();
    fn_7F2EA688(&self->mLists, NULL);
    fn_7F2EA4A0(&self->mLists);
    fn_7F2EA5A4(&self->mLists, 3);
    if (self->mShown & (kShowsSpecial | kShowsWatchers | kShowsMarks)) {
        GXSetBlendMode(1, 4, 1, 0);
        RadarDrawMarks(self);
    }
    RadarPlaceShade(self);
    self->mDraw->mFlags &= ~0x100;
    if (self->mShown & kShowsWalls) {
        GXSetLineWidth(6, 0);
        GXSetZMode(1, 3, 1);
        GXSetBlendMode(1, 1, 0, 0);
        RadarDrawGrounds();
    }
    fn_7F2EA688(&self->mLists, before);
}

static void RadarEnd(Radar* self) {
    fn_7F2E18D4(self->mRoot);
    fn_7F2E4330(self->mSet);
    DrawCallHide(self->mDraw);
    DrawCallFree(self->mDraw);
    fn_7F2EA3DC(&self->mLists);
    sRadar = NULL;
}

static s32 RadarInitPictures(Radar* self) {
    Pair place;

    self->mRoot = fn_7F2E17D4(0, 4, NULL);
    if (self->mRoot == NULL) {
        return -1;
    }
    self->mPanel = fn_7F2E17D4(kPictureTexture, 4, self->mRoot);
    self->mDigits = fn_7F2E17D4(kPictureTexture, 4, self->mPanel);
    self->mLamp = fn_7F2E17D4(kPictureTexture, 4, self->mPanel);
    self->mTitle = fn_7F2E17D4(kPictureTexture, 4, self->mPanel);
    self->mNoise = fn_7F2E17D4(kPictureTexture, 4, self->mRoot);
    self->mBar = fn_7F2E17D4(kPictureTexture, 4, self->mTitle);
    self->mShade = fn_7F2E17D4(kPictureBox, 4, self->mRoot);
    fn_7F2E3F94(self->mPanel, 0x285DDD, self->mSet);
    fn_7F2E3F94(self->mDigits, 0x265DE5, self->mSet);
    fn_7F2E3F94(self->mTitle, 0x7CA427, self->mSet);
    fn_7F2E3F94(self->mNoise, sNoises[0], self->mSet);
    self->mPanel->mAlpha = 0x44;
    self->mPanel->mFlags |= 1;
    self->mDigits->mAlpha = 0x44;
    self->mDigits->mFlags |= 1;
    self->mTitle->mAlpha = 0x44;
    self->mTitle->mFlags |= 1;
    self->mNoise->mAlpha = 0x44;
    self->mNoise->mFlags |= 1;
    fn_7F2E1CA8(self->mShade, 0, 0, 0, 0);
    self->mBar->mAlpha = 0x48;
    self->mBar->mFlags |= 1;
    SET_COLOR(self->mTitle, 0x80, 0x80, 0x80, 0x80);
    SET_COLOR(self->mPanel, 0x80, 0x80, 0x80, 0x80);
    SET_COLOR(self->mDigits, 0x80, 0x80, 0x80, 0x80);
    SET_COLOR(self->mNoise, 0x80, 0x80, 0x80, 0x80);
    self->mPlace.x = 376.0f;
    self->mPlace.y = LINES(12.0f);
    fn_7F2E19C4(self->mRoot, &self->mPlace);
    fn_7F2E1CD4(self->mPanel, &(Pair){0.0f, 0.0f});
    fn_7F2E1CD4(self->mDigits, &(Pair){28.0f, 14.0f + LINES(90.0f)});
    fn_7F2E1CD4(self->mLamp, &(Pair){8.0f, 8.0f});
    fn_7F2E1CD4(self->mNoise, &(Pair){0.0f, 14.0f});
    PictureSetWhole(self->mPanel);
    PictureSetWhole(self->mDigits);
    fn_7F2E1D00(self->mDigits, 88.0f, 8.0f);
    fn_7F2E1D00(self->mLamp, 6.0f, 5.0f);
    PictureSetWhole(self->mNoise);
    place.x = 0.0f;
    place.y = self->mHeight;
    fn_7F2E1CD4(self->mTitle, &place);
    PictureSetWhole(self->mTitle);
    fn_7F2E1D00(self->mBar, 120.0f, 14.0f);
    fn_7F2E1578(self->mTitle, 6);
    fn_7F2E1578(self->mNoise, 5);
    fn_7F2E1578(self->mPanel, 6);
    fn_7F2E1578(self->mDigits, 7);
    fn_7F2E1578(self->mLamp, 7);
    fn_7F2E1578(self->mBar, 7);
    fn_7F2E1578(self->mShade, 7);
    SHOW(self->mRoot);
    HIDE(self->mPanel);
    SHOW(self->mDigits);
    SHOW(self->mLamp);
    SHOW(self->mTitle);
    SHOW(self->mBar);
    SHOW(self->mShade);
    SHOW(self->mNoise);
    RadarSetAlarm(self, gState->x140_);
    return 0;
}

static void RadarInitState(Radar* self) {
    self->mTime = 0;
    self->xa8_ = 0;
    self->mAlarmBefore = gState->x140_;
    if (!(self->mShown & kShowsMap)) {
        self->mHeight = 0.0f;
    } else {
        self->mHeight = LINES(104.0f);
    }
    self->mNoiseNow = 0;
    self->mHadMap = RadarHasMap();
}

static s32 RadarInit(Radar* self, s32 name) {
    DrawCall* draw;

    self->mSet = fn_7F2E425C(0x715D80);
    self->mYaw = ScriptNumber('d', 0);
    self->mYaw &= 0xFFF;
    if (self->mYaw > 0x800) {
        self->mYaw -= 0x1000;
    }
    self->mIsOff = 0;
    self->mZoom = 1.0f;
    self->mScale.x = 0.006f;
    self->mScale.y = 0.0f;
    self->mScale.z = 0.006125f;
    self->mScale.w = 0.0f;
    self->mIsQuiet = 1;
    draw = DrawCallNewMiddle(kDrawCallLast, 4);
    DrawCallShow(draw);
    DrawCallSet(draw, RadarDraw, self);
    self->mDraw = draw;
    fn_7F2EA328(&self->mLists, 0x280);
    self->mShown = RadarChoose(self);
    self->mName = name;
    RadarInitState(self);
    if (RadarInitPictures(self) < 0) {
        return -1;
    }
    sRadar = self;
    return 0;
}

void* NewRadar(s32 name) {
    Radar* self = ActorNew(10, 0x2000, sizeof(Radar), 0xFF);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)RadarUpdate, (ActorFunc)RadarEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        if (RadarInit(self, name) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}

/* The script's command: how near the map is, 1000: as usual. */
s32 RadarZoomCommand(char* at) {
    Radar* self = sRadar;
    f32 zoom = ScriptNextNumber() / 1000.0f;

    self->mZoom = zoom;
    self->mScale.x = 0.006f * zoom;
    self->mScale.z = 0.006125f * zoom;
    return 0;
}
