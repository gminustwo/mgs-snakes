#include "Sound/Sounds.h"

#include "Game/Boot.h"
#include "Runtime/Convert.h"
#include "Runtime/Math.h"
#include "Runtime/Stdio.h"
#include "Runtime/String.h"
#include "Sdk/AI.h"
#include "Sdk/AR.h"
#include "Sdk/AXFX.h"
#include "Sdk/DVD.h"
#include "Sdk/MTX.h"
#include "Sound/Playing.h"
#include "Sound/SoundMath.h"
#include "Sound/Stream.h"
#include "Sound/StreamParts.h"
#include "Sound/Voice.h"

/* The game's sounds: banks of short ones that lie in the sound memory, and streams (sd_stream.c), all of them as one of 64 Sounds. */

#define kSilence (-904)             /* tenths of a decibel */
#define kSoundMemory 0x4FC000       /* what the banks get of the console's 16 MB */
#define kBanks 4
#define kLinesOfBank 0x3FF          /* a sound of a bank is known by the bank's number times 1024 and its place there */

/* one sound of a bank */
typedef struct SoundLine {
    u16 mPair;                      /* 0x0  the second half of one in stereo, or 0 */
    u16 mNumber;                    /* 0x2  the game's number for it */
    u8 mVolume;                     /* 0x4 */
    u8 mLevel;                      /* 0x5  (a guess) */
    u16 x6_;
} SoundLine;
CHECK_SIZEOF(SoundLine, 0x8);

/* several sounds with one number: one of them is played, by chance */
typedef struct SoundGroup {
    union {
        u32 mOffset;                /* in the file, counted in numbers, */
        u16* mNumbers;              /* and in memory */
    } mOf;                          /* 0x0 */
    u16 mNumber;                    /* 0x4 */
    u16 mCount;                     /* 0x6 */
} SoundGroup;
CHECK_SIZEOF(SoundGroup, 0x8);

typedef struct SoundBank {
    SoundLine* mLines;              /* 0x00  as many as mTable has */
    SoundGroup* mGroups;            /* 0x04 */
    u16* mPicked;                   /* 0x08  what each group played last */
    u32 mGroupCount;                /* 0x0C */
    u32 mSamples;                   /* 0x10  in the sound memory */
    SPTable* mTable;                /* 0x14 */
    s32 mTableSize;                 /* 0x18 */
    u16 mNumber;                    /* 0x1C */
    u8 mLoaded;                     /* 0x1E */
} SoundBank;
CHECK_SIZEOF(SoundBank, 0x20);

void fn_80050FA4(Mtx view, const struct Camera* camera);
static u8* sTables = NULL;               /* memory for the banks' tables, one after the other */
static u32 sTablesSize = 0;
static u32 sTablesUsed = 0;
s32 (*gSoundsAllowed)(void) = NULL;
s32 (*gSoundKind)(u32 sound) = NULL;
static void (*sStreamLimits)(u32 sound, s32* source, s32* format, s32 flags) = NULL;
static void (*sEveryFrame)(void) = NULL;
static Vec4* (*sEar)(void) = NULL;
Sound gSounds[kSounds];
static u32 sNext;                   /* the next sound's number without its place */
static u32 sSoundMemoryBlocks[8];
static AXFXReverbHi sReverb;
static s32 sBankCount;
static SoundBank sBanks[kBanks];
static s32 sSpeakers;
static u32 sSpeechOwner;            /* always 0 */

/* Asks for one of kVoiceStart, kVoiceStop, kVoicePause. One that is to stop isn't made to wait instead. */
void fn_8004EAC8(SoundVoice* voice, u32 flag) {
    if (voice != NULL) {
        if (flag == kVoicePause && (voice->mFlags & kVoiceStop)) return;
        voice->mFlags &= ~(kVoiceStart | kVoiceStop | kVoicePause);
        voice->mFlags |= flag;
    }
}

/* Whether it is where its sound lies. */
static s32 VoiceIsInside(SoundVoice* voice) {
    s32 inside = 1;

    if (voice != NULL) {
        s32 enabled = OSDisableInterrupts();
        SPEntry* entry = voice->mEntry;

        if (entry != NULL) {
            AXVoice* chip = voice->mVoice;

            if (chip != NULL) {
                u32 at = chip->mParams.mAddress.mCurrentHigh << 16 | chip->mParams.mAddress.mCurrentLow;

                if (at > entry->mEnd || at < entry->mStart) inside = 0;
            }
        }
        OSRestoreInterrupts(enabled);
    }
    return inside;
}

/* Does what was asked for. */
static void VoiceUpdate(Sound* sound, SoundVoice* voice) {
    if (voice == NULL) return;
    if (voice->mFlags & kVoiceStop) {
        fn_8004EAC8(voice, 0);
        voice->mFlags &= ~kVoicePaused;
        if (voice->mVoice != NULL) AXSetVoiceState(voice->mVoice, kAxStop);
    } else if (voice->mFlags & kVoiceStart) {
        if (!(voice->mFlags & kVoice3D)) {
            fn_8004EAC8(voice, 0);
            voice->mFlags &= ~kVoicePaused;
            if (voice->mVoice != NULL && VoiceIsInside(voice)) AXSetVoiceState(voice->mVoice, kAxPlay);
        }
    } else if (voice->mFlags & kVoicePause) {
        fn_8004EAC8(voice, 0);
        if (voice->mVoice != NULL && voice->mVoice->mParams.mState == kAxPlay) {
            voice->mFlags |= kVoicePaused;
            AXSetVoiceState(voice->mVoice, kAxStop);
        }
    }
}

static void VoicesUpdate(void) {
    Sound* sound;
    s32 i;
    SoundVoice* first;
    SoundVoice* second;

    for (i = 0, sound = gSounds; i < kSounds; i++, sound++) {
        if (sound->mUsed) {
            fn_80050638(sound, &first, &second);
            VoiceUpdate(sound, first);
            VoiceUpdate(sound, second);
            if (sound->mFlags & kSoundLastTime) {
                sound->mFlags &= ~kSoundLastTime;
                if (sound->mStream == 0) {
                    if (first != NULL && first->mVoice != NULL) SPPrepareEnd(first->mEntry, first->mVoice);
                    if (second != NULL && second->mVoice != NULL) SPPrepareEnd(second->mEntry, second->mVoice);
                } else {
                    StreamSetFlags(sound->mStream, kStreamNoLoop, 0);
                }
            }
        }
    }
}

/* every 5 ms, from the sound chip's interrupt */
static void SoundFrame(void) {
    VoicesUpdate();
    StreamsFrame();
    ArtUpdate();
    MIXUpdateSettings();
    if (sEveryFrame != NULL) sEveryFrame();
}

