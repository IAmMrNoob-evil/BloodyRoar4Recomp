@echo off
rem Windows runs the next line, which runs the rest of this file with PowerShell. One line, because an update can replace this file.
set "BR4_UPDATE_FILE=%~f0" & set "BR4_UPDATE_ROOT=%~dp0" & powershell -NoProfile -ExecutionPolicy Bypass -Command "& ([scriptblock]::Create(([IO.File]::ReadAllText($env:BR4_UPDATE_FILE) -split '(?m)^:: PowerShell.*$', 2)[1]))" & pause & exit /b

:: PowerShell from here on.
# Gets the newest version from GitHub and builds what is new. This is one file on purpose: put it into the folder with
# Install.cmd, also into an older version that came without it, and double-click it. It needs Git.
#   1. looks what is new; a folder that came as a ZIP is connected to GitHub first, its files stay as they are
#   2. changes only the files that are different, so that the compiler leaves the rest alone
#   3. runs tools\install.ps1, which builds what the changed files are used in
# The game, saves, settings, your own mods and what is built are not part of it and stay. When you changed a file that the
# new version changes too, nothing is updated and it says which one.
#
# To update from another copy of the repository, set BR4_UPDATE_FROM to its address or folder.
$From = if ($env:BR4_UPDATE_FROM) { $env:BR4_UPDATE_FROM } else { 'https://github.com/IAmMrNoob-evil/BloodyRoar4Recomp.git' }
$Branch = 'main'
$ErrorActionPreference = 'Stop'
$Root = $env:BR4_UPDATE_ROOT.TrimEnd('\')
$Unfinished = "$Root\logs\.update" # there from an update until its build worked

function Step($text) { Write-Host ''; Write-Host "==> $text" -ForegroundColor Cyan }
function Say($text) { Write-Host "    $text" }

function Find-Git {
    $places = @(Get-Command git -CommandType Application -ErrorAction SilentlyContinue | ForEach-Object Source)
    $places += "$env:ProgramFiles\Git\cmd\git.exe", "$env:LOCALAPPDATA\Programs\Git\cmd\git.exe"
    $places | Where-Object { Test-Path $_ } | Select-Object -First 1
}

# Runs Git in this folder. Gives back its lines; $script:Code is 0 when it worked, $script:Said has its messages.
function Git {
    # Windows PowerShell takes everything on the error output for an error; only the exit code counts.
    $ErrorActionPreference = 'Continue'
    $all = & $script:GitExe -C $Root -c "safe.directory=$($Root.Replace('\', '/'))" -c core.longpaths=true -c core.quotepath=false @args 2>&1
    $script:Code = $LASTEXITCODE
    $script:Said = @($all | Where-Object { $_ -is [Management.Automation.ErrorRecord] } | ForEach-Object { "$_".Trim() } | Where-Object { $_ -and $_ -ne 'System.Management.Automation.RemoteException' }) # an empty line
    @($all | Where-Object { $_ -isnot [Management.Automation.ErrorRecord] } | ForEach-Object { "$_" })
}
function Assert-Git([string]$what) { if ($script:Code) { throw "$what did not work: $($script:Said -join ' ')" } }

function Get-New {
    $null = Git fetch -q --no-tags $From $Branch
    if ($script:Code) { throw "the download did not work. Check the internet connection and try again. Git says: $($script:Said -join ' ')" }
}

function Show-List([string[]]$lines, [int]$most) {
    $lines | Select-Object -First $most | ForEach-Object { Say "  - $_" }
    if ($lines.Count -gt $most) { Say "  and $($lines.Count - $most) more" }
}

# A folder from a ZIP does not say which version it is. This finds the one its files are most like: of every version, how many
# files are different here or missing. -Than: only one that is more like it than that version.
function Find-Version([string]$than) {
    $env:GIT_INDEX_FILE = "$Root\.git\br4-files"
    try {
        # From the newest version on, so that Git knows the files that have Windows line ends in the repository too.
        $null = Git read-tree FETCH_HEAD; Assert-Git 'reading the files'
        $null = Git add -A; Assert-Git 'reading the files'
        $files = @(Git write-tree)[0]; Assert-Git 'reading the files'
    } finally { $env:GIT_INDEX_FILE = $null; Remove-Item "$Root\.git\br4-files" -ErrorAction SilentlyContinue }
    $best = $null; $least = [int]::MaxValue
    foreach ($version in @($than) + @(Git rev-list --max-count=200 FETCH_HEAD) | Where-Object { $_ }) {
        # Files that are only here (A) are the person's own.
        $different = @(Git diff --name-only --no-renames --diff-filter=a $version $files).Count; Assert-Git 'comparing'
        if ($different -lt $least) { $best = $version; $least = $different }
        if (-not $least) { break }
    }
    return $best
}
# Tells Git that this folder has that version. Only its own notes change, no file is touched.
function Set-Version([string]$version) {
    $null = Git symbolic-ref HEAD "refs/heads/$Branch"; Assert-Git 'connecting'
    $null = Git reset -q --mixed $version; Assert-Git 'connecting'
}
function Connect-Folder {
    Say 'connecting this folder to GitHub (only the first time)'
    try {
        $null = Git init -q; Assert-Git 'connecting'
        # Windows line ends, as in a copied clone, are no difference. New files get the repository's, as in a ZIP.
        $null = Git config core.autocrlf input; Assert-Git 'connecting'
        $null = Git remote add origin $From; Assert-Git 'connecting'
        $null = Git config br4.zip true; Assert-Git 'connecting'
        Get-New
        Set-Version (Find-Version)
    } catch {
        # As before, so that the next try starts at the beginning. There was no .git here.
        Remove-Item -LiteralPath "$Root\.git" -Recurse -Force -ErrorAction SilentlyContinue
        throw
    }
}

function Update-Files {
    $now = @(Git rev-parse HEAD)[0]; Assert-Git 'looking at this version'
    $branchNow = @(Git rev-parse --abbrev-ref HEAD)[0]
    if ($branchNow -ne $Branch) { throw "this folder is on the branch $branchNow. Update.cmd only updates $Branch." }
    Get-New
    # In a folder from a ZIP, a newer ZIP can have been copied over it since.
    if (@(Git config br4.zip)[0] -eq 'true') {
        $like = Find-Version $now
        if ($like -ne $now) { Set-Version $like; $now = $like }
    }
    $new = @(Git rev-parse FETCH_HEAD)[0]; Assert-Git 'looking at the new version'
    $null = Git merge-base --is-ancestor $new $now
    if (-not $script:Code) { Say 'you have the newest version'; return }
    $null = Git merge-base --is-ancestor $now $new
    if ($script:Code) { throw 'this folder has commits of its own, so it cannot simply be updated. Please merge the new version yourself with Git.' }

    Say 'new since your version:'
    Show-List @(Git log --format=%s "$now..$new") 15
    $changes = @(Git diff --name-only --no-renames $now $new); Assert-Git 'comparing'

    # Your own changes stay, unless the new version changes the same file. Files you deleted are not a change to keep.
    $yours = New-Object 'Collections.Generic.HashSet[string]' (, [string[]](@(Git diff --name-only --no-renames --diff-filter=d HEAD) + @(Git ls-files --others)))
    # This file is not theirs, also when it was put here by hand.
    $own = $yours.Remove('Update.cmd') -and $changes -ccontains 'Update.cmd'
    $both = @($changes | Where-Object { $yours.Contains($_) })
    if ($both.Count) {
        Write-Host ''
        Write-Host '    You changed files that the new version changes too:' -ForegroundColor Yellow
        Show-List $both 15
        Say 'Copy the ones you want to keep to another place, delete them here and run Update.cmd again.'
        throw 'nothing was updated'
    }
    New-Item -ItemType Directory -Force "$Root\logs" | Out-Null
    Set-Content $Unfinished $new
    if ($own) { $was = [IO.File]::ReadAllBytes($env:BR4_UPDATE_FILE); Remove-Item -LiteralPath $env:BR4_UPDATE_FILE }
    $null = Git merge -q --ff-only $new
    if ($script:Code) { if ($own) { [IO.File]::WriteAllBytes($env:BR4_UPDATE_FILE, $was) }; Remove-Item $Unfinished; throw "Git could not update the files: $($script:Said -join ' ')" }
    Say "files updated: $($changes.Count)"
    # These are part of every piece of the game's code.
    if ($changes -match '^(PS2Recomp/ps2xRuntime/include/|recomp/)') { Say 'This version changes files that all of the game''s code uses, so building can take as long as the first time.' }
}

try {
    $Host.UI.RawUI.WindowTitle = 'Bloody Roar 4: updating'
    # Never waits for a sign-in; everything here is public.
    $env:GIT_TERMINAL_PROMPT = '0'; $env:GCM_INTERACTIVE = 'never'
    if (Get-Process ps2EntryRunner -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$Root\*" }) { throw 'the game is running; close it first' }
    $script:GitExe = Find-Git
    if (-not $script:GitExe) { throw 'Git is missing. It is free: get it from https://git-scm.com/download/win, install it with its normal settings and run Update.cmd again.' }

    if (-not (Test-Path "$Root\tools\install.ps1") -or -not (Test-Path "$Root\PS2Recomp")) { throw "Update.cmd has to be in the game's folder, next to Install.cmd. It is in $Root" }

    Step 'Looking for a new version'
    if (-not (Test-Path "$Root\.git")) { Connect-Folder }
    Update-Files
    if (-not (Test-Path $Unfinished)) { exit 0 }

    Step 'Building what is new'
    & "$PSHOME\powershell.exe" -NoProfile -ExecutionPolicy Bypass -File "$Root\tools\install.ps1"
    if ($LASTEXITCODE) { Write-Host '    The files are new, but the build did not work. After fixing the cause, run Update.cmd or Install.cmd again.' -ForegroundColor Yellow; exit 1 }
    Remove-Item $Unfinished
    exit 0
} catch {
    Write-Host ''
    Write-Host "It stopped: $($_.Exception.Message)" -ForegroundColor Red
    exit 1
}
