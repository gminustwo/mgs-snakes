#include "Game/SoundPlace.h"
#include "Engine/Matrix.h"
#include "Engine/Script.h"
#include "Engine/Vector.h"
#include "Game/Camera.h"
#include "Game/Control.h"
#include "Game/Status.h"
#include "Sound/Playing.h"

/* How loud a sound is where the camera is: every kind of sound has distances for what lies in front of the camera and for what lies
   behind it, blended in between. Then the call that starts it. */

/* one direction: full up to mNear, down to nothing at mFar */
typedef struct SoundZone {
    f32 mCos;                       /* 0x0  the angle to where the camera looks that it holds for */
    s16 mNear, mFar;                /* 0x4  millimeters */
    s16 mVolumes[3];                /* 0x8  close by, at mNear, at mFar */
} SoundZone;
CHECK_SIZEOF(SoundZone, 0x10);

typedef struct SoundFalloff {
    SoundZone mFront, mBack;        /* 0x00 */
    f32 x20_;                       /* 0x20  1: not used here */
} SoundFalloff;
CHECK_SIZEOF(SoundFalloff, 0x24);

typedef struct SoundLevel {
    s32 mPan;                       /* 0x0  0x20: the middle */
    s32 mVolume;                    /* 0x4  0 to 63 */
} SoundLevel;


/* Snake's status: the view is through his eyes (a guess) */
#define FIRST_PERSON 0x40000000003ull


s32 gMusic;                         /* 80555F90 */
SoundFalloff gFalloffFar[3];        /* 80555F94  usual, first person, with status bits set */
SoundFalloff gFalloffNear[3];       /* 80556000 */
SoundFalloff gFalloff[3];           /* 8055606C */

/* What SoundTablesInit starts with. */
static SoundFalloff sFalloff0 = {{0.25881905f, 6000, 12000, {63, 24, 0}}, {0.0f, 5000, 10000, {63, 24, 0}}, 1.0f};
static SoundFalloff sFalloff1 = {{0.5f, 0, 10000, {63, 63, 0}}, {0.0f, 0, 9800, {63, 63, 0}}, 1.0f};
static SoundFalloff sFalloff2 = {{0.25881905f, 20000, 30000, {63, 24, 0}}, {0.0f, 5000, 10000, {63, 24, 0}}, 1.0f};
static SoundFalloff sNear0 = {{0.25881905f, 6000, 14000, {63, 56, 31}}, {0.0f, 5000, 12000, {63, 56, 31}}, 1.0f};
static SoundFalloff sNear1 = {{0.5f, 0, 10000, {63, 63, 31}}, {0.0f, 0, 9800, {63, 63, 31}}, 1.0f};
static SoundFalloff sNear2 = {{0.25881905f, 6000, 14000, {63, 56, 31}}, {0.0f, 5000, 12000, {63, 56, 31}}, 1.0f};
static SoundFalloff sFar0 = {{0.25881905f, 6000, 12000, {63, 24, 0}}, {0.0f, 5000, 10000, {63, 24, 0}}, 1.0f};
static SoundFalloff sFar1 = {{0.5f, 0, 10000, {47, 47, 0}}, {0.0f, 0, 9800, {47, 47, 0}}, 1.0f};
static SoundFalloff sFar2 = {{0.25881905f, 6000, 12000, {47, 15, 0}}, {0.0f, 5000, 10000, {47, 15, 0}}, 1.0f};

/* While Snake aims a directional microphone or the like (stances 12 and 20): almost only what lies straight ahead. */
static SoundFalloff sAimed = {{0.9848077f, 4000, 12000, {63, 0, 0}}, {0.9396926f, 0, 2000, {8, 0, 0}}, 1.0f};
static SoundFalloff sAimed5 = {{0.9848077f, 4000, 12000, {47, 0, 0}}, {0.9396926f, 0, 2000, {2, 0, 0}}, 1.0f};
static SoundFalloff sAimed1 = {{0.9848077f, 4000, 12000, {63, 0, 31}}, {0.5f, 0, 2000, {31, 0, 8}}, 1.0f};

