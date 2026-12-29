#include "Game/MovieDecoder.h"
#include "Runtime/String.h"

/* What all kinds of decoders for movies have in common. */

static MovieCodec* sCodecs;         /* 805B0E70 */

static void* AllocZero(s32 size) {
    void* at = MovieAlloc(size);

    if (at == NULL) {
        return NULL;
    }
    memset(at, 0, size);
    return at;
}

static void Free(void* at) {
    if (at != NULL) {
        MovieFree(at);
    }
}

/* Clears it a second time. */
static void* WorkAlloc(u32 size) {
    void* at = AllocZero(size);

    if (at == NULL) {
        return NULL;
    }
    memset(at, 0, size);
    return at;
}

static void WorkFree(void** work) {
    Free(*work);
    *work = NULL;
}

void MovieCodecAdd(MovieCodec* codec) {
    MovieCodec** at = &sCodecs;

    while (*at != NULL) {
        at = &(*at)->mNext;
    }
    *at = codec;
    codec->mNext = NULL;
}

s32 MovieDecoderOpen(MovieDecoder* self, MovieCodec* codec) {
    s32 result;

    self->mCodec = codec;
    self->mFrame = 0;
    if (codec->mWorkSize > 0) {
        self->mWork = WorkAlloc(codec->mWorkSize);
        if (self->mWork == NULL) {
            return -1;
        }
    } else {
        self->mWork = NULL;
    }
    result = self->mCodec->mOpen(self);
    if (result < 0) {
        WorkFree(&self->mWork);
        return result;
    }
    return 0;
}

s32 MovieDecoderDecode(MovieDecoder* self, u8* to, s32 isPlain, u8* from, s32 size) {
    s32 used = self->mCodec->mDecode(self, to, isPlain, from, size);

    self->mFrame++;
    return used;
}

s32 MovieDecoderClose(MovieDecoder* self) {
    if (self->mCodec->mClose != NULL) {
        self->mCodec->mClose(self);
    }
    WorkFree(&self->mWork);
    self->mCodec = NULL;
    return 0;
}

MovieCodec* MovieCodecFind(s32 kind) {
    MovieCodec* codec;

    for (codec = sCodecs; codec != NULL; codec = codec->mNext) {
        if (codec->mDecode != NULL && codec->mKind == kind) {
            return codec;
        }
    }
    return NULL;
}
