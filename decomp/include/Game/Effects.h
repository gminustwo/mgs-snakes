#ifndef GAME_EFFECTS_H
#define GAME_EFFECTS_H

#include "Game/SmokeJet.h"
#include "Game/FollowLamp.h"
#include "Game/BlastPuffs.h"
#include "Game/GlassObject.h"
#include "Game/ObjectWalls.h"
#include "Game/Ragdoll.h"
#include "Game/ScreenTones.h"
#include "Game/Body.h"
#include "Game/Control.h"
#include "Game/MenuFont.h"
#include "Game/Target.h"
#include "Game/TrackDust.h"

/* Effects that are only started here; their files aren't written yet. What the numbers mean is a guess where it is said at all. */

void* fn_7F183A90(void* matrix, u8* state, s32 r5, s32 r6, s32 r7);             /* smoke behind a shell, until *state is 3 */
void* fn_7F229414(Vec4* at, Vec4* way, f32 f1, s32 r5, s32 r6, f32 f2, f32 f3);      /* a blast or a jet of flame that way (a guess) */
void* fn_7F229328(Vec4* at, Vec4* way, f32 speed);                              /* the same with the usual numbers, for 40 frames (Game/LineShower.c) */
void* fn_7F22B074(const Vec4* at);                                               /* a cloud there: adds to one that exists already (a guess) */
void* fn_7F22A570(s32 maps, s32 name, const Vec4* at, TargetDamage* damage);      /* where a shot went into something (a guess) */
void* fn_7F22D458(const Matrix* at);                                            /* steam or spray at a hole (Game/SteamSpray.c) */
void fn_7F1D2694(const Vec4* at);                                               /* shakes or flashes (a guess) when somebody is hit */
void* fn_7F1E50F0(const Matrix* matrix, Vec4* at, const Vec4* way, s32 r6, s32 r7);     /* blood from a wound (a guess) */
void* fn_7F20AD2C(const Matrix* matrix, Vec4* at, const Vec4* way, s32 r6);     /* and more of it */
void* fn_7F23ADAC(const Vec4* at, s32 side, s32 near, s32 far, s32 force, s32 r8, s32 weapon, s32 flags);
void* fn_7F23B434(Vec4* at, s32 side, s32 near, s32 far, s32 force, s32 r8, s32 weapon);     /* the same with flags = 0: an explosion */
void* fn_7F23B458(Matrix* at, s32 side, s32 near, s32 far, s32 force, s32 r8, s32 weapon, s32 flags);     /* at the matrix's place */
void* fn_7F188BE8(const Vec4* at, const Vec4* from, const Vec4* to, f32 size, f32 f2, const Vec4* color, s32 r7, s32 frames);  /* sparks or a flash between them */
void* fn_7F1EDD18(const void* at, const Vec4* way, s32 kind);                 /* a puff of smoke from a place (a Vec4) that way; kind 0 to 4  Game/SmokePuff.c */
void fn_7F174234(const Vec4* way, Angles* angles);                              /* a direction's angles (a guess) */
f32 fn_7F174330(s32 angle);                                                     /* sine and */
f32 fn_7F17438C(s32 angle);                                                     /* cosine, 4096 is a full turn */
void* fn_7F22DD68(ObjectPart* part, Target* target, Control* control);          /* an actor that goes along with a part that can be hit */
void fn_7F22DA88(void* actor, s32 what);                                        /* tells it what happened */
void* fn_7F2C5C9C(void* owner, s32 name, Body* body, s32 part, Vec4* at, s32 r8, s32 r9);
s32* fn_7F2C5D88(void* breath);                                                 /* where its number is; NULL of NULL */
void fn_7F2C5DC0(void* breath);                                                 /* stops it */
void fn_7F2C5DE0(void* breath);                                                 /* and lets it go on */
void fn_7F2F6F10(Body* body);
void* fn_7F0CB0B0(Matrix* at, s32 size);                                        /* something that spreads on the ground */
void* fn_7F0CB158(Matrix* at, s32 size, s32 width, s32 speed, s32 frames);      /* the same; how wide its wave is, how fast, how long */
void* fn_7F0E1564(const Matrix* at, s32 name);                                  /* the lid of a missile that flies off */
void* fn_7F1C7B2C(s32 channel, s32 strength, s32 frames, const Vec4* at);       /* shakes the picture, less if that is far from the eye */
void* fn_7F2CE284(const Matrix* at, const Vec4* max, const Vec4* min, s32 color);       /* a box to see, for tests */
void* HairNew(s32 name, s32 model, s32 kind, Body* body, const Vec4* offset, const Angles* angles, s32 r9, s32 r10, s32 collision, f32 f1);      /* 7F2FDA38 */
void fn_7F176740(s32 voice, s32 r4, const Vec4* place, s32 kind, u8 volume);    /* a sound's volume is made for that place */
/* a bullet (Game/GunBullet.c); flags: see there, side: Target.mSide, weapon: a target's kind, range and speed: millimeters (a frame) */
void* fn_7F27727C(Matrix* gun, s32 flags, s32 side, u32 size, s32 force, u32 range, u32 speed, s32 weapon);
void* fn_7F1F3158(s32 r3, s32 r4, s32 r5, s32 r6, s32 r7, s32 r8, s32 frames, s32 r10, Vec4* at);       /* the picture fades (a guess) */
s32 fn_7F17427C(const Vec4* from, const Vec4* to);                  /* the direction from one to the other */
void* fn_7F266570(Matrix* matrix, Vec4* at, f32 f1);                /* the flash of a gun (a guess) */
s32 fn_7F173D6C(Matrix* matrix);                                    /* the direction it looks in (a guess) */
void* fn_7F219808(Matrix* matrix, s32 kind);                        /* a cartridge or a cloud there (a guess), an actor; scales the last row */
void* fn_7F1D2D04(const Vec4* at, s32 r4, s32 r5, s32 r6, f32 size);               /* a puff of dust or the like (a guess) */
void* fn_7F1D2598(const Vec4* at, s32 r4, s32 r5, s32 r6, s32 r7, s32 r8, f32 f1);     /* blood in the air (a guess) */
void* fn_7F1C7C74(s32 view, s32 strength, s32 special, s32 frames);             /* the same wherever it is; special: the strength with gSnakeStatus & 3, 0: no other */
void fn_7F260C24(Matrix* gun);                                                  /* a shot's flash and case (a guess) */
void fn_7F0B1144(Object* object, s32 r4, s32 isRight, s32 r6, f32 f1);               /* a jeep's lamp (a guess) */
void* fn_7F2FDAF0(s32 name, s32 model, s32 kind, Body* body, const Vec4* offset, const Angles* angles, s32 r9, s32 r10, s32 collision, s32 order, f32 f1);     /* HairNew with the actor's place in its list */