s32 SnakeStance(void);                                          /* 7F2BB4A0 */

/* less than this between the two angles is none */
#define TINY 1e-7

/* from a to b, t is 0 to 1 */
#define BLEND(a, b) ((a) - (s32)(t * ((f32)(a) - (f32)(b))))

/* Remembers which piece of music plays. */
static void MusicRemember(s32 code) {
    if (code >= 0x1000001 && code <= 0x1000008) {
        gMusic = code;
    }
    if (code >= 0x1FFFF0A && code <= 0x1FFFF0D) {
        gMusic = 0;
    }
}

s32 MusicPlaying(void) {
    return gMusic;
}

/* Moves a list of distances out so that the first one is where the camera is. */
void SoundShiftDistances(const Vec4* at, const s32* from, s32* to, s32 count) {
    Vec4 delta;
    s32 distance, i;

    PSVEC4Subtract(ViewGet(0), at, &delta);
    distance = VecLength(&delta);
    to[0] = distance < from[0] ? from[0] : distance;
    for (i = 1; i < count; i++) {
        to[i] = to[0] + (from[i] - from[0]);
    }
}

static s32 VolumeAt(s32 distance, s32 from, s32 to, s32 step, s32 volume) {
    volume = distance < from ? volume : volume - (distance - from) / step;
    if (volume < 0) {
        volume = 0;
    }
    return volume;
}

static s32 SoundInRange(const Vec4* at, const SoundRange* range, SoundLevel* level) {
    Camera* view;
    Vec4 delta;
    s32 distances[4];
    Vec4 ahead, toSound;
    s32 distance, to, from, volumeTo, volumeFrom, volume, step, i;
    f32 cosine, t;

    view = ViewGet(0);
    PSVEC4Subtract(at, view, &delta);
    distance = VecLength(&delta);
    volumeFrom = 0;
    volumeTo = 0;
    from = 0;
    to = 0;
    PSVEC4Subtract(&view->mEye, &view->mTarget, &ahead);
    PSVEC4Subtract(&view->mEye, at, &toSound);
    VecNormalize(&ahead, &ahead);
    VecNormalize(&toSound, &toSound);
    cosine = PSVECDotProduct(&toSound, &ahead);
    if (cosine > range->mCosFront) {
        for (i = 0; i < range->mCount; i++) {
            if (distance < range->mFront.mDistances[i] || i == range->mCount - 1) {
                from = i == 0 ? 0 : range->mFront.mDistances[i - 1];
                to = range->mFront.mDistances[i];
                volumeFrom = range->mFront.mVolumes[i];
                volumeTo = range->mFront.mVolumes[i + 1];
                break;
            }
        }
    } else if (cosine > range->mCosBack) {
        if (range->mCosFront - range->mCosBack < TINY) {
            t = 0.0f;
        } else {
            t = (range->mCosFront - cosine) / (range->mCosFront - range->mCosBack);
        }
        for (i = 0; i < range->mCount; i++) {
            distances[i] = BLEND(range->mFront.mDistances[i], range->mBack.mDistances[i]);
            if (distance < distances[i] || i == range->mCount - 1) {
                from = i == 0 ? 0 : distances[i - 1];
                to = distances[i];
                volumeFrom = BLEND(range->mFront.mVolumes[i], range->mBack.mVolumes[i]);
                volumeTo = BLEND(range->mFront.mVolumes[i + 1], range->mBack.mVolumes[i + 1]);
                break;
            }
        }
    } else {
        for (i = 0; i < range->mCount; i++) {
            if (distance < range->mBack.mDistances[i] || i == range->mCount - 1) {
                from = i == 0 ? 0 : range->mBack.mDistances[i - 1];
                to = range->mBack.mDistances[i];
                volumeFrom = range->mBack.mVolumes[i];
                volumeTo = range->mBack.mVolumes[i + 1];
                break;
            }
        }
    }
    if (distance > to) {
        distance = to;
    }
    if (volumeFrom - volumeTo == 0) {
        volume = volumeFrom;
    } else {
        step = (to - from) / (volumeFrom - volumeTo);
        if (step == 0) {
            step = 1;
        }
        volume = VolumeAt(distance, from, to, step, volumeFrom);
    }
    level->mVolume = volume;
    level->mPan = 0x20;
    if (volume == 0) {
        return -1;
    }
    return 0;
}

