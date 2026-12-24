# Unpacks a Lane package and runs it the way a user would: discovery against
# the real registry, then a daemon that a second process hands a command to.
# CI only: it uses the config file of the user who runs it.
param([Parameter(Mandatory)][string]$Zip)
$ErrorActionPreference = 'Stop'

$dir = Join-Path ([IO.Path]::GetTempPath()) "lane-smoke-$PID"
Expand-Archive $Zip $dir
$exe = (Get-ChildItem $dir -Recurse -Filter lane.exe).FullName

# Firefox profile groups are a SQLite database. Without the driver Lane lists
# only one profile of each group and says nothing on screen.
$drivers = @(Get-ChildItem $dir -Recurse -Filter qsql*.dll | ForEach-Object Name)
if ($drivers.Count -ne 1 -or $drivers[0] -ne 'qsqlite.dll') {
    throw "The package needs qsqlite.dll and no other SQL driver, found: $drivers"
}

# lane.exe is a GUI program, so PowerShell waits for it only when told to.
function Invoke-Lane([string[]]$LaneArgs) {
    $out = Join-Path $dir 'out.txt'
    $err = Join-Path $dir 'err.txt'
    $p = Start-Process $exe $LaneArgs -PassThru -RedirectStandardOutput $out -RedirectStandardError $err
    $null = $p.Handle # keeps ExitCode readable
    if (-not $p.WaitForExit(30000)) { $p.Kill(); throw "lane $LaneArgs did not finish" }
    Get-Content $err | Write-Host
    if ($p.ExitCode -ne 0) { throw "lane $LaneArgs exited with $($p.ExitCode)" }
    Get-Content $out -Raw
}

$list = Invoke-Lane '--list'
Write-Host $list
if ($list -notmatch 'msedge\.exe') { throw 'Microsoft Edge was not discovered' }
if ($list -match 'iexplore') { throw 'Internet Explorer must not be offered' }

$explained = Invoke-Lane '--explain', 'https://example.com/'
Write-Host $explained
if ($explained -notmatch 'https://example\.com/') { throw 'The routing decision was not printed' }

$log = Join-Path $dir 'daemon.txt'
$daemon = Start-Process $exe '--daemon' -PassThru -RedirectStandardError $log
try {
    Start-Sleep 5
    if ($daemon.HasExited) { throw "The daemon ended with $($daemon.ExitCode)" }
    $null = Invoke-Lane '--pick', 'https://example.com/' # the daemon shows the picker
    $null = Invoke-Lane '--settings'
    Start-Sleep 5
    if ($daemon.HasExited) { throw "The daemon ended with $($daemon.ExitCode)" }
} finally {
    if (-not $daemon.HasExited) { $daemon.Kill(); $daemon.WaitForExit() }
    Get-Content $log | Write-Host
}
$text = Get-Content $log -Raw
foreach ($window in 'picker', 'settings') {
    if ($text -notmatch "$window renders on") { throw "The $window window was not drawn" }
}
if ($text -match 'QML failed to load') { throw 'A window failed to load' }
Write-Host 'Smoke test passed'