static void TablesInit(u32 size) {
    if (size != 0) {
        size = (size + 31) & ~31;
        sTablesSize = size;
        sTablesUsed = 0;
        sTables = fn_8004DD4C(size, 1, "sd_sound.c", 330);
    }
}

/* while the disk is watched and nothing is drawn (Game/Boot.h) */
static void SoundsUpdateNowhere(void) {
    fn_80050FA4(NULL, NULL);
}

static void SoundsHold(s32 goesOn) {
    if (!goesOn) {
        fn_80051548(NULL, 255, NULL, 0, kSoundsHold, 1, 0, kSoundsRepeating | kSoundsOnce | kSoundsStreams);
    } else {
        fn_80051548(NULL, 255, NULL, 0, kSoundsGoOnAll, 1, 0, kSoundsRepeating | kSoundsOnce | kSoundsStreams);
    }
}

/* size: for the tables of all banks together */
void fn_8004EEAC(u32 size) {
    sNext = 1;
    gSoundsAllowed = NULL;
    gSoundKind = NULL;
    sStreamLimits = NULL;
    sEveryFrame = NULL;
    ARInit(sSoundMemoryBlocks, 8);
    ARQInit();
    AIInit(NULL);
    AXInit();
    MIXInit();
    ArtInit();
    TablesInit(size);
    SoundStreamsInit();
    fn_8004F038(0, 0, 1);
    Art3DSetSpeedScale(20.0f);
    Art3DSetDistanceScale(40.0f);
    sReverb.mOff = 0;
    sReverb.mTime = 3.0f;
    sReverb.mPreDelay = 0.1f;
    sReverb.mDamping = 0.5f;
    sReverb.mColoration = 0.5f;
    sReverb.mCrosstalk = 0.3f;
    sReverb.mMix = 0.5f;
    if (AXFXReverbHiInit(&sReverb)) AXRegisterAuxACallback((AXAuxCallback)AXFXReverbHiCallback, &sReverb);
    AMInit(ARAlloc(kSoundMemory), kSoundMemory);
    sBankCount = 0;
    memset(sBanks, 0, sizeof(sBanks));
    fn_80051E88();
    fn_80051E24(0, 127, 127);
    AXRegisterCallback(SoundFrame);
    fn_80006A14(SoundsUpdateNowhere);
    fn_80006A2C(SoundsHold);
}

s32 fn_8004F028(void) {
    return sSpeakers;
}

/* set: also in the console's own settings; use: from now on. What the console says about one speaker wins. */
void fn_8004F038(s32 speakers, s32 set, s32 use) {
    u32 mode;

    if (set) {
        if (speakers == 1) {
            OSSetSoundMode(0);
        } else {
            OSSetSoundMode(1);
        }
    }
    mode = OSGetSoundMode();
    if (mode == 0) {
        sSpeakers = 1;
    } else if (mode == 1) {
        if (speakers == 3 || speakers == 4) {
            sSpeakers = speakers;
        } else {
            sSpeakers = 2;
        }
    } else {
        sSpeakers = 2;
    }
    if (use) {
        switch (sSpeakers) {
        case 1:
            AXSetMode(0);
            MIXSetSoundMode(kMixMono);
            break;
        case 2:
            AXSetMode(0);
            MIXSetSoundMode(kMixStereo);
            break;
        case 3:
            AXSetMode(1);
            MIXSetSoundMode(kMixSurround);
            break;
        case 4:
            AXSetMode(2);
            MIXSetSoundMode(kMixProLogic2);
            break;
        }
    }
}

/* Reads a whole file, returns its length up to a multiple of 32. */
static s32 FileRead(s32 entry, const char* path, void* to, u32 room) {
    s32 size = 0;
    DVDFileInfo file;

    if (DVDFastOpen(entry, &file)) {
        size = (file.mLength + 31) & ~31;
        DVDReadPrio(&file, to, size, 0, 2);
    }
    return size;
}

static u8* TablesFree(u32* left) {
    u8* at = NULL;

    if (sTables != NULL) {
        at = sTables + sTablesUsed;
        if (left != NULL) *left = sTablesSize - sTablesUsed;
    }
    return at;
}

static void TablesUse(s32 bytes) {
    sTablesUsed += bytes;
}

/* From offsets to addresses. */
static void BankSetGroups(s32 bank) {
    u16* numbers;
    SoundGroup* group = sBanks[bank].mGroups;
    u32 count = sBanks[bank].mGroupCount;

    if (group != NULL && count != 0) {
        numbers = (u16*)(group + count);

        for (; count != 0; count--, group++) group->mOf.mNumbers = numbers + group->mOf.mOffset;
    }
}

/* change: the path becomes that of the file which was found */
s32 fn_8004F270(char* path, s32 change) {
    s32 entry = -1;
    char* name = path;
    char shared[0x34];

    if (path != NULL) {
        while (*name == '/') name++;
        sprintf(shared, "%s/%s", "shared", name);
        entry = DVDConvertPathToEntrynum(shared);
        if (entry == -1) {
            entry = DVDConvertPathToEntrynum(path);
        } else if (change) {
            strncpy(path, shared, sizeof(shared) - 1);
        }
    }
    return entry;
}

static SoundLine* BankParse(SPTable* table, SoundGroup** groups, u32* groupCount, u16** picked);

void fn_8004F318(s32 number, s32 r4) {
    s32 isNew = 1;
    s32 bank = sBankCount;
    s32 i;

    for (i = 0; i < bank; i++) {
        if (sBanks[i].mNumber == number) isNew = 0;
    }
    if (isNew) {
        char samples[0x34];
        char path[0x34];
        u32 left;
        SoundGroup* groups = NULL;
        u32 groupCount = 0;
        u16* picked = NULL;
        u8* to = TablesFree(&left);

        sprintf(samples, "/audio/banks/bank%03d.spd", number);
        fn_8004F270(samples, 1);
        sBanks[bank].mSamples = AMPushBuffered(samples, to, left, 0, 0);
        if (sBanks[bank].mSamples != 0) {
            s32 size;

            sprintf(path, "/audio/banks/bank%03d.spt", number);
            size = FileRead(fn_8004F270(path, 1), path, to, left);
            TablesUse(size);
            sBanks[bank].mTable = (SPTable*)to;
            sBanks[bank].mTableSize = size;
            sBanks[bank].mNumber = number;
            SPInitSoundTable(sBanks[bank].mTable, sBanks[bank].mSamples, AMGetZeroBuffer());
            sBanks[bank].mLines = BankParse(sBanks[bank].mTable, &groups, &groupCount, &picked);
            sBanks[bank].mGroups = groups;
            sBanks[bank].mGroupCount = groupCount;
            sBanks[bank].mPicked = picked;
            BankSetGroups(bank);
        }
        if (sBanks[bank].mTable != NULL && sBanks[bank].mSamples != 0) {
            sBanks[bank].mLoaded = 1;
            sBankCount++;
        }
    }
}

