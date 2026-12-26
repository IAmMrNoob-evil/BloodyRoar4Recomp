# Makes the game out of your own copy of Bloody Roar 4 (US, SLUS-20795). Install.cmd runs this.
#   1. looks for Visual Studio's C++ compiler, the only program it needs
#   2. copies the files of your disc into game\
#   3. builds the recompiler and translates the game's program to C++, on your PC, from your copy
#   4. builds the game
# Nothing is downloaded: the parts of other projects are in third_party.
# What is done already is skipped, so after an error just run it again.
#
# -Game     your .iso, a folder with the disc's files, or the drive with the disc; asked for when left out
# -Jobs     how many files are compiled at once (default: what your processor and memory can take)
# -Rebuild  translates the game again, for example after changing recomp\config.toml
param([string]$Game = $env:BR4_GAME, [int]$Jobs = 0, [switch]$Rebuild)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$Root = Split-Path -Parent $PSScriptRoot
$Disc = "$Root\game"
$Logs = "$Root\logs"
$Source = "$Root\PS2Recomp"
$Build = "$Source\out\build"
$Release = "$Build\ps2xRuntime\Release"
$Started = [Diagnostics.Stopwatch]::StartNew()

# The one version of the game all of this is made for.
$ElfName = 'SLUS_207.95'
$ElfHash = '6D998E509AA036D8A6B20DC8EDF7A32F499103E45EDDD52626400A6FD155C2CD'


function Step($text) { Write-Host ''; Write-Host "==> $text" -ForegroundColor Cyan }
function Say($text) { Write-Host "    $text" }

# Runs a program with everything it prints in logs\NAME.log, showing only how far it is.
function Run([string]$name, [string]$exe, [string[]]$arguments) {
    $log = "$Logs\$name.log"
    $clock = [Diagnostics.Stopwatch]::StartNew(); $shown = -5; $files = 0
    # Windows PowerShell takes warnings a program prints for errors of its own; only the exit code counts.
    $ErrorActionPreference = 'Continue'
    $writer = New-Object IO.StreamWriter($log, $false, (New-Object Text.UTF8Encoding($false)))
    try {
        & $exe @arguments 2>&1 | ForEach-Object {
            # An empty line of the error output arrives as the name of its type.
            $writer.WriteLine($(if ("$_" -eq 'System.Management.Automation.RemoteException') { '' } else { "$_" }))
            if ("$_" -match '^\s*[\w.\-]+\.(cpp|cc|c|cxx)\s*$') { $files++ }
            if ($clock.Elapsed.TotalSeconds - $shown -ge 2) {
                $shown = $clock.Elapsed.TotalSeconds
                Write-Host -NoNewline ("`r    working... {0} min {1:00} s, {2} files compiled   " -f [int][math]::Floor($clock.Elapsed.TotalMinutes), $clock.Elapsed.Seconds, $files)
            }
        }
        $code = $LASTEXITCODE
    } finally { $writer.Dispose() }
    if ($shown -ge 0) { Write-Host "`r$(' ' * 70)`r" -NoNewline }
    if ($code) {
        Select-String -Path $log -Pattern '(: (fatal )?error |CMake Error|^\s*(fatal|error):)' | ForEach-Object { $_.Line.Trim() } | Select-Object -Unique | Select-Object -First 8 | ForEach-Object { Say $_.Substring(0, [math]::Min(300, $_.Length)) }
        throw "$name did not work (code $code). Everything it said is in $log"
    }
    Say ("{0}: done in {1} min {2:00} s" -f $name, [int][math]::Floor($clock.Elapsed.TotalMinutes), $clock.Elapsed.Seconds)
}

function Test-Program([string]$exe, [string[]]$arguments, [string]$pattern) {
    $ErrorActionPreference = 'Continue'
    try { $said = & $exe @arguments 2>&1 | Out-String } catch { return $null }
    if ($said -match $pattern) { return $Matches[1] }
    return $null
}

function Find-Tools {
    $missing = @()
    $vs = $null
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $vswhere) {
        $vs = & $vswhere -latest -products * -version '[17.0,' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath | Select-Object -First 1
    }
    if ($vs) { Say "C++ compiler: $vs" }
    else { $missing += 'Microsoft''s free C++ compiler. README.md has the command that installs it, under "What you need". If you installed it just now, restart the PC first.' }

    # Visual Studio brings a CMake that knows it, which another one may be too old for.
    $places = @(); if ($vs) { $places += "$vs\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" }
    $places += @(Get-Command cmake -CommandType Application -ErrorAction SilentlyContinue | ForEach-Object Source) + "$env:ProgramFiles\CMake\bin\cmake.exe"
    foreach ($p in $places) {
        if (-not (Test-Path $p)) { continue }
        $v = Test-Program $p @('--version') 'version (\d+\.\d+\.\d+)'
        if ($v -and [version]$v -ge [version]'3.21') { $script:CMake = $p; Say "CMake $v"; break }
    }
    if (-not $script:CMake) { $missing += 'CMake: tick "C++ CMake tools for Windows" in the Visual Studio Installer, or get it from https://cmake.org/download/' }

    if ($missing) {
        Write-Host ''
        Write-Host '    Please install these first, then run Install.cmd again:' -ForegroundColor Yellow
        foreach ($m in $missing) { Write-Host "      - $m" -ForegroundColor Yellow }
        throw "$($missing.Count) program(s) missing"
    }
}

