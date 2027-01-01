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
- Home: dashboard with active-feature count, quick toggles, quick tab jump, active list,
  risk legend, and a red PANIC - Disable All Features button.
- Adventure: Auto Loot (hotkey toggle, Collect All continuous/no-return, on-foot mode
  up to 20 m without teleport), Auto Interact (F), Auto Puzzle (Cable/Optical/Rubik/
  Rotate Pillar/Insertion/Jigsaw/Oracle), Auto Dialogue + Auto Choose, experimental
  Auto Skip Dialogue/Performance, Remove Skip Confirmation, Vacuum Monster, Infinite
  Technique, Peeking, Phone Chat (instant typing by default + auto-reply delay),
  Skip Cutscene.
- Battle: Battle Speed Changer (presets + BattleNew simulation speed), Damage Multiplier
  (HIGH risk; real team damage), Combat Stats / Damage Meter (character names + DPS
  graph), Unlock Auto Battle (optional AI ultimate flags), Dumb Enemies, Crit Indicator
  (placeholder).
- Movement: Global Speed Changer (one global Speed slider), Noclip, Free Camera, FOV
  Changer, Teleport Bookmarks, Teleport to Marked Quest.
- Visuals: ESP/Markers + tracker + optional lines to markers, Hide UI + Hide HUD,
  FPS Indicator + graph, FPS Unlocker.
- Misc: Config + 3 profile slots, Menu Settings + Hotkeys overview, Log Viewer,
  Version & Updates, Credits (Endorfinn-Lab).

Notes
- Auto Quest has been removed.
- Toggle hotkeys default to NONE. Assign a key in the menu or use the Reset button.
- Panic Key defaults to F12: instantly turns off all feature toggles; settings,
  hotkeys and speed values are kept. Menu Settings -> Panic Key can change it.
- Remove Skip Confirmation, Infinite Technique, Dumb Enemies and Unlock Auto Battle
  (and Auto Skip Dialogue/Performance) are checkbox-only (no hotkey/toggle mode).
  Auto Loot and Damage Multiplier now have hotkey/toggle buttons.
- Every feature panel has a LOW / MEDIUM / HIGH risk badge (hover for details).
  HIGH-risk features: Damage Multiplier, Auto Choose, Auto Skip Dialogue/Performance.
- Global Speed Changer is one global slider again: walking, world simulation,
  Time.timeScale and UIManager.Tick all follow it (0.1x-50x, presets 1x/2x/5x/10x/20x).
- Auto Skip Dialogue/Performance is experimental: it sends the GMSkipTalkPart
  notification and fires Force_Story_End, respects the game's skip permission
  (Always, or AfterSeen once seen; never force-ends Never/unseen segments), pauses
  on choices, and can affect quest progression. It does not handle battles or video
  cutscenes (use Skip Cutscene).
- Auto Loot on-foot mode presses F on the nearest lootable within the on-foot range;
  it never teleports, so you must walk near loot first. Range is now 1-20 m (default 6 m).
- Phone Chat: Skip Chat Delay is enabled by default (instant typing); Auto Reply's
  retry delay slider defaults to 0.15 s (0.05-3.00 s, lower = faster).
- ESP has a new 'Lines to markers' checkbox (tracer lines from bottom-center).
- Skin Unlocker has been removed.
- Damage Multiplier: multiplies real damage dealt by your team (not just the displayed
  number) and writes the scaled value back to the damage info so HP loss, finish/kill
  processing and battle stats stay consistent. Covers DamageByAttackProperty +
  ProcessStoredDamage; LoseHP/LoseHPByRatio/AfterPropertyChanged are not covered, and
  post-original scaling can bypass non-lethal/boss-phase clamps. HIGH RISK: may break
  battle balance or be rejected/detected by server checks; start small. Not tested in-game.
- Menu is reorganized into Home / Adventure / Battle / Movement / Visuals / Misc;
  the Search box now searches all tabs; sidebar shows active counts.
- Infinite Technique now lets the normal cast/cost request run and restores MP
  afterwards; server-side MP enforcement may still limit repeated casts.
- Auto Puzzle forces completion for Cable, Optical Illusion, Rubik Cube,
  Rotate Pillar, Insertion, Jigsaw and experimental Oracle; some need one move first.
- Auto Choose, Auto Interact, ESP/Combat Stats and Bookmarks are client-side;
  UID editing, auto daily/farm/claim/salvage/mail and per-widget HUD hiding are not included.
- Config schema is version 5; old config.cfg files are reset to defaults.
- Close the running game and relaunch through the updated launcher.exe so the
  new DLL is loaded. An already-injected game keeps using the old DLL.
