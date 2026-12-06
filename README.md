<p align="center"><img src="docs/banner.jpg" width="100%" alt="Trouble Witches Neo! Recompiled"></p>

<p align="center"><a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a></p>

# Trouble Witches Neo! Recomp

A native PC version for **Windows and Linux** (including Steam Deck) of the Xbox 360 (XBLA) shoot 'em up **Trouble Witches Neo!** (title ID `584109B8`), made by **static recompilation** with [ReXGlue](https://github.com/rexglue/rexglue-sdk). The DLC character **Luca** ("Game Add-on Luca") is supported.

It is not an emulator. The game's PowerPC code is translated into C++ and compiled into a normal Windows or Linux program, which runs the game natively with modern graphics, controllers and options.

> **No game files are included.** You need your own copy of the game in the Xbox 360 GOD/STFS format, and of the DLC if you want Luca. The installer recompiles the game **on your PC** from your files; nothing is downloaded from or uploaded to anywhere.

<p align="center">
  <img src="docs/screenshots/gameplay.jpg" width="49%" alt="Stage 1 gameplay">
  <img src="docs/screenshots/title.jpg" width="49%" alt="Arrange 360 Mode title menu">
</p>

- [Installing](#installing) (Windows · [Linux](#linux-x86-64) · [Steam Deck](#steam-deck-untested))
- [Screenshots](#screenshots)
- [Improvements over the Xbox 360 version](#improvements-over-the-xbox-360-version)
- [Fixes for problems found on emulators](#fixes-for-problems-found-on-emulators)
- [What works, and what is not possible](#what-works-and-what-is-not-possible)
- [HD textures (experimental)](#hd-textures-experimental)
- [Unlock everything and cheats](#unlock-everything-and-cheats)
- [Controls](#controls) · [Saves](#saves) · [Languages and translations](#languages-and-translations) · [Texture mods](#texture-mods)
- [Building from source](#building-from-source) · [Credits and licenses](#credits-and-licenses)

---

## Installing

**You need:**
- Windows 10 or 11, 64-bit (for Linux, see [below](#linux-x86-64)), and about 12 GB of free disk space for the first install (most of it is Microsoft's build tools; the game itself takes about 2 GB).
- Your two game files in GOD/STFS format (no extension, long hexadecimal names):
  - the game, about **990 MB**, usually in `584109B8\000D0000\`;
  - optionally the Luca DLC, **60 KB**, usually in `584109B8\00000002\`.

**Steps:**
1. Download `TroubleWitchesNeoRecomp-<version>-windows-x64.zip` from [Releases](../../releases) and unzip it in the folder where you want the game (for example `C:\Games\`).
2. Run **`INSTALL.bat`**.
3. Select your two game files (hold Ctrl to select both) and click Open.
4. Wait. The installer:
   1. checks that the files really are Trouble Witches Neo! and the Luca DLC;
   2. extracts the game next to the program;
   3. installs the free Microsoft C++ Build Tools, Clang, CMake and Ninja if your PC doesn't have them (Windows may ask for permission; this download is about 6 GB and is needed only once);
   4. **recompiles the game on your PC** with the included ReXGlue SDK (10 to 30 minutes, depending on your CPU);
   5. creates the **Trouble Witches Neo!** shortcut on your Desktop and in the Start menu.
5. Play.

Everything else the program needs (options menu font, controller database, languages) comes ready in the zip: nothing more is downloaded or unpacked during the install.

**With [RecompLauncher](https://recomplauncher.com):** install the game from its catalog, pick your two files on the setup screen (tick *Microsoft Visual Studio Build Tools* if your PC doesn't have them) and press Play. The launcher runs the same installer without any windows, keeps your saves backed up and shows the main video settings on the game's page.

If something goes wrong, `install_log.txt` in the game folder tells what happened. You can run `INSTALL.bat` again at any time (for example to add the DLC later); your saves are never touched.

### Linux (x86-64)

> [!WARNING]
> **Linux support is untested and not guaranteed.** I don't have a Linux PC (or a Steam Deck) to test the game, and I don't know the system well. The Linux build was only checked in a virtual machine (it installs, recompiles and reaches the title screen), not played on real hardware. If something doesn't work, please open an [issue](../../issues) with your distro and the log from the `logs` folder; help from Linux users is very welcome.

**You need:** a 64-bit Linux with glibc 2.38 or newer (Ubuntu 24.04, Fedora 39, Arch and newer), a Vulkan graphics driver, about 4 GB of free disk space, and these build tools: **clang 20 or newer**, **cmake**, **ninja** and **python3**. For example:
- Ubuntu / Debian: `sudo apt install clang-20 cmake ninja-build python3`
- Fedora: `sudo dnf install clang cmake ninja-build python3`
- Arch / SteamOS (in a [Distrobox](https://distrobox.it/) container on the Steam Deck): `sudo pacman -S --needed clang cmake ninja python`

**GCC 13's C++ library is needed too.** The bundled ReXGlue SDK is built against libstdc++ 13, and the game must be built against the same one. Ubuntu 24.04 has it already. On distributions with a newer GCC (Fedora, Arch, Bazzite, Homebrew), install GCC 13 next to it, for example `brew install gcc@13` with Homebrew; the installer finds it by itself. On an atomic distribution (Bazzite, Fedora Atomic) you can also use **`./INSTALL_STEAMDECK.sh`**, which builds in a Distrobox container (the folder must be inside your home folder).

**Steps:**
1. Download `TroubleWitchesNeoRecomp-<version>-linux-x64.tar.gz` from [Releases](../../releases) and unpack it where you want the game: `tar xf TroubleWitchesNeoRecomp-*-linux-x64.tar.gz`
2. In a terminal, in the `TroubleWitchesNeoRecomp` folder, run **`./INSTALL.sh`** and pick your two game files (a file dialog opens if `zenity` or `kdialog` is installed; otherwise type or drag the paths). You can also pass them: `./INSTALL.sh --game <game file> --dlc <DLC file>`. A folder with the game already extracted (the one with `default.xex`) works too.
3. Wait while it extracts and recompiles the game (10 to 30 minutes).
4. Play from **Trouble Witches Neo!** in your applications menu, or run `./twneo` in the folder.

### Steam Deck (untested)

SteamOS has no build tools, so there is a separate installer that does everything inside a [Distrobox](https://distrobox.it/) container (included in SteamOS 3.5 and newer; SteamOS itself is not changed):
1. In **Desktop Mode**, download the Linux `.tar.gz` from [Releases](../../releases) and unpack it somewhere in your home folder (for example `~/Games`). Copy your game files to the Deck too (home folder, SD card or USB drive all work).
2. Right-click **`INSTALL_STEAMDECK.sh`** > **Run in Konsole**. Select the game file (about 990 MB) and the Luca DLC (60 KB) in the window that opens (hold Ctrl to pick both).
3. Wait: the first time it downloads the build container (about 600 MB) and then recompiles the game (20 to 50 minutes in total). It needs an internet connection and about 6 GB of free space.
4. The game is added to Steam as a non-Steam game (`TroubleWitchesNeo.sh`; you can rename it in its properties). Go back to **Game Mode** and play from your library. The Deck controls work like an Xbox controller; the settings menu opens with **L3 + R3**.

If your SteamOS is too old for the built program, the game automatically runs inside the container instead. To remove everything later: delete the game folder and run `distrobox rm twneo-build` in Konsole.

---

## Screenshots

| | |
|---|---|
| ![Stage 1](docs/screenshots/gameplay.jpg) | ![Main menu](docs/screenshots/main-menu.jpg) |
| Stage 1 at 1080p | Main menu |
| ![Story Mode](docs/screenshots/story-ptbr.jpg) | ![Shop](docs/screenshots/shop.jpg) |
| Story Mode | The shop |
| ![Options menu](docs/screenshots/options-menu.jpg) | ![Arrange 360 Mode](docs/screenshots/title.jpg) |
| The options menu / launcher (F1 or L3 + R3) | Arrange 360 Mode |

---

## Improvements over the Xbox 360 version

**Graphics**
- Internal resolution **1x (720p), 2x (1440p) or 3x (4K)**. On a 1080p screen, 2x is sharper than native 1080p and also works as supersampling anti-aliasing.
- FXAA anti-aliasing (normal or strong), anisotropic texture filtering, fullscreen or windowed.
- **Low-latency mode:** V-Sync off for faster controls, with the game still at 60 FPS.
- **Game speed lock (built in):** the game always runs at its original speed (60 FPS), also with V-Sync off and on 120/144 Hz screens.
- **Show FPS:** an optional frames-per-second counter in the corner.

**Options menu and launcher**
- A launcher before the game (optional) and the same menu in-game with **F1** or **L3 + R3**. Settings chosen in the launcher apply when you press PLAY (for resolution and anti-aliasing the game restarts once by itself).
- In **English, Brazilian Portuguese, Japanese and French**, with a full mouse, keyboard and controller interface.
- **Skip logos:** the game opens directly on the "PRESS START" screen.
- A **Cheats** page: unlock everything, invincibility, infinite lives, money and score multipliers.

**Controllers and co-op**
- Modern controllers work: Xbox, DualShock/DualSense, Switch Pro, 8BitDo and more, through SDL3 and the SDL_GameControllerDB list of over 2,000 controllers. A controller plugged in while playing works right away. Full keyboard support.
- **Local co-op:** the first controller is Player 1, the second is Player 2. The keyboard can be either player, so one controller plus the keyboard is enough for two.
- Every controller shares the same local profile, so saving works whichever controller pressed START.

**Game**
- The full game is unlocked (no trial mode), and the **Luca DLC** works.
- **Achievements work offline:** they unlock with a pop-up, are saved with your game, and the game's ACHIEVEMENTS menu (or **F6**) lists them in the menu language. They can be reset from the same window.
- No storage or sign-in questions: saves always go to the `user` folder of the game.
- Brazilian Portuguese was added as a game language, since the original game doesn't have it.

**Mods**
- One click extracts all 7,701 game textures as PNG.
- Replacement textures in PNG, JPG, TGA or BMP, at any size (2x, 3x, 4x or non-integer upscales), with upscaler suffixes in the names. The game converts them by itself.
- Texture packs (a folder in `game\mods`) that can be turned on or off in the menu, plus an optional HD pack (experimental).
- A translation system: each language is a folder in `game\mods` and shows up in the menu.

---

## Fixes for problems found on emulators

These problems happen with the game on emulators (such as Xenia). This version fixes them:

| Problem | Cause | What this version does |
|---|---|---|
| The game **gets stuck at "PRESS START"** | The game waits for a sign-in answer that emulators send in a way it doesn't accept. | The sign-in is answered the way the console does, on every controller port. |
| **Story Mode crashes** when it starts | The game's image (JPEG) decoder uses `setjmp`/`longjmp` to handle errors; returning to the wrong place corrupts the stack. | The recompiler is told where the game's `setjmp`/`longjmp` are, so the jump returns to the right place. |
| A **crash in a jump table** of the game | A table without a bounds check made the recompiler read garbage entries. | The real 16-entry table is given to the recompiler. |
| "**Select a storage device**" and "create game data" questions every start | No memory unit or hard drive is emulated as the game expects. | The questions are answered by themselves; saves go to the `user` folder. |
| "**You must sign in to Xbox LIVE**" when entering Arrange 360 Mode | The local profile is not signed in to Xbox LIVE. | The profile reports as signed in, so the message doesn't appear. |
| **Trial mode** / missing DLC | No Xbox LIVE license. | The full license is given, and the DLC is installed from your own file. |
| Achievements don't unlock | No Xbox LIVE profile. | Achievements are handled locally. |
| The game **runs too fast** with V-Sync off or on 120/144 Hz screens | The game moves one step per frame, and the emulated vertical blank runs faster than 60 Hz with V-Sync off. | A built-in speed lock keeps the game at 60 FPS in every mode. |

---

## What works, and what is not possible

**Works:** Arrange 360 Mode (single play, multi play, Story Mode, Challenge Mode), Original Mode, replays (saving and watching), all characters including Luca and the secret witches, local co-op, achievements, saves, all options above.

**Not possible:**
- **Online features:** Xbox LIVE co-op, online leaderboards and replay downloads. Xbox LIVE for this game no longer exists. The LEADERBOARDS menus answer "disconnected", and the Xbox LIVE menu item answers that the profile is not allowed to use it.
- **SMAA and MSAA:** the graphics engine of ReXGlue only offers FXAA. For the smoothest image, use the 2x or 3x internal resolution, which is supersampling (stronger than MSAA), together with FXAA.
- **Every texture in HD at the same time:** the game has only 480 MB of memory, like the Xbox 360, and an HD texture takes 4 times more. See below.
- **Other operating systems:** Windows x64 and Linux x64 (including Steam Deck, experimental and untested). There is no macOS or Android version.

In Brazilian Portuguese a few images are still in English: menu item names (such as ARRANGE 360 MODE), card and stage titles, and the character descriptions on the select screens.

---

## HD textures (experimental)

> **Warning: HD textures are in testing and MAY CRASH THE GAME.** They are off by default. If the game crashes with them on, set **HD textures** back to **Off** in the menu.

An optional pack with AI-upscaled (2x) art is available in [Releases](../../releases): `TroubleWitchesNeoRecomp-<version>-HD-Textures-EXPERIMENTAL.zip`.

1. Unzip it into the game folder (the one with `twneo.exe`), so that `game\mods\HD Textures (experimental)\` exists.
2. In the launcher, set **HD textures** to **HD Textures (experimental)** and press PLAY. (Changed in-game with F1, it applies to the screens loaded from then on; restart the game to see it everywhere.)
3. The first time, each texture is converted to `game\mods_cache\` when it is first shown, so some screens take a little longer to open once.

**What is in HD**
- **Character art:** portraits and story characters, the HUD face, the shop clerks, boss art, character select, stage intros, results, endings and staff roll pictures.
- **Backgrounds:** story backgrounds, stage backgrounds, the title screens (Arrange and Original), the main menu, and the art on both sides of Original Mode's screen.
- **Arrange 360 Mode:** the witches' and bosses' in-game sprites too.

**What stays original**
- **Original Mode keeps its sprites:** the witches, bosses and mid-bosses in Original Mode are left exactly as in the arcade version on purpose, so that mode keeps its original pixel-art look. Only its drawn art (title, character select, cut-ins, shop, endings, side art) is HD.
- Effects, bullets, items, logos, text and the remaining menus, for the memory reasons below.

**Why it is experimental**
- The game has only **480 MB of memory**, like the console, and a 2x texture takes 4 times the memory of the original. Not everything fits.
- While playing, a texture is shown in HD only if there is room for it, keeping a reserve for the rest of the game; otherwise the original is used. Characters have priority over backgrounds. The menu backgrounds are released before a stage loads, so they cost nothing in-game.
- Arrange and Original Mode have textures with the same names but different pictures; each HD image is checked against the original before use, so the two modes never get mixed up.
- This keeps the game from running out of memory in the tests made, but not every stage and situation has been tested.

---

## Unlock everything and cheats

The launcher and the options menu (F1, or L3 + R3 on a controller) have a **Cheats** page with these switches, all off by default:

- **Unlock everything** opens the two secret witches and the secret difficulty in both modes, without playing for them.
- **Cheat: invincible** makes your witch take no damage.
- **Cheat: infinite lives** gives back a lost heart right away, so a run never ends.
- **Cheat: money** multiplies the gold you pick up (x2, x5, x10) or keeps it always full (999999).
- **Cheat: score** multiplies the points you earn (x2, x5, x10).

Unlock everything and invincibility use developer switches that SNK left in the game, with no menu to reach them. Your save is never changed, so turning a switch off undoes it. They have had little testing: if something behaves oddly, turn them off.

The achievements window (ACHIEVEMENTS in the game's menu, or F6) can reset all achievements: press Y (or R on the keyboard) twice. The game can then award them again.

## Controls

| Action | Controller | Keyboard |
|---|---|---|
| Move | Left stick / D-pad | W A S D |
| Shoot / confirm (A) | A | Space |
| Back (B) | B | Backspace |
| X / Y | X / Y | L / P |
| LB / RB | LB / RB | 1 / 3 |
| Start / Back | Start / Back | Enter / Tab |
| Menu navigation | D-pad | Shift + arrows |
| Options menu | L3 + R3 | F1 |
| Achievements | — | F6 |
| Advanced key settings | — | F4 |

The game's own controls follow the original Xbox 360 layout.

## Saves

Saves and replays are in the game folder, in `user\`. To back them up or move them to another PC, copy the `user` folder. Reinstalling or updating never overwrites it.

## Languages and translations

**Options menu:** English, Brazilian Portuguese, Japanese or French (option **Language**).

**Game text:** the game's own English, Japanese and French, plus Brazilian Portuguese, added because the original game doesn't have it (option **Game language**).

A translation is a folder in `game\mods\<name>\` with a `mod.ini` and its own `Data\` tree:

```
game\mods\pt-br\mod.ini            name=Português (Brasil)
                                   language=1      (the game language it replaces: 1 = English)
game\mods\pt-br\Data\TEXTURE\XBOX\STORY_TEXT\MEPC01_001.BMP ...
```

Every installed translation shows up under **Game language**. The Brazilian Portuguese source text and the tools that draw the images are in [`translations/`](translations); see [docs/TRANSLATION.md](docs/TRANSLATION.md).

## Texture mods

1. In the options menu, choose **Extract textures (for mods)**. Every texture is saved as PNG to `texture_dump\`, with its original folder and name.
2. Edit or upscale the ones you want (Gigapixel, waifu2x, Photoshop...).
3. Either:
   - put each file in `game\Data\` in the same folder it had in `texture_dump\` (for example `texture_dump\TEXTURE\XBOX\TW360_MAIN_TITLE_BG.png` → `game\Data\TEXTURE\XBOX\TW360_MAIN_TITLE_BG.png`), or
   - put all of them, in any layout, in a folder in `game\mods\` and choose it under **HD textures** (a texture pack). Packs use only the textures listed in [What is in HD](#hd-textures-experimental), for the memory reasons above.
4. Start the game. It accepts PNG, JPG, TGA or BMP and names with an upscaler suffix (`TW360_MAIN_TITLE_BG-gigapixel-2x.png`), fixes sizes that are not an exact multiple, puts the transparency back when the upscaler dropped it, and keeps a converted copy that is redone when your file changes.

In a texture pack, an upscale is used only if it still looks like the original texture, so two textures with the same name (one for each mode) never get mixed up. A redrawn picture is different on purpose: name it exactly like the texture (`EVBG_008.png`, no suffix) and it is used as long as its size is a multiple of the original's.

To share a mod, distribute only the files you made.

---

## Building from source

For players, `INSTALL.bat` does all of this. For developers:

- Windows 10/11 x64, Visual Studio 2026 with **Desktop development with C++** and **C++ Clang Compiler for Windows** (or LLVM/Clang 20+), CMake 3.25+ and Ninja.
- The [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk) 0.13 for Windows.
- `assets\default.xex` from your own copy of the game.

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build.ps1 -Sdk C:\path\to\rexglue-sdk
```

On Linux: clang 20+, CMake and Ninja, the ReXGlue SDK built for Linux, then `cmake --preset linux-amd64 -DCMAKE_PREFIX_PATH=<sdk>` and `cmake --build --preset linux-amd64-release`.

**Making a release:** `scripts\MAKE_RELEASE.bat` (or `make_release.ps1 -Version 1.0.0 -Sdk <sdk> -Textures <upscaled textures folder>`) creates in `out\release\`:
- `TroubleWitchesNeoRecomp-<version>-windows-x64.zip`: installer, project source, ReXGlue SDK, Brazilian Portuguese and the menu font. No game files and no recompiled game code.
- `TroubleWitchesNeoRecomp-<version>-HD-Textures-EXPERIMENTAL.zip`: only the textures the HD pack uses (listed in `tools/hd_textures_list.txt`).
- On Linux, `scripts/make_release_linux.sh --version <version> --sdk <ReXGlue SDK for Linux>` makes `TroubleWitchesNeoRecomp-<version>-linux-x64.tar.gz` the same way (installer `INSTALL.sh`, project source, ReXGlue SDK for Linux, languages, font). The HD pack zip is the same for both systems.

**Project layout:**
- `twneo_manifest.toml`: recompiler settings, including the jump-table and `setjmp`/`longjmp` fixes.
- `src/`: host code.
  - `twneo_hooks.cpp`: sign-in, profiles and the PRESS START fix.
  - `twneo_menu.cpp`, `twneo_menu_lang.cpp`: launcher and options menu, achievements window, menu languages.
  - `twneo_mods.cpp`: loose-file loader, translations, texture dump, texture replacement and the HD memory guard.
- `tools/installer/`: the end-user installers: `install.ps1` (Windows) and `install.sh` + `stfs_extract.py` (Linux) and `INSTALL_STEAMDECK.sh` (Steam Deck, builds in a Distrobox container): STFS extraction, build tools, recompilation.
- `translations/`: languages bundled with the release, their source text and tools.
- `thirdparty/`: libmspack (LZX, for the game's `.PACK` archives) and stb_image.

## Credits and licenses

- [ReXGlue](https://github.com/rexglue/rexglue-sdk) static recompiler and runtime, based on [Xenia](https://github.com/xenia-project/xenia). The SDK is included in the release; see `THIRD_PARTY_NOTICES.md`.
- [libmspack](https://www.cabextract.org.uk/libmspack/) LZX decoder (LGPL-2.1), [stb](https://github.com/nothings/stb) (public domain / MIT), [SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB), [M PLUS Rounded 1c](https://github.com/coz-m/MPLUS_FONTS) font (SIL OFL 1.1).
- *Trouble Witches* is © Studio SiestA. *Trouble Witches Neo!* was published on Xbox 360 by SNK Playmore. This project is not affiliated with or endorsed by them.

## Legal

This project contains no game code, no recompiled game code and no game files. Each player provides their own legally obtained copy, and the game is recompiled on the player's own PC. The Brazilian Portuguese translation and the optional HD texture pack contain images derived from the game, distributed as fan modifications for owners of the game.