/* Forgets the last bank, returns its place or -1. */
s32 fn_8004F500(void) {
    s32 bank = -1;

    if (sBankCount != 0) {
        bank = --sBankCount;
        sBanks[bank].mLoaded = 0;
        AMPop();
        TablesUse(-sBanks[bank].mTableSize);
        sBanks[bank].mNumber = 0;
    }
    return bank;
}

void fn_8004F594(AXVoice* chip) {
    SoundVoice* voice = NULL;

    if (chip != NULL) voice = chip->mUser;
    if (voice != NULL) {
        voice->mVoice = NULL;
        fn_80050734(voice);
    }
}

void fn_8004F5D8(SoundVoice* voice, u32 rate, s32 in3D) {
    s32 enabled = OSDisableInterrupts();

    voice->mFlags = 0;
    if (voice->mVoice != NULL) {
        ArtSoundInit(&voice->mArt, voice->mVoice, rate);
        OSRestoreInterrupts(enabled);
        if (in3D == 1) {
            Art3DInit(&voice->m3D);
            ArtSoundAddPart(&voice->mArt, &voice->m3D.mPart);
            voice->mFlags |= kVoice3D;
        } else {
            ArtPanningInit(&voice->mPanning);
            ArtSoundAddPart(&voice->mArt, &voice->mPanning.mPart);
        }
        ArtPitchInit(&voice->mPitch);
        ArtSoundAddPart(&voice->mArt, &voice->mPitch.mPart);
        ArtVolumeRampInit(&voice->mFade);
        ArtSoundAddPart(&voice->mArt, &voice->mFade.mPart);
        ArtVolumeRampInit(&voice->mFadeToo);
        ArtSoundAddPart(&voice->mArt, &voice->mFadeToo.mPart);
        ArtVolumeAInit(&voice->mEcho);
        voice->mEcho.mValue = kSilence << 16;
        ArtSoundAddPart(&voice->mArt, &voice->mEcho.mPart);
        ArtSoundAdd(&voice->mArt);
        voice->mFlags |= kVoiceArt;
    } else {
        OSRestoreInterrupts(enabled);
    }
}

/* What the game's own tools put behind the library's table: a mark, the lines, two counts, the groups, their numbers, another mark, and
   room for what the groups play last. */
static SoundLine* BankParse(SPTable* table, SoundGroup** groups, u32* groupCount, u16** picked) {
    SoundLine* lines = NULL;
    SoundGroup* ofGroups = NULL;
    u16* ofPicked = NULL;
    u32 count = 0;

    if (table != NULL) {
        SPEntry* entry;
        u8* at;
        u32 entries;
        u32 i;
        u8* rest;
        u32* counts;
        u32 numbers;

        entries = table->mCount;
        entry = table->mEntries;
        at = (u8*)(entry + entries);
        for (i = 0; i < entries; i++) {
            if (entry[i].mAdpcm != NULL) at += sizeof(SPAdpcm);
        }
        rest = at;
        if (*(u32*)at == 0x6666BABE) {
            rest = at + 4;
            lines = (SoundLine*)rest;
        }
        counts = (u32*)(rest + entries * sizeof(SoundLine));
        count = counts[0];
        numbers = counts[1];
        if (count != 0) {
            u16* end;

            ofGroups = (SoundGroup*)(counts + 2);
            end = (u16*)(ofGroups + count);
            end += numbers;
            if (*end == 0x1234) ofPicked = end + 1;
        }
    }
    if (groups != NULL) *groups = ofGroups;
    if (groupCount != NULL) *groupCount = count;
    if (picked != NULL) *picked = ofPicked;
    return lines;
}

static SoundLine* LinesOfTable(SPTable* table) {
    SoundLine* lines = NULL;
    SoundBank* bank = sBanks;
    s32 i;

    for (i = sBankCount; i != 0; i--) {
        if (bank->mLoaded == 1 && bank->mTable == table) {
            lines = bank->mLines;
            break;
        }
        bank++;
    }
    return lines;
}

/* One of a group's sounds, not the last one again if there are more than two. bank: whose it is. 0: there is no such group. */
static u16 GroupPick(u16 number, s32* bank) {
    u16 found = 0;
    s32 i;

    for (i = 0; i < sBankCount && found == 0; i++) {
        if (sBanks[i].mLoaded == 1 && sBanks[i].mTable != NULL) {
            u32 count = sBanks[i].mGroupCount;
            SoundGroup* group = sBanks[i].mGroups;
            u16* picked = sBanks[i].mPicked;
            u32 k;

            for (k = 0; k < count; k++) {
                if (group->mNumber == number) {
                    u16 pick = rand() % group->mCount;

                    if (group->mCount > 2 && pick == picked[k]) {
                        pick++;
                        if (pick == group->mCount) pick = 0;
                    }
                    picked[k] = pick;
                    found = group->mOf.mNumbers[pick];
                    *bank = i;
                    break;
                }
                group++;
            }
        }
    }
    return found;
}

static s32 BankFind(s32 number) {
    s32 found = -1;
    s32 i;

    for (i = 0; i < sBankCount; i++) {
        if (number == sBanks[i].mNumber && sBanks[i].mLoaded) {
            found = i;
            break;
        }
    }
    return found;
}

/* The sound the library knows the game's by: bank * 1024 + place. id: that number if it is known already, or 0. */
u16 fn_8004F994(u16 number, u16 id, u8* volume, u16* pair, u8* level) {
    s32 bank = -1;
    SoundLine* line = NULL;

    if (id != 0) bank = BankFind(id >> 10 & 0x3F);
    if (id == 0) id = GroupPick(number, &bank);
    if (id != 0) {
        if (bank != -1) line = &sBanks[bank].mLines[id & kLinesOfBank];
    } else {
        SoundBank* of = sBanks;
        s32 banks = sBankCount;

        for (bank = 0; bank < banks && line == NULL; bank++, of++) {
            if (of->mLoaded == 1 && of->mTable != NULL) {
                SoundLine* at = of->mLines;
                u32 count = of->mTable->mCount;

                if (at != NULL) {
                    u32 k;

                    for (k = 0; k < count; k++, at++) {
                        if (at->mNumber == number) {
                            id = of->mNumber << 10 | k;
                            line = at;
                            break;
                        }
                    }
                }
            }
        }
    }
    if (line != NULL) {
        if (volume != NULL) *volume = line->mVolume;
        if (pair != NULL) *pair = line->mPair;
        if (level != NULL) *level = line->mLevel;
    } else {
        id = 0;
        if (volume != NULL) *volume = 0;
        if (pair != NULL) *pair = 0;
        if (level != NULL) *level = 0;
    }
    return id;
}