/* The first distance is at least Snake's own from the camera: what happens beside him is loud however far the camera is. */
static s32 SoundWithFalloff(const Vec4* at, const SoundFalloff* falloff, SoundLevel* level) {
    Camera* view;
    Vec4 delta, ahead, toSound;
    s32 distance, from, to, volumeFrom, volumeTo, volume, step, near, least, span, spanBack;
    f32 cosine, t;

    view = ViewGet(0);
    if (gGameStatus & 0x78000000) {
        near = falloff->mFront.mNear;
    } else {
        PSVEC4Subtract(view, &gSnakePosition, &delta);
        near = VecLength(&delta);
    }
    PSVEC4Subtract(at, view, &delta);
    distance = VecLength(&delta);
    PSVEC4Subtract(&view->mEye, &view->mTarget, &ahead);
    PSVEC4Subtract(&view->mEye, at, &toSound);
    VecNormalize(&ahead, &ahead);
    VecNormalize(&toSound, &toSound);
    cosine = PSVECDotProduct(&toSound, &ahead);
    if (cosine > falloff->mFront.mCos) {
        if (near < falloff->mFront.mNear) {
            near = falloff->mFront.mNear;
        }
        if (distance < near) {
            from = 0;
            to = near;
            volumeFrom = falloff->mFront.mVolumes[0];
            volumeTo = falloff->mFront.mVolumes[1];
        } else {
            from = near;
            to = near + (falloff->mFront.mFar - falloff->mFront.mNear);
            volumeFrom = falloff->mFront.mVolumes[1];
            volumeTo = falloff->mFront.mVolumes[2];
        }
    } else if (cosine > falloff->mBack.mCos) {
        if (falloff->mFront.mCos - falloff->mBack.mCos < TINY) {
            t = 0.0f;
        } else {
            t = (falloff->mFront.mCos - cosine) / (falloff->mFront.mCos - falloff->mBack.mCos);
        }
        near = BLEND(near, falloff->mBack.mNear);
        least = BLEND(falloff->mFront.mNear, falloff->mBack.mNear);
        if (near < least) {
            near = least;
        }
        if (distance < near) {
            from = 0;
            to = near;
            volumeFrom = BLEND(falloff->mFront.mVolumes[0], falloff->mBack.mVolumes[0]);
            volumeTo = BLEND(falloff->mFront.mVolumes[1], falloff->mBack.mVolumes[1]);
        } else {
            span = falloff->mFront.mFar - falloff->mFront.mNear;
            spanBack = falloff->mBack.mFar - falloff->mBack.mNear;
            from = near;
            to = near + span - (s32)(t * ((f32)span - (f32)spanBack));
            volumeFrom = BLEND(falloff->mFront.mVolumes[1], falloff->mBack.mVolumes[1]);
            volumeTo = BLEND(falloff->mFront.mVolumes[2], falloff->mBack.mVolumes[2]);
        }
    } else {
        near = falloff->mBack.mNear;
        if (distance < near) {
            from = 0;
            to = near;
            volumeFrom = falloff->mBack.mVolumes[0];
            volumeTo = falloff->mBack.mVolumes[1];
        } else {
            from = near;
            to = falloff->mBack.mFar;
            volumeFrom = falloff->mBack.mVolumes[1];
            volumeTo = falloff->mBack.mVolumes[2];
        }
    }
    if (distance > to) {
        distance = to;
    }
    if (volumeFrom - volumeTo == 0) {
        volume = volumeFrom;
    } else {
        step = (to - from) / (volumeFrom - volumeTo);
        if (step == 0) {
            step = 1;
        }
        volume = VolumeAt(distance, from, to, step, volumeFrom);
    }
    level->mVolume = volume;
    level->mPan = 0x20;
    if (volume == 0) {
        return -1;
    }
    return 0;
}

