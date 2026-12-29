#include "Engine/GameState.h"
#include "Engine/Script.h"
#include "Game/Font.h"
#include "Game/NewGameCommands.h"

s32 ScriptLanguageCommand(void) {
    ScriptSetLanguage(GameLanguage);
    return 0;
}

s32 NewGameCommand(char* at) {
    GameStateNewGame();
    return 0;
}
