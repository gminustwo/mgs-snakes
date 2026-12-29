#include "Engine/Actor.h"
#include "Engine/DisplayLists.h"
#include "Engine/DrawCall.h"
#include "Engine/Script.h"
#include "Engine/gcn_dgd.h"
#include "Game/Font.h"
#include "Game/Layout.h"
#include "Game/NewGameMenu.h"
#include "Game/PadRepeat.h"
#include "Game/Picture.h"
#include "Game/ScreenTones.h"
#include "Game/SoundPlace.h"
#include "Game/StageTexts.h"
#include "Game/TextWindow.h"
#include "Game/TitleScreen.h"
#include "Sdk/OS.h"

/* The menu of the briefing's films: three groups of two, five and nine, a fourth way to all of them (a guess), and the way out. A film that has been
   watched is marked, and stays so while the game runs. What is chosen goes to a function of the script, which starts this menu again
   after the film. The pictures and their movements are a layout's; many of the movements exist once for each way some films can be
   marked. */

enum { kGroupLeaves = 4, kGroupChosen = 5, kGroups = 5, kFilms = 17, kFilmPictures = 20, kFadeFrames = 20 };

/* sSeen: a bit for each film, 1 for the script's start; those that the movements depend on */
enum {
    kSeenStart = 1,
    kSeen10 = 0x2,                  /* the first group's first film */
    kSeen20 = 0x8,                  /* the second's first, */
    kSeen22 = 0x20,                 /* and third */
    kSeen33 = 0x800,                /* the third's fourth, */
    kSeen35 = 0x2000,               /* sixth */
    kSeen37 = 0x8000,               /* and eighth */
    kSeenGroup1 = 0x6,
    kSeenGroup2 = 0xF8,
    kSeenGroup3 = 0x1FF00,
    kSeenAll = 0x1FFFF,
    kToldAll = 0x40000,             /* what the script is told only once: all were watched, */
    kToldStart = 0x20000            /* not all */
};

typedef struct Briefing {
    Actor mActor;                   /* 0x000 */
    s32 mName;                      /* 0x030 */
    s32 mIsMoving;                  /* 0x034 */
    s32 mLayout;                    /* 0x038 */
    s32 mFirst;                     /* 0x03C  movements that wait: this one goes before */
    s32 mNext;                      /* 0x040  this one, */
    s32 mAfter;                     /* 0x044  and this one comes after it; 0: none */
    s32 mHasLine;                   /* 0x048  the water's surface goes up first */
    WaterLine mLine;                /* 0x04C */
    DrawCall* mDrawCall;            /* 0x08C */
    DisplayLists mLists;            /* 0x090 */
    s32 mScript;                    /* 0x0AC  the function that is told */
    PadRepeat mPad;                 /* 0x0B0 */
    s32 mGroup;                     /* 0x140  -1: one is being chosen, 1 to 3: a film of it, or kGroup... */
    s32 mItem;                      /* 0x144 */
    s32 mMark;                      /* 0x148  the marked group */
    u8 x14c_[0x14];
    s32 mFade;                      /* 0x160  frames since the choice */
    void* mTone;                    /* 0x164 */
    void* mWindow;                  /* 0x168 */
    s32 mTextShown;                 /* 0x16C */
    s32 mText;                      /* 0x170  at the bottom, -1: none */
    Picture* mPictures[kFilmPictures];      /* 0x174  each film's mark, those of the three groups */
} Briefing;
CHECK_OFFSETOF(Briefing, mGroup, 0x140);
CHECK_OFFSETOF(Briefing, mPictures, 0x174);
CHECK_SIZEOF(Briefing, 0x1C4);

static s32 sSeen;

static void BriefingTell(Briefing* self) {
    ScriptArgs args;
    s32 values[2];

    if (self->mScript != 0 && self->mScript != 1) {
        values[0] = self->mMark;
        values[1] = self->mItem;
        args.mCount = 2;
        args.mValues = values;
        ScriptCall(self->mScript, &args);
    }
}

/* These three find the movements for a film: one when it is chosen, one when the menu comes back from it, and one that marks it after that.
   With the last parameter the film has been watched. */
static void BriefingFilm1(s32 film, s32* chosen, s32* comesBack, s32* marks) {
    s32 go = 0;
    s32 back = 0;
    s32 next = 0;

    switch (film) {
    case 0:
        if (sSeen & kSeen10) {
            go = 0xB55AB4;
            back = 0x2FB7B0;
        } else {
            go = 0xB55AB3;
            back = 0x2FB7AF;
            next = 0xACCCA1;
        }
        break;
    case 1:
        go = 0xF94EBC;
        back = 0x382D54;
        break;
    }
    if (chosen != NULL) {
        *chosen = go;
    }
    if (comesBack != NULL) {
        *comesBack = back;
    }
    if (marks != NULL) {
        *marks = next;
        sSeen |= 2 << film;
    }
}

