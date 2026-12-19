# Drives the test shell with window messages and checks what it does. No input is
# simulated. Takes about a minute and a half.
param([Parameter(Mandatory)][string]$Exe, [Parameter(Mandatory)][string]$Out)
$ErrorActionPreference = 'Stop'
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class U {
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr FindWindow(string c, string t);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern uint RegisterWindowMessage(string s);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint p);
  [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern IntPtr FindWindowEx(IntPtr p, IntPtr a, string c, string t);
  public static bool HasMenu(uint process) {
    for (IntPtr h = IntPtr.Zero; (h = FindWindowEx(IntPtr.Zero, h, "#32768", null)) != IntPtr.Zero;) {
      uint p; GetWindowThreadProcessId(h, out p); if (p == process && IsWindowVisible(h)) return true; }
    return false; }
  [DllImport("user32.dll")] public static extern int GetGuiResources(IntPtr p, int kind);
}
'@
New-Item -ItemType Directory -Force $Out | Out-Null
$trace = Join-Path $Out 'shell.trace'
$key = 'HKCU:\Software\OpenAliveShellTest'
$bad = 0
function Post([uint32]$m, [int]$w = 0, [int]$l = 0) { $null = [U]::PostMessage($script:w, $m, [IntPtr]$w, [IntPtr]$l) }
function Lines { $s = [IO.File]::Open($trace, 'Open', 'Read', 'ReadWrite'); $r = New-Object IO.StreamReader $s
  try { @($r.ReadToEnd() -split '\r?\n' | Where-Object { $_ }) } finally { $r.Dispose() } }
function Since([int]$n) { @(Lines | Select-Object -Skip $n) }
function Check([bool]$ok, [string]$what) { if (-not $ok) { $script:bad++ }; '{0} {1}' -f $(if ($ok) { 'ok  ' } else { 'FAIL' }), $what }
function Open([string]$arguments) {
  Remove-Item $trace -ErrorAction Ignore
  $script:p = Start-Process $Exe -ArgumentList "--trace `"$trace`" $arguments" -PassThru; $null = $p.Handle
  Start-Sleep 1; $script:w = [U]::FindWindow('OpenAliveShellTestHost', [NullString]::Value) }
function Shut { Post 0x12; if (-not $p.WaitForExit(5000)) { Check $false 'closes'; $p.Kill() } }
$tray = 0x8002; $menuCommand = 0x111
function MenuWindow { [U]::HasMenu($p.Id) }

try {
  # Off
  New-Item $key -Force | Out-Null
  Set-ItemProperty $key OpenAlive '"C:\old place\openalive.exe"'
  Open ''
  $value = (Get-ItemProperty $key).OpenAlive
  Check ($value -eq "`"$Exe`"") 'autostart: an old path is changed to this program'
  Check ((Lines) -contains 'icon present') 'the icon is added'
  $n = (Lines).Count
  $before = ($p.Threads | ForEach-Object { $_.TotalProcessorTime.Ticks } | Measure-Object -Sum).Sum
  Start-Sleep 5; $p.Refresh()
  $after = ($p.Threads | ForEach-Object { $_.TotalProcessorTime.Ticks } | Measure-Object -Sum).Sum
  Check ((Lines).Count -eq $n -and $after -eq $before) 'off: nothing happens in 5 s and no CPU time is used'

  # Icon events
  foreach ($e in @(@(0x201, 'left click'), @(0x401, 'Enter or space'))) {
    $n = (Lines).Count; Post $tray 1 $e[0]; Start-Sleep -Milliseconds 300
    Check ((Since $n) -contains 'command 1') "icon: $($e[1]) shows the window" }
  foreach ($e in @(@(0x205, 'right click'), @(0x7B, 'menu key'))) {
    Post $tray 1 $e[0]; Start-Sleep -Milliseconds 800; Check (MenuWindow) "icon: $($e[1]) opens the menu"
    Post 0x1F; Start-Sleep -Milliseconds 300; Check (-not (MenuWindow)) 'the menu closes' }

  # Second instance
  $n = (Lines).Count
  $second = Start-Process $Exe -PassThru; $null = $second.Handle
  Check ($second.WaitForExit(4000) -and $second.ExitCode -eq 2) 'second instance: it exits'
  Start-Sleep -Milliseconds 300
  Check ((Since $n) -contains 'command 1') 'second instance: the first one shows itself'

  # Resources: 100 menus
  $count = { [U]::GetGuiResources($p.Handle, 0), [U]::GetGuiResources($p.Handle, 1) }
  $warm = & $count
  foreach ($i in 1..100) { Post $tray 1 0x205; Start-Sleep -Milliseconds 60; Post 0x1F; Start-Sleep -Milliseconds 30 }
  Start-Sleep -Milliseconds 500; $end = & $count
  Check ($end[0] -le $warm[0] + 2 -and $end[1] -le $warm[1] + 2) "100 menus: GDI $($warm[0]) -> $($end[0]), USER $($warm[1]) -> $($end[1])"
  $created = [U]::RegisterWindowMessage('TaskbarCreated')
  foreach ($i in 1..100) { Post $created }
  Start-Sleep 1; $end = & $count
  Check ($end[0] -le $warm[0] + 2 -and -not $p.HasExited) "icon added again 100 times: GDI $($end[0])"
  Shut; Check ((Lines)[-1] -eq 'closed') 'closes cleanly'

  # On
  Open '--on --interval 5'
  Start-Sleep 6
  Check (@((Lines) -match 'Mouse').Count -eq 1) 'on: the first action comes after about 6 s'
  # Anything else that takes the focus closes the menu, so it may take a second try.
  foreach ($try in 1..3) {
    $n = (Lines).Count; Post $tray 1 0x205; Start-Sleep 1; $during = 0
    foreach ($i in 1..26) { if (-not (MenuWindow)) { break }; $during = @((Since $n) -match 'Mouse').Count; Start-Sleep -Milliseconds 500 }
    if ($during -ge 2) { break } }
  Post 0x1F
  Check ($during -ge 2) "menu open: actions continue ($during, try $try)"
  foreach ($x in @(@(0x218, 0x12, 'resume'), @(0x1E, 0, 'clock change'), @(0x2B1, 7, 'lock'), @(0x2B1, 8, 'unlock'))) {
    $n = (Lines).Count; Post $x[0] $x[1]; Start-Sleep -Milliseconds 300
    Check ((Since $n) -contains 'conditions changed') "notice: $($x[2]) wakes the engine" }
  Shut; Check ((Lines)[-1] -eq 'closed') 'closes cleanly while on'
} finally {
  Remove-Item $key -Recurse -ErrorAction Ignore
  if ($p -and -not $p.HasExited) { $p.Kill() }
}
if ($bad) { "$bad failed"; exit 1 } else { 'all passed' }