/* the game's number for a sound of a table */
static u16 LineNumber(SPTable* table, u32 index) {
    u16 number = 0;

    if (table != NULL && index < table->mCount) {
        SoundLine* lines = LinesOfTable(table);

        if (lines != NULL) number = lines[index].mNumber;
    }
    return number;
}

/* Gets a voice and begins. */
static void SoundBegin(Sound* sound, SPTable* table, u32 index) {
    s32 enabled;

    sound->mVoice.mVoice = AXAcquireVoice(15, fn_8004F594, &sound->mVoice);
    enabled = OSDisableInterrupts();
    if (sound->mVoice.mVoice != NULL) {
        AXLowPass lowPass;

        lowPass.mOn = 0;
        AXSetVoiceLowPass(sound->mVoice.mVoice, &lowPass);
        sound->mVoice.mEntry = SPGetSoundEntry(table, index);
        sound->mLine = LineNumber(table, index);
        if (sound->mVoice.mEntry != NULL) {
            s32 level = StreamLevel(sound->mPercent);

            SPPrepareSound(sound->mVoice.mEntry, sound->mVoice.mVoice, 0);
            fn_8004F5D8(&sound->mVoice, sound->mVoice.mEntry->mRate, (sound->mFlags & kSoundIn3D) != 0);
            fn_800505A4(&sound->mVoice, level, 0, 0);
            if (!(sound->mFlags & kSoundHeld)) fn_8004EAC8(&sound->mVoice, kVoiceStart);
        } else {
            AXFreeVoice(sound->mVoice.mVoice);
            sound->mVoice.mVoice = NULL;
        }
    }
    OSRestoreInterrupts(enabled);
}

static Sound* SoundNew(void) {
    Sound* sound;
    s32 i;

    for (i = 0, sound = gSounds; i < kSounds; i++, sound++) {
        if (!sound->mUsed) {
            memset(sound, 0, sizeof(Sound));
            sound->mUsed = 1;
            sound->mId = sNext << 6 | i;
            sound->mStream = 0;
            sNext++;
            if (sNext >= 0x3FFFFFF) sNext = 1;
            break;
        }
    }
    if (i == kSounds) sound = NULL;
    return sound;
}

static s32 IdSplit(u16 id, SPTable** table, u32* index) {
    u32 place = id & kLinesOfBank;
    s32 bank = BankFind(id >> 10 & 0x3F);
    s32 found = 0;

    if (bank != -1) {
        found = 1;
        *table = sBanks[bank].mTable;
        *index = place;
    }
    return found;
}

/* A shared one that plays already at the same place. */
static Sound* SoundFindSame(u16 number, u16 owner, const Vec* at, u32 flags) {
    Sound* sound = gSounds;
    Sound* found = NULL;
    s32 i;

    if (flags & kSoundShared) {
        for (i = 0; i < kSounds; i++, sound++) {
            if (sound->mUsed == 1 && !(sound->mFlags & kSoundEnds) && (sound->mFlags & kSoundShared) &&
                (sound->mFlags & kSoundStream) == (flags & kSoundStream) && sound->mNumber == number && sound->mOwner == owner &&
                sound->mPlace.x == at->x && sound->mPlace.y == at->y && sound->mPlace.z == at->z) {
                found = sound;
                break;
            }
        }
    }
    return found;
}

static Sound* SoundMake(u16 number, u8 percent, const Vec* at, u32 reach, u8 r7, u8 curve, u8 group, u16 owner, u32 flags) {
    Sound* sound = SoundNew();

    if (sound != NULL) {
        sound->mNumber = number;
        sound->mPercent = percent;
        sound->xcd_ = r7;
        sound->mCurve = curve;
        sound->mGroup = group;
        sound->mOwner = owner;
        sound->mReach = reach;
        sound->mFlags = flags;
        if (at != NULL) {
            sound->mPlace = *at;
            sound->mFlags |= kSoundIn3D | kSoundPlaced | kSoundFar;
        } else {
            sound->mPlace.x = 0.0f;
            sound->mPlace.y = 0.0f;
            sound->mPlace.z = 0.0f;
        }
        if (flags & kSoundHeld) sound->mFrames = 3;
    }
    return sound;
}

/* the voices of the Codec's faces (a guess) */
void fn_8004FF78(u16 id, u8 percent) {
    fn_8004FFC4(id, percent, NULL, 50, 0, 1, 0, sSpeechOwner, 0);
}

s32 fn_8004FFC4(u16 id, u8 percent, const Vec4* at, s32 reach, u8 r7, u8 curve, u8 group, u16 owner, s32 flags) {
    u32 playing = 0;
    SPTable* table;
    u32 index;

    if (IdSplit(id, &table, &index)) {
        Sound* sound = SoundFindSame(id, owner, (const Vec*)at, flags);

        if (sound != NULL) {
            playing = sound->mId;
        } else {
            sound = SoundMake(id, percent, (const Vec*)at, reach, r7, curve, group, owner, flags);
            if (sound != NULL) {
                SoundBegin(sound, table, index);
                playing = sound->mId;
            }
        }
    }
    return playing;
}

static void SoundSetAngles(Sound* sound, f32 x, f32 y) {
    sound->mAngleX = x;
    sound->mAngleY = y;
}

s32 fn_80050098(u16 id, u8 percent, f32 x, f32 y, u8 group, u16 owner, s32 flags) {
    u32 playing = 0;
    SPTable* table;
    u32 index;

    if (IdSplit(id, &table, &index)) {
        Sound* sound = SoundMake(id, percent, NULL, 0, 0, 6, group, owner, flags | kSoundAngles);

        if (sound != NULL) {
            SoundSetAngles(sound, x, y);
            SoundBegin(sound, table, index);
            playing = sound->mId;
        }
    }
    return playing;
}

s32 fn_80050158(u16 id, u8 percent, const Vec4* at, u8 group, u16 owner, s32 flags) {
    u32 playing = 0;
    SPTable* table;
    u32 index;

    if (IdSplit(id, &table, &index)) {
        Sound* sound = SoundMake(id, percent, (const Vec*)at, 0, 0, 6, group, owner, flags);

        if (sound != NULL) {
            sound->mFlags &= ~kSoundFar;
            SoundBegin(sound, table, index);
            playing = sound->mId;
        }
    }
    return playing;
}

s32 fn_800501FC(u16 number, u8 percent, const Vec4* at, s32 reach, u8 r7, u8 curve, u8 group, u16 owner, u32 flags, u32 less) {
    u32 playing = 0;
    Sound* sound;

    flags |= kSoundStream;
    sound = SoundFindSame(number, owner, (const Vec*)at, flags);
    if (sound != NULL) {
        playing = sound->mId;
    } else {
        sound = SoundMake(number, percent, (const Vec*)at, reach, r7, curve, group, owner, flags);
        if (sound != NULL) {
            sound->mFlags &= ~less;
            if (fn_80051974(sound)) {
                playing = sound->mId;
            } else {
                sound->mUsed = 0;
            }
        }
    }
    return playing;
}

