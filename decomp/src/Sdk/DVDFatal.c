#include "Sdk/DVDPriv.h"
#include "Sdk/GX.h"
#include "Sdk/VI.h"

/* The text for an error that only the power switch ends. */

static const char* const sTextsInEurope[6] = {      /* by OSGetLanguage */
    "\n\n\nAn error has occurred.\nTurn the power off and refer to the\nNintendo GameCube\x99 Instruction Booklet\nfor further instructions.",
    "\n\n\nEin Fehler ist aufgetreten.\nBitte schalten Sie den NINTENDO GAMECUBE\naus und lesen Sie die Bedienungsanleitung,\n"
    "um weitere Informationen zu erhalten.",
    "\n\n\nUne erreur est survenue.\nEteignez la console et r\xe9" "f\xe9rez-vous au\nmanuel d'instructions NINTENDO GAMECUBE\n"
    "pour de plus amples informations.",
    "\n\n\nSe ha producido un error.\nApaga la consola y consulta el manual\nde instrucciones de NINTENDO GAMECUBE\n"
    "para obtener m\xe1s informaci\xf3n.",
    "\n\n\nSi \xe8 verificato un errore.\nSpegni (OFF) e controlla il manuale\nd'istruzioni del NINTENDO GAMECUBE\nper ulteriori indicazioni.",
    "\n\n\nEr is een fout opgetreden.\nZet de NINTENDO GAMECUBE uit en\nraadpleeg de handleiding van de\nNintendo GameCube voor nadere\ninstructies.",
};
/* "An error has occurred. Push the power button to turn the power off and follow the booklet", in Shift JIS */
static const char* sTextJapanese =
    "\n\n\n\x83G\x83\x89\x81[\x82\xaa\x94\xad\x90\xb6\x82\xb5\x82\xdc\x82\xb5\x82\xbd\x81" "B\n\n"
    "\x96{\x91\xcc\x82\xcc\x83p\x83\x8f\x81[\x83{\x83^\x83\x93\x82\xf0\x89\x9f\x82\xb5\x82\xc4\x93" "d\x8c\xb9\x82\xf0OFF\x82\xc9\x82\xb5\x81" "A\n"
    "\x96{\x91\xcc\x82\xcc\x8e\xe6\x88\xb5\x90\xe0\x96\xbe\x8f\x91\x82\xcc\x8ew\x8e\xa6\x82\xc9\x8f]\x82\xc1\x82\xc4\x82\xad\x82\xbe\x82\xb3\x82\xa2\x81" "B";
static const char* sTextEnglish =
    "\n\n\nAn error has occurred.\nTurn the power off and refer to the\nNintendo GameCube Instruction Booklet\nfor further instructions.";

static void (*sShow)(void);         /* NULL: nothing is shown */

static void ShowFatalError(void) {
    GXColor back = {0, 0, 0, 0};
    GXColor letters = {255, 255, 255, 0};
    const char* text;
    if (VIGetTvFormat() == kViNtsc) {
        if (OSGetFontEncode() == 1) text = sTextJapanese;
        else text = sTextEnglish;
    } else {
        text = sTextsInEurope[OSGetLanguage()];
    }
    OSFatal(letters, back, text);
}

s32 DVDSetAutoFatalMessaging(s32 on) {
    s32 enabled;
    s32 before;
    enabled = OSDisableInterrupts();
    before = sShow != NULL ? 1 : 0;
    sShow = on ? ShowFatalError : NULL;
    OSRestoreInterrupts(enabled);
    return before;
}

void DVDShowFatalMessage(void) {
    if (sShow != NULL) sShow();
}
