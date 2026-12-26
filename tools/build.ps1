# tools/build.ps1 [-Target ps2EntryRunner|ps2x_tests] [-Jobs files at once] : Release build with a symbol map (logs/runner.map) for prof.py.
param([string]$Target='ps2EntryRunner',[int]$Jobs=0)
$root=Split-Path $PSScriptRoot
if(Get-Process ps2EntryRunner -ErrorAction SilentlyContinue | ? { $_.Path -like '*\Release\*' }){'ps2EntryRunner is running; close it first';exit 1}
if($Target -eq 'ps2EntryRunner'){$env:LINK="/MAP:$root\logs\runner.map"}
$sw=[Diagnostics.Stopwatch]::StartNew()
# The CMake that set the build up; it may be the one inside Visual Studio, which is not on the PATH.
$cache="$root\PS2Recomp\out\build\CMakeCache.txt"
if(-not (Test-Path $cache)){'nothing is set up to build yet; run Install.cmd first';exit 1}
$cmake=(Select-String -Path $cache -Pattern '^CMAKE_COMMAND:INTERNAL=(.+)$').Matches[0].Groups[1].Value
# Compile several files at once: as many as there are processor threads with nothing to do, one stays free for the PC itself.
# Each needs up to 2 GB of memory, so there are fewer when that is short. -Jobs sets the number by hand.
if(-not $env:CL){
 if($Jobs -lt 1){
  $threads=[Environment]::ProcessorCount
  $busy=(Get-CimInstance Win32_Processor | Measure-Object LoadPercentage -Average).Average/100
  $idle=[math]::Max([math]::Floor($threads/2),[math]::Round($threads*(1-$busy)))
  $Jobs=[math]::Min([math]::Min($idle,$threads-1),[math]::Floor((Get-CimInstance Win32_OperatingSystem).FreePhysicalMemory/2MB))
 }
 $env:CL="/MP$([math]::Max(1,$Jobs))"
}
& $cmake '--build' "$root\PS2Recomp\out\build" '--config' 'Release' '--target' $Target '--' '-m' '-v:m' *> "$root\logs\build.log"
$code=$LASTEXITCODE
Select-String -Path "$root\logs\build.log" -Pattern ': (fatal )?error ' | Select-Object -First 15 | ForEach-Object Line
"exit $code after $([int]$sw.Elapsed.TotalSeconds)s"
exit $code
