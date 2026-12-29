#include "Lib/Vp3.h"
#include "Runtime/String.h"

/* Which blocks of a picture are in the stream: flags for super blocks and blocks, stored as the lengths of runs. */

static void ReadCoded(Vp3* self);

void Vp3ReadCoded(Vp3* self) {
    ReadCoded(self);
}

static void RunBegin(Vp3* self);
static s32 RunBit(Vp3* self, u32 bit, s32* length);
static s32 ShortRunBit(Vp3* self, u32 bit, s32* length);
static void FirstShort(Vp3* self);
static u8 NextShort(Vp3* self);
static void FirstLong(Vp3* self);
static u8 NextLong(Vp3* self);

static void ReadCoded(Vp3* self) {
    u32 super, macro, n, coded, i;
    s32 block, hasOthers;

    coded = 0;
    self->mCodedCount = 0;
    memset(self->mIsCoded, 0, self->mBlocks);
    if (Vp3FrameType(self) == 0) {
        memset(self->mSuperIsPart, 1, self->mSupers);
        memset(self->mSuperIsWhole, 1, self->mSupers);
        memset(self->mMacroIsCoded, 0, self->mMacros);
    } else {
        memset(self->mSuperIsPart, 0, self->mSupers);
        memset(self->mMacroIsCoded, 0, self->mMacros);
        FirstLong(self);
        for (i = 0; i < self->mSupers; i++) {
            self->mSuperIsWhole[i] = NextLong(self);
        }
        hasOthers = 0;
        for (i = 0; i < self->mSupers; i++) {
            if (self->mSuperIsWhole[i] == 0) {
                hasOthers = 1;
                break;
            }
        }
        if (hasOthers) {
            FirstLong(self);
            for (i = 0; i < self->mSupers; i++) {
                while (i < self->mSupers && self->mSuperIsWhole[i] != 0) {
                    i++;
                }
                if (i < self->mSupers) {
                    self->mSuperIsPart[i] = NextLong(self);
                    if (self->mSuperIsPart[i] != 0) {
                        self->mSuperIsWhole[i] = 1;
                    }
                }
            }
        }
        for (i = 0; i < self->mSupers; i++) {
            if (self->mSuperIsWhole[i] != 0 && self->mSuperIsPart[i] == 0) {
                FirstShort(self);
                break;
            }
        }
    }
    for (super = 0; super < self->mSupers; super++) {
        for (macro = 0; macro < 4; macro++) {
            if (Vp3MapMacro(self->mMap, super, macro) >= 0) {
                if (self->mSuperIsWhole[super] != 0) {
                    for (n = 0; n < 4; n++) {
                        block = Vp3MapBlock(self->mMap, super, macro, n);
                        if (block >= 0) {
                            if (self->mSuperIsPart[super] != 0) {
                                self->mIsCoded[block] = 1;
                            } else {
                                self->mIsCoded[block] = NextShort(self);
                            }
                            if (self->mIsCoded[block] != 0) {
                                self->mMacroIsCoded[coded] = 1;
                                self->mCoded[self->mCodedCount] = block;
                                self->mCodedCount++;
                            }
                        }
                    }
                }
                coded++;
            }
        }
    }
}

static void RunBegin(Vp3* self) {
    self->mRunBits = 0;
    self->mRunLength = 0;
}

/* One more bit of a run's length, 1 to 4129. 1: that was the last. */
static s32 RunBit(Vp3* self, u32 bit, s32* length) {
    u32 bits;
    s32 isDone = 0;

    self->mRunLength++;
    self->mRunBits = (self->mRunBits << 1) + (bit & 1);
    bits = self->mRunBits;
    switch (self->mRunLength) {
    case 1:
        if (bits == 0) {
            isDone = 1;
            *length = 1;
        }
        break;
    case 3:
        if ((bits & 2) == 0) {
            isDone = 1;
            *length = (bits & 1) + 2;
        }
        break;
    case 4:
        if ((bits & 2) == 0) {
            isDone = 1;
            *length = (bits & 1) + 4;
        }
        break;
    case 6:
        if ((bits & 4) == 0) {
            isDone = 1;
            *length = (bits & 3) + 6;
        }
        break;
    case 8:
        if ((bits & 8) == 0) {
            isDone = 1;
            *length = (bits & 7) + 10;
        }
        break;
    case 10:
        if ((bits & 0x10) == 0) {
            isDone = 1;
            *length = (bits & 0xF) + 18;
        }
        break;
    case 18:
        isDone = 1;
        *length = (bits & 0xFFF) + 34;
        break;
    default:
        isDone = 0;
        break;
    }
    return isDone;
}

