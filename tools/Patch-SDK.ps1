[CmdletBinding()]
param(
    [string]$SdkRoot = ""
)

$ErrorActionPreference = "Stop"
$ProjectRoot = Split-Path -Parent $PSScriptRoot

if (-not $SdkRoot) {
    $SdkRoot = Join-Path $ProjectRoot "include\global\unitysdk"
}

$ObjectHeader = Join-Path $SdkRoot "System\Object.h"

if (-not (Test-Path -LiteralPath $ObjectHeader)) {
    throw "Could not find System.Object header at $ObjectHeader."
}

$Text = [System.IO.File]::ReadAllText($ObjectHeader)
$Marker = "Pipsi-HSR object header"

if ($Text.Contains($Marker)) {
    Write-Host "SDK object layout already patched."
    exit 0
}

$Pattern = '(class Object\s*\r?\n\s*\{\s*\r?\n\s*public:)'

if (-not [regex]::IsMatch($Text, $Pattern)) {
    throw "Could not locate the System.Object class declaration in $ObjectHeader."
}

$Replacement = @"
`$1
		// ${Marker}: managed reference objects begin with a 16-byte IL2CPP header
		// (klass and monitor). AnimeSDK's generated field offsets include those
		// bytes, so model the header explicitly to keep every field aligned.
		void* PipsiObjectHeader[2];
"@

$Patched = [regex]::Replace($Text, $Pattern, $Replacement, 1)
[System.IO.File]::WriteAllText($ObjectHeader, $Patched, (New-Object System.Text.UTF8Encoding($false)))
Write-Host "Patched SDK object layout: $ObjectHeader"
