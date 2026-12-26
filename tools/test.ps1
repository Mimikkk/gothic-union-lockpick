# Runs the test player (src\Test.cpp) inside the real game. The plugin gothic-union-fastsave next to this folder loads the save and
# puts saves and settings back afterwards.
#   tools\test.ps1 [-Slot 17] [-Locks 12]
#   -Keys: with the real mouse and keyboard. The game window needs the focus
#   -Last: the player only has the one pick of the save, and it breaks
#   -Lock NAME: only this lock, for example DAGOBERT_CHEST
# Exit code 0 = every lock behaved as expected.
param([string]$Lock, [switch]$Keys, [switch]$Last, [int]$Slot = 17, [int]$Locks = 12, [int]$TimeoutSec = 500)
. "$PSScriptRoot\common.ps1"
$fastsave = Join-Path (Split-Path $Root -Parent) "gothic-union-fastsave"
Assert-GameClosed
$commands = @(); foreach ($i in 1..$Locks) { $commands += "load $Slot", "wait 1500" }; $commands += "quit"
$before = if (Test-Path $PluginDll) { [IO.File]::ReadAllBytes($PluginDll) } else { $null }
Copy-Item $BuildDll $PluginDll -Force
$log = Join-Path $System "zLockpick.log"
try {
  $env:ZLOCKPICK_TEST = if ($Lock) { "lock=$Lock" } elseif ($Keys) { "keys" } elseif ($Last) { "last" } else { "1" }
  & "$fastsave\tools\selftest.ps1" -Commands $commands -Name "lockpick" -TimeoutSec $TimeoutSec
}
finally {
  $env:ZLOCKPICK_TEST = $null
  if ($before) { [IO.File]::WriteAllBytes($PluginDll, $before) } else { Remove-Item $PluginDll -Force }
}
Get-Content $log
$text = Get-Content $log -Raw
if ($text -match '!!!' -or $text -notmatch 'TEST done') { "FAILED"; exit 1 }
"all good"
