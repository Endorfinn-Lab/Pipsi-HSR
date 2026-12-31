# Pipsi-HSR

A clean and simple, no threads internal game hack for Honkai: Star Rail with GUI.

<p align="center"><img width="710" height="380" alt="image" src="https://github.com/user-attachments/assets/b8fb2698-81f6-43a7-b426-91197ee8b4c6" /></p>

# Disclaimer
This project is for educational and research purposes only.

# Features

- Battle Speed Changer
- Dumb Enemies
- FOV Changer
- FPS Indicator
- FPS Unlocker
- Free Camera
- Global Speed Changer
- Hide UI
- Noclip
- Peeking
- Skip Cutscene
- Phone Chat (skip chat delay / auto reply)
- Auto Loot (chests / other collectibles, range, configurable delay)
- Auto Quest (follow tracked quest objective, auto talk, configurable delay)
- Version status and automatic SDK update helper (4.8.0)
- Launcher (starts the game suspended and injects the DLL)

# Step-by-step Build Guide

1. Clone the repository

```bash
git clone https://github.com/Endorfinn-Lab/Pipsi-HSR.git
cd Pipsi-HSR
```

2. Create include folder structure and clone AnimeSDK (4.8.0 branch)

```bash
mkdir -p include/global
git clone -b honkai-star-rail https://github.com/djdoolky76/AnimeSDK include/global
```

Or run `tools\Update-SDK.ps1 -NoBuild` to fetch the SDK branch matching the installed game.

3. SDK compatibility and hook library

MinHook is vendored under `vendor/minhook`; vcpkg and Detours are no longer required.

AnimeSDK's generated reference classes omit the 16-byte IL2CPP object header from their C++ layout. `tools\Patch-SDK.ps1` adds it to `System\Object.h` so all direct field offsets match the game. Both build scripts and the Visual Studio pre-build target apply this patch automatically. If you build another way, run `tools\Patch-SDK.ps1` once after fetching the SDK.

4. Compile the project

Prebuilt artifacts are in `dist/`:

- `dist/Pipsi-HSR.dll`
- `dist/launcher.exe`

To rebuild with Visual Studio:

- Open the `.sln` solution file in **Visual Studio 2022**
- Set configuration to **Release** and platform to **x64**
- Build the solution (`Ctrl + Shift + B`)

To rebuild with LLVM-MinGW (no Visual Studio required):

```powershell
winget install --id MartinStorsjo.LLVM-MinGW.UCRT --scope user
powershell -ExecutionPolicy Bypass -File tools\Build-Release.ps1
```

Or run `tools\Build-Release.cmd`. The script creates a MinGW-safe SDK view under `bld/mingw`, builds `Pipsi-HSR.dll` with vendored MinHook, builds `launcher.cpp`, and writes both binaries to `dist/`.

# Updating for a new game version

This is a compiled internal cheat. Game updates move function addresses, class layouts and sometimes enum values, so a DLL built for one version cannot safely run on another. True in-game self-updating is not possible without a compiler, but the update workflow is automated:

```powershell
powershell -ExecutionPolicy Bypass -File tools\Update-SDK.ps1
```

Or run `tools\Update-SDK.cmd` from Explorer. Add `-CheckOnly` to either command to check without changing files.

The script detects the installed game version, fetches the matching `honkai-star-rail` SDK branch, updates `include/global`, reapplies the object-layout compatibility patch, and regenerates `sdk_version.h`. It builds with MSBuild when available, otherwise it falls back to `tools\Build-Release.ps1` (LLVM-MinGW). It refuses to install an SDK whose version does not match the game unless `-Force` is passed.

Options:

- `-CheckOnly` - compare the installed game, current SDK and latest SDK without changing files.
- `-NoBuild` - update the SDK headers without building.
- `-GameDir "D:\Path\To\Game"` - read `config.ini` from a specific game directory instead of the Windows registry.
- `-SdkRepository` / `-SdkBranch` - use a different AnimeSDK fork or branch.
- `-GitPath` - point to a specific `git.exe` if Git is not on `PATH`.

The **Misc -> Version & Updates** panel shows the detected game version against the SDK version used to build the DLL. If they differ, run the update script and rebuild.

# How to Use

1. Close `StarRail.exe` if it is running. Early injection is required.
2. Keep `launcher.exe` and `Pipsi-HSR.dll` in the same folder.
3. Run `launcher.exe` (or `dist\launcher.exe`).

The launcher finds the installed game from the Windows registry, starts `StarRail.exe` suspended, injects `Pipsi-HSR.dll`, and then resumes the game with the correct working directory. If detection fails, a file dialog lets you select `StarRail.exe`.

Useful launcher options:

```powershell
launcher.exe --dry-run
launcher.exe --game "D:\Games\HoYoPlay\games\Star Rail Games\StarRail.exe" --dll ".\Pipsi-HSR.dll"
```

If the game requires administrator rights, run `launcher.exe` as administrator. Press **INSERT** in game to open the menu.

**Skip Cutscene:** Enable it under the **Adventure** tab. It shows and unlocks the in-game skip button on video cutscenes; click the game's skip button to skip the cutscene. Enable **Auto Skip** to end video cutscenes directly as soon as they start playing.

**Phone Chat:** Under the **Adventure** tab, enable **Skip Chat Delay** to remove the typing delay for phone messages, and **Auto Reply** to automatically select the first available reply option in phone messages.

**Auto Loot:** Under the **Adventure** tab, enable **Auto Loot** and choose **Chests**, **Other Collectibles**, or both. It targets lootables within **Range** of your position when the sweep starts, teleports near each and faces it, waits the configured **Delay**, presses **F** to interact, closes reading/reward windows when one opens, and restores your original position and facing when finished. It pauses while the game is unfocused, a dialogue is open, or player control is locked. Keep the game window focused; increase the delay if lootables or reward popups need more time.

**Auto Quest:** Under the **Adventure** tab, enable **Auto Quest**. It follows the currently tracked quest's active in-map objective, teleports near NPC or prop targets and faces them, waits the configured **Delay**, and presses **F** to interact, retrying up to a few times if the interaction does not register. It pauses while dialogues or full-screen/UI locks are active and closes reading/reward windows opened by its own interaction. With **Auto Talk** enabled, it also presses **Space** to advance dialogue text opened by Auto Quest; dialogue choices still require manual selection. Re-enable Auto Quest if an interaction does not advance the objective. It does not switch maps or complete combat, anchor, or minigame objectives. Use Auto Quest and Auto Loot separately, since both move the player.

**Version & Updates:** Under the **Misc** tab, check whether the built SDK matches the installed game version. The panel includes buttons to copy the update command and SDK commit.

# Diagnostics

- All four Adventure features require the game to be in **Adventure** mode. Noclip and Global Speed also pause while full-screen/UI locks or dialogues are active.
- Global Speed applies during exploration/overworld phases; use **Battle Speed Changer** for combat.
- The DLL waits for the engine to finish initializing before installing game hooks. Hook setup retries once per second if a target is not ready.
- Diagnostics are written to `%TEMP%\Pipsi-HSR.log` (for example `C:\Users\<name>\AppData\Local\Temp\Pipsi-HSR.log`). The log records hook installation results, Auto Loot targets, and Auto Quest status changes. Attach it when reporting a remaining issue.
