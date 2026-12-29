#ifndef GAME_CODECSCREEN_H
#define GAME_CODECSCREEN_H

#include "Engine/Actor.h"
#include "Game/Layout.h"
#include "Game/Picture.h"

/* What the codec shows around its two faces: the frequency, the lamps, the list of the saved frequencies. Its movements follow each other by
 * themselves (Game/CodecScreen.c); the functions here only say where to go. All of them do nothing when the screen isn't there. The names
 * are guesses. */

void* NewCodecScreen(s32 layout, s32 isOther);              /* 7F1957C0  layout: the file's name; NULL when there is one already */
Picture* CodecScreenPicture(s32 name);                      /* 7F194820 */
void CodecScreenShake(s32 on, s32 length, s32 size);        /* 7F194864  length 0: until it is told to stop. 300: a second */
void CodecScreenButtons(s32 pad);                           /* 7F194A20  the arrows light up: 0x20 and 0x10 of the pad */
void CodecScreenOpen(void);                                 /* 7F194AD8 */
void fn_7F194AF8(s32 which);                                /* 0 to 2: three movements */
s32 fn_7F194B54(void);                                      /* 0: at rest, 1: not, -1: no screen */
s32 CodecScreenShowList(s32 chosen);                        /* 7F194B9C  0 */
s32 CodecScreenChoose(s32 line);                            /* 7F194BBC  0, or -1: it can't be chosen now */
s32 CodecScreenHideList(void);                              /* 7F194C0C  0 */
s32 fn_7F194C28(void);                                      /* 0: the list or the frequency is ready */
s32 fn_7F194C68(void);                                      /* 0: at rest, 1: not, -1: no screen */
s32 fn_7F194CAC(s32 state);                                 /* -1 to 1; returns 0 */
s32 fn_7F194D1C(void);                                      /* 1: at rest */
s32 CodecScreenSetFrequency(s32 frequency);                /* 7F194D64  14015 is 140.15. Returns the last three digits; nobody looks */
s32 fn_7F194D80(s32 r3);
s32 fn_7F194DB8(void);
s32 fn_7F194DE0(void);
s32 fn_7F194E08(s32 unused);                                /* 0, or -1: no screen */
s32 fn_7F194E1C(s32 isCalling);
s32 CodecScreenClose(void);                                 /* 7F194EAC */
s32 CodecScreenIsClosing(void);                             /* 7F194ED4  1: yes, 0: it is closed, -1: neither */
s32 CodecScreenSetShown(s32 on);                            /* 7F194F24 */

/* Game/CodecMemory.c: the saved frequencies */
enum { kCodecMemories = 8 };
char* CodecMemoryText(s32 number);                          /* 7F1968F8  the name in one of the entries */
s32 CodecMemoryCount(void);                                 /* 7F196948 */
s32 CodecMemoryFrequency(s32 line);                         /* 7F19697C  -1: nothing on that line of the list */
s32 CodecMemorySet(s32 number, s32 frequency, s32 text);    /* 7F1969BC */
s32 CodecMemoryChoose(s32 line);                            /* 7F1969FC */
void* NewCodecMemory(s32 layout, s32 chosen);               /* 7F197464  the list */
s32 CodecMemoryClear(void);                                 /* 7F197518 */
extern s32 gCodecMemoryLine;                                /* 7F47D130  the line chosen last, -1: none */

#endif