static s32 SoundWhenAimed(const Vec4* at, s32 closer, SoundLevel* level, s32 kind) {
    s32 distance;
    const SoundFalloff* falloff;
    Camera* view;
    Vec4 delta, ahead, toSound;
    s32 from, to, volumeFrom, volumeTo, step;
    f32 cosine, t;

    switch (kind) {
    case 5:
        falloff = &sAimed5;
        break;
    case 1:
        falloff = &sAimed1;
        break;
    default:
        falloff = &sAimed;
        break;
    }
    view = ViewGet(0);
    PSVEC4Subtract(at, view, &delta);
    distance = VecLength(&delta);
    distance -= closer;
    if (distance < 0) {
        distance = 0;
    }
    PSVEC4Subtract(&view->mEye, &view->mTarget, &ahead);
    PSVEC4Subtract(&view->mEye, at, &toSound);
    VecNormalize(&ahead, &ahead);
    VecNormalize(&toSound, &toSound);
    cosine = PSVECDotProduct(&toSound, &ahead);
    if (cosine > falloff->mFront.mCos) {
        to = falloff->mFront.mFar;
        from = falloff->mFront.mNear;
        volumeTo = falloff->mFront.mVolumes[2];
        volumeFrom = falloff->mFront.mVolumes[0];
    } else if (cosine > falloff->mBack.mCos) {
        if (falloff->mFront.mCos - falloff->mBack.mCos < TINY) {
            t = 0.0f;
        } else {
            t = (falloff->mFront.mCos - cosine) / (falloff->mFront.mCos - falloff->mBack.mCos);
        }
        to = BLEND(falloff->mFront.mFar, falloff->mBack.mFar);
        from = BLEND(falloff->mFront.mNear, falloff->mBack.mNear);
        volumeTo = BLEND(falloff->mFront.mVolumes[2], falloff->mBack.mVolumes[2]);
        volumeFrom = BLEND(falloff->mFront.mVolumes[0], falloff->mBack.mVolumes[0]);
    } else {
        to = falloff->mBack.mFar;
        from = falloff->mBack.mNear;
        volumeTo = falloff->mBack.mVolumes[2];
        volumeFrom = falloff->mBack.mVolumes[0];
    }
    if (distance > to) {
        distance = to;
    }
    step = (to - from) / (volumeFrom - volumeTo);
    volumeFrom = VolumeAt(distance, from, to, step, volumeFrom);
    level->mVolume = volumeFrom;
    level->mPan = 0x20;
    if (volumeFrom <= 0) {
        return -1;
    }
    return 0;
}

/* By the caller's own ranges: usual, first person, with status bits set, aimed. */
static s32 SoundByRanges(const Vec4* at, SoundLevel* level, SoundRange* const* ranges) {
    if (SnakeStance() == 12 || SnakeStance() == 20) {
        return SoundInRange(at, ranges[3], level);
    }
    if (gGameStatus & 0x78000000) {
        return SoundInRange(at, ranges[2], level);
    }
    if (SnakeStatus(FIRST_PERSON, 0) != 0) {
        return SoundInRange(at, ranges[1], level);
    }
    return SoundInRange(at, ranges[0], level);
}

static s32 SoundUsual(const Vec4* at, SoundLevel* level) {
    if (SnakeStance() == 12 || SnakeStance() == 20) {
        return SoundWhenAimed(at, 0, level, 0);
    }
    if (gGameStatus & 0x78000000) {
        return SoundWithFalloff(at, &gFalloff[2], level);
    }
    if (SnakeStatus(FIRST_PERSON, 0) != 0) {
        return SoundWithFalloff(at, &gFalloff[1], level);
    }
    return SoundWithFalloff(at, &gFalloff[0], level);
}

