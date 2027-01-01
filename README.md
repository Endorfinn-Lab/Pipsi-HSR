# Pipsi-HSR

A clean and simple, no threads internal game hack for Honkai: Star Rail with GUI.

<p align="center"><img width="710" height="380" alt="image" src="https://github.com/user-attachments/assets/b8fb2698-81f6-43a7-b426-91197ee8b4c6" /></p>

# Disclaimer
This project is for educational and research purposes only.

# Features

- Auto Battle Unlock (unlock the auto-battle button, remove stage restrictions, optional AI ultimate flags)
- Auto Dialogue (advances dialogue text, optional Auto Choose with position/keyword and fallback)
- Auto Skip Dialogue / Performance (automatic skip request while a story dialogue/performance is active; experimental)
- Auto Interact (press F on the nearest interactable prop)
- Auto Puzzle (Cable, Optical Illusion, Rubik Cube, Rotate Pillar, Insertion, Jigsaw, experimental Oracle; per-type toggles and activity status)
- Battle Speed Changer
- Dumb Enemies
- FOV Changer
- FPS Indicator (numeric + optional FPS graph)
- FPS Unlocker
- Free Camera
- Global Speed Changer (one Global speed slider for walk, world, and UI; stays active in dialogues/menus)
- Hide UI
- Infinite Technique
- Noclip (with configurable toggle key; default NONE)
- Peeking
- Remove Skip Confirmation (skip story/dialogue confirmation dialog)
- Skip Cutscene
- Phone Chat (instant typing delay by default + configurable auto-reply delay)
- Auto Loot (hotkey toggle; chests and recognized collectibles; Collect All continuous sweep, optional return, and on-foot mode up to 20 m that presses F without teleporting)
- Teleport to Marked Quest (one-shot teleport to the tracked quest's in-map objective)
- Teleport Bookmarks (save current position, teleport/delete; persisted in `pipsi-bookmarks.txt`)
- Vacuum Monster (pull nearby overworld monsters with adjustable radius)
- ESP / Markers (chests, collectibles, puzzle props, NPCs, monsters, tracked quest target; input-transparent; optional tracer lines) + tracker counters
- Combat Stats / Damage Meter (damage, DPS, turns, rounds, perform time, character names, per-slot damage and a DPS history graph)
- Damage Multiplier (HIGH risk; multiplies real team damage, reflected in enemy HP and battle results)
- Panic Key (default F12): instantly disables every feature toggle while keeping settings, hotkeys and speed values
- Hide HUD (main HUD page only) in addition to Hide All
- Config profiles (3 slots) + in-game Log Viewer + Hotkey overview/conflict detector
- Version status and automatic SDK update helper (4.8.0)
- Launcher (requests administrator rights, starts the game suspended and injects the DLL)
- Home dashboard with quick toggles, quick tab jump, active feature list, risk legend, and a red Panic button
- Risk badges on every feature panel (LOW / MEDIUM / HIGH) and search across all tabs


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

**Menu and hotkeys:** The menu defaults to scale **1.0×** with a larger base window. Tabs are now **Home**, **Adventure**, **Battle**, **Movement**, **Visuals**, **Misc**. **Home** shows the active-feature count, overlay FPS, current Menu/Panic keys, a red **PANIC - Disable All Features** button, quick toggles for common features, quick tab jump buttons with active counts, the active feature list, and the risk legend. Each feature panel carries a colored **LOW / MEDIUM / HIGH** risk badge; hover it for an explanation. The **Search features...** box searches across all tabs and has a Clear button. Sidebar tabs show how many features are active in each tab. Custom scale is available under **Misc -> Menu Settings**; the same tab shows every bound hotkey (including Auto Loot and Damage Multiplier) and flags duplicate bindings. Toggle hotkeys default to **NONE** (the checkbox alone controls the feature); click a hotkey to assign a key, press **Escape** to clear it, or use its **Reset** button. The **Menu Key** also has a Reset button back to INSERT. **Panic Key** (default **F12**) instantly turns off every feature toggle — FPS indicator/graph, FOV, Hide UI/HUD, ESP, FPS Unlocker, Dumb Enemies, Global Speed, Noclip, Free Camera, Peeking, Combat Stats, Damage Multiplier, Battle Speed, Skip Cutscene (+ Auto), Phone Chat, Auto Loot, Auto Interact, Auto Dialogue (+ Auto Choose + Auto Skip), Remove Skip Confirmation, Teleport to Marked Quest, Infinite Technique, Unlock Auto Battle (+ AI ultimate flags), Vacuum Monster and Auto Puzzle — while preserving your keybinds, menu settings and speed values. Set it to NONE to disable the panic key. **Remove Skip Confirmation**, **Auto Skip Dialogue / Performance**, **Infinite Technique**, **Dumb Enemies**, **Unlock Auto Battle** and the Auto Battle AI flags are checkbox-only; Auto Loot and Damage Multiplier now have hotkey/toggle buttons.

**Risk levels:** Every panel is tagged. **LOW** = visual/client-side convenience or easily reversible. **MEDIUM** = changes gameplay, movement, loot, or story flow; use caution. **HIGH** = can affect server-side state, quest/story progression, or account safety; use only if you accept the risk. HIGH-risk features currently are **Damage Multiplier**, **Auto Choose**, and **Auto Skip Dialogue / Performance**.

**Skip Cutscene:** Enable it under the **Adventure** tab. It shows and unlocks the in-game skip button on video cutscenes; click the game's skip button to skip the cutscene. Enable **Auto Skip** to end video cutscenes directly as soon as they start playing.

**Phone Chat:** Under the **Adventure** tab, **Skip Chat Delay** is now enabled by default and forces phone typing/wait time to 0 for faster messages. When **Auto Reply** is enabled, the first available reply is selected automatically and **Auto-reply delay** controls how quickly the same reply may be retried (0.05–3.00 s, default 0.15 s; lower is faster, raise it if a reply is sent twice). Auto Reply can change chat outcomes and is rated MEDIUM.

**Auto Loot:** Under the **Adventure** tab, enable **Auto Loot** (or bind the new **Auto Loot hotkey** with HOLD/TOGGLE mode) and choose **Chests**, **Other Collectibles**, or both. It targets lootables within **Range** of your position when the sweep starts, teleports near each and faces it, waits the configured **Delay**, presses **F** to interact, closes reading/reward windows when one opens, and restores your original position and facing when finished. **Other Collectibles** only matches recognized collectibles (readables/books, Origami Birds, Nymphs, Stickers); ordinary F-interaction props such as levers, doors, switches and quest mechanisms are intentionally ignored. **Collect All (continuous)** keeps re-sweeping automatically around your current position; **Return to start** can be disabled to stop restoring the saved position. It pauses while the game is unfocused, a dialogue is open, or player control is locked. Keep the game window focused; increase the delay if lootables or reward popups need more time. Enable **On-foot mode (no teleport)** to stop teleporting: it instead finds the nearest eligible lootable within **On-foot range** (1–20 m, default 6.0 m), checks that the chest is openable or the collectible shows an interaction prompt, presses **F**, and closes the interaction window with Escape afterwards. It does not sweep to distant targets, so walk near loot before enabling it; the game still requires you to be close enough to see the interaction prompt.

**Auto Dialogue:** Under the **Adventure** tab, enable **Auto Dialogue**. While the game is in Adventure mode and a dialogue is open, it sends **Space** every **Delay** seconds to advance the text. It stops automatically while a dialogue choice or talk event is waiting, pauses in performances/cutscenes and when the game is unfocused. The previous **Auto Quest** feature has been removed; use **Teleport to Marked Quest** instead.

**Auto Choose (Auto Dialogue Choice):** Enable **Auto Choose option**. When a dialogue choice appears, it selects the option at **Choice position (0-based)**, matches **Keyword** against the option text when a keyword is filled in, and falls back to the game's own default option if neither matches. It latches once per option set and uses the game's `TalkChooseOption` notification so normal dialogue effects/requests still run. Quest-critical or irreversible choices can be affected; use with care.

**Auto Skip Dialogue / Performance:** Under the **Adventure** tab, enable **Auto Skip Dialogue / Performance**. While a story dialogue or performance is active (Adventure phase and game focused), it requests a skip every ~1.5 s, up to 4 attempts per dialogue/performance: it sends the game's `GMSkipTalkPart` notification to Lua and then fires the game's `Force_Story_End` custom string event on the current performance world. It only acts when the game's own skip permission allows it — `Always`, or `AfterSeen` once that performance has been seen — and never force-ends `Never` or unseen `AfterSeen` segments. It pauses while a dialogue choice or talk event is waiting, and does not handle battles or video cutscenes (use **Skip Cutscene** for videos). **Remove Skip Confirmation** remains useful for manual skips of the confirmation prompt. This feature is experimental: it uses internal skip notifications and can affect quest progression and skip summaries, so avoid it on important story segments you have not seen and disable it if a segment behaves unexpectedly.

**Auto Interact (F):** Under the **Adventure** tab, enable **Auto Interact (F)**. It finds the nearest prop with an interaction prompt within **Range** and presses **F** after **Delay**; it does not teleport. **Ignore chests & collectibles** avoids duplicating Auto Loot. It is suspended while Auto Loot is enabled and pauses while the game is unfocused, in dialogue, or player control is locked. Doors/quest props can also be triggered, so use a modest range.

**Remove Skip Confirmation:** Under the **Adventure** tab, enable **Remove Skip Confirmation**. When you press the game's own skip-story/skip-dialogue button, the confirmation prompt is bypassed and the skip proceeds immediately. Video cutscenes are still handled by **Skip Cutscene**.

**Teleport to Marked Quest:** Under the **Movement** tab, enable **Teleport to Marked Quest**. Each time the toggle is switched on it looks up the currently tracked quest's active in-map NPC or prop objective and teleports you next to it, then stops. If the objective is on another map, is not loaded, or requires combat/anchor/minigame handling, the status line explains why and no teleport happens. Toggle it off and on again to teleport again. Map switching is not performed automatically.

**Infinite Technique:** Under the **Adventure** tab, enable **Infinite Technique**. Each technique cast still runs the game's normal cost request (so the server authorizes and executes the technique), then restores the local Technique Point (Maze MP) pool to full. The player is kept topped up between casts as well. The client-side cost gate is also bypassed. If the server tracks its own MP, casts may eventually be rejected once the server-side pool is exhausted; the local bar can still look full.

**Teleport Bookmarks:** Under the **Movement** tab, type a name in **Teleport Bookmarks**, click **Save Current** to store the player's current position, and use **Teleport** / **Delete** per entry. Bookmarks persist in `pipsi-bookmarks.txt` in the game's working directory. A new name updates an existing entry with the same name.

**Noclip:** Under the **Movement** tab, tick **Enable**. The toggle key defaults to **NONE**, so Noclip is active whenever the checkbox is enabled; click the key button to bind a key if you want a hotkey toggle, or use **Reset** to return it to NONE. Use `WASD` to move, `Space`/`Ctrl` for up/down, and `Shift` to boost. Noclip only moves while the game is in Adventure mode, focused, and player control is not locked.

**Unlock Auto Battle:** Under the **Battle** tab, enable **Unlock Auto Battle**. It makes the Auto Battle feature available (system-open checks report it unlocked), bypasses stage/forbid checks, and turns auto-battle on once at the start of each battle. Optional **Auto Ultimate (AI flag)** and **Insert Ultimate in advance** set the game's AI ultimate flags while enabled (experimental). The persisted in-game Auto Battle setting is restored if you later disable the feature while no longer forcing it. Use of this in restricted/tutorial stages can conflict with server-side rules.

**Vacuum Monster:** Under the **Adventure** tab, enable **Vacuum Monster** and set **Radius**. Every tick it gathers living regular overworld monsters within the radius around the player and pulls them onto a small ring near you. Special encounters (FarmElement / Stagnant Shadow, Rogue relic guardians) are left untouched, as are monsters too far above/below your current floor. It pauses when the game is unfocused, in dialogue/performance, or when player control is locked (including UI locks).

**Global Speed Changer:** Under the **Movement** tab, enable **Global Speed Changer**. A single **Speed** slider (0.1×–50×, default 2.0×) with **1× / 2× / 5× / 10× / 20×** presets drives everything together: walking speed (local player reference speed), world simulation/animations through the game's simulation speed hook, `Time.timeScale` for `Time.deltaTime`-driven UI/animations, and the `UIManager.Tick` hook (with a capped delta) for HSR's tick-driven UI. Unscaled-time/real-time-only interface timers (for example input caret/long-press) stay at normal speed. It keeps running for dialogues, menus, UI/fullscreen/pause locks, and when the window loses focus. Combat is still left to **Battle Speed Changer** so the two do not stack. Very high speeds may make animations outrun voice/audio; 5–10× is recommended for UI use.

**Auto Puzzle:** Under the **Adventure** tab, enable **Auto Puzzle**. It forces completion of supported overworld puzzles: Cable (wire/connection boards), Optical Illusion, Rubik Cube, Rotate Pillar, Insertion and Jigsaw. While enabled it also suppresses gameplay locks used during puzzle animations so completion can proceed. Some puzzles may still require you to make the first move or start the interaction yourself. Behaviour is client-side and may be rejected or behave differently where the server validates puzzle state.

Auto Puzzle also exposes per-type checkboxes (Cable, Optical, Rubik, Rotate Pillar, Insertion, Jigsaw, experimental Oracle), an optional **Suppress puzzle locks** toggle, and a **Last activity** status. The Oracle hook is experimental; disable it if that puzzle misbehaves.

**ESP / Markers & Tracker:** Under the **Visuals** tab, enable **ESP / Markers**. It scans entities on the main thread and draws input-transparent markers in the overlay for **Chests**, **Collectibles**, **Puzzles**, **NPCs**, **Monsters**, and the tracked **Quest target** within **Max distance**. **Show tracker** adds a small counter window for each category, and **Lines to markers** draws a tracer line from the bottom-center of the screen to every on-screen marker in the category color. Marker projection uses the active world camera; markers are drawn only in Adventure mode while the game is focused. This is a render overlay only and does not interact with objects.

**Combat Stats / Damage Meter:** Under the **Battle** tab, enable **Combat Stats / Damage Meter**. During a normal battle it shows damage, DPS, battle/avatar turns, rounds, perform time, per-slot damage and a **DPS history graph** (sampled every ~0.5 s, last 120 samples). Each slot shows the character's name from the game's team member data (falling back to `Slot N`), and cumulative DPS is damage divided by perform time. Per-slot damage uses the game's accumulated FixPoint field; values should be treated as approximate if the game changes its statistics layout.

**Damage Multiplier (HIGH risk):** Under the **Battle** tab, enable **Damage Multiplier** and set **Multiplier** (1.00×–10.00×, default 2.00×). It hooks `AbilityStatic::DamagePostProcess` and scales the final FixPoint damage value when the attacker is player-side (Camp `Player`/`MazePlayerAlly` or Team `TeamLight`) and the target is enemy-side (Camp `NpcMonster` or Team `TeamDark`); enemy hits on you and friendly fire are not scaled. The scaled value is written to both the stack damage passed to `TargetDamageHP` and the damage source's `NCJILFFNINI::ECGPMEJIHOK` (+0x130), so enemy HP loss, damage numbers, finish/kill processing, logging and battle statistics all see the multiplied value — this is real damage, not a visual-only number. Coverage is hits routed through `DamageByAttackProperty` (normal/skill/ultimate) and `ProcessStoredDamage`; `LoseHP`, `LoseHPByRatio` and `AfterPropertyChanged` call `TargetDamageHP` directly and are not scaled. Scaling after the original call bypasses the non-lethal/HP-protection clamps in `_MORTALLYWONDEDPROCESS`, so boss phase locks or "survive at 1 HP" mechanics may be overkilled. Battle simulation appears client-side, but server acceptance is not guaranteed: **HIGH RISK** of abnormal battle results or detection/rejection by server checks. Start with a small multiplier and use only if you accept the risk.

**Hide HUD (main page only):** Under **Visuals -> Hide UI**, **Hide HUD** hides the main HUD page (`MazeMainPage`) via its view alpha while keeping the world and other UI pages visible. The existing **Enable** toggle still disables the UI camera to hide all UI. The granular per-widget split (separate minimap/quest tracker/chat checkboxes) is not implemented because HSR's HUD is a Lua-driven page without stable per-widget toggles.

**Config profiles, Log Viewer, Hotkeys & Credits:** Under **Misc**, **Config** has **Save**, **Load**, **Reset** and three profile slots (`config-profile-1.cfg` … `3.cfg`); old config layouts are reset to defaults. **Log Viewer** shows the last 40 lines of `%TEMP%\Pipsi-HSR.log` with a Refresh button. **Menu Settings** includes the Menu Key, Custom Menu Scale, and a **Hotkeys** overview that flags duplicate bound keys. **Version & Updates** shows game/SDK versions and update helpers. **Credits** shows Endorfinn-Lab.

# Diagnostics

- Adventure features require the game to be in **Adventure** mode. Noclip also pauses while full-screen/UI locks or dialogues are active. Global Speed intentionally keeps running through dialogues, menus and UI/fullscreen/pause locks.
- Global Speed applies outside combat; use **Battle Speed Changer** for combat. One **Speed** slider drives walking, the simulation speed hook, `Time.timeScale`, and the `UIManager.Tick` hook together.
- **BattleNew** (real-time/defence mode) uses `BattlePhaseNew`, not `BattleGamePhase`; Battle Speed Changer only scales its global simulation speed and does not dereference a battle instance for that phase.
- **Damage Multiplier** scales the post-processed `FixPoint` damage only for player-side → enemy-side hits and only for hits that go through `AbilityStatic::DamagePostProcess` (`DamageByAttackProperty` and `ProcessStoredDamage` routes); the scaled value is written back to `NCJILFFNINI+0x130` as well as the stack damage so finish/log/stat code stays consistent. `LoseHP`, `LoseHPByRatio` and `AfterPropertyChanged` bypass it, and scaling after the original call can bypass non-lethal/boss-phase clamps. Battle simulation appears client-side, but server validation/anti-cheat behavior is unverified; treat this as a HIGH-risk feature.
- The DLL waits for the engine to finish initializing before installing game hooks. Hook setup retries once per second if a target is not ready.
- ESP/tracker and Combat Stats run snapshots on the main thread; marker drawing and the stats window are render-only and do not capture input.
- The menu defaults to 1.0× scale with a larger base window. This build uses config schema version 5; when it loads an older `config.cfg` (different layout/version), it discards stale menu/toggle state and recreates the config with defaults. Three config profile slots are stored alongside it.
- Diagnostics are written to `%TEMP%\Pipsi-HSR.log` (for example `C:\Users\<name>\AppData\Local\Temp\Pipsi-HSR.log`). The log records hook installation results, Auto Loot targets, Auto Puzzle hook installation/activity, Auto Dialogue/skip-confirm/auto-choice/auto-skip activity, Bookmarks, and Teleport to Marked Quest status changes. Attach it when reporting a remaining issue.

# Not Included (intentionally)

- **UID Editor:** rewriting the UID globally would affect account/network/social/telemetry code, not just the visible label; the safe label-only variants were not implemented.
- **Auto daily / auto farm loop / auto claim reward / auto salvage relics / auto mail:** these mutate server-side state and require network/protocol APIs; they are out of scope for this client-side build.
- **Per-widget HUD hiding (separate minimap/quest tracker/chat):** only Hide All (UI camera) and Hide HUD (main page) are implemented; the HUD is a Lua-driven page without stable per-widget toggles.
- **Auto retry/exit battle and target-priority AI:** not wired because they depend on result-page/network transitions that need careful runtime validation; the AI ultimate flags and battle speed presets are included instead.
