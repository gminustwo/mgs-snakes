#include "Engine/DisplayLists.h"
#include "Engine/DrawCall.h"
#include "Engine/Script.h"
#include "Engine/ViewClear.h"
#include "Game/CodecScreen.h"
#include "Game/CodecTools.h"
#include "Game/Font.h"
#include "Game/Texts.h"
#include "Runtime/String.h"

/* The frequencies that the codec remembers, and the list of them on its screen. */

/* A name, drawn into a picture. */
typedef struct MemoryText {
    TextPicture mPicture;           /* 0x00 */
    u8* mPixels;                    /* 0x44 */
    s32 mWidth, mHeight;            /* 0x48 */
    s32 mSize;                      /* 0x50  bytes */
    s32 mLeft, mTop;                /* 0x54  on the screen, 512 x 448 */
    s32 mShownWidth, mShownHeight;  /* 0x5C */
} MemoryText;
CHECK_SIZEOF(MemoryText, 0x64);

typedef struct MemoryLine {
    Picture* mBox;                  /* 0x00  where the name goes */
    Picture* mPlace;                /* 0x04  where the frequency goes */
    Picture* mFrequency;            /* 0x08  only for the lines that are used: the others' isn't set */
    MemoryText mText;               /* 0x0C */
} MemoryLine;
CHECK_SIZEOF(MemoryLine, 0x70);

typedef struct MemoryList {
    Actor mActor;                   /* 0x000 */
    s32 mLayout;                    /* 0x030 */
    Picture* mPicture;              /* 0x034  nothing is ever done with it */
    DrawCall* mDraw;                /* 0x038 */
    u8 x3c_[4];
    MemoryLine mLines[kCodecMemories];  /* 0x040 */
    DisplayLists mLists;            /* 0x3C0 */
    u8 x3dc_[4];
    u32 mPalettes[16][4];           /* 0x3E0 */
    s32 mChosen;                    /* 0x4E0 */
    u8 x4e4_[0xC];
} MemoryList;
CHECK_SIZEOF(MemoryList, 0x4F0);

typedef struct CodecMemory {
    s16 mIsUsed;                    /* 0x0 */
    s16 mFrequency;                 /* 0x2  the last three digits */
    s32 mText;                      /* 0x4  its number in the file of texts */
} CodecMemory;

/* by lines, which run down first: two columns of four */
static s32 sBoxes[kCodecMemories] = {0x4820F2, 0x4820F6, 0x4820F3, 0x4820F7, 0x4820F4, 0x4820F8, 0x4820F5, 0x4820F9};
static s32 sPlaces[kCodecMemories] = {0x5450E3, 0x5450E7, 0x5450E4, 0x5450E8, 0x5450E5, 0x5450E9, 0x5450E6, 0x5450EA};
static s32 sDigits[10] = {0x38E1D0, 0x38E1D1, 0x38E1D2, 0x38E1D3, 0x38E1D4, 0x38E1D5, 0x38E1D6, 0x38E1D7, 0x38E1D8, 0x38E1D9};
static CodecMemory sMemories[kCodecMemories] = {
    {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1}, {0, 0, -1},
};
s32 gCodecMemoryLine = -1;

static MemoryList* sList;
static s32 sLineOf[kCodecMemories];         /* of an entry; -1: it isn't used */
static s32 sEntryOn[kCodecMemories];        /* on a line; -1: none */

static void MemoryDraw(MemoryList* self, s32 chosen);

char* CodecMemoryText(s32 number) {
    if (number < 0 || number > kCodecMemories - 1) {
        return NULL;
    }
    return TextGet(4, sMemories[number].mText);
}

s32 CodecMemoryCount(void) {
    s32 count = 0;
    s32 i;

    for (i = 0; i < kCodecMemories; i++) {
        if (sMemories[i].mIsUsed) {
            count++;
        }
    }
    return count;
}

s32 CodecMemoryFrequency(s32 line) {
    s32 number = sEntryOn[line];

    if (number < 0 || number > kCodecMemories - 1) {
        return -1;
    }
    return sMemories[number].mFrequency;
}

s32 CodecMemorySet(s32 number, s32 frequency, s32 text) {
    if (number < 0 || number > kCodecMemories - 1) {
        return -1;
    }
    sMemories[number].mFrequency = frequency;
    sMemories[number].mText = text;
    sMemories[number].mIsUsed = 1;
    return 0;
}