/* A stream that the game fills itself. */
s32 fn_800502C8(u8 percent, u8 group, u32 flags, u32 less, OSMessageQueue* queue) {
    u32 playing = 0;
    Sound* sound = SoundMake(0, percent, NULL, 0, 0, 0, group, 0, flags | kSoundFromGame | kSoundStream);

    if (sound != NULL) {
        sound->mFlags &= ~less;
        sound->mQueue = queue;
        if (fn_80051974(sound)) {
            playing = sound->mId;
        } else {
            sound->mUsed = 0;
        }
    }
    return playing;
}

/* Two streams that begin together. */
s32 fn_80050360(u16 number, u16 second, u32* playing, u32* secondPlaying, u8 percent, u8 secondPercent, u8 group, u8 secondGroup, u16 owner,
                u32 flags, u32 less) {
    Sound* sound;
    u32 id = 0;
    u32 secondId = 0;
    s32 started = 0;
    Sound* other;

    flags |= kSoundLinked | kSoundStream;
    sound = SoundMake(number, percent, NULL, 0, 0, 0, group, owner, flags);
    if (sound != NULL) {
        sound->mFlags &= ~less;
        other = SoundMake(second, secondPercent, NULL, 0, 0, 0, secondGroup, owner, flags);
        if (other != NULL) {
            other->mFlags &= ~less;
            if (fn_80051974(sound)) {
                if (fn_80051974(other)) {
                    sound->mPair = second;
                    other->mPair = number;
                    id = sound->mId;
                    secondId = other->mId;
                    StreamsLink(sound->mStream, other->mStream);
                    started = 1;
                } else {
                    fn_80050B54(other->mId, 0);
                    fn_80050B54(sound->mId, 0);
                }
            } else {
                fn_80050B54(other->mId, 0);
                fn_80050B54(sound->mId, 0);
            }
        } else {
            fn_80050B54(sound->mId, 0);
        }
    }
    if (playing != NULL) *playing = id;
    if (secondPlaying != NULL) *secondPlaying = secondId;
    return started;
}

static Sound* SoundFind(u32 id) {
    Sound* found = NULL;

    if (id != 0) {
        Sound* sound = &gSounds[id & (kSounds - 1)];

        if (sound->mUsed == 1 && sound->mId == id) found = sound;
    }
    return found;
}

/* One of a bank with the first number or a stream with the second; 0: none of these. */
static Sound* SoundFindNumber(u16 number, u16 stream) {
    Sound* found = NULL;
    Sound* sound;
    s32 i;

    if (number != 0 || stream != 0) {
        for (i = 0, sound = gSounds; i < kSounds; i++, sound++) {
            if (sound->mUsed == 1) {
                if (sound->mStream == 0) {
                    if (number != 0 && sound->mNumber == number) {
                        found = sound;
                        break;
                    }
                } else if (stream != 0 && sound->mNumber == stream) {
                    found = sound;
                    break;
                }
            }
        }
    }
    return found;
}

void fn_800505A4(SoundVoice* voice, s32 level, s32 frames, s32 second) {
    s32 enabled = OSDisableInterrupts();
    ArtRamp* fade;

    if (second == 1) {
        fade = &voice->mFadeToo;
    } else {
        fade = &voice->mFade;
    }
    fade->mGoal = level << 16;
    if (frames != 0) {
        fade->mStep = (fade->mGoal - fade->mValue) / (frames * 1000 / 300);
    } else {
        fade->mStep = 0;
        fade->mValue = fade->mGoal;
    }
    OSRestoreInterrupts(enabled);
}

void fn_80050638(Sound* sound, SoundVoice** first, SoundVoice** second) {
    if (sound != NULL) {
        if (sound->mStream == 0) {
            if (first != NULL) *first = &sound->mVoice;
            if (second != NULL) *second = NULL;
        } else {
            StreamGetVoices(sound->mStream, first, second);
        }
    } else {
        if (first != NULL) *first = NULL;
        if (second != NULL) *second = NULL;
    }
}

void fn_800506B8(s32 playing, s32 level, s32 frames) {
    Sound* sound = SoundFind(playing);
    SoundVoice* first;
    SoundVoice* second;

    if (sound != NULL) {
        fn_80050638(sound, &first, &second);
        if (first != NULL) fn_800505A4(first, level, frames, 0);
        if (second != NULL) fn_800505A4(second, level, frames, 0);
    }
}

void fn_80050734(SoundVoice* voice) {
    s32 enabled = OSDisableInterrupts();

    if (voice->mFlags & kVoiceArt) {
        ArtSoundRemove(&voice->mArt);
        voice->mFlags &= ~kVoiceArt;
    }
    voice->mFlags &= ~(kVoicePaused | kVoiceStart | kVoiceStop | kVoicePause);
    voice->mArt.mParts = NULL;
    if (voice->mVoice != NULL) {
        AXFreeVoice(voice->mVoice);
        voice->mVoice = NULL;
    }
    OSRestoreInterrupts(enabled);
}

static void SoundEnd(Sound* sound) {
    if (sound->mStream == 0) {
        fn_80050734(&sound->mVoice);
    } else {
        StreamStopById(sound->mStream);
    }
    sound->mUsed = 0;
}

static void SoundPause(Sound* sound) {
    s32 enabled = OSDisableInterrupts();
    SoundVoice* first;
    SoundVoice* second;
    SoundStream* stream;

    fn_80050638(sound, &first, &second);
    if (first != NULL && first->mVoice != NULL && first->mVoice->mParams.mState == kAxPlay) fn_8004EAC8(first, kVoicePause);
    if (second != NULL && second->mVoice != NULL && second->mVoice->mParams.mState == kAxPlay) fn_8004EAC8(second, kVoicePause);
    stream = SoundStreamFind(sound->mStream);
    if (stream != NULL) {
        stream->mFlags |= kStreamWait;
        stream = stream->mPair;
        if (stream != NULL) stream->mFlags |= kStreamWait;
    }
    OSRestoreInterrupts(enabled);
}

static void SoundGoOn(Sound* sound) {
    s32 enabled = OSDisableInterrupts();
    SoundVoice* first;
    SoundVoice* second;
    SoundStream* stream;

    fn_80050638(sound, &first, &second);
    if (first != NULL && first->mVoice != NULL && (first->mFlags & kVoicePaused)) fn_8004EAC8(first, kVoiceStart);
    if (second != NULL && second->mVoice != NULL && (second->mFlags & kVoicePaused)) fn_8004EAC8(second, kVoiceStart);
    stream = SoundStreamFind(sound->mStream);
    if (stream != NULL) {
        stream->mFlags &= ~kStreamWait;
        stream = stream->mPair;
        if (stream != NULL) stream->mFlags &= ~kStreamWait;
    }
    OSRestoreInterrupts(enabled);
}

