[CmdletBinding()]
param(
    [string]$GameDir = "",
    [string]$SdkRepository = "https://github.com/djdoolky76/AnimeSDK.git",
    [string]$SdkBranch = "honkai-star-rail",
    [string]$GitPath = "",
    [switch]$CheckOnly,
    [switch]$NoBuild,
    [switch]$Force
)

$ErrorActionPreference = "Continue"
$ProjectRoot = Split-Path -Parent $PSScriptRoot
$SdkDir = Join-Path $ProjectRoot "include\global"
$VersionHeader = Join-Path $ProjectRoot "sdk_version.h"
$SolutionPath = Join-Path $ProjectRoot "Pipsi-HSR.sln"

function Find-Git {
    if ($GitPath -and (Test-Path -LiteralPath $GitPath)) {
        return $GitPath
    }

    $Command = Get-Command git -ErrorAction SilentlyContinue
    if ($Command) {
        return $Command.Source
    }

    $Candidates = @(
        (Join-Path $env:ProgramFiles "Git\cmd\git.exe"),
        (Join-Path ${env:ProgramFiles(x86)} "Git\cmd\git.exe"),
        (Join-Path $env:LOCALAPPDATA "Programs\Git\cmd\git.exe")
    )

    foreach ($Candidate in $Candidates) {
        if ($Candidate -and (Test-Path -LiteralPath $Candidate)) {
            return $Candidate
        }
    }

    throw "Git was not found. Install Git or pass -GitPath."
}

function Read-SdkVersion([string]$Directory, [string]$Ref = "HEAD") {
    if (-not (Test-Path -LiteralPath (Join-Path $Directory ".git"))) {
        return $null
    }

    $Subject = & $script:Git -c http.sslBackend=openssl -C $Directory log -1 --format=%s $Ref 2>$null

    if ($Subject -and ($Subject -match "(\d+\.\d+\.\d+)")) {
        return $Matches[1]
    }

    return $null
}

function Read-ConfigVersion([string]$IniPath) {
    if (-not (Test-Path -LiteralPath $IniPath)) {
        return $null
    }

    foreach ($Line in Get-Content -LiteralPath $IniPath -ErrorAction SilentlyContinue) {
        if ($Line -match "^\s*game_version\s*=\s*([0-9]+(?:\.[0-9]+)+)") {
            return $Matches[1]
        }
    }

    return $null
}

function Get-GameVersion {
    if ($GameDir) {
        $Version = Read-ConfigVersion (Join-Path $GameDir "config.ini")

        if ($Version) {
            return $Version
        }

        throw "Could not read game_version from $GameDir\config.ini."
    }

    $UninstallKeys = @(
        "HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\*",
        "HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\*",
        "HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\*"
    )

    $Entry = Get-ItemProperty $UninstallKeys -ErrorAction SilentlyContinue |
        Where-Object { $_.DisplayName -match "^Honkai:? Star Rail$" } |
        Select-Object -First 1

    if ($Entry -and $Entry.DisplayVersion) {
        return [string]$Entry.DisplayVersion
    }

    throw "Honkai: Star Rail was not found in the Windows uninstall registry. Pass -GameDir."
}

function Find-MsBuild {
    $Command = Get-Command msbuild -ErrorAction SilentlyContinue

    if ($Command) {
        return $Command.Source
    }

    $VsWhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"

    if (Test-Path -LiteralPath $VsWhere) {
        $MsBuild = & $VsWhere -latest -products * -requires Microsoft.Component.MSBuild -find "MSBuild\**\Bin\MSBuild.exe" |
            Select-Object -First 1

        if ($MsBuild -and (Test-Path -LiteralPath $MsBuild)) {
            return $MsBuild
        }
    }

    return $null
}

$Git = Find-Git
$GameVersion = Get-GameVersion
$CurrentSdkVersion = Read-SdkVersion $SdkDir

Write-Host "Game version:  $GameVersion"
Write-Host "Current SDK:   $(if ($CurrentSdkVersion) { $CurrentSdkVersion } else { 'not installed' })"

if ($CheckOnly) {
    $TempDir = Join-Path $ProjectRoot (".sdk-check-" + [Guid]::NewGuid().ToString("N"))
    try {
        & $Git -c http.sslBackend=openssl clone --depth 1 --branch $SdkBranch $SdkRepository $TempDir 2>$null | Out-Null

        if ($LASTEXITCODE -ne 0) {
            throw "Failed to fetch the latest SDK for the version check."
        }

        $RemoteVersion = Read-SdkVersion $TempDir
        $RemoteCommit = (& $Git -c http.sslBackend=openssl -C $TempDir rev-parse HEAD).Trim()
        $CurrentCommit = ""

        if (Test-Path -LiteralPath (Join-Path $SdkDir ".git")) {
            $CurrentCommit = (& $Git -c http.sslBackend=openssl -C $SdkDir rev-parse HEAD).Trim()
        }

        Write-Host "Latest SDK:    $(if ($RemoteVersion) { $RemoteVersion } else { 'unknown' })"

        if ($RemoteVersion -eq $GameVersion -and $CurrentSdkVersion -eq $GameVersion) {
            if ($CurrentCommit -and $CurrentCommit -eq $RemoteCommit) {
                Write-Host "Status: compatible and up to date."
            } else {
                Write-Host "Status: an SDK update for this game version is available."
            }
        } elseif ($RemoteVersion -eq $GameVersion) {
            Write-Host "Status: an SDK update for this game version is available."
        } else {
            Write-Host "Status: the latest SDK does not match the installed game version yet."
        }
    } finally {
        if (Test-Path -LiteralPath $TempDir) {
            Remove-Item -LiteralPath $TempDir -Recurse -Force -ErrorAction SilentlyContinue
        }
    }

    exit 0
}

