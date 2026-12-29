#ifndef GAME_SHUTTER_H
#define GAME_SHUTTER_H

/* The displays of the camera in Snake's hands (Game/HeldCamera.h): what it shows, and the shutter. Both belong to the actor that makes them. */

void* fn_7F25758C(f32 f1, f32 f2);          /* the display (Game/CameraDisplay.c); the least and the greatest zoom (a guess: it only keeps them) */
void* fn_7F257868(void);                    /* the shutter; it sends its owner 0x10 for every frame and 0x20 at the end */

#endif