static void BriefingFilm2(s32 film, s32* chosen, s32* comesBack, s32* marks) {
    s32 go = 0;
    s32 back = 0;
    s32 next = 0;

    switch (film) {
    case 0:
        switch (sSeen & (kSeen20 | kSeen22)) {
        case 0:
            go = 0xE8F9E5;
            back = 0x6356E1;
            next = 0x1FDF93;
            break;
        case kSeen22:
            go = 0xE8F9E6;
            back = 0x6356E2;
            next = 0x1FDF94;
            break;
        case kSeen20:
            go = 0xE8FDE6;
            back = 0x635AE2;
            break;
        case kSeen20 | kSeen22:
            go = 0xE8FDE6;
            back = 0x635AE2;
            break;
        }
        break;
    case 1:
        switch (sSeen & (kSeen22)) {
        case 0:
            go = 0xC5ACC2;
            back = 0x4369F1;
            break;
        case kSeen22:
            go = 0xC5ACC3;
            back = 0x4369F2;
            break;
        }
        break;
    case 2:
        switch (sSeen & (kSeen20 | kSeen22)) {
        case 0:
            go = 0x3D7294;
            back = 0x19457C;
            next = 0x9FB886;
            break;
        case kSeen22:
            go = 0x3D7295;
            back = 0x19457D;
            break;
        case kSeen20:
            go = 0x3D7694;
            back = 0x19497C;
            next = 0x9FBC86;
            break;
        case kSeen20 | kSeen22:
            go = 0x3D7695;
            back = 0x19497D;
            break;
        }
        break;
    case 3:
        switch (sSeen & (kSeen20)) {
        case 0:
            go = 0xF2B545;
            back = 0x3E54B5;
            break;
        case kSeen20:
            go = 0xF2B945;
            back = 0x3E58B5;
            break;
        }
        break;
    case 4:
        switch (sSeen & (kSeen20 | kSeen22)) {
        case 0:
            go = 0x6FC337;
            back = 0xBB62A6;
            break;
        case kSeen22:
            go = 0x6FC338;
            back = 0xBB62A7;
            break;
        case kSeen20:
            go = 0x6FC737;
            back = 0xBB66A6;
            break;
        case kSeen20 | kSeen22:
            go = 0x6FC738;
            back = 0xBB66A7;
            break;
        }
        break;
    }
    if (chosen != NULL) {
        *chosen = go;
    }
    if (comesBack != NULL) {
        *comesBack = back;
    }
    if (marks != NULL) {
        *marks = next;
        sSeen |= 8 << film;
    }
}

