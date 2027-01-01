[CmdletBinding()]
param(
    [string]$ClangPath = "",
    [string]$OutputDir = "",
    [string]$BuildDir = ""
)

$ErrorActionPreference = "Continue"
$ProjectRoot = Split-Path -Parent $PSScriptRoot

if (-not $OutputDir) {
    $OutputDir = Join-Path $ProjectRoot "dist"
}

if (-not $BuildDir) {
    $BuildDir = Join-Path $ProjectRoot "bld\mingw"
}

function Find-Clang {
    if ($ClangPath) {
        if (Test-Path -LiteralPath $ClangPath -PathType Container) {
            $Candidate = Join-Path $ClangPath "clang++.exe"
            if (Test-Path -LiteralPath $Candidate) {
                return $Candidate
            }
        } elseif (Test-Path -LiteralPath $ClangPath) {
            return $ClangPath
        }

        throw "The specified ClangPath does not contain clang++.exe."
    }

    $Command = Get-Command clang++ -ErrorAction SilentlyContinue
    if ($Command) {
        return $Command.Source
    }

    $Packages = Join-Path $env:LOCALAPPDATA "Microsoft\WinGet\Packages"
    if (Test-Path -LiteralPath $Packages) {
        foreach ($Package in (Get-ChildItem -LiteralPath $Packages -Directory -Filter "MartinStorsjo.LLVM-MinGW.UCRT_*" -ErrorAction SilentlyContinue)) {
            $Candidate = Get-ChildItem -LiteralPath $Package.FullName -Recurse -Filter "clang++.exe" -ErrorAction SilentlyContinue |
                Select-Object -First 1

            if ($Candidate) {
                return $Candidate.FullName
            }
        }
    }

    throw "clang++ was not found. Install it with: winget install --id MartinStorsjo.LLVM-MinGW.UCRT --scope user"
}

function Prepare-SdkView([string]$Destination) {
    $SdkRoot = Join-Path $ProjectRoot "include\global\unitysdk"
    $ProjectFiles = Get-ChildItem -LiteralPath $ProjectRoot -File -ErrorAction SilentlyContinue |
        Where-Object { $_.Extension -eq ".cpp" -or $_.Extension -eq ".h" }
    $Roots = New-Object System.Collections.Generic.HashSet[string]

    foreach ($File in $ProjectFiles) {
        $Text = [System.IO.File]::ReadAllText($File.FullName)

        foreach ($Match in [regex]::Matches($Text, '#include\s+"unitysdk/([^"]+)"')) {
            [void]$Roots.Add($Match.Groups[1].Value)
        }
    }

    if (Test-Path -LiteralPath $Destination) {
        Remove-Item -LiteralPath $Destination -Recurse -Force
    }

    New-Item -ItemType Directory -Path $Destination -Force | Out-Null
    $Queue = New-Object System.Collections.Generic.Queue[string]
    $Seen = New-Object System.Collections.Generic.HashSet[string]

    foreach ($Root in $Roots) {
        $Queue.Enqueue($Root)
    }

    while ($Queue.Count -gt 0) {
        $Relative = $Queue.Dequeue()

        if (-not $Seen.Add($Relative)) {
            continue
        }

        $Source = Join-Path $SdkRoot ($Relative -replace "/", "\")

        if (-not (Test-Path -LiteralPath $Source)) {
            throw "SDK header not found: $Relative. Run tools\Update-SDK.ps1 first."
        }

        $Text = [System.IO.File]::ReadAllText($Source)
        $Text = $Text.Replace("alignas(4)", "")
        $Target = Join-Path $Destination ($Relative -replace "/", "\")
        $TargetDirectory = Split-Path -Parent $Target

        if (-not (Test-Path -LiteralPath $TargetDirectory)) {
            New-Item -ItemType Directory -Path $TargetDirectory -Force | Out-Null
        }

        [System.IO.File]::WriteAllText($Target, $Text, (New-Object System.Text.UTF8Encoding($false)))

        foreach ($Match in [regex]::Matches($Text, '#include\s+"unitysdk/([^"]+)"')) {
            $Include = $Match.Groups[1].Value

            if (-not $Seen.Contains($Include)) {
                $Queue.Enqueue($Include)
            }
        }
    }

    Write-Host "Prepared MinGW SDK view: $($Seen.Count) headers."
}

$Clang = Find-Clang
$ProjectDir = $ProjectRoot
$MinHookDir = Join-Path $ProjectDir "vendor\minhook"
$MinHookInclude = Join-Path $MinHookDir "include"

Write-Host "Compiler: $Clang"
New-Item -ItemType Directory -Path $BuildDir -Force | Out-Null
New-Item -ItemType Directory -Path $OutputDir -Force | Out-Null

$SdkView = Join-Path $BuildDir "sdk"
Prepare-SdkView (Join-Path $SdkView "unitysdk")

& powershell.exe -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot "Patch-SDK.ps1") -SdkRoot (Join-Path $SdkView "unitysdk")

if ($LASTEXITCODE -ne 0) {
    throw "Failed to apply the SDK object-layout compatibility patch."
}

$DllSources = Get-ChildItem -LiteralPath $ProjectDir -Filter "*.cpp" |
    Where-Object { $_.Name -ne "launcher.cpp" } |
    ForEach-Object { $_.FullName }

$MinHookSources = @(
    (Join-Path $MinHookDir "src\buffer.c"),
    (Join-Path $MinHookDir "src\hook.c"),
    (Join-Path $MinHookDir "src\trampoline.c"),
    (Join-Path $MinHookDir "src\hde\hde64.c")
)

$CommonFlags = @(
    "-std=c++20",
    "-O2",
    "-DNDEBUG",
    "-DWIN32",
    "-D_WIN32_WINNT=0x0A00",
    "-DUNICODE",
    "-D_UNICODE",
    "-fms-extensions",
    "-Wno-unknown-pragmas",
    "-Wno-deprecated",
    "-Wno-deprecated-declarations",
    "-Wno-extra-qualification",
    "-Wno-implicitly-unsigned-literal",
    "-static",
    "-static-libgcc",
    "-static-libstdc++"
)

$DllOutput = Join-Path $OutputDir "Pipsi-HSR.dll"
$DllArguments = @(
    $CommonFlags
    "-I$SdkView"
    "-I$ProjectDir"
    "-I$MinHookInclude"
    "-shared"
    "-o"
    $DllOutput
    $DllSources
    $MinHookSources
    "-ld3d11"
    "-ldxgi"
    "-ld3dcompiler"
    "-luser32"
    "-lgdi32"
    "-lshell32"
    "-lole32"
    "-ladvapi32"
    "-lpsapi"
    "-lntdll"
    "-lwinmm"
    "-limm32"
    "-ldwmapi"
    "-luxtheme"
)

Write-Host "Building Pipsi-HSR.dll..."
& $Clang @DllArguments

if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath $DllOutput)) {
    throw "DLL build failed."
}

