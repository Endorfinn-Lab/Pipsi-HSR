Pipsi-HSR
SDK version: 4.8.0
Credit: Endorfinn-Lab

Run launcher.exe to start Honkai: Star Rail and inject Pipsi-HSR.dll.
Keep launcher.exe and Pipsi-HSR.dll in the same folder.
Close StarRail.exe before running the launcher.
The launcher requests administrator rights automatically (approve the UAC prompt).
Press INSERT in game to open the cheat menu (menu defaults to 1.0x scale).
Diagnostics: %TEMP%\Pipsi-HSR.log

Features in this build
- Adventure: Auto Loot (chests and recognized collectibles only), Auto Puzzle, Auto Dialogue,
  Remove Skip Confirmation, Teleport to Marked Quest, Infinite Technique,
  Noclip (toggle key default NONE), Vacuum Monster (adjustable radius),
  Global Speed Changer, Dumb Enemies, Peeking, Phone Chat, Skip Cutscene.
- Battle: Battle Speed Changer, Crit Indicator, Unlock Auto Battle.
- Visuals: FOV Changer, FPS Indicator, Free Camera, Hide UI.
- Misc: Config, FPS Unlocker, Menu Settings, Version & Updates, Credits (Endorfinn-Lab).

Notes
- Auto Quest has been removed.
- Toggle hotkeys default to NONE. Assign a key in the menu or use the Reset button.
- Remove Skip Confirmation, Infinite Technique, Dumb Enemies and Unlock Auto Battle
  are checkbox-only (no hotkey/toggle mode).
- Global Speed Changer speeds walking, world simulation and interface time
  (Time.timeScale + UIManager.Tick), and keeps running in dialogues/menus/UI.
- Infinite Technique now lets the normal cast/cost request run and restores MP
  afterwards; server-side MP enforcement may still limit repeated casts.
- Auto Puzzle forces completion for Cable, Optical Illusion, Rubik Cube,
  Rotate Pillar, Insertion and Jigsaw puzzles; some need one manual move first.
- Old config.cfg files with a different layout/version are reset to defaults.
- Close the running game and relaunch through the updated launcher.exe so the
  new DLL is loaded. An already-injected game keeps using the old DLL.
