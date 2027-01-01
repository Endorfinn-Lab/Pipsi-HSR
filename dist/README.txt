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
- Adventure: Auto Loot (Collect All continuous/no-return + on-foot mode without teleport),
  Auto Interact (F), Auto Puzzle (Cable/Optical/Rubik/Rotate Pillar/Insertion/Jigsaw/Oracle
  + per-type toggles), Auto Dialogue + Auto Choose (position/keyword), experimental
  Auto Skip Dialogue/Performance, Remove Skip Confirmation,
  Teleport to Marked Quest, Teleport Bookmarks, Infinite Technique, Noclip,
  Vacuum Monster, Global Speed Changer (separate Walk/World/UI speed sliders),
  Dumb Enemies, Peeking, Phone Chat, Skip Cutscene.
- Battle: Battle Speed Changer (presets + BattleNew simulation speed), Combat Stats /
  Damage Meter (character names + DPS graph), Crit Indicator (placeholder), Unlock Auto
  Battle (optional AI ultimate flags).
- Visuals: ESP/Markers + chest/collectible tracker, FOV Changer, FPS Indicator + graph,
  Free Camera, Hide UI + Hide HUD (main page), Skin Unlocker (local UI).
- Misc: Config + 3 profile slots, Log Viewer, FPS Unlocker, Menu Settings + Hotkeys
  conflict overview, Version & Updates, Credits (Endorfinn-Lab).

Notes
- Auto Quest has been removed.
- Toggle hotkeys default to NONE. Assign a key in the menu or use the Reset button.
- Panic Key defaults to F12: instantly turns off all feature toggles; settings,
  hotkeys and speed values are kept. Menu Settings -> Panic Key can change it.
- Remove Skip Confirmation, Infinite Technique, Dumb Enemies and Unlock Auto Battle
  (and Auto Skip Dialogue/Performance) are checkbox-only (no hotkey/toggle mode).
- Global Speed Changer has separate Walk / World / UI speed sliders (0.1x-50x;
  presets 1x/2x/5x/10x/20x set all three). World/UI stay active in dialogues/menus.
- Auto Skip Dialogue/Performance is experimental: it sends the GMSkipTalkPart
  notification and fires Force_Story_End, respects the game's skip permission
  (Always, or AfterSeen once seen; never force-ends Never/unseen segments), pauses
  on choices, and can affect quest progression. It does not handle battles or video
  cutscenes (use Skip Cutscene).
- Auto Loot on-foot mode presses F on the nearest lootable within the on-foot range;
  it never teleports, so you must walk near loot first.
- Infinite Technique now lets the normal cast/cost request run and restores MP
  afterwards; server-side MP enforcement may still limit repeated casts.
- Auto Puzzle forces completion for Cable, Optical Illusion, Rubik Cube,
  Rotate Pillar, Insertion, Jigsaw and experimental Oracle; some need one move first.
- Auto Choose, Auto Interact, ESP/Combat Stats and Bookmarks are client-side;
  UID editing, auto daily/farm/claim/salvage/mail and per-widget HUD hiding are not included.
- Config schema is version 4; old config.cfg files are reset to defaults.
- Close the running game and relaunch through the updated launcher.exe so the
  new DLL is loaded. An already-injected game keeps using the old DLL.