static s32 SoundLoud(const Vec4* at, SoundLevel* level) {
    if (SnakeStance() == 12 || SnakeStance() == 20) {
        return SoundWhenAimed(at, 0, level, 1);
    }
    if (gGameStatus & 0x78000000) {
        return SoundWithFalloff(at, &gFalloffNear[2], level);
    }
    if (SnakeStatus(FIRST_PERSON, 0) != 0) {
        return SoundWithFalloff(at, &gFalloffNear[1], level);
    }
    return SoundWithFalloff(at, &gFalloffNear[0], level);
}

/* heard only in first person */
static s32 SoundQuiet(const Vec4* at, SoundLevel* level) {
    if (SnakeStance() == 12 || SnakeStance() == 20) {
        return SoundWhenAimed(at, 0, level, 2);
    }
    if (SnakeStatus(FIRST_PERSON, 0) != 0) {
        return SoundWithFalloff(at, &gFalloffFar[1], level);
    }
    return -1;
}

static s32 SoundOnlyAimed(const Vec4* at, SoundLevel* level) {
    if ((SnakeStance() == 12 || SnakeStance() == 20) && GameStatus(4) == 0) {
        return SoundWhenAimed(at, 0, level, 5);
    }
    return -1;
}

/* -1: not to be heard. No place: full volume. */
static s32 SoundLevelAt(const Vec4* at, s32 kind, SoundLevel* level) {
    level->mVolume = 63;
    level->mPan = 0;
    if (at != NULL) {
        switch (kind) {
        case 0:
            if (SoundUsual(at, level) < 0) {
                return -1;
            }
            break;
        case 1:
            if (SoundLoud(at, level) < 0) {
                return -1;
            }
            break;
        case 2:
            if (SoundQuiet(at, level) < 0) {
                return -1;
            }
            break;
        case 3:
            if (SoundUsual(at, level) < 0) {
                return -1;
            }
            break;
        case 4:
            if (SoundUsual(at, level) < 0) {
                return -1;
            }
            break;
        case 5:
            if (SoundOnlyAimed(at, level) < 0) {
                return -1;
            }
            break;
        }
    }
    return 0;
}

void SoundCommandNow(s32 code) {
    MusicRemember(code);
    SoundSend(code, NULL);
}

/* Sounds, and the command 0xF6......, are dropped while the game has the status 0x10000000. */
void SoundSend(s32 code, const Vec4* at) {
    u32 kind = code & 0xFF000000;

    if ((kind == 0 || kind == 0xF6000000) && GameStatus(0x10000000) != 0) {
        return;
    }
    SoundCommand(code, at);
}

void SoundPlay(s32 pan, s32 volume, s32 sound) {
    SoundSend(SoundCode(pan, volume, sound), NULL);
}

/* The pan is not used. */
s32 SoundCode(s32 pan, s32 volume, s32 sound) {
    s32 most = (u8)volume;

    if (most > 63) {
        most = 63;
    }
    return most << 18 | (sound & 0x1FFFF);
}

/* even while the game has the status that stops sounds */
void SoundPlayAlways(s32 volume, s32 sound) {
    SoundCommand(SoundCode(0, volume, sound), NULL);
}

s32 SoundPanAt(const Vec4* at, s32 kind) {
    return 0x20;
}

s32 SoundVolumeAt(const Vec4* at, s32 kind) {
    SoundLevel level;

    if (SoundLevelAt(at, kind, &level) < 0) {
        return 0;
    }
    return level.mVolume;
}

void SoundLevelByRanges(const Vec4* at, s32* volume, s32* pan, SoundRange* const* ranges) {
    SoundLevel level;

    *volume = 0;
    level.mVolume = 0;
    *pan = 0x20;
    level.mPan = 0x20;
    if (SoundByRanges(at, &level, ranges) >= 0) {
        *volume = level.mVolume;
        *pan = level.mPan;
    }
}

void SoundPlayAt(s32 sound, const Vec4* at, s32 kind) {
    SoundLevel level;

    if (SoundLevelAt(at, kind, &level) >= 0) {
        SoundPlayFrom(level.mPan, level.mVolume, sound, at);
    }
}