s32 CodecMemoryChoose(s32 line) {
    MemoryList* self = sList;
    s32 number = sEntryOn[line];

    if (line < 0 || line > kCodecMemories - 1) {
        return -1;
    }
    if (number < 0) {
        return -1;
    }
    if (sMemories[number].mText < 0) {
        return -1;
    }
    if (self->mChosen != line) {
        MemoryDraw(self, line);
        self->mChosen = line;
    }
    return 0;
}

static void MemoryUpdate(MemoryList* self) {
}

static void MemoryEnd(MemoryList* self) {
    s32 i;

    if (self->mPicture != NULL) {
        fn_7F2E18D4(self->mPicture);
    }
    DrawCallHide(self->mDraw);
    DrawCallFree(self->mDraw);
    fn_7F2EA3DC(&self->mLists);
    for (i = 0; i < kCodecMemories; i++) {
        CodecFreeLater(self->mLines[i].mText.mPixels);
        if (sMemories[i].mIsUsed) {
            fn_7F2E18D4(self->mLines[i].mFrequency);
        }
    }
    FontSet(2, ScriptFont());
    if (self == sList) {
        sList = NULL;
    }
}

static void MemoryShow(MemoryList* self) {
    if (self != NULL) {
        fn_7F2EA6CC(&self->mLists);
    }
}

static void MemoryDraw(MemoryList* self, s32 chosen) {
    GXColor bright = {255, 255, 255, 255};
    GXColor dim = {88, 192, 168, 128};
    s32 i;
    DisplayLists* before;

    fn_7F2EA428(&self->mLists);
    before = fn_7F2EA4A0(&self->mLists);
    for (i = 0; i < kCodecMemories; i++) {
        if (sMemories[i].mIsUsed) {
            MemoryText* text = &self->mLines[i].mText;
            f32 left = text->mLeft;
            f32 top = text->mTop;
            f32 width = text->mShownWidth;
            f32 height = text->mShownHeight;
            GXColor color;

            if (i == chosen) {
                color = bright;
            } else {
                color = dim;
            }
            fn_7F2EAB18(&text->mPicture.mTexture, 16.0f * left, 16.0f * top, 16.0f * (left + width), 16.0f * (top + height), color);
        }
    }
    fn_7F2EA688(&self->mLists, before);
}

static void fn_7F196D28(MemoryList* self, MemoryText* text) {
}

/* The places in the layout count 512 x 384; the text is made for 640 x 480. */
static void MemoryMakeText(MemoryLine* line) {
    MemoryText* text = &line->mText;

    line->mText.mLeft = line->mBox->mBox.mFrom.x;
    line->mText.mTop = line->mBox->mBox.mFrom.y;
    line->mText.mShownWidth = line->mBox->mBox.mTo.x - line->mText.mLeft;
    text->mShownHeight = line->mBox->mBox.mTo.y - line->mText.mTop;
    text->mLeft = text->mLeft * 512 / 512.0f;
    text->mTop = text->mTop * 448 / 384.0f;
    text->mShownWidth = text->mShownWidth * 512 / 512.0f;
    text->mShownHeight = text->mShownHeight * 448 / 384.0f;
    text->mWidth = text->mShownWidth * 640 / 512.0f + 48.0f;
    text->mHeight = text->mShownHeight * 480 / 384.0f;
    text->mWidth += text->mWidth & 1;
    text->mHeight += text->mHeight & 1;
    text->mHeight = (text->mHeight + 7) / 8 * 8;
    text->mWidth = (text->mWidth + 7) / 8 * 8;
    text->mSize = text->mWidth * text->mHeight * 4 / 8;
    text->mPixels = CodecAlloc(text->mSize);
    memset(text->mPixels, 0, text->mSize);
    TextPictureInit(&text->mPicture, text->mPixels, text->mWidth, text->mHeight, 0, 8, 2);
}

static void MemoryMakeLine(MemoryList* self, MemoryLine* line) {
    MemoryMakeText(line);
    fn_7F196D28(self, &line->mText);
}

static void MemoryShowPicture(void* self, Picture* picture) {
    picture->mFlags &= ~kPictureUnseen;
}

