#include "Engine/Actor.h"
#include "Engine/Channel.h"
#include "Engine/Message.h"
#include "Engine/NameHash.h"
#include "Engine/ObjectDraw.h"
#include "Engine/Script.h"
#include "Game/BoxFallen.h"
#include "Game/Control.h"
#include "Game/Effects.h"
#include "Game/LooseThing.h"
#include "Game/MantisThing.h"
#include "Game/RoadFire.h"
#include "Game/SoundPlace.h"
#include "Game/Status.h"
#include "Sdk/MTX.h"

/* A floor under current: arcs jump between twelve places of it, to Snake when he stands on it, and to things that fly over it or lie there.
   With a model it stays when the current is off, else its actor ends then. */

enum { kRows = 3, kColumns = 4, kPlaces = kRows * kColumns };

typedef struct ElectricFloor {
    Actor mActor;                   /* 0x000 */
    s32 mName;                      /* 0x030  0: it gets no messages */
    u8 x034_[8];
    s32 mIsSnakeOn;                 /* 0x03C */
    s32 mTime;                      /* 0x040  counts down: arcs only in its last 30 frames, and below 0 */
    s32 mSnakeWait;                 /* 0x044  to the next arc to Snake, */
    s32 mWait;                      /* 0x048  and between places of the floor */
    s32 mGlow;                      /* 0x04C  so long there are arcs around Snake */
    Vec4 mMiddle;                   /* 0x050 */
    s32 mFrame;                     /* 0x060 */
    Vec4 mColor;                    /* 0x064  0 to 255 */
    s32 mLightFrames;               /* 0x074 */
    Vec4 mLightAt;                  /* 0x078 */
    Message* mMessages;             /* 0x088 */
    s32 mIsOff;                     /* 0x08C */
    s32 mModelOn;                   /* 0x090 */
    s32 mModelOff;                  /* 0x094 */
    f32 mMinX, mMaxX;               /* 0x098 */
    f32 mSpreadX;                   /* 0x0A0  how far around its places arcs begin */
    f32 mMinZ, mMaxZ;               /* 0x0A4 */
    f32 mSpreadZ;                   /* 0x0AC */
    f32 mHeight;                    /* 0x0B0 */
    f32 mPlacesX[kRows];            /* 0x0B4 */
    f32 mPlacesZ[kColumns];         /* 0x0C0 */
    Control mControl;               /* 0x0D0 */
    u8 x1b0_[0xB0];
    Body mBody;                     /* 0x260  mObject NULL: without a model */
    Lighting mLighting;             /* 0x28C */
    u8 x30c_[4];
} ElectricFloor;
CHECK_OFFSETOF(ElectricFloor, mBody, 0x260);
CHECK_SIZEOF(ElectricFloor, 0x310);

static void ElectricFloorReadMessages(ElectricFloor* self) {
    Message* message;
    s32 i;

    if (self->mName == 0) {
        return;
    }
    i = MessagesFor(self->mName, &self->mMessages);
    message = self->mMessages;
    for (; i > 0; i--) {
        switch (message->mWords[0]) {
        case 0:
            self->mIsOff = 1;
            break;
        }
        message++;
    }
}

/* From the floor to a thing. */
static void ElectricFloorStrike(ElectricFloor* self, Vec4* at, f32 size, s32 frames) {
    Vec4 by, from;
    s32 number = (u32)Random() % kPlaces;

    from.x = self->mSpreadX * RandomBothWays() + self->mPlacesX[number / kColumns];
    from.y = -100.0f;
    from.z = self->mSpreadZ * RandomBothWays() + self->mPlacesZ[number % kColumns];
    from.w = 1.0f;
    PSVEC4Add(&from, at, &by);
    PSVEC4Scale(&by, &by, 0.5f);
    by.x += 250.0f * RandomBothWays();
    by.y += 250.0f * RandomBothWays() + 500.0f;
    by.z += 250.0f * RandomBothWays();
    fn_7F188BE8(at, &by, &from, size, 1.0f, &self->mColor, 0, frames);
    SoundPlayAt(0x54C, at, 0);
}