static void BriefingFilm3(s32 film, s32* chosen, s32* comesBack, s32* marks) {
    s32 go = 0;
    s32 back = 0;
    s32 next = 0;

    switch (film) {
    case 0:
        switch (sSeen & (kSeen33 | kSeen35 | kSeen37)) {
        case 0:
            go = 0x8AD4A6;
            back = 0x891D5;
            break;
        case kSeen37:
            go = 0x8AD4A7;
            back = 0x891D6;
            break;
        case kSeen35:
            go = 0x8AD4C6;
            back = 0x891F5;
            break;
        case kSeen35 | kSeen37:
            go = 0x8AD4C7;
            back = 0x891F6;
            break;
        case kSeen33:
            go = 0x8AD8A6;
            back = 0x895D5;
            break;
        case kSeen33 | kSeen37:
            go = 0x8AD8A7;
            back = 0x895D6;
            break;
        case kSeen33 | kSeen35:
            go = 0x8AD8C6;
            back = 0x895F5;
            break;
        case kSeen33 | kSeen35 | kSeen37:
            go = 0x8AD8C7;
            back = 0x895F6;
            break;
        }
        break;
    case 1:
        switch (sSeen & (kSeen33 | kSeen35 | kSeen37)) {
        case 0:
            go = 0x62D0B7;
            back = 0xE08DE5;
            break;
        case kSeen37:
            go = 0x62D0B8;
            back = 0xE08DE6;
            break;
        case kSeen35:
            go = 0x62D0D7;
            back = 0xE08E05;
            break;
        case kSeen35 | kSeen37:
            go = 0x62D0D8;
            back = 0xE08E06;
            break;
        case kSeen33:
            go = 0x62D4B7;
            back = 0xE091E5;
            break;
        case kSeen33 | kSeen37:
            go = 0x62D4B8;
            back = 0xE091E6;
            break;
        case kSeen33 | kSeen35:
            go = 0x62D4D7;
            back = 0xE09205;
            break;
        case kSeen33 | kSeen35 | kSeen37:
            go = 0x62D4D8;
            back = 0xE09206;
            break;
        }
        break;
    case 2:
        switch (sSeen & (kSeen33 | kSeen35 | kSeen37)) {
        case 0:
            go = 0xDE4B29;
            back = 0x523913;
            break;
        case kSeen37:
            go = 0xDE4B2A;
            back = 0x523914;
            break;
        case kSeen35:
            go = 0xDE4B49;
            back = 0x523933;
            break;
        case kSeen35 | kSeen37:
            go = 0xDE4B4A;
            back = 0x523934;
            break;
        case kSeen33:
            go = 0xDE4F29;
            back = 0x523D13;
            break;
        case kSeen33 | kSeen37:
            go = 0xDE4F2A;
            back = 0x523D14;
            break;
        case kSeen33 | kSeen35:
            go = 0xDE4F49;
            back = 0x523D33;
            break;
        case kSeen33 | kSeen35 | kSeen37:
            go = 0xDE4F4A;
            back = 0x523D34;
            break;
        }
        break;
    case 3:
        switch (sSeen & (kSeen33 | kSeen35 | kSeen37)) {
        case 0:
            go = 0x904865;
            back = 0x4364F;
            next = 0x65958A;
            break;
        case kSeen37:
            go = 0x904866;
            back = 0x43650;
            next = 0x65958B;
            break;
        case kSeen35:
            go = 0x904885;
            back = 0x4366F;
            next = 0x6595AA;
            break;
        case kSeen35 | kSeen37:
            go = 0x904886;
            back = 0x43670;
            next = 0x6595AB;
            break;
        case kSeen33:
            go = 0x904C65;
            back = 0x43A4F;
            break;
        case kSeen33 | kSeen37:
            go = 0x904C66;
            back = 0x43A50;
            break;
        case kSeen33 | kSeen35:
            go = 0x904C85;
            back = 0x43A6F;
            break;
        case kSeen33 | kSeen35 | kSeen37:
            go = 0x904C86;
            back = 0x43A70;
            break;
        }
        break;
    case 4:
        switch (sSeen & (kSeen35 | kSeen37)) {
        case 0:
            go = 0x5AF385;
            back = 0xD55080;
            break;
        case kSeen37:
            go = 0x5AF386;
            back = 0xD55081;
            break;
        case kSeen35:
            go = 0x5AF3A5;
            back = 0xD550A0;
            break;
        case kSeen35 | kSeen37:
            go = 0x5AF3A6;
            back = 0xD550A1;
            break;
        }
        break;
    case 5:
        switch (sSeen & (kSeen33 | kSeen35 | kSeen37)) {
        case 0:
            go = 0x2B4462;
            back = 0x76E3D1;
            next = 0x9D4B8B;
            break;
        case kSeen37:
            go = 0x2B4463;
            back = 0x76E3D2;
            next = 0x9D4B8C;
            break;
        case kSeen35:
            go = 0x2B4482;
            back = 0x76E3F1;
            break;
        case kSeen35 | kSeen37:
            go = 0x2B4483;
            back = 0x76E3F2;
            break;
        case kSeen33:
            go = 0x2B4862;
            back = 0x76E7D1;
            next = 0x9D4F8B;
            break;
        case kSeen33 | kSeen37:
            go = 0x2B4863;
            back = 0x76E7D2;
            next = 0x9D4F8C;
            break;
        case kSeen33 | kSeen35:
            go = 0x2B4882;
            back = 0x76E7F1;
            break;
        case kSeen33 | kSeen35 | kSeen37:
            go = 0x2B4883;
            back = 0x76E7F2;
            break;
        }
        break;
    case 6:
        switch (sSeen & (kSeen33 | kSeen37)) {
        case 0:
            go = 0xD642CD;
            back = 0x4A30B7;
            break;
        case kSeen37:
            go = 0xD642CE;
            back = 0x4A30B8;
            break;
        case kSeen33:
            go = 0xD646CD;
            back = 0x4A34B7;
            break;
        case kSeen33 | kSeen37:
            go = 0xD646CE;
            back = 0x4A34B8;
            break;
        }
        break;
    case 7:
        switch (sSeen & (kSeen33 | kSeen35 | kSeen37)) {
        case 0:
            go = 0x3C6C84;
            back = 0x183F6C;
            next = 0x41CBDF;
            break;
        case kSeen37:
            go = 0x3C6C85;
            back = 0x183F6D;
            break;
        case kSeen35:
            go = 0x3C6CA4;
            back = 0x183F8C;
            next = 0x2466F1;
            break;
        case kSeen35 | kSeen37:
            go = 0x3C6CA5;
            back = 0x183F8D;
            break;
        case kSeen33:
            go = 0x3C7084;
            back = 0x18436C;
            next = 0x2466F1;
            break;
        case kSeen33 | kSeen37:
            go = 0x3C7085;
            back = 0x18436D;
            break;
        case kSeen33 | kSeen35:
            go = 0x3C70A4;
            back = 0x18438C;
            next = 0x41CFFF;
            break;
        case kSeen33 | kSeen35 | kSeen37:
            go = 0x3C70A5;
            back = 0x18438D;
            break;
        }
        break;
    case 8:
        switch (sSeen & (kSeen33 | kSeen35)) {
        case 0:
            go = 0x8AB6;
            back = 0x74789F;
            break;
        case kSeen35:
            go = 0x8AD6;
            back = 0x7478BF;
            break;
        case kSeen33:
            go = 0x8EB6;
            back = 0x7478BF;
            break;
        case kSeen33 | kSeen35:
            go = 0x8ED6;
            back = 0x747CBF;
            break;
        }
        break;
    }
    if (chosen != NULL) {
        *chosen = go;
    }
    if (comesBack != NULL) {
        *comesBack = back;
    }
    if (marks != NULL) {
        *marks = next;
        sSeen |= 0x100 << film;
    }
}

