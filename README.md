# Pipsi-HSR

A clean and simple, no threads internal game hack for Honkai: Star Rail with GUI.

<p align="center"><img width="710" height="380" alt="image" src="https://github.com/user-attachments/assets/b8fb2698-81f6-43a7-b426-91197ee8b4c6" /></p>

# Disclaimer
This project is for educational and research purposes only.

# Features

- Auto Battle Unlock (unlock the auto-battle button and remove stage restrictions)
- Auto Dialogue (advances dialogue text, stops at choices)
- Auto Puzzle (auto-completes Cable, Optical Illusion, Rubik Cube, Rotate Pillar, Insertion and Jigsaw puzzles)
- Battle Speed Changer
- Dumb Enemies
- FOV Changer
- FPS Indicator
- FPS Unlocker
- Free Camera
- Global Speed Changer (Adventure tab; speeds walking, world simulation, and UI; stays active in dialogues/menus)
- Hide UI
- Infinite Technique
- Noclip (with configurable toggle key; default NONE)
- Peeking
- Remove Skip Confirmation (skip story/dialogue confirmation dialog)
- Skip Cutscene
- Phone Chat (skip chat delay / auto reply)
- Auto Loot (chests and recognized collectibles; ignores ordinary F interactions such as levers/doors)
- Teleport to Marked Quest (one-shot teleport to the tracked quest's in-map objective)
- Vacuum Monster (pull nearby overworld monsters with adjustable radius)
- Version status and automatic SDK update helper (4.8.0)
- Launcher (requests administrator rights, starts the game suspended and injects the DLL)

Menu credit is shown under **Misc -> Credits: Endorfinn-Lab**.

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

The launcher requests administrator rights automatically (UAC) before launching, finds the installed game from the Windows registry, starts `StarRail.exe` suspended, injects `Pipsi-HSR.dll`, and then resumes the game with the correct working directory. If detection fails, a file dialog lets you select `StarRail.exe`. `--dry-run` is informational only and does not request elevation.

Useful launcher options:

```powershell
launcher.exe --dry-run
launcher.exe --game "D:\Games\HoYoPlay\games\Star Rail Games\StarRail.exe" --dll ".\Pipsi-HSR.dll"
```

Approve the UAC prompt when it appears. Press **INSERT** in game to open the menu.

**Menu and hotkeys:** The menu defaults to scale **1.0×** with a larger base window. Custom scale is available under **Misc -> Menu Settings**. Toggle hotkeys default to **NONE** (the checkbox alone controls the feature); click a hotkey to assign a key, press **Escape** to clear it, or use its **Reset** button. The **Menu Key** also has a Reset button back to INSERT. **Remove Skip Confirmation**, **Infinite Technique**, **Dumb Enemies** and **Unlock Auto Battle** are checkbox-only and have no hotkey/toggle mode.

**Skip Cutscene:** Enable it under the **Adventure** tab. It shows and unlocks the in-game skip button on video cutscenes; click the game's skip button to skip the cutscene. Enable **Auto Skip** to end video cutscenes directly as soon as they start playing.

**Phone Chat:** Under the **Adventure** tab, enable **Skip Chat Delay** to remove the typing delay for phone messages, and **Auto Reply** to automatically select the first available reply option in phone messages.

**Auto Loot:** Under the **Adventure** tab, enable **Auto Loot** and choose **Chests**, **Other Collectibles**, or both. It targets lootables within **Range** of your position when the sweep starts, teleports near each and faces it, waits the configured **Delay**, presses **F** to interact, closes reading/reward windows when one opens, and restores your original position and facing when finished. **Other Collectibles** only matches recognized collectibles (readables/books, Origami Birds, Nymphs, Stickers); ordinary F-interaction props such as levers, doors, switches and quest mechanisms are intentionally ignored. It pauses while the game is unfocused, a dialogue is open, or player control is locked. Keep the game window focused; increase the delay if lootables or reward popups need more time.

**Auto Dialogue:** Under the **Adventure** tab, enable **Auto Dialogue**. While the game is in Adventure mode and a dialogue is open, it sends **Space** every **Delay** seconds to advance the text. It stops automatically while a dialogue choice or talk event is waiting, pauses in performances/cutscenes and when the game is unfocused, and leaves choices for you to select. The previous **Auto Quest** feature has been removed; use **Teleport to Marked Quest** instead.

**Remove Skip Confirmation:** Under the **Adventure** tab, enable **Remove Skip Confirmation**. When you press the game's own skip-story/skip-dialogue button, the confirmation prompt is bypassed and the skip proceeds immediately. Video cutscenes are still handled by **Skip Cutscene**.

**Teleport to Marked Quest:** Under the **Adventure** tab, enable **Teleport to Marked Quest**. Each time the toggle is switched on it looks up the currently tracked quest's active in-map NPC or prop objective and teleports you next to it, then stops. If the objective is on another map, is not loaded, or requires combat/anchor/minigame handling, the status line explains why and no teleport happens. Toggle it off and on again to teleport again. Map switching is not performed automatically.

**Infinite Technique:** Under the **Adventure** tab, enable **Infinite Technique**. Each technique cast still runs the game's normal cost request (so the server authorizes and executes the technique), then restores the local Technique Point (Maze MP) pool to full. The player is kept topped up between casts as well. The client-side cost gate is also bypassed. If the server tracks its own MP, casts may eventually be rejected once the server-side pool is exhausted; the local bar can still look full.

**Noclip:** Under the **Adventure** tab, tick **Enable**. The toggle key defaults to **NONE**, so Noclip is active whenever the checkbox is enabled; click the key button to bind a key if you want a hotkey toggle, or use **Reset** to return it to NONE. Use `WASD` to move, `Space`/`Ctrl` for up/down, and `Shift` to boost. Noclip only moves while the game is in Adventure mode, focused, and player control is not locked.

**Unlock Auto Battle:** Under the **Battle** tab, enable **Unlock Auto Battle**. It makes the Auto Battle feature available (system-open checks report it unlocked), bypasses stage/forbid checks, and turns auto-battle on once at the start of each battle. The persisted in-game Auto Battle setting is restored if you later disable the feature while no longer forcing it. Use of this in restricted/tutorial stages can conflict with server-side rules.

**Vacuum Monster:** Under the **Adventure** tab, enable **Vacuum Monster** and set **Radius**. Every tick it gathers living regular overworld monsters within the radius around the player and pulls them onto a small ring near you. Special encounters (FarmElement / Stagnant Shadow, Rogue relic guardians) are left untouched, as are monsters too far above/below your current floor. It pauses when the game is unfocused, in dialogue/performance, or when player control is locked (including UI locks).

**Global Speed Changer:** Under the **Adventure** tab, enable **Global Speed Changer** and set **Speed**. It drives walking speed (local player reference speed), world simulation/animations, and the interface: `Time.timeScale` speeds `Time.deltaTime`-driven UI animations, and a separate `UIManager.Tick` hook speeds HSR's tick-driven UI (menu controllers, UI state machines, UI3D) with a capped delta. It no longer pauses for dialogues, menus, UI/fullscreen/pause locks, or when the window loses focus. Combat is still left to **Battle Speed Changer** so the two do not stack. The ImGui overlay itself and real-time-only interface timers (for example input caret/long-press, unscaled-time paths) stay at normal speed. Very high speeds may make UI animations outrun voice/audio; 5–10× is recommended for UI use.

**Auto Puzzle:** Under the **Adventure** tab, enable **Auto Puzzle**. It forces completion of supported overworld puzzles: Cable (wire/connection boards), Optical Illusion, Rubik Cube, Rotate Pillar, Insertion and Jigsaw. While enabled it also suppresses gameplay locks used during puzzle animations so completion can proceed. Some puzzles may still require you to make the first move or start the interaction yourself. Behaviour is client-side and may be rejected or behave differently where the server validates puzzle state.

**Version & Updates:** Under the **Misc** tab, check whether the built SDK matches the installed game version. The panel includes buttons to copy the update command and SDK commit.

# Diagnostics

- Adventure features require the game to be in **Adventure** mode. Noclip also pauses while full-screen/UI locks or dialogues are active. Global Speed intentionally keeps running through dialogues, menus and UI/fullscreen/pause locks.
- Global Speed applies outside combat; use **Battle Speed Changer** for combat. Walking is driven by the local player's reference speed, world simulation by the game's simulation speed hook, and interface speed by `Time.timeScale` plus the `UIManager.Tick` hook.
- The DLL waits for the engine to finish initializing before installing game hooks. Hook setup retries once per second if a target is not ready.
- The menu defaults to 1.0× scale with a larger base window. When this build first loads an older `config.cfg` (different layout/version), it discards the stale menu/toggle state and recreates the config with defaults.
- Diagnostics are written to `%TEMP%\Pipsi-HSR.log` (for example `C:\Users\<name>\AppData\Local\Temp\Pipsi-HSR.log`). The log records hook installation results, Auto Loot targets, Auto Puzzle hook installation, Auto Dialogue/skip-confirm activity, and Teleport to Marked Quest status changes. Attach it when reporting a remaining issue.