/* What flies over it or has come to lie there. */
static void ElectricFloorStrikeThings(ElectricFloor* self) {
    LooseThing* thing;
    LooseThing* next = lbl_805809C0;
    Vec4* at;

    while (next != NULL) {
        thing = next;
        next = thing->mNext;
        at = thing->mPosition;
        if (at->x > self->mMinX && at->x < self->mMaxX && at->z > self->mMinZ && at->z < self->mMaxZ && at->y < 500.0f + self->mHeight) {
            switch (thing->mKind) {
            case 8:
            case 9:
                break;
            case 21:
                if (!(thing->mFlags & 1)) {
                    Matrix matrix;

                    thing->mFlags |= 1;
                    ElectricFloorStrike(self, thing->mPosition, 5.0f * RandomBothWays() + 15.0f, 5);
                    matrix = kIdentity;
                    matrix.mRow[3] = *thing->mPosition;
                    NewRoadFire(&matrix);
                }
                break;
            case 16:
                if (PSVECDotProduct(thing->mStep, thing->mStep) > 25.0f && thing->mPosition->y <= 50.0f) {
                    ElectricFloorStrike(self, thing->mPosition, 5.0f * RandomBothWays() + 15.0f, 5);
                }
                break;
            default:
                if (PSVECDotProduct(thing->mStep, thing->mStep) > 25.0f) {
                    if (thing->mPosition->y <= 50.0f) {
                        ElectricFloorStrike(self, thing->mPosition, 5.0f * RandomBothWays() + 15.0f, 5);
                    }
                } else {
                    ElectricFloorStrike(self, thing->mPosition, 10.0f * RandomBothWays() + 30.0f, 15);
                    if (thing->mKind == 16) {
                        thing->mFlags |= 1;
                    } else {
                        thing->mFlags |= 0x10;
                    }
                }
                break;
            }
        }
    }
}

#define SNAKE_PART(part, row) (&SnakeActorPtr->mObject->mParts[part].mMatrix.mRow[row])

/* From one part of Snake to another, bent towards an axis of a part between them. */
#define SNAKE_ARC(from, part, axis, away, to)                                                               \
    PSVEC4Scale(SNAKE_PART(part, axis), &at, away);                                                         \
    PSVEC4Add(&at, SNAKE_PART(part, 3), &at);                                                               \
    fn_7F1899C8(SNAKE_PART(from, 3), &at, SNAKE_PART(to, 3), size, &self->mColor, 4)