static const s32 sEnter[kGroups] = {0x41BD7, 0x66EE17, 0xDDEF79, 0x370EDF, 0xBD7DA5};
static const s32 sDown[kGroups] = {0xEA5944, 0xEA6945, 0xEA7946, 0x8BFF27, 0xC4F63F};
static const s32 sUp[kGroups] = {0x8BFF24, 0xEA4945, 0xEA5946, 0xEA6947, 0xC4F64B};

#define SOUND_BACK()    SoundPlay(32, 63, 0xF7)
#define SOUND_MOVE()    SoundPlay(32, 63, 0xF8)
#define SOUND_CHOOSE()  SoundPlay(32, 63, 0xF9)

/* A frame in which nothing on the screen moves. */
static void BriefingChoose(Briefing* self) {
    s32 before = -1;                /* the group that was marked, if that changes */

    self->mText = -1;
    switch (self->mGroup) {
    case -1:
        if (self->mPad.mPressed & kPadCircle) {
            before = self->mMark;
            self->mNext = 0xBD7DA5;
            self->mGroup = kGroupLeaves;
            self->mMark = kGroupLeaves;
            self->mText = -1;
            SOUND_BACK();
        } else if (self->mPad.mPressed & kPadSquare) {
            self->mNext = sEnter[self->mMark];
            self->mGroup = self->mMark;
            self->mItem = 0;
            SOUND_CHOOSE();
        } else {
            switch (self->mPad.mPressed & (kPadUp | kPadDown)) {
            default:
                if (self->mMark != 4) {
                    self->mText = self->mMark + 22;
                }
                break;
            case kPadUp:
                before = self->mMark;
                self->mNext = sUp[self->mMark];
                self->mMark--;
                if (self->mMark < 0) {
                    self->mMark = kGroups - 1;
                }
                SOUND_MOVE();
                break;
            case kPadDown:
                before = self->mMark;
                self->mNext = sDown[self->mMark];
                self->mMark++;
                if (self->mMark >= kGroups) {
                    self->mMark = 0;
                }
                SOUND_MOVE();
                break;
            }
        }
        break;
    case 1:
        if (self->mPad.mPressed & kPadCircle) {
            self->mGroup = -1;
            self->mNext = 0xB00829;
            SOUND_BACK();
        } else if (self->mPad.mPressed & kPadSquare) {
            BriefingFilm1(self->mItem, &self->mNext, NULL, NULL);
            self->mGroup = kGroupChosen;
            SOUND_CHOOSE();
        } else {
            switch (self->mPad.mPressed & (kPadUp | kPadDown)) {
            default:
                self->mText = self->mItem + 26;
                break;
            case kPadUp:
            case kPadDown:
                switch (self->mItem) {
                case 0:
                    if (sSeen & kSeen10) {
                        self->mNext = 0x202763;
                        self->mItem = 1;
                        SOUND_MOVE();
                    }
                    break;
                case 1:
                    self->mNext = 0x99DA;
                    self->mItem = 0;
                    SOUND_MOVE();
                    break;
                }
                break;
            }
        }
        break;
    case 2:
        if (self->mPad.mPressed & kPadCircle) {
            switch (sSeen & (kSeen20 | kSeen22)) {
            case 0:
                self->mNext = 0x165B34;
                break;
            case kSeen22:
                self->mNext = 0x165B35;
                break;
            case kSeen20:
                self->mNext = 0x165B54;
                break;
            case kSeen20 | kSeen22:
                self->mNext = 0x165B55;
                break;
            }
            self->mGroup = -1;
            SOUND_BACK();
        } else if (self->mPad.mPressed & kPadSquare) {
            BriefingFilm2(self->mItem, &self->mNext, NULL, NULL);
            self->mGroup = kGroupChosen;
            SOUND_CHOOSE();
        } else {
            switch (self->mPad.mPressed & (kPadUp | kPadDown)) {
            default:
                self->mText = self->mItem + 28;
                break;
            case kPadUp:
                switch (self->mItem) {
                case 1:
                    self->mNext = 0x14FEBC;
                    self->mItem = 0;
                    break;
                case 2:
                    if (sSeen & kSeen20) {
                        self->mNext = 0x799BBC;
                        self->mItem = 1;
                    } else {
                        self->mNext = 0x96C2A4;
                        self->mItem = 0;
                    }
                    break;
                case 3:
                    if (sSeen & kSeen20) {
                        self->mNext = 0xA2728C;
                    } else {
                        self->mNext = 0xA26E8C;
                    }
                    self->mItem = 2;
                    break;
                case 4:
                    switch (sSeen & (kSeen20 | kSeen22)) {
                    case 0:
                        self->mNext = 0x734DB3;
                        self->mItem = 2;
                        break;
                    case kSeen22:
                        self->mNext = 0xB0DA2;
                        self->mItem = 3;
                        break;
                    case kSeen20:
                        self->mNext = 0x7351B3;
                        self->mItem = 2;
                        break;
                    case kSeen20 | kSeen22:
                        self->mNext = 0xB11A2;
                        self->mItem = 3;
                        break;
                    }
                    break;
                case 0:
                    break;
                }
                SOUND_MOVE();
                break;
            case kPadDown:
                switch (self->mItem) {
                case 0:
                    if (sSeen & kSeen20) {
                        self->mNext = 0x904D7B;
                        self->mItem = 1;
                    } else {
                        self->mNext = 0x44DFB8;
                        self->mItem = 2;
                    }
                    break;
                case 1:
                    self->mNext = 0x8A1C3C;
                    self->mItem = 2;
                    break;
                case 2:
                    switch (sSeen & (kSeen20 | kSeen22)) {
                    case 0:
                        self->mNext = 0xF67BC1;
                        self->mItem = 4;
                        break;
                    case kSeen22:
                        self->mNext = 0xFC5FDD;
                        self->mItem = 3;
                        break;
                    case kSeen20:
                        self->mNext = 0xF67FC1;
                        self->mItem = 4;
                        break;
                    case kSeen20 | kSeen22:
                        self->mNext = 0xFC63DD;
                        self->mItem = 3;
                        break;
                    }
                    break;
                case 3:
                    if (sSeen & kSeen20) {
                        self->mNext = 0xA9C662;
                    } else {
                        self->mNext = 0xA9C262;
                    }
                    self->mItem = 4;
                    break;
                case 4:
                    break;
                }
                SOUND_MOVE();
                break;
            }
        }
        break;
    case 3:
        if (self->mPad.mPressed & kPadCircle) {
            switch (sSeen & (kSeen33 | kSeen35)) {
            case 0:
                self->mNext = 0xCB86C3;
                break;
            case kSeen35:
                self->mNext = 0xCB86E3;
                break;
            case kSeen33:
                self->mNext = 0xCB8AC3;
                break;
            case kSeen33 | kSeen35:
                self->mNext = 0xCB8AE3;
                break;
            }
            self->mGroup = -1;
            SOUND_BACK();
        } else if (self->mPad.mPressed & kPadSquare) {
            BriefingFilm3(self->mItem, &self->mNext, NULL, NULL);
            self->mGroup = kGroupChosen;
            SOUND_CHOOSE();
        } else {
            switch (self->mPad.mPressed & (kPadUp | kPadDown)) {
            default:
                self->mText = self->mItem + 33;
                break;
            case kPadUp:
                switch (self->mItem) {
                case 1:
                    self->mNext = 0x2F3CA9;
                    self->mItem = 0;
                    break;
                case 2:
                    self->mNext = 0xD67431;
                    self->mItem = 1;
                    break;
                case 3:
                    self->mNext = 0x6E9D68;
                    self->mItem = 2;
                    break;
                case 4:
                    self->mNext = 0x2CC2D9;
                    self->mItem = 3;
                    break;
                case 5:
                    if (sSeen & kSeen33) {
                        self->mNext = 0x6637;
                        self->mItem = 4;
                    } else {
                        self->mNext = 0x107561;
                        self->mItem = 3;
                    }
                    break;
                case 6:
                    if (sSeen & kSeen33) {
                        self->mNext = 0xE94693;
                    } else {
                        self->mNext = 0xE94293;
                    }
                    self->mItem = 5;
                    break;
                case 7:
                    switch (sSeen & (kSeen33 | kSeen35)) {
                    case 0:
                        self->mNext = 0x5D80F7;
                        self->mItem = 5;
                        break;
                    case kSeen35:
                        self->mNext = 0x719E7A;
                        self->mItem = 6;
                        break;
                    case kSeen33:
                        self->mNext = 0x5D84F7;
                        self->mItem = 5;
                        break;
                    case kSeen33 | kSeen35:
                        self->mNext = 0x71A27B;
                        self->mItem = 6;
                        break;
                    }
                    break;
                case 8:
                    switch (sSeen & (kSeen33 | kSeen35)) {
                    case 0:
                        self->mNext = 0x688B9F;
                        break;
                    case kSeen35:
                        self->mNext = 0x688BBF;
                        break;
                    case kSeen33:
                        self->mNext = 0x688BBF;
                        break;
                    case kSeen33 | kSeen35:
                        self->mNext = 0x688FBF;
                        break;
                    }
                    self->mItem = 7;
                    break;
                case 0:
                    break;
                }
                SOUND_MOVE();
                break;
            case kPadDown:
                switch (self->mItem) {
                case 0:
                    self->mNext = 0x683949;
                    self->mItem = 1;
                    break;
                case 1:
                    self->mNext = 0xF48AAE;
                    self->mItem = 2;
                    break;
                case 2:
                    self->mNext = 0x2C818A;
                    self->mItem = 3;
                    break;
                case 3:
                    if (sSeen & kSeen33) {
                        self->mNext = 0x29A2A2;
                        self->mItem = 4;
                    } else {
                        self->mNext = 0xFC4CED;
                        self->mItem = 5;
                    }
                    break;
                case 4:
                    self->mNext = 0x27A888;
                    self->mItem = 5;
                    break;
                case 5:
                    switch (sSeen & (kSeen33 | kSeen35)) {
                    case 0:
                        self->mNext = 0x2A3877;
                        self->mItem = 7;
                        break;
                    case kSeen35:
                        self->mNext = 0xE0EEA1;
                        self->mItem = 6;
                        break;
                    case kSeen33:
                        self->mNext = 0x2A3C77;
                        self->mItem = 7;
                        break;
                    case kSeen33 | kSeen35:
                        self->mNext = 0xE0F2A1;
                        self->mItem = 6;
                        break;
                    }
                    break;
                case 6:
                    if (sSeen & kSeen33) {
                        self->mNext = 0xC40F4C;
                    } else {
                        self->mNext = 0xC40B4B;
                    }
                    self->mItem = 7;
                    break;
                case 7:
                    switch (sSeen & (kSeen33 | kSeen35 | kSeen37)) {
                    case kSeen37:
                        self->mNext = 0xC62E69;
                        self->mItem = 8;
                        break;
                    case kSeen35 | kSeen37:
                        self->mNext = 0xC62E89;
                        self->mItem = 8;
                        break;
                    case kSeen33 | kSeen37:
                        self->mNext = 0xC62E89;
                        self->mItem = 8;
                        break;
                    case kSeen33 | kSeen35 | kSeen37:
                        self->mNext = 0xC63289;
                        self->mItem = 8;
                        break;
                    case 0:
                    case kSeen33:
                    case kSeen35:
                    case kSeen33 | kSeen35:
                        break;
                    }
                    break;
                case 8:
                    break;
                }
                SOUND_MOVE();
                break;
            }
        }
        break;
    case kGroupLeaves:
        if ((sSeen & kSeenAll) == kSeenAll) {
            if (!(sSeen & kToldAll)) {
                sSeen |= kToldAll;
                self->mItem = 2;
            } else {
                self->mItem = 0;
            }
        } else {
            if (!(sSeen & kToldStart)) {
                sSeen |= kToldStart;
                self->mItem = 1;
            } else {
                self->mItem = 0;
            }
        }
        self->mGroup = kGroupChosen;
        /* and on */
    case 0:
    case kGroupChosen:
        self->mFade++;
        if (self->mFade > kFadeFrames) {
            lbl_7F4934CC = 4;
            BriefingTell(self);
            ActorEnd(self);
        } else {
            GXColor color = {0, 0, 0, 0};
            DisplayLists* lists;

            color.a = self->mFade * 255 / kFadeFrames;
            lists = fn_7F2EA4A0(&self->mLists);
            fn_7F2EA8C0();
            fn_7F2EA944();
            fn_7F2EAEA0(0, 0, 0x2000, 0x1C00, color);
            fn_7F2EA688(&self->mLists, lists);
        }
        break;
    }
    if (before >= 0) {
        /* the lines of a group's films fade out and in with its mark */
        switch (before) {
        case 1:
            switch (sSeen & kSeen10) {
            case kSeen10:
                self->mFirst = 0x381489;
                break;
            default:
                self->mFirst = 0x381488;
                break;
            }
            break;
        case 2:
            switch (sSeen & (kSeen20 | kSeen22)) {
            case kSeen20 | kSeen22:
                self->mFirst = 0x6230F1;
                break;
            case kSeen22:
                self->mFirst = 0x622CF1;
                break;
            case kSeen20:
                self->mFirst = 0x6230F0;
                break;
            default:
                self->mFirst = 0x622CF0;
                break;
            }
            break;
        case 3:
            switch (sSeen & (kSeen33 | kSeen35 | kSeen37)) {
            case kSeen33 | kSeen35 | kSeen37:
                self->mFirst = 0xC3D1D9;
                break;
            case kSeen33 | kSeen35:
                self->mFirst = 0xC3D1D8;
                break;
            case kSeen33 | kSeen37:
                self->mFirst = 0xC3CDD9;
                break;
            case kSeen33:
                self->mFirst = 0xC3CDD8;
                break;
            case kSeen35 | kSeen37:
                self->mFirst = 0xB3D1D9;
                break;
            case kSeen35:
                self->mFirst = 0xB3D1D8;
                break;
            case kSeen37:
                self->mFirst = 0xB3CDD9;
                break;
            default:
                self->mFirst = 0xB3CDD8;
                break;
            }
            break;
        }
        if (before != self->mMark) {
            switch (self->mMark) {
            case 1:
                switch (sSeen & kSeen10) {
                case kSeen10:
                    self->mAfter = 0x9244D1;
                    break;
                default:
                    self->mAfter = 0x9244D0;
                    break;
                }
                break;
            case 2:
                switch (sSeen & (kSeen20 | kSeen22)) {
                case kSeen20 | kSeen22:
                    self->mAfter = 0x23525A;
                    break;
                case kSeen22:
                    self->mAfter = 0x234E5A;
                    break;
                case kSeen20:
                    self->mAfter = 0x235259;
                    break;
                default:
                    self->mAfter = 0x234E59;
                    break;
                }
                break;
            case 3:
                switch (sSeen & (kSeen33 | kSeen35 | kSeen37)) {
                case kSeen33 | kSeen35 | kSeen37:
                    self->mAfter = 0x4974DE;
                    break;
                case kSeen33 | kSeen35:
                    self->mAfter = 0x4974DD;
                    break;
                case kSeen33 | kSeen37:
                    self->mAfter = 0x4970DE;
                    break;
                case kSeen33:
                    self->mAfter = 0x4970DD;
                    break;
                case kSeen35 | kSeen37:
                    self->mAfter = 0x3974DE;
                    break;
                case kSeen35:
                    self->mAfter = 0x3974DD;
                    break;
                case kSeen37:
                    self->mAfter = 0x3970DE;
                    break;
                default:
                    self->mAfter = 0x3970DD;
                    break;
                }
                break;
            }
        }
    }
}

