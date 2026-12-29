#ifndef GAME_MOTIONSOUNDS_H
#define GAME_MOTIONSOUNDS_H

#include "Game/Body.h"
#include "Game/Motion.h"

/* The sounds that go with motions: for each motion a list of events, played while it goes on (Game/MotionSounds.c). */

typedef struct SoundEvent {
    u16 mTime;                      /* 0x0  0xFFFF: the end */
    u8 mSize;                       /* 0x2  the next one is so far from here */
    u8 mSound;                      /* 0x3  which of the list's */
} SoundEvent;

/* What an event list begins with. */
typedef struct EventSounds {
    s32 x0_;
    struct EventSound {
        u16 mSound;                 /* 0x0  a sound, or a material (MotionSoundsStep) */
        u8 mKind;                   /* 0x2 */
        u8 mPart;                   /* 0x3  the object's part where it is heard */
        u8 x4_[4];
    } mSounds[1];                   /* 0x4 */
} EventSounds;

typedef struct SoundFile {
    s32 mMagic;                     /* 0x00  0x154F6 */
    s32 mCount;                     /* 0x04 */
    u8 x08_[0x18];
    struct {
        s32 mIsUsed;                /* 0x0 */
        u8* mData;                  /* 0x4  EventSounds */
        s32 x8_;
        s32 mEventsAt;              /* 0xC  in mData */
    } mMotions[1];                  /* 0x20 */
} SoundFile;

enum {                              /* SoundLayer.mFlags */
    kSoundsPlay = 1,
    kSoundsSilent = 2,
    kSoundsRepeat = 4,
    kSoundsWait = 8
};

typedef struct SoundLayer {
    f32 mTime;                      /* 0x00 */
    f32 mLength;                    /* 0x04 */
    f32 mSpeed;                     /* 0x08 */
    s32 mFlags;                     /* 0x0C */
    s32 mNumber;                    /* 0x10  which motion's */
    EventSounds* mSounds;           /* 0x14 */
    SoundEvent* mNext;              /* 0x18 */
    u8 x1c_[4];
} SoundLayer;
CHECK_SIZEOF(SoundLayer, 0x20);

typedef struct MotionSounds {
    s32 x00_;
    s32 mCount;                     /* 0x04  layers */
    s32 mIsFile;                    /* 0x08  1: mFile is a SoundFile (a guess) */
    SoundFile* mFile;               /* 0x0C */
    Object* mObject;                /* 0x10  where they are heard */
    s32 (*mFunc)(SoundLayer* layer, s32 number, Object* object);    /* 0x14  gets each event first. 1: it is done with it. Or NULL */
    u8 x18_[8];
    SoundLayer mLayers[1];          /* 0x20 */
} MotionSounds;
CHECK_OFFSETOF(MotionSounds, mLayers, 0x20);

void fn_7F10E198(const Vec4* at);                               /* empty */
MotionSounds* fn_7F10E19C(s32 layers, s32 name, s32 r5);        /* the file 's' of that name; NULL: none, or no memory */
void fn_7F10E25C(MotionSounds* sounds);                         /* frees them */
void fn_7F10E420(MotionSounds* sounds, f32 speed);
void fn_7F10E454(MotionSounds* sounds, s32 layer, s32 number, s32 flags, s32 length);
void fn_7F10E4FC(MotionSounds* sounds, s32 layer);              /* stops a layer's */
void fn_7F10E66C(MotionSounds* sounds, Motion* motion, Object* object, BodyShadow* shadow);     /* the next frame, for either of the two */

#endif