$LauncherSource = Join-Path $ProjectDir "launcher.cpp"
$LauncherOutput = Join-Path $OutputDir "launcher.exe"
$LauncherArguments = @(
    $CommonFlags
    "-municode"
    "-o"
    $LauncherOutput
    $LauncherSource
    "-ladvapi32"
    "-lcomdlg32"
    "-luser32"
    "-lshell32"
)

Write-Host "Building launcher.exe..."
& $Clang @LauncherArguments

if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath $LauncherOutput)) {
    throw "Launcher build failed."
}

$Version = "unknown"
$VersionHeader = Join-Path $ProjectDir "sdk_version.h"

if (Test-Path -LiteralPath $VersionHeader) {
    $VersionText = Get-Content -LiteralPath $VersionHeader -Raw
    if ($VersionText -match 'PIPSI_SDK_VERSION\s+"([^"]+)"') {
        $Version = $Matches[1]
    }
}

@(
    "Pipsi-HSR"
    "SDK version: $Version"
    "Credit: Endorfinn-Lab"
    ""
    "Run launcher.exe to start Honkai: Star Rail and inject Pipsi-HSR.dll."
    "Keep launcher.exe and Pipsi-HSR.dll in the same folder."
    "Close StarRail.exe before running the launcher."
    "The launcher requests administrator rights automatically (approve the UAC prompt)."
    "Press INSERT in game to open the cheat menu (menu defaults to 1.0x scale)."
    "Diagnostics: %TEMP%\Pipsi-HSR.log"
    ""
    "Features in this build"
    "- Home: dashboard with active-feature count, quick toggles, quick tab jump, active list,"
    "  risk legend, and a red PANIC - Disable All Features button."
    "- Adventure: Auto Loot (hotkey toggle, Collect All continuous/no-return, on-foot mode"
    "  up to 20 m without teleport), Auto Interact (F), Auto Puzzle (Cable/Optical/Rubik/"
    "  Rotate Pillar/Insertion/Jigsaw/Oracle), Auto Dialogue + Auto Choose, experimental"
    "  Auto Skip Dialogue/Performance, Remove Skip Confirmation, Vacuum Monster, Infinite"
    "  Technique, Peeking, Phone Chat (instant typing by default + auto-reply delay),"
    "  Skip Cutscene."
    "- Battle: Battle Speed Changer (presets + BattleNew simulation speed), Damage Multiplier"
    "  (HIGH risk; real team damage), Combat Stats / Damage Meter (character names + DPS"
    "  graph), Unlock Auto Battle (optional AI ultimate flags), Dumb Enemies, Crit Indicator"
    "  (placeholder)."
    "- Movement: Global Speed Changer (one global Speed slider), Noclip, Free Camera, FOV"
    "  Changer, Teleport Bookmarks, Teleport to Marked Quest."
    "- Visuals: ESP/Markers + tracker + optional lines to markers, Hide UI + Hide HUD,"
    "  FPS Indicator + graph, FPS Unlocker."
    "- Misc: Config + 3 profile slots, Menu Settings + Hotkeys overview, Log Viewer,"
    "  Version & Updates, Credits (Endorfinn-Lab)."
    ""
    "Notes"
    "- Auto Quest has been removed."
    "- Toggle hotkeys default to NONE. Assign a key in the menu or use the Reset button."
    "- Panic Key defaults to F12: instantly turns off all feature toggles; settings,"
    "  hotkeys and speed values are kept. Menu Settings -> Panic Key can change it."
    "- Remove Skip Confirmation, Infinite Technique, Dumb Enemies and Unlock Auto Battle"
    "  (and Auto Skip Dialogue/Performance) are checkbox-only (no hotkey/toggle mode)."
    "  Auto Loot and Damage Multiplier now have hotkey/toggle buttons."
    "- Every feature panel has a LOW / MEDIUM / HIGH risk badge (hover for details)."
    "  HIGH-risk features: Damage Multiplier, Auto Choose, Auto Skip Dialogue/Performance."
    "- Global Speed Changer is one global slider again: walking, world simulation,"
    "  Time.timeScale and UIManager.Tick all follow it (0.1x-50x, presets 1x/2x/5x/10x/20x)."
    "- Auto Skip Dialogue/Performance is experimental: it sends the GMSkipTalkPart"
    "  notification and fires Force_Story_End, respects the game's skip permission"
    "  (Always, or AfterSeen once seen; never force-ends Never/unseen segments), pauses"
    "  on choices, and can affect quest progression. It does not handle battles or video"
    "  cutscenes (use Skip Cutscene)."
    "- Auto Loot on-foot mode presses F on the nearest lootable within the on-foot range;"
    "  it never teleports, so you must walk near loot first. Range is now 1-20 m (default 6 m)."
    "- Phone Chat: Skip Chat Delay is enabled by default (instant typing); Auto Reply's"
    "  retry delay slider defaults to 0.15 s (0.05-3.00 s, lower = faster)."
    "- ESP has a new 'Lines to markers' checkbox (tracer lines from bottom-center)."
    "- Skin Unlocker has been removed."
    "- Damage Multiplier: multiplies real damage dealt by your team (not just the displayed"
    "  number) and writes the scaled value back to the damage info so HP loss, finish/kill"
    "  processing and battle stats stay consistent. Covers DamageByAttackProperty +"
    "  ProcessStoredDamage; LoseHP/LoseHPByRatio/AfterPropertyChanged are not covered, and"
    "  post-original scaling can bypass non-lethal/boss-phase clamps. HIGH RISK: may break"
    "  battle balance or be rejected/detected by server checks; start small. Not tested in-game."
    "- Menu is reorganized into Home / Adventure / Battle / Movement / Visuals / Misc;"
    "  the Search box now searches all tabs; sidebar shows active counts."
    "- Infinite Technique now lets the normal cast/cost request run and restores MP"
    "  afterwards; server-side MP enforcement may still limit repeated casts."
    "- Auto Puzzle forces completion for Cable, Optical Illusion, Rubik Cube,"
    "  Rotate Pillar, Insertion, Jigsaw and experimental Oracle; some need one move first."
    "- Auto Choose, Auto Interact, ESP/Combat Stats and Bookmarks are client-side;"
    "  UID editing, auto daily/farm/claim/salvage/mail and per-widget HUD hiding are not included."
    "- Config schema is version 5; old config.cfg files are reset to defaults."
    "- Close the running game and relaunch through the updated launcher.exe so the"
    "  new DLL is loaded. An already-injected game keeps using the old DLL."
) | Set-Content -LiteralPath (Join-Path $OutputDir "README.txt") -Encoding Ascii

Write-Host ""
Write-Host "Build complete:"
Get-Item -LiteralPath $DllOutput, $LauncherOutput | ForEach-Object {
    $Hash = (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash
    Write-Host ("  {0} ({1:N0} bytes) SHA256 {2}" -f $_.FullName, $_.Length, $Hash)
}