static void BriefingUpdate(Briefing* self) {
    fn_7F2EA428(&self->mLists);
    if (self->mHasLine != 0) {
        if (WaterLineUpdate(&self->mLine) != 0) {
            self->mHasLine = 0;
        }
    } else {
        if (fn_7F2E50A0(self->mLayout) == 0) {
            if (self->mNext != 0 || self->mFirst != 0) {
                if (self->mFirst != 0) {
                    fn_7F2E4C98(self->mLayout, self->mFirst);
                    self->mFirst = 0;
                } else {
                    fn_7F2E4C98(self->mLayout, self->mNext);
                    self->mNext = self->mAfter;
                    self->mAfter = 0;
                }
                self->mIsMoving = 1;
            } else {
                self->mIsMoving = 0;
            }
        } else {
            self->mIsMoving = 1;
        }
        fn_7F306FA4(&self->mPad, 30, 20, self->mIsMoving);
        if (self->mIsMoving == 0) {
            BriefingChoose(self);
        }
    }
    if (self->mText != self->mTextShown) {
        fn_7F19C738(self->mWindow);
        if (self->mText >= 0) {
            char* text = StageText(kTitleTexts[GameLanguage - 1], self->mText);

            fn_7F19C814(self->mWindow, 0, 0, 336, gFontMargin + 182, 0, 0, text);
        }
        self->mTextShown = self->mText;
    }
    switch (GameLanguage) {
    case 7:
    case 1:
        break;
    default: {
        s32 height = gFontMargin + 182;

        fn_7F19C9BC(self->mWindow, 33, 195, 257, height * 16 / 24 + 195, 0, 0, 336, height, 0x80909090);
        break;
    }
    }
}