void SoundPlayFrom(s32 pan, s32 volume, s32 sound, const Vec4* at) {
    SoundSend(SoundCode(pan, volume, sound), at);
}

/* The handle of the sound, 0 when none was started. */
s32 SoundStartWith(s32 sound, s32 volume, const Vec4* at, s32 r6, s32 r7) {
    s32 handle = 0;
    s32 code = SoundCode(0, volume, sound);

    if (code != 0) {
        u32 kind = code & 0xFF000000;

        if ((kind == 0 || kind == 0xF6000000) && GameStatus(0x10000000) != 0) {
            return 0;
        }
        handle = SoundStart(code, at, r6, r7);
    }
    return handle;
}

s32 SoundStartAt(s32 sound, const Vec4* at, s32 kind, s32 r6, s32 r7) {
    s32 volume = SoundVolumeAt(at, kind);
    s32 handle = 0;

    if (volume != 0) {
        handle = SoundStartWith(sound, volume, at, r6, r7);
    }
    return handle;
}

void SoundPlayScaled(s32 sound, const Vec4* at, s32 kind, f32 scale) {
    SoundLevel level;

    if (SoundLevelAt(at, kind, &level) >= 0) {
        level.mVolume = level.mVolume * scale;
        SoundPlayFrom(level.mPan, level.mVolume, sound, at);
    }
}

void SoundCommandAt(s32 sound, const Vec4* at, s32 kind) {
    SoundLevel level;

    if (SoundLevelAt(at, kind, &level) >= 0) {
        SoundSend(SoundCode(level.mPan, level.mVolume, sound) | 0xF6000000, at);
    }
}

void SoundPlayFull(const Vec4* at, s32 sound) {
    SoundPlayFrom(0, 63, sound, at);
}

void SoundPlayVolume(const Vec4* at, s32 sound, s32 volume) {
    SoundPlayFrom(0, volume, sound, at);
}

void SoundPlayByRanges(s32 sound, const Vec4* at, SoundRange* const* ranges) {
    SoundLevel level;

    level.mVolume = 63;
    level.mPan = 0;
    if (SoundByRanges(at, &level, ranges) >= 0) {
        SoundPlayFrom(level.mPan, level.mVolume, sound, at);
    }
}

/* the command 0xFB: a running sound's pan and volume */
void SoundAdjust(s32 which, s32 pan, s32 volume) {
    s32 code = 0xFB000000;

    code |= which << 16;
    code |= pan << 8;
    code |= volume;
    SoundCommandNow(code);
}

void SoundAdjustAt(s32 which, const Vec4* at, s32 kind) {
    SoundLevel level;

    level.mVolume = 63;
    level.mPan = 0;
    SoundLevelAt(at, kind, &level);
    SoundAdjust(which, level.mPan, level.mVolume);
}

void SoundTablesInit(void) {
    gFalloff[0] = sFalloff0;
    gFalloff[1] = sFalloff1;
    gFalloff[2] = sFalloff2;
    gFalloffNear[0] = sNear0;
    gFalloffNear[1] = sNear1;
    gFalloffNear[2] = sNear2;
    gFalloffFar[0] = sFar0;
    gFalloffFar[1] = sFar1;
    gFalloffFar[2] = sFar2;
}

/* The script's command: s the sound, p the place, m the kind. */
s32 SoundScript(void) {
    s32 sound, kind;
    s32 words[4];
    Vec4 at;
    Vec4* place = &at;

    if (ScriptFind('s') == NULL) {
        return -1;
    }
    sound = ScriptNextNumber();
    if (ScriptFind('p') == NULL) {
        place = NULL;
    } else {
        ScriptNextVector(words);
        at.x = words[0];
        at.y = words[1];
        at.z = words[2];
    }
    if (ScriptFind('m') == NULL) {
        return -1;
    }
    kind = ScriptNextNumber();
    SoundPlayAt(sound, place, kind);
    return 1;
}
