#ifndef GAME_TIMEDPICTURE_H
#define GAME_TIMEDPICTURE_H

/* A picture on the screen that comes, stays a while and goes; what else is to be known stands in the script's options:
   t: the texture's name, x: its set, p: place, s: size, b: scale (10000: 1), c: frames to come, to stay and to go, a: how solid,
   f: flags, l: lbl_8057F6E0 is 1 as long as it is there. A message to the name ends it. NULL: not made. */
void* fn_7F21BBD8(s32 name);

#endif