static void MemoryMakeFrequency(MemoryList* self, MemoryLine* line, s32 number) {
    if (sMemories[number].mIsUsed) {
        s32 frequency = sMemories[number].mFrequency;
        s32 place = sLineOf[number];
        struct LayoutShape* shape;
        Picture* picture;

        shape = fn_7F2E5028(self->mLayout, 0x7A0236);
        if (shape != NULL) {
            s32 digit = sDigits[frequency / 100 % 10];

            fn_7F2E5104(shape, digit, digit, 1.0f);
        }
        shape = fn_7F2E5028(self->mLayout, 0x798256);
        if (shape != NULL) {
            s32 digit = sDigits[frequency / 10 % 10];

            fn_7F2E5104(shape, digit, digit, 1.0f);
        }
        shape = fn_7F2E5028(self->mLayout, 0x798237);
        if (shape != NULL) {
            s32 digit = sDigits[frequency % 10];

            fn_7F2E5104(shape, digit, digit, 1.0f);
        }
        picture = fn_7F2E4FB0(self->mLayout, 0x229397);
        if (picture != NULL) {
            line->mFrequency = fn_7F2E20A8(picture);
            fn_7F2E19C4(line->mFrequency, &fn_7F2E4FB0(self->mLayout, sPlaces[place])->mPlace);
            fn_7F2E788C(self, line->mFrequency, MemoryShowPicture);
        }
    }
}

static void fn_7F1971CC(MemoryList* self) {
}

static void fn_7F1971D0(MemoryList* self) {
}

static s32 MemoryInit(MemoryList* self, s32 layout, s32 chosen) {
    s32 i;
    s32 line;
    Text text;

    if (sList != NULL) {
        return -1;
    }
    sList = self;
    self->mLayout = layout;
    self->mChosen = chosen;
    self->mPicture = fn_7F2E17D4(0, 4, NULL);
    self->mPicture->mFlags &= ~kPictureUnseen;
    FontSet(2, ScriptFont());
    TextPaletteSet(self->mPalettes, 0, 0x80C8C8C8, 0x80000000);
    self->mPalettes[0][0] &= 0xFFFFFF;
    line = 0;
    for (i = 0; i < kCodecMemories; i++) {
        sEntryOn[i] = -1;
        sLineOf[i] = -1;
    }
    for (i = 0; i < kCodecMemories; i++) {
        if (sMemories[i].mIsUsed) {
            sEntryOn[line] = i;
            sLineOf[i] = line;
            line++;
        }
    }
    for (i = 0; i < kCodecMemories; i++) {
        self->mLines[i].mBox = CodecScreenPicture(sBoxes[i]);
        self->mLines[i].mPlace = CodecScreenPicture(sPlaces[i]);
        MemoryMakeLine(self, &self->mLines[i]);
        MemoryMakeFrequency(self, &self->mLines[i], i);
    }
    fn_7F1971CC(self);
    fn_7F1971D0(self);
    self->mDraw = DrawCallNewMiddle(kDrawCallAlways | kDrawCallLast, 8);
    FontSet(2, ScriptFont());
    for (i = 0; i < kCodecMemories; i++) {
        if (sMemories[i].mIsUsed) {
            char* name;

            TextInit(&text, &self->mLines[sLineOf[i]].mText.mPicture);
            TextSetPlace(&text, 0, 0);
            name = CodecMemoryText(i);
            TextLayout(&text, (u8*)name);
        }
    }
    fn_7F2EA328(&self->mLists, 0x400);
    MemoryDraw(self, chosen);
    DrawCallShow(self->mDraw);
    DrawCallSet(self->mDraw, (DrawCallFunc)MemoryShow, self);
    return 0;
}

void* NewCodecMemory(s32 layout, s32 chosen) {
    MemoryList* self = CodecActorNew(1, sizeof(MemoryList), 0xF0);

    if (self == NULL) {
        return NULL;
    }
    ActorSetFuncs(self, (ActorFunc)MemoryUpdate, (ActorFunc)MemoryEnd);
    self->mActor.mFlags |= 0x80;
    self->mActor.mSibling = NULL;
    self->mActor.mOwner = NULL;
    self->mActor.mChild = NULL;
    self->mActor.mMessage = ActorDefaultMessage;
    if (MemoryInit(self, layout, chosen) != 0) {
        ActorEnd(self);
        return NULL;
    }
    return self;
}

s32 CodecMemoryClear(void) {
    s32 i;

    gCodecMemoryLine = -1;
    for (i = 0; i < kCodecMemories; i++) {
        sMemories[i].mIsUsed = 0;
        sMemories[i].mFrequency = 0;
        sMemories[i].mText = -1;
    }
    return 0;
}