void* fn_7F1A74DC(s32 frames);                              /* these two: actors that darken the picture (a guess) */
void* fn_7F1A9A28(s32 frames, s32 r4, s32 r5, s32 r6, s32 r7);
void fn_7F1A5ECC(Matrix* at, Vec4 color);                   /* a burst of 24 bits (a guess) */
void* fn_7F1D4CD8(s32 count, Matrix* at, Angles* from, Angles* range, const Vec4* color, s32 frames, f32 speed, f32 faster, f32 fall,
                  f32 length);                              /* up to 256 sparks, see Game/SparkLines.c; may change both angles */
s32 fn_7F191DD8(void);                                      /* 0: one of the first kind may be made (a guess) */
void* fn_7F182160(Vec* at, s8* state, f32 size);            /* a fire (a guess); goes by *state */
void* fn_7F205744(const Vec4* at, s32 kind);                /* fire or a flash (a guess) */
void* fn_7F228CE4(Control* control);                        /* an actor that follows it (a guess) */

void* fn_7F1C62E0(s32 r3, s32 map, s32 r5, s32 r6, s32 r7, s32 model, Vec4* at, s32 r10, f32 height, s32 s8, s32 sc, s32 s10, Vec4* s14,
                  s32 s18);                                 /* something that lies there to be taken or bursts (a guess) */
void fn_7F26ED88(Matrix* hand, Body* body, const Vec4* at); /* goes with a guard's shot */
void fn_7F26EDA8(Matrix* hand, Body* holder, const Vec4* by);  /* a cartridge flies off (a guess) */
s32 fn_7F173B8C(s32 range);                                 /* a random number, 1 - range to range */
void MatrixReadPlace(const Matrix* from, Vec4* place);      /* 7F173EA8  where a matrix is */
void fn_7F173EC4(const Vec4* place, Matrix* to);            /* sets its place */