/* Its frames are over: what the flags want then. */
static void SoundFaded(Sound* sound) {
    if (sound->mFlags & kSoundEnds) {
        SoundEnd(sound);
    } else if (sound->mFlags & kSoundRests) {
        if (sound->mStream == 0) {
            fn_80050734(&sound->mVoice);
        } else {
            StreamStopById(sound->mStream);
        }
    } else if (sound->mFlags & kSoundHeld) {
        s32 enabled = OSDisableInterrupts();

        if (sound->mVoice.mVoice != NULL) fn_8004EAC8(&sound->mVoice, kVoiceStart);
        OSRestoreInterrupts(enabled);
    } else if (sound->mFlags & kSoundPauses) {
        SoundPause(sound);
    }
    sound->mFlags &= ~kSoundEnds;
    sound->mFlags &= ~kSoundRests;
    sound->mFlags &= ~kSoundHeld;
    sound->mFlags &= ~kSoundPauses;
}

void fn_80050A88(Sound* sound, s32 level, u8 frames, u32 flag) {
    SoundVoice* first;
    SoundVoice* second;

    if (sound != NULL && (!(sound->mFlags & kSoundEnds) || (frames < sound->mFrames && (flag & kSoundEnds)))) {
        sound->mFlags &= ~(kSoundEnds | kSoundRests | kSoundHeld | kSoundPauses);
        sound->mFlags |= flag;
        sound->mFrames = frames;
        if (frames != 0) {
            fn_80050638(sound, &first, &second);
            if (first != NULL) fn_800505A4(first, level, frames, 0);
            if (second != NULL) fn_800505A4(second, level, frames, 0);
        } else {
            SoundFaded(sound);
        }
    }
}

void fn_80050B54(s32 playing, u8 frames) {
    Sound* sound = SoundFind(playing);

    if (sound != NULL) fn_80050A88(sound, kSilence, frames, kSoundEnds);
}

void fn_80050B98(u8 frames) {
    Sound* sound;
    s32 i;

    for (i = 0, sound = gSounds; i < kSounds; i++, sound++) {
        if (sound->mUsed == 1 && (sound->mFlags & kSoundStream) && !(sound->mFlags & kSoundKept)) {
            fn_80050A88(sound, kSilence, frames, kSoundEnds);
        }
    }
}

/* what SoundState finds: the chip's own two, and */
enum { kStateNone = 2, kStatePaused = 4 };

static s32 SoundState(Sound* sound) {
    s32 state = kStateNone;

    if (sound != NULL) {
        s32 enabled = OSDisableInterrupts();

        if (sound->mVoice.mVoice != NULL) {
            state = sound->mVoice.mVoice->mParams.mState;
            if (state == kAxStop) {
                if (sound->mVoice.mFlags & kVoicePaused) {
                    state = kStatePaused;
                } else if (sound->mVoice.mFlags & kVoiceStart) {
                    state = kAxPlay;
                }
            }
        }
        OSRestoreInterrupts(enabled);
    }
    return state;
}

#pragma pool_data off                   /* as the game has it: each constant by its own address */

/* Its direction and volume for where it is heard from. NULL: nowhere. */
static void SoundPlaceIt(Sound* sound, Mtx view, const Vec* eye) {
    s32 level = 0;
    SoundVoice* first;
    SoundVoice* second = NULL;
    SoundStream* stream = SoundStreamFind(sound->mStream);
    u32 flags = sound->mFlags;
    f32 distance, angleX, angleY;
    s32 enabled;

#ifndef __MWERKS__
    angleX = angleY = 0.0f;             /* the game has whatever the registers held where nothing sets them, below */
#endif
    if (view == NULL || eye == NULL) flags &= ~(kSoundPlaced | kSoundFar);
    if (stream != NULL) {
        first = &stream->mVoice;
        if (stream->mPair != NULL) second = &stream->mPair->mVoice;
    } else {
        first = &sound->mVoice;
    }
    if (flags & kSoundPlaced) {
        Vec at;

        PSMTXMultVec(view, &sound->mPlace, &at);
        if (at.z > 0.0f) {
            f32 turn;
            f32 x;

            if (at.x > 0.0f) {
                turn = -AtanFloat(at.x / at.z);
                x = 3.14f + turn;
            } else {
                turn = -AtanFloat(at.x / at.z);
                x = turn - 3.14f;
            }
            angleX = x;
            if (at.y > 0.0f) {
                turn = -AtanFloat(at.y / at.z);
                angleY = 3.14f + turn;
            } else {
                turn = -AtanFloat(at.y / at.z);
                angleY = turn - 3.14f;
            }
        } else if (at.z < 0.0f) {       /* at 0 both stay what they were: nothing */
            angleX = -AtanFloat(at.x / at.z);
            angleY = -AtanFloat(at.y / at.z);
        }
        distance = fn_80051D98(0.0f, 0.0f, 0.0f, at.x, at.y, at.z);
    } else if (flags & kSoundAngles) {
        angleX = sound->mAngleX;
        angleY = sound->mAngleY;
        distance = 0.0f;
    } else {
        angleY = angleX = distance = 0.0f;
    }
    if (flags & kSoundFar) {
        if (sEar != NULL) {
            Vec4* ear = sEar();
            f32 fromEar = fn_80051D98(ear->x, ear->y, ear->z, sound->mPlace.x, sound->mPlace.y, sound->mPlace.z);
            f32 fromEye = fn_80051D98(eye->x, eye->y, eye->z, sound->mPlace.x, sound->mPlace.y, sound->mPlace.z);

            level = fn_80051F14(TO_U32(fromEar < fromEye ? fromEar : fromEye), sound->mReach, sound->mCurve);
            sound->mLevel = level;
        }
    }
    enabled = OSDisableInterrupts();
    first->m3D.mAngleX = angleX;
    first->m3D.mAngleY = angleY;
    first->m3D.mDistance = distance;
    first->m3D.mSpeed = 0.0f;
    first->m3D.mVolume = level << 16;
    first->m3D.mChanged = 1;
    if (second != NULL) {
        first->m3D.mAngleX = 4.712389f;
        second->m3D.mAngleX = 1.5707964f;
        second->m3D.mAngleY = angleY;
        second->m3D.mDistance = distance;
        second->m3D.mSpeed = 0.0f;
        second->m3D.mVolume = level << 16;
        second->m3D.mChanged = 1;
        if (second->mFlags & kVoice3D) second->mFlags &= ~kVoice3D;
    }
    if (first->mFlags & kVoice3D) first->mFlags &= ~kVoice3D;
    OSRestoreInterrupts(enabled);
}

