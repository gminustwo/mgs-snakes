#include "Engine/Actor.h"
#include "Engine/gcn_dgd.h"
#include "Engine/Script.h"
#include "Game/StageTexts.h"
#include "Game/TextWindow.h"
#include "Sdk/DVD.h"
#include "Sdk/VI.h"

/* The names at the end of the game: a text of the stage's file whose lines go up the screen. In the text "&" begins a command:
     &l100 &r500  goes on in the same line, left or right aligned there (no number: at the usual place)
     &c           in the middle
     &dl &dr &dc  how the next lines are aligned
     &ml12 &mr500 the usual places
     &h24         how high the lines are
     &s2          calls one of the script's functions
     &O           an apostrophe
     &e           the end */

enum { kLines = 50 };

enum { kAlignRight = 1, kAlignLeft = 2, kAlignMiddle = 3 };

typedef struct RollLine {
    void* mWindow;                  /* 0x00 */
    s32 mY;                         /* 0x04  4096 a pixel */
    s32 mIsUsed;                    /* 0x08 */
    s32 mHeight;                    /* 0x0C */
    s32 mAlign;                     /* 0x10 */
    s32 mX;                         /* 0x14 */
    s32 mWidth;                     /* 0x18  of the text, drawn 24 pixels high */
} RollLine;
CHECK_SIZEOF(RollLine, 0x1C);

typedef struct StaffRoll {
    ActorListEnd mActor;            /* 0x000 */
    RollLine mLines[kLines];        /* 0x020 */
    char* mAt;                      /* 0x598  the text that isn't on the screen yet */
    s32 mSpeed;                     /* 0x59C  a frame */
    s32 mWait;                      /* 0x5A0  this far until the next line */
    s32 mEndScript;                 /* 0x5A4  -1: none */
    s32 mIsRead;                    /* 0x5A8  the text's end was seen */
    s32 mAlign;                     /* 0x5AC */
    s32 mLeft;                      /* 0x5B0 */
    s32 mRight;                     /* 0x5B4 */
    s32 mHeight;                    /* 0x5B8 */
    s32 mScripts[4];                /* 0x5BC */
    s32 mFrames;                    /* 0x5CC */
    s32 mTime;                      /* 0x5D0  the television's frames */
    s32 mLastTime;                  /* 0x5D4 */
    s32 mLength;                    /* 0x5D8  of mText */
    char mText[0x100];              /* 0x5DC  what goes into the line */
    RollLine* mLine;                /* 0x6DC  the one that is made */
} StaffRoll;
CHECK_SIZEOF(StaffRoll, 0x6E0);

static void StaffRollEnd(StaffRoll* self) {
    u32 i;

    for (i = 0; i < kLines; i++) {
        if (self->mLines[i].mWindow != NULL) {
            ActorEnd(self->mLines[i].mWindow);
        }
    }
    gFrameWait = 1;
}

static s32 StaffRollNumber(StaffRoll* self) {
    s32 number = 0;

    while (*self->mAt >= '0' && *self->mAt <= '9') {
        number *= 10;
        number += *self->mAt - '0';
        self->mAt++;
    }
    return number;
}

static void RollLineStart(StaffRoll* self) {
    self->mLine->mY = 480 << 12;
    self->mLine->mIsUsed = 1;
}

static RollLine* RollLineNew(StaffRoll* self);

