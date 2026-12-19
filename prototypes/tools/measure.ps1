# The script in docs/baseline.md plus -ExitArgs and -TrayArgs, because the
# prototypes take arguments instead of config.json.
param([Parameter(Mandatory)][string]$Exe, [string]$Sha256 = '', [int]$Launches = 3,
  [string]$ExitArgs = '', [string]$TrayArgs = '')
$ErrorActionPreference = 'Stop'
Add-Type @'
using System; using System.Text; using System.Runtime.InteropServices;
public static class Native {
  delegate bool EnumProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll")] static extern bool EnumWindows(EnumProc cb, IntPtr l);
  [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern int GetWindowText(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("kernel32.dll")] public static extern bool QueryProcessCycleTime(IntPtr h, out ulong c);
  public static IntPtr FindVisible(uint pid) {
    IntPtr found = IntPtr.Zero;
    EnumWindows((h, l) => { uint p; GetWindowThreadProcessId(h, out p);
      if (p == pid && IsWindowVisible(h)) { var s = new StringBuilder(128); GetWindowText(h, s, 128);
        if (s.ToString().StartsWith("OpenAlive")) { found = h; return false; } }
      return true; }, IntPtr.Zero);
    return found; }
}
'@
if (Get-Process OpenAlive -ErrorAction SilentlyContinue) { throw 'OpenAlive is already running; close it and retry.' }
$hash = (Get-FileHash $Exe -Algorithm SHA256).Hash.ToLower()
if ($Sha256 -and $hash -ne $Sha256) { throw "Unexpected executable: $hash" }
$dir = Join-Path $env:TEMP ('openalive-bench-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory $dir | Out-Null
$copy = Join-Path $dir 'OpenAlive.exe'
Copy-Item $Exe $copy
function Set-Config([bool]$toTray) {
  # Activity stays off: manual switch off, no schedule, no autostart.
  @{ start_active = $false; schedule_enabled = $false; start_with_windows = $false; keystroke_enabled = $false
     language = 'en'; tray_hint_shown = $true; minimize_on_close = $toTray } |
    ConvertTo-Json | Set-Content (Join-Path $dir 'config.json') -Encoding ASCII
}
function Start-App([string]$arguments) {
  $sw = [Diagnostics.Stopwatch]::StartNew()
  $p = if ($arguments) { Start-Process $copy -ArgumentList $arguments -PassThru } else { Start-Process $copy -PassThru }
  $script:proc = $p
  $null = $p.Handle
  while (($w = [Native]::FindVisible($p.Id)) -eq [IntPtr]::Zero) {
    if ($sw.ElapsedMilliseconds -gt 15000) { throw 'No window after 15 s' }
    [Threading.Thread]::Sleep(2)
  }
  [pscustomobject]@{ P = $p; W = $w; Ms = [math]::Round($sw.Elapsed.TotalMilliseconds) }
}
function Sample($p, [string]$state, [int]$settle, [int]$window) {
  Start-Sleep $settle
  $c0 = [uint64]0; $c1 = [uint64]0
  $null = [Native]::QueryProcessCycleTime($p.Handle, [ref]$c0)
  Start-Sleep $window
  $null = [Native]::QueryProcessCycleTime($p.Handle, [ref]$c1)
  $p.Refresh()
  $r = Get-CimInstance Win32_PerfRawData_PerfProc_Process -Filter "IDProcess=$($p.Id)"
  [pscustomobject]@{ State = $state
    PrivateMB = [math]::Round($p.PrivateMemorySize64 / 1MB, 2)
    PrivateWSMB = [math]::Round($r.WorkingSetPrivate / 1MB, 2)
    WorkingSetMB = [math]::Round($p.WorkingSet64 / 1MB, 2)
    Threads = $p.Threads.Count; Handles = $p.HandleCount
    MCyclesPerSec = [math]::Round(($c1 - $c0) / 1e6 / $window, 3) }
}
$script:proc = $null
try {
  Set-Config $false
  $startup = for ($i = 0; $i -lt $Launches; $i++) {
    $a = Start-App $ExitArgs
    Start-Sleep -Milliseconds 500
    $null = [Native]::PostMessage($a.W, 0x10, [IntPtr]::Zero, [IntPtr]::Zero)   # WM_CLOSE: real exit
    if (-not $a.P.WaitForExit(5000)) { throw 'App did not exit on close' }
    $a.Ms
  }
  Set-Config $true
  $a = Start-App $TrayArgs
  $rows = @(Sample $a.P 'window visible' 8 10)
  $null = [Native]::PostMessage($a.W, 0x10, [IntPtr]::Zero, [IntPtr]::Zero)     # WM_CLOSE: hide to tray
  Start-Sleep 1
  if ($a.P.HasExited) { throw 'App exited instead of hiding' }
  if ([Native]::FindVisible($a.P.Id) -ne [IntPtr]::Zero) { throw 'Window still visible' }
  $rows += Sample $a.P 'tray' 8 20
  [pscustomobject]@{ Sha256 = $hash; ExeBytes = (Get-Item $Exe).Length; StartupMs = ($startup -join ', ') } | Format-List
  $rows | Format-Table -AutoSize | Out-String -Width 200
} finally {
  if ($script:proc -and -not $script:proc.HasExited) { $script:proc.Kill(); $script:proc.WaitForExit() }
  Remove-Item $dir -Recurse -Force -ErrorAction SilentlyContinue
}
