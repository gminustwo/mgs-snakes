#ifndef SOUND_STREAM_H
#define SOUND_STREAM_H

#include "Sound/Sounds.h"

/* Sounds that are played while they are read, eight at most: speech and music from the disk, or a film's sound, which the game itself hands
   over piece by piece. A stream in stereo is a pair of them. They are known by a number, 0: none. */

/* mSource */
enum {
    kStreamFromDisk = 1,
    kStreamFromGame,                /* the game fills what it is asked for (Game/StreamSound.c) */
    kStreamFromPair                 /* the second half of a Vorbis stream: the first one decodes both */
};

/* mFormat */
enum { kStreamAdpcm = 1, kStreamPcm, kStreamVorbis, kStreamVorbisPair };

/* sd_stream.c */
void StreamIdsInit(void);
u32 StreamNextId(void);
s32 StreamLevel(u8 percent);                                        /* tenths of a decibel */
void StreamGetVoices(u32 id, SoundVoice** first, SoundVoice** second);
void StreamsChoose(void);                                           /* which sounds may have a stream: two, the highest levels */

/* sd_stream2.c */
void SoundStreamsInit(void);
void StreamsUpdate(void);
void StreamsFrame(void);                                            /* with every 5 ms of the sound chip */
s32 SoundStreamsCount(void);
/* starts it, returns its number; channels: 1 or 2; flags: of the stream */
u32 StreamStart(Sound* sound, s32 source, s32 format, s32* channels, u32 flags);
void StreamStopById(u32 id);
void StreamsLink(u32 a, u32 b);                                     /* they begin together */
void StreamGoOn(u32 id);                                            /* one that waits begins */
s32 StreamGetPlace(u32 id);                                         /* in bytes; below 0: an error */
s32 StreamWaits(u32 id);                                            /* it is ready and waits; -2: no such stream */
s32 StreamGetFormat(u32 id);
void StreamSetFlags(u32 id, u32 set, u32 clear);

/* What the game answers to a request (kStreamFromGame). */
struct StreamRequest;
void StreamRequestFilled(struct StreamRequest* request);            /* 8005325C */
void StreamRequestStopped(struct StreamRequest* request);           /* 8005335C  the voice stops */

#endif