static void BriefingDraw(void* data) {
    Briefing* self = data;

    fn_7F2EA6CC(&self->mLists);
}

static void BriefingEnd(Briefing* self) {
    if (self->mTone != NULL) {
        ActorEnd(self->mTone);
        ActorEnd(self->mWindow);
    }
    if (self->mLayout >= 0) {
        fn_7F2E4F04(self->mLayout);
    }
    if (self->mDrawCall != NULL) {
        DrawCallHide(self->mDrawCall);
        DrawCallFree(self->mDrawCall);
        fn_7F2EA3DC(&self->mLists);
    }
    TitleSend(kTitleFadeIn);
}

/* The script's options: p: the function that is told; c: the group and the film that were chosen before, and 0 if the film was watched. */
static void BriefingReadOptions(Briefing* self) {
    s32 isSeen;
    s32* marks;

    self->mLayout = -1;
    self->mScript = 0;
    if (ScriptFind('p') != NULL) {
        self->mScript = ScriptNextNumber();
    }
    if (ScriptFind('c') != NULL) {
        self->mGroup = ScriptNextNumber();
        self->mItem = ScriptNextNumber();
        isSeen = !ScriptNextNumber();
        self->mMark = self->mGroup;
        OSReport("Step %i Sub %i Watched %i\n", self->mGroup, self->mItem, isSeen);
        OSReport("Step %i Sub %i Watched %i\n", self->mGroup, self->mItem, isSeen);
        marks = isSeen ? &self->mAfter : NULL;
        switch (self->mGroup) {
        case -1:
            self->mNext = 0xAE0921;
            self->mMark = 0;
            if (isSeen) {
                sSeen |= kSeenStart;
            }
            break;
        case 0:
            self->mNext = 0x42FA6E;
            self->mGroup = -1;
            if (isSeen) {
                sSeen |= kSeenStart;
            }
            break;
        case 1:
            BriefingFilm1(self->mItem, NULL, &self->mNext, marks);
            break;
        case 2:
            BriefingFilm2(self->mItem, NULL, &self->mNext, marks);
            break;
        case 3:
            BriefingFilm3(self->mItem, NULL, &self->mNext, marks);
            break;
        default:
            self->mNext = 0xAE0921;
            break;
        }
    } else {
        self->mNext = 0xAE0921;
        self->mGroup = -1;
    }
}