static void ElectricFloorUpdate(ElectricFloor* self) {
    Matrix matrix;
    Vec4 start;
    Vec4 by;
    Vec4 from;
    Vec4 at;
    Vec4 snake;
    Angles low, high;
    s32 number, part;
    f32 size;

    if (self->mBody.mObject != NULL) {
        LightsAt(&self->mControl.mPosition, &self->mLighting, &self->mBody.mObject->mLights);
        fn_7F023170(&self->mControl);
        fn_7F0427FC(&self->mBody);
    }
    if (self->mIsOff == 1) {
        return;
    }
    if (++self->mFrame % 6 == 0) {
        SoundPlaySpaced(0x56A, &self->mMiddle, 0, 15);
    }
    if (gSnakeControl == NULL) {
        return;
    }
    snake = gSnakeControl->mPosition;
    ElectricFloorReadMessages(self);
    if (self->mIsOff == 1) {
        Body* body = &self->mBody;

        lbl_80573028 = 0;
        if (self->mBody.mObject != NULL) {
            fn_7F042AAC(body);
            fn_7F04272C(body, self->mModelOff, 2);
            fn_7F042B20(body, &self->mLighting);
        } else {
            ActorEnd(self);
        }
        return;
    }
    ElectricFloorStrikeThings(self);
    if (snake.x > self->mMinX && snake.x < self->mMaxX && snake.z > self->mMinZ && snake.z < self->mMaxZ) {
        if (self->mIsSnakeOn == 0) {
            self->mTime = 30;
        }
        self->mIsSnakeOn = 1;
        if (gSnakeStatus & 0x4000) {
            lbl_80573028 = 1;
        }
    } else {
        if (self->mIsSnakeOn == 1) {
            self->mGlow = 120;
        }
        self->mIsSnakeOn = 0;
    }
    if (--self->mTime < 30) {
        if (self->mIsSnakeOn) {
            if (--self->mSnakeWait == 0) {
                switch ((u32)Random() % 6) {
                case 0:
                    part = 0;
                    break;
                case 1:
                    part = 12;
                    break;
                case 2:
                    part = 6;
                    break;
                case 3:
                    part = 10;
                    break;
                case 4:
                    part = 4;
                    break;
                case 5:
                    part = 8;
                    break;
                default:
                    part = 0;
                    break;
                }
                number = (u32)Random() % kPlaces;
                from.x = self->mSpreadX * RandomBothWays() + self->mPlacesX[number / kColumns];
                from.y = -100.0f;
                from.z = self->mSpreadZ * RandomBothWays() + self->mPlacesZ[number % kColumns];
                from.w = 1.0f;
                PSVEC4Add(&from, SNAKE_PART(part, 3), &by);
                PSVEC4Scale(&by, &by, 0.5f);
                by.x += 250.0f * RandomBothWays();
                by.y += 250.0f * RandomBothWays() + 500.0f;
                by.z += 250.0f * RandomBothWays();
                fn_7F188BE8(SNAKE_PART(part, 3), &by, &from, 10.0f * RandomBothWays() + 30.0f, 1.0f, &self->mColor, 1, 15);
                SoundPlayAt(0x54C, &gSnakePosition, 0);
                matrix = kIdentity;
                matrix.mRow[3] = from;
                low.x = 0xA00;
                low.y = 0;
                low.z = 0;
                high.x = 0x400;
                high.y = 0x400;
                high.z = 1;
                fn_7F1D4B50(30, &matrix, &low, &high, 1.0f, 50.0f * RandomBothWays() + 200.0f, 10.0f, 1.0f, &self->mColor, 20);
                self->mSnakeWait = (Random() & 7) + 3;
                self->mGlow = 39;
            }
        } else if (--self->mWait == 0) {
            number = (u32)Random() % kPlaces;
            start.x = self->mSpreadX * RandomBothWays() + self->mPlacesX[number / kColumns];
            start.y = -100.0f;
            start.z = self->mSpreadZ * RandomBothWays() + self->mPlacesZ[number % kColumns];
            start.w = 1.0f;
            /* to one of the places next to it; the three "& 1" with three cases are the game's */
            switch (number) {
            case 0:
                switch (Random() & 1) {
                case 0:
                    number++;
                    break;
                case 1:
                    number += kColumns;
                    break;
                }
                break;
            case 1:
            case 2:
                switch ((u32)Random() % 3) {
                case 0:
                    number++;
                    break;
                case 1:
                    number--;
                    break;
                case 2:
                    number += kColumns;
                    break;
                }
                break;
            case 3:
                switch (Random() & 1) {
                case 0:
                    number--;
                    break;
                case 1:
                    number += kColumns;
                    break;
                }
                break;
            case 4:
                switch (Random() & 1) {
                case 0:
                    number++;
                    break;
                case 1:
                    number += kColumns;
                    break;
                case 2:
                    number -= kColumns;
                    break;
                }
                break;
            case 5:
            case 6:
                switch (Random() & 3) {
                case 0:
                    number++;
                    break;
                case 1:
                    number--;
                    break;
                case 2:
                    number += kColumns;
                    break;
                case 3:
                    number -= kColumns;
                    break;
                }
                break;
            case 7:
                switch ((u32)Random() % 3) {
                case 0:
                    number--;
                    break;
                case 1:
                    number += kColumns;
                    break;
                case 2:
                    number -= kColumns;
                    break;
                }
                break;
            case 8:
                switch (Random() & 1) {
                case 0:
                    number++;
                    break;
                case 1:
                    number -= kColumns;
                    break;
                }
                break;
            case 9:
            case 10:
                switch (Random() & 1) {
                case 0:
                    number++;
                    break;
                case 1:
                    number--;
                    break;
                case 2:
                    number -= kColumns;
                    break;
                }
                break;
            case 11:
                switch (Random() & 1) {
                case 0:
                    number--;
                    break;
                case 1:
                    number -= kColumns;
                    break;
                }
                break;
            }
            from.x = self->mSpreadX * RandomBothWays() + self->mPlacesX[number / kColumns];
            from.y = -100.0f;
            from.z = self->mSpreadZ * RandomBothWays() + self->mPlacesZ[number % kColumns];
            from.w = 1.0f;
            PSVEC4Add(&start, &from, &by);
            PSVEC4Scale(&by, &by, 0.5f);
            by.x += 200.0f * RandomBothWays();
            by.y += 150.0f * RandomBothWays() + 300.0f;
            by.z += 200.0f * RandomBothWays();
            fn_7F188BE8(&start, &by, &from, 5.0f * RandomBothWays() + 15.0f, 1.0f, &self->mColor, 0, 4);
            SoundPlaySpaced(0x4E, &by, 0, 15);
            matrix = kIdentity;
            matrix.mRow[3] = start;
            low.x = 0xA00;
            low.y = 0;
            low.z = 0;
            high.x = 0x400;
            high.y = 0x400;
            high.z = 1;
            fn_7F1D4B50(16, &matrix, &low, &high, 1.0f, 25.0f * RandomBothWays() + 100.0f, 10.0f, 1.0f, &self->mColor, 10);
            matrix.mRow[3] = from;
            fn_7F1D4B50(16, &matrix, &low, &high, 1.0f, 25.0f * RandomBothWays() + 100.0f, 10.0f, 1.0f, &self->mColor, 10);
            self->mLightAt = by;
            self->mLightFrames = 4;
            {
                Object* object;
                Lighting* lighting;
                LightSources* sources;

                object = ChannelFindObject(gChannels, NameHash("area11a"));
                lighting = LightingSpare();
                sources = &object->mLights;
                sources->mKinds[0] = kLightLamp;
                sources->mLights[0] = NULL;
                sources->mCount = 1;
                sources->mMode = 0;
                lighting->mX[0] = by.x;
                lighting->mY[0] = by.y;
                lighting->mZ[0] = by.z;
                lighting->mPower[0] = 50.0f;
                lighting->mColors[0].x = self->mColor.x;
                lighting->mColors[0].y = self->mColor.y;
                lighting->mColors[0].z = self->mColor.z;
                lighting->mColors[0].w = 255.0f;
                ObjectSetLights(object, lighting, sources);
            }
            self->mWait = (u32)Random() % 10 + 4;
        }
    }
    if (self->mLightFrames > 0) {
        LightAddPoint(&self->mLightAt, 50.0f * self->mLightFrames + 1500.0f, 100.0f * self->mLightFrames + 3000.0f,
                      (s32)self->mColor.z << 8 | ((s32)self->mColor.x << 24 | (s32)self->mColor.y << 16), 0x300);
        self->mLightFrames--;
        if (self->mLightFrames == 0) {
            Object* object;
            Lighting* lighting;
            LightSources* sources;

            object = ChannelFindObject(gChannels, NameHash("area11a"));
            lighting = LightingSpare();
            sources = &object->mLights;
            sources->mCount = 0;
            sources->mMode = 0;
            lighting->mX[0] = 0.0f;
            lighting->mY[0] = 0.0f;
            lighting->mZ[0] = 0.0f;
            lighting->mPower[0] = 0.0f;
            lighting->mColors[0].x = 0.0f;
            lighting->mColors[0].y = 0.0f;
            lighting->mColors[0].z = 0.0f;
            lighting->mColors[0].w = 0.0f;
            ObjectSetLights(object, lighting, sources);
        }
    }
    if (self->mGlow > 0) {
        f32 reach, radius;

        if (self->mGlow % 3 == 0) {
            size = 10.0f * RandomBothWays() + 20.0f;
            SoundPlaySpaced(0x4E, &gSnakePosition, 0, 10);
            switch ((u32)Random() % 6) {
            case 0:
                SNAKE_ARC(0, 14, 2, 10.0f, 15);
                break;
            case 1:
                SNAKE_ARC(0, 18, 2, 10.0f, 19);
                break;
            case 2:
                SNAKE_ARC(11, 4, 0, 10.0f, 6);
                break;
            case 3:
                SNAKE_ARC(11, 8, 0, 80.0f, 10);
                break;
            case 4:
                SNAKE_ARC(0, 2, 2, 80.0f, 3);
                break;
            case 5:
                SNAKE_ARC(0, 2, 2, -10.0f, 7);
                break;
            }
            switch ((u32)Random() % 6) {
            case 0:
                SNAKE_ARC(0, 14, 2, -10.0f, 15);
                break;
            case 1:
                SNAKE_ARC(0, 18, 2, 10.0f, 19);
                break;
            case 2:
                SNAKE_ARC(12, 4, 0, 10.0f, 6);
                break;
            case 3:
                SNAKE_ARC(12, 8, 0, -10.0f, 10);
                break;
            case 4:
                SNAKE_ARC(12, 2, 2, -50.0f, 13);
                break;
            case 5:
                SNAKE_ARC(12, 2, 2, -50.0f, 17);
                break;
            }
        }
        PSVEC4Scale(&gChannels[kChannelMain].mCamera.mRow[2], &at, -2000.0f);
        PSVEC4Add(&at, &gSnakePosition, &at);
        reach = self->mGlow * (500.0f * RandomBothWays() + 3000.0f) / 40.0f;
        radius = self->mGlow * (250.0f * RandomBothWays() + 1500.0f) / 40.0f;
        LightAddPoint(&at, radius, reach, (s32)self->mColor.z << 16 | ((s32)self->mColor.x | (s32)self->mColor.y << 8), 0x300);
        self->mGlow--;
    }
    if (self->mTime == 0) {
        self->mTime = (u32)Random() % 90 + 30;
    }
}