#pragma pool_data on

/* One frame: ends what is over, places the others. */
void fn_80050FA4(Mtx view, const struct Camera* camera) {
    Sound* sound;
    s32 i;

    for (i = 0, sound = gSounds; i < kSounds; i++, sound++) {
        s32 state;

        if (sound->mUsed != 1) continue;
        if (sound->mStream != 0 && !(sound->mFlags & kSoundShared) && SoundStreamFind(sound->mStream) == NULL) {
            SoundEnd(sound);
            continue;
        }
        if (sound->mFrames != 0) {
            sound->mFrames--;
            if (sound->mFrames == 0) SoundFaded(sound);
        }
        if (sound->mFlags & kSoundHeld) continue;
        state = SoundState(sound);
        if (state == kAxStop) {
            SoundEnd(sound);
        } else if (state == kStateNone && sound->mStream == 0) {
            SoundEnd(sound);
        } else if (state != kStatePaused) {
            SoundPlaceIt(sound, view, (const Vec*)camera);
        }
    }
}

void fn_800510B4(Mtx view, const struct Camera* camera) {
    fn_80050FA4(view, camera);
    StreamsUpdate();
    StreamsChoose();
}

void fn_800510DC(s32 playing, const Vec4* at) {
    Sound* sound = SoundFind(playing);

    if (sound != NULL && at != NULL) sound->mPlace = *(const Vec*)at;
}

void fn_80051130(s32 playing, u8 percent) {
    Sound* sound = SoundFind(playing);

    if (sound != NULL) sound->mPercent = percent;
}

void fn_80051168(s32 playing, s32 level) {
    Sound* sound = SoundFind(playing);

    if (sound != NULL) sound->mVoice.mEcho.mValue = level << 16;
}

void fn_800511A4(s32 playing, u8 frames) {
    Sound* sound = SoundFind(playing);

    if (frames == 0) frames = 1;
    if (sound != NULL) sound->mFrames = frames;
}

s32 fn_800511E8(s32 count, const s32* list) {
    s32 one = 0;

    if (count != 0 && list != NULL) {
        s32 i;

        if (count == 2 || count == 4 || count == 8 || count == 16) {
            i = rand() & (count - 1);
        } else {
            i = rand() % count;
        }
        one = list[i];
    }
    return one;
}

/* What the game can have done with those that play; see Voice.h. */
static void SoundAct(Sound* sound, s32 action, s32 value, s32 percent) {
    if (action == kSoundsHold) {
        SoundStream* stream = SoundStreamFind(sound->mStream);

        if (SoundState(sound) != kStatePaused && (stream == NULL || !(stream->mFlags & kStreamWait)) &&
            !(sound->mFlags & kSoundPauses) && !(sound->mFlags & kSoundEnds)) {
            sound->mFlags |= kSoundStopped;
        }
        action = kSoundsPause;
    } else if (action == kSoundsGoOnAll) {
        if (sound->mFlags & kSoundStopped) {
            action = kSoundsGoOn;
        } else {
            action = kSoundsNothing;
        }
    }
    switch (action) {
    case kSoundsStop:
        fn_80050B54(sound->mId, 0);
        break;
    case kSoundsFadeOut:
        fn_80050B54(sound->mId, value);
        break;
    case kSoundsPause:
        if (!(sound->mFlags & kSoundEnds)) fn_80050A88(sound, kSilence, value, kSoundPauses);
        break;
    case kSoundsGoOn:
        sound->mFlags &= ~kSoundStopped;
        if (!(sound->mFlags & kSoundEnds)) {
            s32 level = StreamLevel(sound->mPercent);

            sound->mFlags &= ~kSoundPauses;
            SoundGoOn(sound);
            fn_800506B8(sound->mId, level, value);
        }
        break;
    case kSoundsSetGroup:
        sound->mGroup = value;
        break;
    case kSoundsLastTime: {
        s32 enabled = OSDisableInterrupts();

        sound->mFlags |= 0x4000 | kSoundLastTime;
        OSRestoreInterrupts(enabled);
        break;
    }
    case kSoundsFadeTo:
        if (!(sound->mFlags & kSoundEnds)) {
            s32 level = StreamLevel(percent);

            fn_800506B8(sound->mId, level, value);
        }
        break;
    case kSoundsFadeBack:
        if (!(sound->mFlags & kSoundEnds)) {
            s32 level = StreamLevel(sound->mPercent);

            fn_800506B8(sound->mId, level, value);
        }
        break;
    case kSoundsSetPercent:
        fn_80051130(sound->mId, value < 0 ? 0 : value > 100 ? 100 : value);
        break;
    case kSoundsSetLine:
        sound->mLine = value;
        break;
    case kSoundsNothing:
    case 4:
    case kSoundsCount:
        break;
    }
}

/* It has a voice of its own and goes on until it is stopped. */
static s32 SoundRepeats(Sound* sound) {
    s32 repeats = 0;
    SoundVoice* voice;

    fn_80050638(sound, &voice, NULL);
    if (voice != NULL && voice->mEntry != NULL && voice->mEntry->mLoopEnd != 0) repeats = 1;
    return repeats;
}

static s32 SoundIsKind(Sound* sound, s32 kinds) {
    s32 is = 0;

    if (sound->mStream == 0) {
        if (SoundRepeats(sound)) {
            if (kinds & kSoundsRepeating) is = 1;
        } else if (kinds & kSoundsOnce) {
            is = 1;
        }
    } else if (kinds & kSoundsStreams) {
        is = 1;
    }
    return is;
}

s32 fn_80051548(const u8* groups, u32 count, const u8* others, u32 otherCount, s32 action, s32 value, s32 percent, s32 kinds) {
    Sound* sound;
    s32 i;
    s32 acted = 0;

    for (i = 0, sound = gSounds; i < kSounds; i++, sound++) {
        if (sound->mUsed == 1) {
            s32 in = 0;
            s32 out = 0;
            u32 k;

            if (count == 255) {
                in = 1;
            } else {
                for (k = 0; k < count; k++) {
                    if (sound->mGroup == groups[k]) {
                        in = 1;
                        break;
                    }
                }
            }
            if (otherCount != 0) {
                for (k = 0; k < otherCount; k++) {
                    if (sound->mGroup == others[k]) {
                        out = 1;
                        break;
                    }
                }
            }
            if (in && !out && SoundIsKind(sound, kinds)) {
                acted++;
                SoundAct(sound, action, value, percent);
            }
        }
    }
    return acted;
}