/* Films that are not on the list yet: two pictures of each are hidden */
static const s32 sHidden1[6] = {0xE2C3A7, 0x9725E7, 0x45793, 0x920517, 0xE0A53A, 0x12B3D};
static const s32 sHidden2[6] = {0xE84667, 0x510AE7, 0x2B6E3E, 0x46C947, 0xE4098D, 0x251592};
static const s32 sHiddenUntil[6] = {kSeen10, kSeen20, kSeen22, kSeen33, kSeen35, kSeen37};

#define MARK(picture, isSeen)                               \
    if (isSeen) {                                           \
        fn_7F2E3F94(picture, 0xEB920A, set);                \
    } else {                                                \
        fn_7F2E3F94(picture, 0x477065, set);                \
    }

/* after every step of a movement */
static void BriefingLayoutStep(void* data, s32 move) {
    Briefing* self = data;
    u32 k, n;
    s32 i, set;
    Picture* picture;

    for (k = 0; k < 6; k++) {
        if (!(sSeen & sHiddenUntil[k])) {
            fn_7F2E4FB0(self->mLayout, sHidden1[k])->mFlags |= kPictureUnseen;
            fn_7F2E4FB0(self->mLayout, sHidden2[k])->mFlags |= kPictureUnseen;
        }
    }
    for (n = 0; n < kFilmPictures; n++) {
        PictureSpreadAlpha(self->mPictures[n]->mParent);
    }
    if (move != 0x8A3FB) {
        set = self->mPictures[0]->mSet;
        for (i = 0; i <= 16; i++) {
            picture = self->mPictures[i];
            MARK(picture, sSeen & (1 << i));
        }
        MARK(self->mPictures[17], (sSeen & kSeenGroup1) == (u32)kSeenGroup1);
        MARK(self->mPictures[18], (sSeen & kSeenGroup2) == (u32)kSeenGroup2);
        MARK(self->mPictures[19], (sSeen & kSeenGroup3) == (u32)kSeenGroup3);
    }
}