static void ElectricFloorEnd(ElectricFloor* self) {
    if (self->mBody.mObject != NULL) {
        fn_7F023E10(&self->mControl);
        fn_7F042AAC(&self->mBody);
    }
}

static void ElectricFloorInit(ElectricFloor* self, s32 name, s32 map) {
    f32 size, part, part2;

    self->mMinX = ScriptNumber('a', 0);
    self->mMaxX = ScriptNumber('b', 0);
    self->mMinZ = ScriptNumber('c', 0);
    self->mMaxZ = ScriptNumber('d', 0);
    self->mHeight = ScriptNumber('e', 0);
    if (ScriptFind('m') != NULL) {
        Control* control;
        Body* body;

        self->mModelOn = ScriptNextNumber();
        self->mModelOff = ScriptNextNumber();
        control = &self->mControl;
        fn_7F022FB4(control, name, map, 0);
        fn_7F023F7C(control, -1, -2, -1);
        control->mFlags |= 3;
        control->x30_ = 0;
        body = &self->mBody;
        fn_7F04272C(body, self->mModelOn, 2);
        fn_7F042B20(body, &self->mLighting);
    }
    size = self->mMaxX - self->mMinX;
    part = 0.2f * size;
    self->mPlacesX[0] = self->mMaxX - part;
    self->mPlacesX[1] = self->mMaxX - size / 2.0f;
    self->mPlacesX[2] = self->mMinX + part;
    self->mSpreadX = 0.9f * part;
    size = self->mMaxX - self->mMinX;       /* the game takes the other side here, too */
    part = 0.12f * size;
    part2 = 0.36f * size;
    self->mPlacesZ[0] = self->mMaxZ - part;
    self->mPlacesZ[1] = self->mMaxZ - part2;
    self->mPlacesZ[2] = self->mMinZ + part2;
    self->mPlacesZ[3] = self->mMinZ + part;
    self->mSpreadZ = 0.9f * part;
    self->mTime = 30;
    self->mSnakeWait = (u32)Random() % 10 + 15;
    self->mWait = (u32)Random() % 10 + 15;
    self->mGlow = 0;
    self->mMiddle.x = 0.5f * (self->mMaxX + self->mMinX);
    self->mMiddle.y = 0.0f;
    self->mMiddle.z = 0.5f * (self->mMaxZ + self->mMinZ);
    self->mMiddle.w = 1.0f;
    self->mFrame = 0;
    self->mColor.x = 32.0f;
    self->mColor.y = 100.0f;
    self->mColor.z = 190.0f;
    self->mColor.w = 64.0f;
    lbl_80573028 = 0;
}

void* NewElectricFloor(s32 name, s32 map) {
    ElectricFloor* self = ActorNew(9, kActorNoLowMemory, sizeof(ElectricFloor), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)ElectricFloorUpdate, (ActorFunc)ElectricFloorEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        self->mName = name;
        ElectricFloorInit(self, name, map);
    }
    return self;
}