$DidClone = $false
$SdkRef = "FETCH_HEAD"

if (-not (Test-Path -LiteralPath (Join-Path $SdkDir ".git"))) {
    if (Test-Path -LiteralPath $SdkDir) {
        throw "$SdkDir exists but is not a git checkout. Move it aside or clone AnimeSDK there first."
    }

    New-Item -ItemType Directory -Path (Split-Path -Parent $SdkDir) -Force | Out-Null
    & $Git -c http.sslBackend=openssl clone --depth 1 --branch $SdkBranch $SdkRepository $SdkDir

    if ($LASTEXITCODE -ne 0) {
        throw "Failed to clone AnimeSDK from $SdkRepository."
    }

    $DidClone = $true
    $SdkRef = "HEAD"
} else {
    & $Git -c http.sslBackend=openssl -C $SdkDir fetch --depth 1 --force $SdkRepository $SdkBranch

    if ($LASTEXITCODE -ne 0) {
        throw "Failed to fetch AnimeSDK from $SdkRepository."
    }
}

$RemoteVersion = Read-SdkVersion $SdkDir $SdkRef

if (-not $RemoteVersion) {
    $Subject = & $Git -c http.sslBackend=openssl -C $SdkDir log -1 --format=%s $SdkRef 2>$null

    if ($Subject -and ($Subject -match "(\d+\.\d+\.\d+)")) {
        $RemoteVersion = $Matches[1]
    }
}

if (-not $RemoteVersion) {
    throw "Could not determine the SDK version from its latest commit message."
}

Write-Host "Latest SDK:    $RemoteVersion"

if ($RemoteVersion -ne $GameVersion -and -not $Force) {
    if ($DidClone) {
        Remove-Item -LiteralPath $SdkDir -Recurse -Force -ErrorAction SilentlyContinue
    }

    throw "Latest SDK ($RemoteVersion) does not match the installed game ($GameVersion). Refusing to update headers. Use -Force to override."
}

if (-not $DidClone) {
    & $Git -c http.sslBackend=openssl -C $SdkDir reset --hard FETCH_HEAD

    if ($LASTEXITCODE -ne 0) {
        throw "Failed to check out the updated SDK."
    }
}

$Commit = (& $Git -c http.sslBackend=openssl -C $SdkDir rev-parse HEAD).Trim()

if ($LASTEXITCODE -ne 0 -or -not $Commit) {
    throw "Could not read the updated SDK commit."
}

@(
    "#pragma once"
    ""
    "#define PIPSI_SDK_VERSION `"$RemoteVersion`""
    "#define PIPSI_SDK_COMMIT `"$Commit`""
) | Set-Content -LiteralPath $VersionHeader -Encoding Ascii

Write-Host "SDK updated to $RemoteVersion ($Commit)."

& powershell.exe -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot "Patch-SDK.ps1") -SdkRoot (Join-Path $SdkDir "unitysdk")

if ($LASTEXITCODE -ne 0) {
    throw "Failed to apply the SDK object-layout compatibility patch."
}

if ($NoBuild) {
    exit 0
}

$MsBuild = Find-MsBuild

if (-not $MsBuild) {
    $MinGwBuild = Join-Path $PSScriptRoot "Build-Release.ps1"

    if (Test-Path -LiteralPath $MinGwBuild) {
        Write-Host "MSBuild was not found. Building with LLVM-MinGW..."
        & $MinGwBuild

        if ($LASTEXITCODE -ne 0) {
            throw "LLVM-MinGW build failed with exit code $LASTEXITCODE."
        }

        exit 0
    }

    Write-Warning "MSBuild was not found. The SDK is updated, but rebuild the DLL in Visual Studio before injecting it."
    exit 2
}

& $MsBuild $SolutionPath /m /p:Configuration=Release /p:Platform=x64

if ($LASTEXITCODE -ne 0) {
    throw "MSBuild failed with exit code $LASTEXITCODE."
}

$Dll = @()

foreach ($OutputDir in @(
    (Join-Path $ProjectRoot "x64\Release"),
    (Join-Path $ProjectRoot "Release"),
    (Join-Path $ProjectRoot "x64")
)) {
    if (Test-Path -LiteralPath $OutputDir) {
        $Dll += Get-ChildItem -LiteralPath $OutputDir -Filter "Pipsi-HSR.dll" -Recurse -ErrorAction SilentlyContinue
    }
}

$Dll = $Dll | Sort-Object LastWriteTime -Descending | Select-Object -First 1

if ($Dll) {
    Write-Host "Built DLL: $($Dll.FullName)"
} else {
    Write-Host "Build completed. Check the Release\x64 output folder for Pipsi-HSR.dll."
}