function Test-Elf([string]$file) { (Test-Path -LiteralPath $file) -and (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash -eq $ElfHash }

function Copy-Disc {
    if ((Test-Elf "$Disc\$ElfName") -and (Test-Path "$Disc\.complete")) { Say 'the disc''s files are here already'; return }
    if (-not $Game) {
        Say 'Choose the .iso of your Bloody Roar 4 disc in the window that opens.'
        Add-Type -AssemblyName System.Windows.Forms
        $ask = New-Object Windows.Forms.OpenFileDialog
        $ask.Title = 'Your copy of Bloody Roar 4 (US, SLUS-20795)'
        $ask.Filter = "Disc image or its program (*.iso; $ElfName)|*.iso;$ElfName"
        $top = New-Object Windows.Forms.Form -Property @{ TopMost = $true }
        if ($ask.ShowDialog($top) -ne 'OK') { throw 'no game chosen' }
        $script:Game = $ask.FileName
    }
    if (-not (Test-Path -LiteralPath $Game)) { throw "there is no $Game" }
    $item = Get-Item -LiteralPath $Game
    $mounted = $null
    try {
        if ($item.PSIsContainer) { $from = $item.FullName.TrimEnd('\') }
        elseif ($item.Name -eq $ElfName) { $from = $item.DirectoryName }
        elseif ($item.Extension -eq '.iso') {
            Say 'opening the .iso'
            $mounted = $item.FullName
            $letter = $null
            $volume = Mount-DiskImage -ImagePath $mounted -Access ReadOnly -PassThru | Get-Volume
            if ($volume) { $letter = $volume.DriveLetter }
            if (-not $letter) { throw 'Windows could not open this .iso. Unpack it with 7-Zip and give the folder instead: Install.cmd "C:\that folder"' }
            $from = "${letter}:"
        }
        else { throw 'please give an .iso, or a folder with the disc''s files (a .bin/.cue has to be turned into an .iso first)' }

        $elf = "$from\$ElfName"
        if (-not (Test-Path -LiteralPath $elf)) { throw "this is not the US version of Bloody Roar 4: there is no $ElfName on it. Other versions do not work." }
        if (-not (Test-Elf $elf)) { throw "the $ElfName on it is not the original one (a changed or damaged copy?), and everything here depends on the original." }
        Say 'it is the right version; copying its files (about 1.2 GB)'
        New-Item -ItemType Directory -Force $Disc | Out-Null
        # Saves that lie in an unpacked folder stay there. Files on a disc are read-only, the copies are not.
        & "$env:SystemRoot\System32\robocopy.exe" "$from\." "$Disc" /E /A-:R /XD mc0 mc1 output '$RECYCLE.BIN' 'System Volume Information' /R:1 /W:1 /NFL /NDL /NP "/LOG:$Logs\disc.log" | Out-Null
        if ($LASTEXITCODE -ge 8) { throw "copying the disc's files did not work, see $Logs\disc.log" }
        if (-not (Test-Elf "$Disc\$ElfName")) { throw "the copy of $ElfName is damaged" }
        foreach ($folder in 'FPACK', 'MODULES', 'STR') { if (-not (Test-Path "$Disc\$folder")) { throw "the disc has no $folder folder" } }
        Set-Content "$Disc\.complete" 'copied by tools\install.ps1'
    } finally { if ($mounted) { Dismount-DiskImage -ImagePath $mounted | Out-Null } }
}

function Invoke-Configure {
    New-Item -ItemType Directory -Force "$Source\ps2xRuntime\src\runner" | Out-Null
    Run 'configure' $script:CMake @('-S', $Source, '-B', $Build, '-A', 'x64', '-DPS2X_BUILD_STUDIO=OFF', '-DPS2X_BUILD_TEST=OFF', '-DPS2X_BUILD_ANALYZER=OFF')
}
function Build-Target([string]$target) {
    Run "build-$target" $script:CMake @('--build', $Build, '--config', 'Release', '--target', $target, '--parallel', "$Jobs", '--', '/v:m')
}

# The game's program as C++: made here from the disc's, never part of what is shared.
function Convert-Game {
    $runner = "$Source\ps2xRuntime\src\runner"
    $work = "$Root\recomp\work"
    $made = "$work\.done"
    $now = (@("$Root\recomp\config.toml", "$Root\recomp\map.csv", "$Root\recomp\zz_bloody_roar4_overrides.cpp") | ForEach-Object { (Get-FileHash $_).Hash }) -join ' '
    if (-not $Rebuild -and (Test-Path $made) -and (Get-Content $made -Raw).Trim() -eq $now) { Say 'the game is translated already'; return }
    if (Test-Path $work) { Remove-Item -LiteralPath $work -Recurse -Force }
    New-Item -ItemType Directory -Force "$work\output" | Out-Null
    Copy-Item "$Root\recomp\config.toml", "$Root\recomp\map.csv", "$Disc\$ElfName" $work
    Push-Location $work
    try { Run 'translate' "$Build\ps2xRecomp\Release\ps2_recomp.exe" @('config.toml') } finally { Pop-Location }
    Copy-Item "$Root\recomp\zz_bloody_roar4_overrides.cpp" "$work\output"
    $code = @(Get-ChildItem "$work\output" -Filter *.cpp)
    if ($code.Count -lt 4000) { throw "only $($code.Count) files came out of the recompiler, see $Logs\translate.log" }
    # Only what is different, so that a second time compiles little.
    $names = @{}; $code | ForEach-Object { $names[$_.Name] = 1 }
    Get-ChildItem $runner -Filter *.cpp | Where-Object { -not $names[$_.Name] } | Remove-Item
    foreach ($f in @($code) + @(Get-ChildItem "$work\output" -Filter *.h)) {
        $to = if ($f.Extension -eq '.h') { "$Source\ps2xRuntime\include\$($f.Name)" } else { "$runner\$($f.Name)" }
        if (-not (Test-Path $to) -or (Get-Item $to).Length -ne $f.Length -or [IO.File]::ReadAllText($to) -cne [IO.File]::ReadAllText($f.FullName)) { Copy-Item $f.FullName $to -Force }
    }
    Say "$($code.Count) files"
    Set-Content $made $now
}

function Set-Start {
    # The mods are ready-made in mods\ and start switched off.
    $list = "$Root\mods\mods.ini"
    if ((Test-Path "$Root\mods") -and -not (Test-Path $list)) {
        $names = @(Get-ChildItem "$Root\mods" -Directory | Where-Object { Test-Path "$($_.FullName)\mod.ini" } | ForEach-Object Name | Sort-Object)
        [IO.File]::WriteAllLines($list, [string[]](@('# 1 = load at start, 0 = switched off (changed from the F2 menu''s Mods tab)') + @($names | ForEach-Object { "$_=0" })))
    }
    # The graphics card draws; without this the slow software renderer does.
    if (-not (Test-Path "$Release\ps2x_settings.ini")) { [IO.File]::WriteAllLines("$Release\ps2x_settings.ini", [string[]]@('renderer=vulkan')) }
}

try {
    $Host.UI.RawUI.WindowTitle = 'Bloody Roar 4: installing'
    New-Item -ItemType Directory -Force $Logs | Out-Null
    if ($Root -match '[^\x20-\x7e]') { throw "please move this folder to a place without special letters in its path, such as C:\BR4 (it is in $Root)" }
    if ($Root.Length -gt 90) { throw "the path of this folder is too long for the compiler. Please move it to a short one, such as C:\BR4 (it is in $Root)" }
    if (Get-Process ps2EntryRunner -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$Root\*" }) { throw 'the game is running; close it first' }
    if (-not $Jobs) {
        $memory = [math]::Floor((Get-CimInstance Win32_ComputerSystem).TotalPhysicalMemory / 2.5GB)
        $Jobs = [math]::Max(1, [math]::Min([Environment]::ProcessorCount, $memory))
    }
    # Compiles the many files of one project at the same time, but no more than $Jobs altogether.
    $env:UseMultiToolTask = 'true'; $env:EnforceProcessCountAcrossBuilds = 'true'; $env:CL_MPCount = "$Jobs"
    # No build programs that stay behind: after a cancelled install they would keep their share of that number, and the next one would wait forever.
    $env:MSBUILDDISABLENODEREUSE = '1'

    if (-not (Test-Path "$Root\third_party\pcsx2")) { throw 'the third_party folder is missing. Please download everything again.' }

    Step 'Programs needed'; Find-Tools
    Step 'Your copy of the game'; Copy-Disc
    Step 'Recompiler'; Invoke-Configure; Build-Target 'ps2_recomp'
    Step 'Translating the game to C++'; Convert-Game
    Step 'Building the game (the long part)'; Invoke-Configure; Build-Target 'ps2EntryRunner'
    Set-Start
    Write-Host ''
    Write-Host ("==> Ready after {0} minutes. Start the game with Play.cmd." -f [int]$Started.Elapsed.TotalMinutes) -ForegroundColor Green
    exit 0
} catch {
    Write-Host ''
    Write-Host "It stopped: $($_.Exception.Message)" -ForegroundColor Red
    exit 1
}
