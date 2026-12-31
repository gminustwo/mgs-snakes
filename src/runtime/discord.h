#pragma once
// Discord Rich Presence (discord.cpp): the player's Discord profile shows that they are playing
// Twin Snakes Decomp, where Snake is ("Tank Hangar", "Sneaking"), and for how long. Only the
// Discord app on this computer is talked to (its local IPC endpoint), and only while the setting
// discord_presence is on. Not on Android, nor in automated runs (R2_DISCORD=1 allows it there).
#include <string>

namespace rt::discord {

// At start, after the settings: the worker thread that keeps the connection (none without an
// application ID in the build, on Android or in automated runs)
void init();

// The launcher is open (gx_bridge.cpp runLauncher): "In the launcher"
void setLauncher(bool open);

// What the game is doing (hle_game.cpp gameStateTick, four times a second): the kind of stage,
// the stage's name (area14a), the codec on screen, and RetroAchievements' name for the area when
// the stage is not in the port's own list ("" none)
enum class Phase : int { Booting = 0, Title, Play, Cutscene };
void gameUpdate(Phase phase, const std::string& stage, bool codec, const std::string& raArea);

// The area a stage is in, as the game names it on its pause screen ("Cave"); "" not known
const char* areaName(const std::string& stage);

// For the menu: what the presence is doing now ("Shown on your Discord profile", "Discord is not
// running on this PC", ...)
std::string statusText();

}  // namespace rt::discord
