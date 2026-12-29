#include "Game/SoundRules.h"
#include "Game/StreamSound.h"
#include "Sdk/OS.h"
#include "Sound/Driver.h"
#include "Sound/Voice.h"

/* The clock of a stream without a sound, and the answers to what the sound driver asks the game. */

#define kBusClock (*(u32*)0x800000F8)       /* the console's own note of it */
#define MILLISECONDS() ((u32)(OSGetTime() / (kBusClock / 4 / 1000)))

void fn_7F39AD54(StreamClock* clock, s32 time) {
    clock->mSince = MILLISECONDS();
    clock->mTime = time;
}

s32 fn_7F39ADA8(StreamClock* clock) {
    u32 now;
    s32 time;

    now = MILLISECONDS();
    now -= clock->mSince;
    time = clock->mTime + now / 5;
    time *= 1.5f;
    return time;
}

static s32 SoundIsAllowed(void) {
    return 1;
}

static s32 SoundKind(u32 sound) {
    s32 kind = 1;

    switch (sound & 0xFFFF) {
    case 1: case 3: case 4: case 5: case 6: case 7: case 8: case 9: case 10: case 11: case 12: case 13: case 14: case 15: case 16:
     case 17: case 18: case 19: case 20: case 21: case 22: case 24: case 25: case 27: case 34: case 36: case 37: case 39: case 41:
     case 44: case 45: case 46: case 47: case 48: case 49: case 50: case 51: case 52: case 53: case 54: case 55: case 56: case 57:
     case 58: case 59: case 60: case 61: case 62: case 63: case 64: case 65: case 66: case 67: case 68: case 69: case 70: case 71:
     case 72: case 73: case 74: case 75: case 76: case 77: case 78: case 79: case 80: case 81: case 82: case 83: case 84: case 85:
     case 86: case 87: case 88: case 89: case 90: case 91: case 92: case 93: case 94: case 95: case 96: case 97: case 98: case 99:
     case 100: case 101: case 150: case 151: case 152: case 153: case 154: case 155: case 156: case 176: case 177: case 178:
     case 180: case 181: case 184: case 200: case 201: case 202: case 203: case 204: case 205: case 206: case 207: case 208:
     case 209: case 210: case 211: case 212: case 213: case 214: case 215: case 216: case 217: case 218: case 364: case 398:
     case 399: case 420: case 421: case 422: case 423: case 424: case 425: case 426: case 427: case 428: case 429: case 430:
     case 431: case 432: case 433: case 434: case 435: case 436: case 437: case 438: case 439: case 440: case 441: case 442:
     case 443: case 444: case 445: case 446: case 447: case 448: case 449: case 450: case 451: case 452: case 453: case 454:
     case 455: case 456: case 457: case 458: case 459: case 460: case 461: case 462: case 463: case 464: case 465: case 466:
     case 467: case 468: case 469: case 470: case 471: case 472: case 473: case 474: case 475: case 476: case 477: case 478:
     case 479: case 484: case 485: case 486: case 487: case 488: case 489: case 490: case 491: case 492: case 493: case 494:
     case 495: case 496: case 497: case 498: case 499: case 900: case 1989: case 1990: case 1991: case 1992: case 1995: case 1996:
     case 1997: case 1998: case 1999: case 2001: case 4000: case 4001: case 4002: case 4003: case 4004: case 4005: case 4006:
     case 4007: case 4008: case 4100: case 4101: case 4102: case 4103: case 4104: case 4105: case 4106: case 4107: case 4108:
     case 4109: case 4110: case 4111: case 4112: case 4113: case 4114: case 4115: case 4116: case 4117: case 4118: case 4119:
     case 4120: case 4121: case 4122: case 4123: case 4125: case 4127: case 4128: case 4129: case 4130: case 4131: case 4132:
     case 4133: case 4134: case 4135: case 4136: case 4137: case 4138: case 4139: case 4144: case 4145: case 4148: case 4149:
     case 4150: case 4151: case 4152: case 4153: case 4156: case 4157: case 4158: case 4159: case 4160: case 4161: case 4162:
     case 4163: case 4164: case 4165: case 4166: case 4167: case 4168: case 4169: case 4170: case 4171: case 4172: case 4173:
     case 4174: case 4175: case 4176: case 4177: case 4178: case 4179: case 4180: case 4181: case 4182: case 4183: case 4184:
     case 4185: case 4186: case 4187: case 4188: case 4189: case 4190: case 4191: case 4192: case 4193: case 4194: case 4195:
     case 4196: case 4197: case 4198: case 4199: case 4200: case 4201: case 4202: case 4203: case 4204: case 4205: case 4206:
     case 4207: case 4208: case 4209: case 4210: case 4211: case 4212: case 4213: case 4214: case 4215: case 4216: case 4217:
     case 4218: case 4219: case 4220: case 4221: case 4222: case 4223: case 4224: case 4225: case 4226: case 4227: case 4228:
     case 4229: case 4230: case 4231: case 4232: case 4233: case 4234: case 4236: case 4241: case 4242: case 4243: case 4244:
     case 4245: case 4246: case 4247: case 4248: case 4249: case 4250: case 4251: case 4252: case 4253: case 4254: case 4255:
     case 4256: case 4257: case 4258: case 4259: case 4260: case 4261: case 4262: case 4263: case 4264: case 4265: case 4266:
     case 4267: case 4268: case 4269: case 4270: case 4271: case 4272: case 4273: case 4274: case 4275: case 4276: case 4277:
     case 4278: case 4279: case 4280: case 4281: case 4282: case 4283: case 4284: case 4285: case 4286: case 4287: case 4288:
     case 4289: case 4290: case 4291: case 4292: case 4293: case 4294: case 4295: case 4296: case 4297: case 4298: case 4299:
     case 4300: case 4301: case 4302: case 4303: case 4304: case 4305: case 4306: case 4307: case 4308: case 4309: case 4310:
     case 4311: case 4312: case 4313: case 4314: case 4315: case 4316: case 4317: case 4318: case 4319: case 4320: case 4321:
     case 4322: case 4323: case 4324: case 4325: case 4326: case 4327: case 4328: case 4329: case 4330: case 4331: case 4332:
     case 4333: case 4334: case 4335: case 4336: case 4337: case 4338: case 4339: case 4340: case 4341: case 4342: case 4343:
     case 4344: case 4345: case 4346: case 4347: case 4348: case 4349: case 4350: case 4351: case 4352: case 4353: case 4354:
     case 4355: case 4356: case 4357: case 4358: case 4359: case 4360: case 4361: case 4362: case 4363: case 4400: case 5080:
     case 5081: case 5091: case 5233: case 5360: case 5361: case 5362: case 5363: case 5364: case 5365: case 5366: case 5367:
     case 5368: case 5369: case 5370: case 5371: case 5372: case 5373: case 5374: case 5375: case 5376: case 5377: case 5378:
     case 5379: case 5380: case 5381: case 5382: case 5383: case 5384: case 5385: case 5386: case 5387: case 5388: case 5389:
     case 5480: case 5481: case 5482: case 5483: case 5484: case 5485: case 5486: case 5487: case 5488: case 5489: case 5490:
     case 5491: case 5492: case 5493: case 5494: case 5495: case 5496: case 5497: case 5498: case 5599: case 5600: case 5601:
     case 5602: case 5603: case 6000: case 6001: case 6002: case 6003: case 6004: case 6005: case 6006: case 6007: case 6008:
     case 6009: case 9000: case 9005: case 9006:
        kind = 2;
        break;
    }
    return kind;
}

/* Two numbers for a sound (guesses: how many may play at once, and which goes first). */
static void SoundLimits(u32 sound, s32* most, s32* rank, s32 flags) {
    s32 a, b;

    if (flags & 0x20000) {
        a = 2;
        b = 3;
    } else {
        switch (sound & 0xFFFF) {
        case 0x232A:
            a = 1;
            b = 2;
            break;
        case 0xB5:
        case 0x232E:
        case 0x232F:
            a = 1;
            b = 3;
            break;
        default:
            a = 1;
            b = 1;
            break;
        }
    }
    if (most != NULL) {
        *most = a;
    }
    if (rank != NULL) {
        *rank = b;
    }
}

s32 fn_7F39B184(void) {
    return 0xC800;
}

void SoundRulesInit(void) {
    fn_80051D5C(SoundIsAllowed);
    fn_80051D68(SoundKind);
    fn_80051D74(SoundLimits);
    fn_80051D80(MusicUpdate);
    fn_80051D8C(SnakePlace);
}
