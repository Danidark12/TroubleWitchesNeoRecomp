#pragma once

#include <string>

namespace rex::ui {
class IUISystem;
}
namespace rex::hid {
class IInputSystem;
}

inline constexpr const char* kTwneoMenuName = "opcoes";

/** Adds the in-game options menu (F1 / L3+R3). Call from OnInit. */
void TwneoMenuInit(rex::ui::IUISystem& ui, rex::hid::IInputSystem& input);

/** True when the player wants the menu shown before the game starts. */
bool TwneoLauncherWanted();
/** Shows the menu as a launcher (PLAY / Exit). */
void TwneoShowLauncher();
/** True until the player picks PLAY in the launcher. */
bool TwneoLauncherOpen();

/** Texture extraction to texture_dump/ (only once the game has loaded). In twneo_mods.cpp. */
bool TwneoDumpAvailable();
void TwneoDumpStart();
void TwneoDumpStatus(int& done, int& total, int& failed, bool& running);

/** Folder name (under game\mods) of the active text/translation mod, or empty. In twneo_menu.cpp. */
const std::string& TwneoActiveTextMod();

/** Buttons the port presses for player 1 (storage questions, skip intro). In twneo_mods.cpp. */
#include <cstdint>
uint16_t TwneoAutoButtons(bool skip_intro);
// money: 0 normal, 1 x2, 2 x5, 3 x10, 4 always full. score: 0 normal, 1 x2, 2 x5, 3 x10.
void TwneoApplyCheats(bool unlock_all, bool invincible, bool infinite_lives, int money, int score);
// Clears the achievements the game marks as awarded in its save, so it can award them again.
void TwneoClearGameAchievements();

/** Called when a player presses START (before the port's own presses are added). */
void TwneoNoteStartPress();

/** Folder name (under game\\mods) of the active texture pack, or empty. In twneo_menu.cpp. */
const std::string& TwneoActiveTexturePack();

/** Game speed lock (keeps the game at 60 FPS): 0 auto, 1 always, 2 off. In twneo_pacing.cpp. */
void TwneoSetSpeedLock(int mode);
/** Frames the game drew in the last second, 0 before the first second. */
int TwneoGameFps();
/** True when the speed lock paced the game's last frame. */
bool TwneoSpeedLockActive();