/* What Meryl has with her in both of her actors (Game/Meryl.h, Game/MerylAlly.h). */
void* fn_7F21E1A0(s32 r3, s32 r4);                          /* an actor of which there is one only; r3 below 0: it ends */
void* fn_7F2D8CF0(Object* object, s32 name);
void fn_7F2D8754(void* mark, f32 much);                     /* a guess: how much of it is seen; mark: from fn_7F2D8CF0 */
void* fn_7F306788(Object* object, s32 part, s32 r5, s32 r6, s32 parent);    /* a part that swings; NULL: no memory */
void fn_7F306768(void* swing);                              /* frees it */
void fn_7F306938(void* swing);                              /* its frame */
void fn_7F306920(void* swing, f32 f1, f32 f2, f32 f3, f32 f4, f32 f5);      /* sets how it swings */
void* fn_7F2C742C(Body* body, s32 name);                    /* an actor; name: a texture or model (a guess) */
s32 fn_7F37CE50(s32 number);                                /* 1: Snake has this dog tag, */
s32 fn_7F37CE98(s32 number);                                /* or had it in the last save */
void* fn_7F17D79C(Body* body, s32* isShown);                /* actors: the tag's */
void* fn_7F2136D0(Body* body, s32 name, const Vec4* at, s32* isShown);
void fn_7F3A1F28(void* mark, s32 target, s32 kind, Target* from, const Vec4* at);       /* the mark of a bullet (a guess); mark: from fn_7F2D8CF0 */
void fn_7F2D8350(void* scars, s32 part, Vec4* at, f32 size);    /* a bullet's mark on a part of a body (a guess) */
void fn_7F12BFFC(Body* body, s32 part, const Vec4* at);     /* an arrow of the tranquilizer gun ("m92_bul2") sticks there */
void* fn_7F0DC5AC(void);                                    /* an actor while Snake hangs on the torture machine */
void fn_7F0DCF70(Body* body, s32 r4, s32 r5, s32 map, f32 f1);      /* a pool of blood below three parts (a guess) */

/* What goes with a figure that walks (Game/Walker.h). */
void* fn_7F1F5448(Body* body, Control* control, s32* foot, s32 r6);         /* the prints of his feet: Game/GroundPrints.c. r6: how long one stays */
void fn_7F1F5544(void* dust, s32 kind);                                     /* on any ground, for kind frames */
void fn_7F1F5558(void* dust);                                               /* no new prints; NULL may be given */
void* fn_7F1F6378(Body* body, Control* control);                            /* splashes where he steps into water: Game/FootSplash.c */

void fn_7F2615E8(Matrix* gun, s32 r4, s32 r5);              /* the flash of a gun, as fn_7F260C24 (a guess) */
void fn_7F26E954(Matrix* at, s32 kind);                     /* a cartridge flies off (a guess); kind 0 to 5 */
void* fn_7F1E1F58(Vec4* at, s32 frames, s32 steams, f32 size, s32 map);     /* a pool of blood below somebody who falls (Game/BloodPool.c) */
void* fn_7F20C798(const Matrix* at, const Vec4* offset, s32* flags);     /* somebody's breath in the cold, once (Game/Breath.c) */
void* fn_7F3828F4(Body* body, s32* state, s32 kind);        /* his eyelids (Game/Eyelids.c); *state 1: he blinks, -1: they go */

void fn_7F260B40(Matrix* at);                               /* the flash of a gun in a jeep (a guess) */
void fn_7F2F6FA4(s32 kind, Body* body, s32 r5, s32 r6, s32 r7);
f32 fn_7F174108(const Vec4* way);                          /* its length (a guess: seen from above) */
s32 fn_7F174188(const Vec4* way);                           /* VecYaw, 0 to 4095 */

void* fn_7F1D32AC(const Matrix* at, s32* isShown, s32* map);    /* an actor that goes with something carried (a guess) */
void fn_7F173C6C(Body* body, s32 map);                      /* the map it is in: its textures */
void fn_7F173EE0(Matrix* matrix, const Vec4* scale);
s32 fn_7F1741D8(const Vec4* way);                           /* a direction's pitch, 0 to 4095 (a guess); up is negative */
s32 fn_7F22F7F8(const Vec4* normal, const Lighting* lighting);  /* the color of something lit so: red is the lowest byte */
void fn_7F173F74(Matrix* to, const Angles* angles);         /* a matrix that turns, without a place */

/* What a guard has with him (Game/Watcher.h; Game/Guard.h has the same). Those that return an actor get it linked to the guard; an s32* is
 * a number of the guard's that they look at. */
void* NewShadow(Matrix* part1, Matrix* part2, Control* control, Lighting* lighting, s32* isShown);
void* fn_7F176E10(Body* body, const Vec4* at, s32* state, s32 r6);
void* fn_7F207F3C(Matrix* gun, s32* isOn, s32 kind, s32* map);              /* the lamp on his gun (a guess) */
void* fn_7F275D10(s32* state, Body* body, Body* gun, s32 kind);
void* fn_7F176630(Body* wearer, s32 name, s32* flags, s32 r6);              /* his radio, see Game/GuardRadio.c */
void* fn_7F206130(Object* object);
void* fn_7F1F642C(Body* body, Control* control, s32* isShown);
void* fn_7F175E30(s32 name, void* owner, Body* body, s32 pieces, s32 gun, s32 secondGun);     /* see Game/SoldierGear.c */
void fn_7F2C5DA0(void* breath);                                             /* clears a bit of it, */
void fn_7F2C5DB0(void* breath);                                             /* and sets it */