void fn_80051688(s32 playing, s32 action, s32 value, s32 percent) {
    Sound* sound = SoundFind(playing);

    if (sound != NULL) SoundAct(sound, action, value, percent);
}

s32 fn_800516D4(s32 first, s32 last, s32 action, s32 value, s32 percent, s32 kinds) {
    s32 acted = 0;
    Sound* sound;
    s32 i;

    for (i = 0, sound = gSounds; i < kSounds; i++, sound++) {
        if (sound->mUsed == 1 && sound->mLine >= first && sound->mLine <= last && SoundIsKind(sound, kinds)) {
            acted++;
            SoundAct(sound, action, value, percent);
        }
    }
    return acted;
}

s32 fn_80051784(s32 number, s32 action, s32 value, s32 percent, s32 kinds) {
    s32 acted = 0;
    Sound* sound;
    s32 i;

    for (i = 0, sound = gSounds; i < kSounds; i++, sound++) {
        if (sound->mUsed == 1 && sound->mNumber == number && SoundIsKind(sound, kinds)) {
            acted++;
            SoundAct(sound, action, value, percent);
        }
    }
    return acted;
}

s32 fn_80051828(s32 action, s32 value, s32 kinds) {
    s32 banks = kinds & (kSoundsRepeating | kSoundsOnce);
    s32 acted = 0;
    Sound* sound;
    s32 i;

    for (i = 0, sound = gSounds; i < kSounds; i++, sound++) {
        if (sound->mUsed == 1 && sound->mStream == 0 && !(sound->mFlags & kSoundKept) && banks && SoundRepeats(sound)) {
            acted++;
            SoundAct(sound, action, value, 0);
        }
    }
    return acted;
}

s32 fn_800518D4(s32 number, s32 group, s32 kinds, s32 keep) {
    s32 banks = kinds & (kSoundsRepeating | kSoundsOnce);
    s32 streams = kinds & kSoundsStreams;
    s32 marked = 0;
    Sound* sound = gSounds;
    s32 i;

    for (i = 0; i < kSounds; i++, sound++) {
        if (sound->mUsed == 1 && (sound->mNumber == number || sound->mGroup == group)) {
            if ((sound->mStream == 0 && banks) || (sound->mStream != 0 && streams)) {
                if (keep == 1) {
                    sound->mFlags |= kSoundKept;
                } else {
                    sound->mFlags &= ~kSoundKept;
                }
                marked++;
            }
        }
    }
    return marked;
}

s32 fn_80051974(Sound* sound) {
    s32 started = 0;
    s32 channels, source, format;

    if (SoundStreamFind(sound->mStream) == NULL && (sound->mFlags & kSoundStream)) {
        u32 flags = 0;

        if (sound->mFlags & kSoundWaits) flags |= kStreamWait;
        if (sound->mFlags & kSoundOnce) flags |= 1;
        if (sound->mFlags & kSoundLinked) flags |= kStreamLinked | kStreamUnlinked;
        if (sound->mFlags & kSoundIn3D) flags |= kStreamIn3D;
        if (sStreamLimits != NULL) sStreamLimits(sound->mNumber, &source, &format, sound->mFlags);
        sound->mStream = StreamStart(sound, source, format, &channels, flags);
        if (sound->mStream != 0) {
            started = 1;
            if (channels == 2) sound->mFlags &= ~kSoundPlaced;
        }
    }
    return started;
}

void fn_80051A5C(s32 playing) {
    Sound* sound = SoundFind(playing);

    if (sound != NULL && (sound->mFlags & kSoundStream) && (sound->mFlags & kSoundWaits)) StreamGoOn(sound->mStream);
}

s32 fn_80051AA0(s32 playing) {
    Sound* sound = SoundFind(playing);
    s32 waits = -1;

    if (sound != NULL && (sound->mFlags & kSoundStream) && (sound->mFlags & kSoundWaits)) waits = StreamWaits(sound->mStream);
    return waits;
}

s32 fn_80051AF0(s32 playing, s32 r4) {
    Sound* sound = SoundFind(playing);
    s32 time = -1;
    SoundVoice* voice;

    if (sound != NULL && sound->mUsed) {
        if (sound->mFlags & kSoundStream) {
            time = StreamGetPlace(sound->mStream);
            if (time >= 0) {
                if (StreamGetFormat(sound->mStream) == kStreamVorbis) {
                    fn_80050638(sound, &voice, NULL);
                    if (voice != NULL) {
                        u32 rate = TO_U32(voice->mArt.mRate);

                        if (rate != 0) time = time * 10 / (rate / 50);
                    }
                } else {
                    time /= 305;
                }
            }
        } else {
            time = -2;
        }
    }
    return time;
}

s32 fn_80051BB0(u32 playing, u16 number, u16 stream) {
    s32 plays = 0;
    Sound* sound;
    SoundVoice* first;
    SoundVoice* second;

    if (playing != 0) {
        sound = SoundFind(playing);
    } else {
        sound = SoundFindNumber(number, stream);
    }
    if (sound != NULL && !(sound->mFlags & kSoundEnds)) {
        fn_80050638(sound, &first, &second);
        if (first != NULL || second != NULL) plays = 1;
    }
    return plays;
}

#pragma pool_data off

s32 fn_80051C34(u32 number) {
    s32 length = -1;
    s32 kind;
    DVDFileInfo file;
    char path[0x20];

    if (gSoundKind != NULL) {
        kind = gSoundKind(number);
    } else {
        kind = 1;
    }
    if (kind == 1) {
        sprintf(path, "%s%04d%s", "audio/stream/", number & 0xFFFF, "");
    } else {
        sprintf(path, "%s%04dL%s", "audio/stream/", number & 0xFFFF, "");
    }
    if (DVDFastOpen(fn_8004F270(path, 0), &file)) {
        length = (file.mLength - sizeof(AdpcmHead)) / 305;
        DVDClose(&file);
    }
    return length;
}

#pragma pool_data on

s32 fn_80051D14(void) {
    s32 none = 1;
    Sound* sound = gSounds;
    s32 i;

    for (i = 0; i < kSounds; i++, sound++) {
        if (sound->mUsed == 1 && (sound->mFlags & kSoundStream) && (sound->mFlags & kSoundEnds)) none = 0;
    }
    return none;
}

void fn_80051D5C(s32 (*isAllowed)(void)) {
    gSoundsAllowed = isAllowed;
}

void fn_80051D68(s32 (*kind)(u32 sound)) {
    gSoundKind = kind;
}

void fn_80051D74(void (*limits)(u32 sound, s32* source, s32* format, s32 flags)) {
    sStreamLimits = limits;
}

void fn_80051D80(void (*update)(void)) {
    sEveryFrame = update;
}

void fn_80051D8C(Vec4* (*ear)(void)) {
    sEar = ear;
}