/* The same for single blocks, 1 to 30. */
static s32 ShortRunBit(Vp3* self, u32 bit, s32* length) {
    u32 bits;
    s32 isDone = 0;

    self->mRunLength++;
    self->mRunBits = (self->mRunBits << 1) + (bit & 1);
    bits = self->mRunBits;
    switch (self->mRunLength) {
    case 2:
        if ((bits & 2) == 0) {
            isDone = 1;
            *length = (bits & 1) + 1;
        }
        break;
    case 3:
        if ((bits & 2) == 0) {
            isDone = 1;
            *length = (bits & 1) + 3;
        }
        break;
    case 4:
        if ((bits & 2) == 0) {
            isDone = 1;
            *length = (bits & 1) + 5;
        }
        break;
    case 6:
        if ((bits & 4) == 0) {
            isDone = 1;
            *length = (bits & 3) + 7;
        }
        break;
    case 7:
        if ((bits & 4) == 0) {
            isDone = 1;
            *length = (bits & 3) + 11;
        }
        break;
    case 9:
        isDone = 1;
        *length = (bits & 0xF) + 15;
        break;
    }
    return isDone;
}

#define MORE_BITS()                                                    \
    self->mRunBits = self->mRunBits << 1 | Vp3ReadBit(&self->mBits)

s32 Vp3ReadMode(Vp3* self) {
    self->mRunBits = 0;
    self->mRunLength = 0;
    self->mRunBits = Vp3ReadBit(&self->mBits);
    if (self->mRunBits == 0) {
        return 0;
    }
    MORE_BITS();
    if (self->mRunBits == 2) {
        return 1;
    }
    MORE_BITS();
    if (self->mRunBits == 6) {
        return 2;
    }
    MORE_BITS();
    if (self->mRunBits == 0xE) {
        return 3;
    }
    MORE_BITS();
    if (self->mRunBits == 0x1E) {
        return 4;
    }
    MORE_BITS();
    if (self->mRunBits == 0x3E) {
        return 5;
    }
    MORE_BITS();
    if (self->mRunBits == 0x7E) {
        return 6;
    }
    return 7;
}

static void FirstShort(Vp3* self) {
    self->mRunValue = Vp3ReadBit(&self->mBits);
    RunBegin(self);
    while (!ShortRunBit(self, Vp3ReadBit(&self->mBits), &self->mRunLeft)) {
    }
}

static u8 NextShort(Vp3* self) {
    if (self->mRunLeft == 0) {
        self->mRunValue = self->mRunValue == 1 ? (u8)0 : (u8)1;
        RunBegin(self);
        while (!ShortRunBit(self, Vp3ReadBit(&self->mBits), &self->mRunLeft)) {
        }
    }
    self->mRunLeft--;
    return self->mRunValue;
}

static void FirstLong(Vp3* self) {
    self->mRunValue = Vp3ReadBit(&self->mBits);
    RunBegin(self);
    while (!RunBit(self, Vp3ReadBit(&self->mBits), &self->mRunLeft)) {
    }
}

static u8 NextLong(Vp3* self) {
    if (self->mRunLeft == 0) {
        self->mRunValue = self->mRunValue == 1 ? (u8)0 : (u8)1;
        RunBegin(self);
        while (!RunBit(self, Vp3ReadBit(&self->mBits), &self->mRunLeft)) {
        }
    }
    self->mRunLeft--;
    return self->mRunValue;
}
