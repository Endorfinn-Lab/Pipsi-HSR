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
- Adventure: Auto Loot (Collect All continuous/no-return), Auto Interact (F), Auto Puzzle
  (Cable/Optical/Rubik/Rotate Pillar/Insertion/Jigsaw/Oracle + per-type toggles),
  Auto Dialogue + Auto Choose (position/keyword), Remove Skip Confirmation,
  Teleport to Marked Quest, Teleport Bookmarks, Infinite Technique, Noclip,
  Vacuum Monster, Global Speed Changer, Dumb Enemies, Peeking, Phone Chat, Skip Cutscene.
- Battle: Battle Speed Changer (presets + BattleNew simulation speed), Combat Stats /
  Damage Meter, Crit Indicator, Unlock Auto Battle (optional AI ultimate flags).
- Visuals: ESP/Markers + chest/collectible tracker, FOV Changer, FPS Indicator + graph,
  Free Camera, Hide UI + Hide HUD (main page), Skin Unlocker (local UI).
- Misc: Config + 3 profile slots, Log Viewer, FPS Unlocker, Menu Settings + Hotkeys
  conflict overview, Version & Updates, Credits (Endorfinn-Lab).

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
  Rotate Pillar, Insertion, Jigsaw and experimental Oracle; some need one move first.
- Auto Choose, Auto Interact, ESP/Combat Stats and Bookmarks are client-side;
  UID editing, auto daily/farm/claim/salvage/mail and per-widget HUD hiding are not included.
- Config schema is version 3; old config.cfg files are reset to defaults.
- Close the running game and relaunch through the updated launcher.exe so the
  new DLL is loaded. An already-injected game keeps using the old DLL.