/* Object.mFlags. */
void fn_7F1737F0(void* object, s32 flags);                                  /* clears these; NULL may be given */
void fn_7F173808(void* object, s32 flags);                                  /* sets these; NULL may be given */
void fn_7F173820(Object* object, s32 flags);                                /* clears these, in its parts as well */
void fn_7F173864(Object* object, s32 flags);                                /* sets these, in its parts as well */
void fn_7F173CD0(Object* from, Object* to);                                 /* gives it the same place and pose */
s32 fn_7F173E40(Matrix* matrix);                                            /* its pitch, as fn_7F173D6C its yaw */
s32 fn_7F173600(const Vec4* at, const Angles* angles, s32 grounds, s32 r6, s32 r7, f32 length);     /* the slope there, as fn_7F12A86C */

void* NewHolster(Body* owner, s32 first, s32 second, s32* wanted);          /* 7F11BCA8  Game/Holster.c */
s32 fn_7F173B30(s32 count);                                                 /* a random number below count */
s32 fn_7F173BCC(Control* control, s32 yaw);                                 /* -1, or where it turns to along the wall (a guess) */
f32 fn_7F1738A4(struct Motion* motion);                                     /* how far the motion goes in this frame (a guess) */
void fn_7F22ED88(void);                                                     /* shows the picture's channel 1 again (a guess) */
void* fn_7F384AF4(Vec4* from, Vec4* to, f32 height, s32 side, s32 frames, s16 kind);     /* something is thrown there: it falls and bounces */
void fn_7F173570(void);                                                     /* counts a kill (a guess) */
void* fn_7F1DB83C(Vec4* at, const TargetDamage* damage, GXColor color, f32 size);     /* Game/HitRays.c: rays where a shot hits (a guess) */
void* fn_7F1E44B4(const Matrix* part, const Vec4* at, const Vec4* direction);
void* fn_7F1CEC04(Object* object);                                          /* an actor for a guard who is held or lies there (a guess) */
void FindNearestVertex(Vec4* to, Vec4* direction, Object* object, s32 part, Vec4* way);    /* 7F30375C  Game/NearestVertex.c */
s32 fn_7F17413C(const Vec4* way);                                           /* its length */

/* Sparks and electric arcs. */
void* fn_7F1899C8(const Vec4* from, const Vec4* by, const Vec4* to, f32 size, const Vec4* color, s32 frames);      /* a small arc by way of a point */
void* fn_7F1D4B50(s32 count, const Matrix* at, Angles* from, Angles* range, f32 speed, f32 faster, f32 fall, f32 length, const Vec4* color,
                  s32 frames);                              /* the same, Game/SparkLines.c */
void* fn_7F1D49C8(s32 count, Vec4* at, Angles* from, Angles* range, f32 speed, f32 faster, f32 fall, f32 length, const Vec4* color,
                  s32 frames);                              /* the same from a place, not turned with a matrix */
void fn_7F1C6BF4(const Vec4* to, const Vec4* from, Angles* angles);         /* the angles of the way from one to the other */
f32 fn_7F1C68BC(const Vec4* a, const Vec4* b);                              /* how far apart, along the axis where that is most */
void fn_7F1E2AD8(const Vec4* at, s32 r4);                                    /* blood on the picture (a guess); at: -1 to 1 */

/* What is seen where somebody goes into water or comes out (guesses). */
void* fn_7F1CA758(const Vec4* at, f32 f1, f32 f2);
void* NewFallingBits(const Vec4* at, f32 radius, f32 speed, u32 color, s32 frames);     /* 7F1CB048 */
void* fn_7F1D0654(const Vec4* at, s32 r4, f32 f1);          /* 33 at a time at most */
void* fn_7F1D1614(const Vec4* at, f32 f1, f32 f2, s32 color);       /* 5 at a time at most */
void fn_7F1C77B0(f32* to, s32 count);                       /* random numbers, from a table of 4096 (a guess: -1 to 1) */

/* Smoke that flies off that way (Game/SmokeSpurt.c). */
void* NewSmokeSpurt(Vec4* at, Vec4* velocity, s32 count);                    /* 7F1CE9D4 */
void* NewSmokeSpurtSized(Vec4* at, Vec4* velocity, s32 count, f32 size);    /* 7F1CEA70  the other one's size is 2.5 */

#endif
