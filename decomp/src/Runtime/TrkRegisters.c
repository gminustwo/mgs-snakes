#include "Runtime/Trk.h"

/* The special registers of the program. Assembly in the game, and no C for it: the test runs know nothing of these. The parts that
   a jump passes over are for other processors of the family. */
#ifdef __MWERKS__

asm void TrkSaveSpecial(void) {
    nofralloc
    lis r2, gTrkRegisters@h
    ori r2, r2, gTrkRegisters@l
    mfsr r16, 0; mfsr r17, 1; mfsr r18, 2; mfsr r19, 3
    mfsr r20, 4; mfsr r21, 5; mfsr r22, 6; mfsr r23, 7
    mfsr r24, 8; mfsr r25, 9; mfsr r26, 10; mfsr r27, 11
    mfsr r28, 12; mfsr r29, 13; mfsr r30, 14; mfsr r31, 15
    stmw r16, TrkRegisters.mSr[0](r2)
    mftb r10
    mftbu r11
    mfspr r12, HID0; mfspr r13, HID1; mfspr r14, SRR1; mfspr r15, PVR
    mfspr r16, 528; mfspr r17, 529; mfspr r18, 530; mfspr r19, 531
    mfspr r20, 532; mfspr r21, 533; mfspr r22, 534; mfspr r23, 535
    mfspr r24, 536; mfspr r25, 537; mfspr r26, 538; mfspr r27, 539
    mfspr r28, 540; mfspr r29, 541; mfspr r30, 542; mfspr r31, 543
    stmw r10, TrkRegisters.mTimeLow(r2)
    mfspr r22, SDR1; mfspr r23, DAR; mfspr r24, DSISR; mfspr r25, SPRG0
    mfspr r26, SPRG1; mfspr r27, SPRG2; mfspr r28, SPRG3
    li r29, 0
    mfspr r30, IABR; mfspr r31, EAR
    stmw r22, TrkRegisters.mSdr1(r2)
    mfspr r20, 912; mfspr r21, 913; mfspr r22, 914; mfspr r23, 915
    mfspr r24, 916; mfspr r25, 917; mfspr r26, 918; mfspr r27, 919
    mfspr r28, 920; mfspr r29, 921; mfspr r30, 922; mfspr r31, 923
    stmw r20, TrkRegisters.mGqr[0](r2)
    b common
    mfspr r16, 928; mfspr r17, 935; mfspr r18, 936; mfspr r19, 937
    mfspr r20, 938; mfspr r21, 939; mfspr r22, 940; mfspr r23, 941
    mfspr r24, 942; mfspr r25, 943; mfspr r26, 944; mfspr r27, 951
    mfspr r28, 959; mfspr r29, 1014; mfspr r30, 1015; mfspr r31, 1023
    stmw r16, TrkRegisters.x2b8_[0](r2)
common:
    mfspr r19, 1013; mfspr r20, 953; mfspr r21, 954; mfspr r22, 957
    mfspr r23, 958; mfspr r24, 955; mfspr r25, 952; mfspr r26, 956
    mfspr r27, 1020; mfspr r28, 1021; mfspr r29, 1022
    mfspr r30, 1019
    mfspr r31, 1017
    stmw r19, TrkRegisters.mDabr(r2)
    blr
}

asm void fn_8000B95C(void) {           /* nobody comes here: for other processors */
    nofralloc
    mfspr r25, 976; mfspr r26, 977; mfspr r27, 978; mfspr r28, 979
    mfspr r29, 980; mfspr r30, 981; mfspr r31, 982
    stmw r25, TrkRegisters.x240_[0](r2)
    mfspr r31, DEC
    stw r31, TrkRegisters.mDec(r2)
    blr
}

asm void TrkRestoreSpecial(void) {
    nofralloc
    lis r2, gTrkRegisters@h
    ori r2, r2, gTrkRegisters@l
    lis r5, gTrkRestore@h
    ori r5, r5, gTrkRestore@l
    lbz r3, TrkRestoreFlags.mTime(r5)
    lbz r6, TrkRestoreFlags.mDec(r5)
    li r0, 0
    stb r0, TrkRestoreFlags.mTime(r5)
    stb r0, TrkRestoreFlags.mDec(r5)
    cmpwi r3, 0
    beq keepTime
    lwz r24, TrkRegisters.mTimeLow(r2)
    lwz r25, TrkRegisters.mTimeHigh(r2)
    mttbl r24
    mttbu r25
keepTime:
    lmw r20, TrkRegisters.mGqr[0](r2)
    mtspr 912, r20; mtspr 913, r21; mtspr 914, r22; mtspr 915, r23
    mtspr 916, r24; mtspr 917, r25; mtspr 918, r26; mtspr 919, r27
    mtspr 920, r28
    mtspr 922, r30; mtspr 923, r31
    b common
    lmw r26, TrkRegisters.x2b8_[10](r2)
    mtspr 0x3b0, r26; mtspr 0x3b7, r27; mtspr 0x3f6, r29; mtspr 0x3f7, r30; mtspr 0x3ff, r31
common:
    lmw r19, TrkRegisters.mDabr(r2)
    mtspr 1013, r19; mtspr 953, r20; mtspr 954, r21; mtspr 957, r22
    mtspr 958, r23; mtspr 955, r24; mtspr 952, r25; mtspr 956, r26
    mtspr 1020, r27; mtspr 1021, r28; mtspr 1022, r29
    mtspr 1019, r30
    mtspr 1017, r31
    b shared
    cmpwi r6, 0
    beq keepDec
    lwz r26, TrkRegisters.mDec(r2)
    mtspr DEC, r26
keepDec:
    lmw r25, TrkRegisters.x240_[0](r2)
    mtspr 976, r25; mtspr 977, r26; mtspr 978, r27; mtspr 979, r28
    mtspr 980, r29; mtspr 981, r30; mtspr 982, r31
shared:
    lmw r16, TrkRegisters.mSr[0](r2)
    mtsr 0, r16; mtsr 1, r17; mtsr 2, r18; mtsr 3, r19
    mtsr 4, r20; mtsr 5, r21; mtsr 6, r22; mtsr 7, r23
    mtsr 8, r24; mtsr 9, r25; mtsr 10, r26; mtsr 11, r27
    mtsr 12, r28; mtsr 13, r29; mtsr 14, r30; mtsr 15, r31
    lmw r12, TrkRegisters.mHid0(r2)
    mtspr HID0, r12; mtspr HID1, r13; mtspr SRR1, r14; mtspr PVR, r15
    mtspr 528, r16; mtspr 529, r17; mtspr 530, r18; mtspr 531, r19
    mtspr 532, r20; mtspr 533, r21; mtspr 534, r22; mtspr 535, r23
    mtspr 536, r24; mtspr 537, r25; mtspr 538, r26; mtspr 539, r27
    mtspr 540, r28; mtspr 541, r29; mtspr 542, r30; mtspr 543, r31
    lmw r22, TrkRegisters.mSdr1(r2)
    mtspr SDR1, r22; mtspr DAR, r23; mtspr DSISR, r24; mtspr SPRG0, r25
    mtspr SPRG1, r26; mtspr SPRG2, r27; mtspr SPRG3, r28
    mtspr IABR, r30; mtspr EAR, r31
    blr
}

#endif