static void StaffRollCommands(StaffRoll* self) {
    s32 number;
    s32 isCommand;

    do {
        isCommand = 0;
        while (*self->mAt == '&') {
            isCommand = 1;
            switch (self->mAt[1]) {
            case 'e':
                self->mAt += 2;
                self->mIsRead = 1;
                break;
            case 'd':
                self->mAt += 2;
                switch (*self->mAt) {
                case 'l':
                    self->mAlign = kAlignLeft;
                    break;
                case 'r':
                    self->mAlign = kAlignRight;
                    break;
                case 'c':
                    self->mAlign = kAlignMiddle;
                    break;
                }
                self->mLine->mAlign = self->mAlign;
                self->mAt++;
                break;
            case 'm':
                self->mAt += 2;
                switch (*self->mAt) {
                case 'l':
                    self->mAt++;
                    self->mLeft = StaffRollNumber(self);
                    break;
                case 'r':
                    self->mAt++;
                    self->mRight = StaffRollNumber(self);
                    break;
                }
                self->mLine->mX = number;       /* the game's mistake: the last number of &l, &r or &s, or anything */
                break;
            case 'h':
                self->mAt += 2;
                self->mHeight = StaffRollNumber(self);
                if (self->mLength == 0) {
                    self->mLine->mHeight = self->mHeight;
                }
                break;
            case 'c':
                self->mAt += 2;
                self->mLine->mAlign = kAlignMiddle;
                break;
            case 'r':
                self->mAt += 2;
                number = StaffRollNumber(self);
                if (number == 0) {
                    number = self->mRight;
                }
                if (self->mLength != 0) {
                    self->mText[self->mLength] = '\n';
                    self->mLine->mWidth = fn_7F19C814(self->mLine->mWindow, 0, 0, 640, 24, 0, 0, self->mText);
                    RollLineStart(self);
                    self->mLine = RollLineNew(self);
                }
                self->mLine->mAlign = kAlignRight;
                self->mLine->mX = number;
                break;
            case 'l':
                self->mAt += 2;
                number = StaffRollNumber(self);
                if (number == 0) {
                    number = self->mLeft;
                }
                if (self->mLength != 0) {
                    self->mText[self->mLength] = '\n';
                    self->mLine->mWidth = fn_7F19C814(self->mLine->mWindow, 0, 0, 640, 24, 0, 0, self->mText);
                    RollLineStart(self);
                    self->mLine = RollLineNew(self);
                }
                self->mLine->mAlign = kAlignLeft;
                self->mLine->mX = number;
                break;
            case 'O':
                self->mAt += 2;
                self->mText[self->mLength] = '\'';
                self->mLength++;
                break;
            case 's':
                self->mAt += 2;
                number = StaffRollNumber(self);
                if (self->mScripts[number] != 0) {
                    ScriptCall(self->mScripts[number], NULL);
                }
                break;
            default:
                isCommand = 0;
                self->mText[self->mLength] = *self->mAt;
                self->mLength++;
                self->mAt++;
                break;
            }
        }
    } while (isCommand);
}

static void StaffRollRead(StaffRoll* self) {
    self->mLength = 0;
    while (*self->mAt != '\n' && !self->mIsRead) {
        if (*self->mAt == '&') {
            StaffRollCommands(self);
        } else {
            self->mText[self->mLength] = *self->mAt;
            self->mAt++;
            self->mLength++;
        }
    }
    self->mAt++;
    self->mText[self->mLength] = '\n';
    self->mLine->mWidth = fn_7F19C814(self->mLine->mWindow, 0, 0, 640, 24, 0, 0, self->mText);
}

/* How high the whole text is. */
static s32 StaffRollHeight(StaffRoll* self) {
    s32 all = 0;
    s32 isRead = 0;
    s32 height = 24;
    char* at = self->mAt;

    while (!isRead) {
        while (*at != '\n' && !isRead) {
            if (*at == '&') {
                if (at[1] == 'e') {
                    isRead = 1;
                    at += 2;
                }
                if (at[1] == 'h') {
                    height = 0;
                    at += 2;
                    while (*at >= '0' && *at <= '9') {
                        height *= 10;
                        height += *at - '0';
                        at++;
                    }
                }
            }
            at++;
        }
        at++;
        all = height + all;
        all += 10;
    }
    return all;
}

/* NULL: all are on the screen */
static RollLine* RollLineNew(StaffRoll* self) {
    s32 i;

    for (i = 0; i < kLines; i++) {
        if (self->mLines[i].mIsUsed == 0) {
            self->mLines[i].mIsUsed = 1;
            fn_7F19C738(self->mLines[i].mWindow);
            self->mLines[i].mHeight = self->mHeight;
            self->mLength = 0;
            switch (self->mAlign) {
            case kAlignRight:
                self->mLines[i].mX = self->mRight;
                break;
            case kAlignLeft:
                self->mLines[i].mX = self->mLeft;
                break;
            case kAlignMiddle:
                self->mLines[i].mX = 0;
                break;
            }
            self->mLines[i].mAlign = self->mAlign;
            return &self->mLines[i];
        }
    }
    return NULL;
}

