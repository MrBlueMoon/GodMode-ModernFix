$ErrorActionPreference = "Stop"

function Test-SamePath([string]$a, [string]$b) {
    return [string]::Equals([IO.Path]::GetFullPath($a), [IO.Path]::GetFullPath($b), "OrdinalIgnoreCase")
}

# Locate GodMode\bin
$binDir = $null
if (Test-Path (Join-Path $PSScriptRoot "GodMode.exe")) {
    $binDir = $PSScriptRoot
} elseif (Test-Path (Join-Path $PSScriptRoot "bin\GodMode.exe")) {
    $binDir = Join-Path $PSScriptRoot "bin"
} else {
    $inputPath = Read-Host "Enter path to your GodMode\bin folder (or drag it here)"
    $inputPath = $inputPath.Trim('"').Trim()
    if (Test-Path (Join-Path $inputPath "GodMode.exe")) {
        $binDir = $inputPath
    } elseif (Test-Path (Join-Path $inputPath "bin\GodMode.exe")) {
        $binDir = Join-Path $inputPath "bin"
    }
}

if (-not $binDir) {
    Write-Error "Could not find GodMode.exe. Extract this folder into GodMode\bin\ or provide a valid path."
    exit 1
}

Write-Host "`nTarget folder: $binDir" -ForegroundColor Cyan

# Step 1: Install proxy DLL and DXVK files
foreach ($file in @("dinput8.dll", "dxvk.conf", "d3d9.dll")) {
    $src = Join-Path $PSScriptRoot $file
    $dst = Join-Path $binDir $file
    if ((Test-Path $src) -and -not (Test-SamePath $src $dst)) {
        Copy-Item $src $dst -Force
        Write-Host "[OK] Installed $file" -ForegroundColor Green
    } elseif (Test-Path $dst) {
        Write-Host "[OK] $file already in place" -ForegroundColor Green
    }
}

# Step 2: Unlock FPS in game.cfg
$cfgPath = Join-Path $binDir "game.cfg"
if (Test-Path $cfgPath) {
    $cfgBak = "$cfgPath.bak"
    if (-not (Test-Path $cfgBak)) { Copy-Item $cfgPath $cfgBak }
    $cfg = Get-Content $cfgPath -Raw
    if ($cfg -match '(?m)^\s*LockFps\s*=') {
        $cfg = $cfg -replace '(?m)^\s*LockFps\s*=\s*\S+', '  LockFps = 0'
    } else {
        $cfg = $cfg -replace '(Video\s*=\s*\{)', "`$1`r`n  LockFps = 0"
    }
    Set-Content -Path $cfgPath -Value $cfg -Encoding ASCII -NoNewline
    Write-Host "[OK] Set LockFps = 0 in game.cfg" -ForegroundColor Green
} else {
    Write-Host "[WARN] game.cfg not found yet. Launch the game once, then re-run Apply_Fix.bat to unlock FPS." -ForegroundColor Yellow
}

# Step 3: Check for Steamless output and apply 4GB Large Address Aware
$exePath = Join-Path $binDir "GodMode.exe"
$exeBak  = Join-Path $binDir "GodMode.exe.bak"
if (-not (Test-Path $exeBak)) {
    Copy-Item $exePath $exeBak
    Write-Host "[OK] Backed up original GodMode.exe -> GodMode.exe.bak" -ForegroundColor Green
}

foreach ($cand in @("GodMode.exe.unpacked.exe", "GodMode.exe.bak.unpacked.exe")) {
    $candPath = Join-Path $binDir $cand
    if (Test-Path $candPath) {
        Copy-Item $candPath $exePath -Force
        Write-Host "[OK] Replaced GodMode.exe with Steamless output ($cand)" -ForegroundColor Green
        break
    }
}

[IO.File]::SetAttributes($exePath, [IO.FileAttributes]::Normal)
$bytes = [IO.File]::ReadAllBytes($exePath)
$peOff = [BitConverter]::ToInt32($bytes, 0x3C)
if ([BitConverter]::ToUInt32($bytes, $peOff) -ne 0x00004550) {
    Write-Error "Invalid PE header in GodMode.exe."
    exit 1
}

$numSec  = [BitConverter]::ToUInt16($bytes, $peOff + 6)
$optSize = [BitConverter]::ToUInt16($bytes, $peOff + 20)
$secOff  = $peOff + 24 + $optSize
$isSteamStub = $false
for ($i = 0; $i -lt $numSec; $i++) {
    $secName = [Text.Encoding]::ASCII.GetString($bytes, $secOff + ($i * 40), 8).TrimEnd([char]0)
    if ($secName -eq ".bind") { $isSteamStub = $true; break }
}

if ($isSteamStub) {
    Write-Host "`n[INFO] GodMode.exe is still SteamStub-packed (.bind section detected)." -ForegroundColor Yellow
    Write-Host "       Skipped 4GB LAA patch to avoid Steam Error 3:0000065432." -ForegroundColor Yellow
    Write-Host "       - Startup CPU fix + FPS unlock are ACTIVE (playable on Low textures)." -ForegroundColor Yellow
    Write-Host "       - For Medium/High textures: unwrap GodMode.exe with Steamless, then re-run Apply_Fix.bat." -ForegroundColor Cyan
} else {
    $charOff = $peOff + 22
    $chars   = [BitConverter]::ToUInt16($bytes, $charOff)
    if (($chars -band 0x0020) -ne 0) {
        Write-Host "[OK] GodMode.exe is already 4GB Large Address Aware." -ForegroundColor Green
    } else {
        $newChars = [uint16]($chars -bor 0x0020)
        $cb = [BitConverter]::GetBytes($newChars)
        $bytes[$charOff]     = $cb[0]
        $bytes[$charOff + 1] = $cb[1]
        $chkOff = $peOff + 24 + 64
        $bytes[$chkOff] = 0; $bytes[$chkOff + 1] = 0; $bytes[$chkOff + 2] = 0; $bytes[$chkOff + 3] = 0
        [IO.File]::WriteAllBytes($exePath, $bytes)
        Write-Host "[OK] Enabled 4GB Large Address Aware on GodMode.exe (Medium & High textures unlocked)." -ForegroundColor Green
    }
}

Write-Host "`nDone! Launch God Mode through Steam." -ForegroundColor Cyan