static const s32 sPictures[kFilmPictures] = {
    0x5BA028, 0x48E55E, 0x9AF7C7, 0xE1D30, 0xA227D5, 0x85CD5F, 0xE071A2, 0x1D755B, 0x7D73B9, 0xCFFC72,
    0xE193C, 0xB54EE, 0xB402F5, 0xEB8DA2, 0x59D34, 0x859D5E, 0x4DA45E, 0x5BA048, 0x5BA068, 0x5BA088,
};
static WaterLineStep sLineSteps[4] = {{0x1C00, 66}, {0x1400, 30}, {0x640, 66}, {0, 66}};

static void BriefingInit(Briefing* self) {
    u32 i;

    BriefingReadOptions(self);
    if (GameLanguage == 7) {
        self->mLayout = fn_7F2E4AE4(0x86D301, 4, 0, 0);
    } else {
        self->mLayout = fn_7F2E4AE4(0x86D2FC, 4, 0, 0);
    }
    fn_7F2E4B6C(self->mLayout, self, BriefingLayoutStep);
    fn_7F2E57F8(self->mLayout);
    self->mTone = fn_7F2CF874();
    self->mWindow = fn_7F19CF4C();
    self->mDrawCall = DrawCallNew(0xE1, 4, 150);
    DrawCallShow(self->mDrawCall);
    DrawCallSet(self->mDrawCall, BriefingDraw, self);
    fn_7F2EA328(&self->mLists, 0x100);
    WaterLineInit(&self->mLine, sLineSteps, 4, &self->mLists);
    self->mLine.mLineColor = 0x7F2F00FF;
    self->mLine.mBelowColor = 0x7F2F0032;
    self->mLine.mAboveColor = 0x502F00C8;
    self->mLine.mDeepColor = 0xA050000;
    self->mLine.x30_ = 0x502F005A;
    self->mLine.mMiddleColor = 0xFF;
    self->mLine.mTopColor = -1;
    self->mText = -1;
    self->mTextShown = -1;
    if (self->mNext == 0xAE0921) {
        self->mHasLine = 1;
        WaterLineStart(&self->mLine);
    }
    for (i = 0; i < kFilmPictures; i++) {
        self->mPictures[i] = fn_7F2E4FB0(self->mLayout, sPictures[i]);
    }
}

void* NewBriefing(s32 name) {
    Briefing* self = ActorNew(6, 0x2000, sizeof(Briefing), 0);

    if (self != NULL) {
        self->mName = name;
        TitleSend(kTitleHide);
        ActorSetFuncs(self, (ActorFunc)BriefingUpdate, (ActorFunc)BriefingEnd);
        self->mActor.mFlags |= 0x80;
        self->mActor.mSibling = NULL;
        self->mActor.mOwner = NULL;
        self->mActor.mChild = NULL;
        self->mActor.mMessage = ActorDefaultMessage;
        ActorEndOn(self, name);
        BriefingInit(self);
    }
    return self;
}