static void StaffRollUpdate(StaffRoll* self) {
    RollLine* line;
    u32 i;
    s32 count, now;

    if (!self->mIsRead && self->mWait <= 0) {
        line = RollLineNew(self);
        if (line != NULL) {
            self->mLine = line;
            StaffRollRead(self);
            RollLineStart(self);
            self->mWait += (self->mHeight + 10) << 12;
        } else {
            self->mWait += 34 << 12;
        }
    }
    for (i = 0; i < kLines; i++) {
        if (self->mLines[i].mIsUsed) {
            s32 left, top, bottom;
            f32 scale;

            top = self->mLines[i].mY * 16 / 4096;           /* sixteenths of a pixel */
            bottom = top + self->mLines[i].mHeight * 16;
            scale = self->mLines[i].mHeight / 24.0f;
            left = self->mLines[i].mX;
            switch (self->mLines[i].mAlign) {
            case kAlignRight:
                left = self->mLines[i].mX - self->mLines[i].mWidth * scale;
                break;
            case kAlignLeft:
                left = self->mLines[i].mX;
                break;
            case kAlignMiddle:
                left = 256.0f - self->mLines[i].mWidth * scale / 2.0f;
                break;
            }
            left *= 16;
            fn_7F19C850(self->mLines[i].mWindow, left + 32, top + 32, 32.0f + (16.0f * (640.0f * scale) + left), bottom + 36, 0, 0, 640, 28,
                        0xFF000000);
            fn_7F19C850(self->mLines[i].mWindow, left, top, 16.0f * (640.0f * scale) + left, bottom + 64, 0, 0, 640, 28, 0xFFFFFFFF);
        }
    }
    now = VIGetRetraceCount();
    self->mTime += now - self->mLastTime;
    self->mFrames++;
    self->mLastTime = now;
    count = 0;
    for (i = 0; i < kLines; i++) {
        self->mLines[i].mY -= self->mSpeed;
        if (self->mLines[i].mY < -(48 << 12)) {
            self->mLines[i].mIsUsed = 0;
        }
        if (self->mLines[i].mIsUsed) {
            count++;
        }
    }
    self->mWait -= self->mSpeed;
    if (self->mIsRead && count == 0 && self->mEndScript != -1) {
        ScriptCall(self->mEndScript, NULL);
        ActorEnd(self);
    }
}

static s32 StaffRollInit(StaffRoll* self) {
    s32 name;
    u32 i;
    s32 height;

    switch (fn_8004DB8C()->mGame[3]) {
    default:
        name = 0x33F776;
        break;
    case 'P':
        name = 0xCC7FB3;
        break;
    case 'J':
        name = 0x1B8FB3;
        break;
    }
    self->mIsRead = 0;
    self->mAt = StageText(name, 0);
    self->mHeight = 24;
    self->mLeft = 12;
    self->mRight = 500;
    self->mEndScript = ScriptNumber('p', -1);
    if (ScriptFind('s') != NULL) {
        self->mScripts[0] = ScriptNextNumber();
        self->mScripts[1] = ScriptNextNumber();
        self->mScripts[2] = ScriptNextNumber();
        self->mScripts[3] = ScriptNextNumber();
    }
    for (i = 0; i < kLines; i++) {
        if (self->mLines[i].mWindow == NULL) {
            self->mLines[i].mWindow = fn_7F19CE98(650, 34, 0);
            if (self->mLines[i].mWindow == NULL) {
                return 1;
            }
        }
    }
    height = StaffRollHeight(self);
    self->mTime = 0;
    self->mLastTime = VIGetRetraceCount();
    self->mSpeed = 2.0f * (4096.0f * (height / 18900.0f));      /* 18900: how many frames it may take, a guess */
    self->mWait = 0;
    self->mFrames = 0;
    gFrameWait = 2;
    return 0;
}

void* NewStaffRoll(void) {
    StaffRoll* self = ActorNew(3, 0x2000, sizeof(StaffRoll), 0);

    if (self != NULL) {
        ActorSetFuncs(self, (ActorFunc)StaffRollUpdate, (ActorFunc)StaffRollEnd);
        if (StaffRollInit(self) < 0) {
            ActorEnd(self);
            return NULL;
        }
    }
    return self;
}
