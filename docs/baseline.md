# Performance baseline: v1.3.0

Reference numbers for the C++23 migration, taken from the published **v1.3.0**
executable. No other version may stand in for it.

## Subject

| Item | Value |
|---|---|
| Executable | 6,743,552 bytes, from the published portable zip |
| SHA-256 | `9691c540ab3401d15fdf85f8a3eeb05f06dc96fed01654150e15094004a8f409` |
| Portable zip | 2,479,257 bytes |
| Installer | 3,929,074 bytes |
| Machine | Windows 11, build 26100, Intel Core i5-8265U, 8 logical processors |

## Results

Three runs, activity switched off, window language English.

| Window visible | Run 1 | Run 2 | Run 3 | Median |
|---|---|---|---|---|
| Private memory (MB) | 19.08 | 18.64 | 19.09 | **19.08** |
| Private working set (MB) | 7.23 | 7.07 | 7.27 | **7.23** |
| Working set (MB) | 27.14 | 24.98 | 27.16 | **27.14** |
| Threads | 10 | 10 | 10 | **10** |
| Handles | 273 | 248 | 271 | **271** |
| CPU (million cycles/s) | 0.593 | 0.582 | 0.377 | **0.582** |

| Hidden in the tray | Run 1 | Run 2 | Run 3 | Median |
|---|---|---|---|---|
| Private memory (MB) | 19.14 | 18.69 | 19.15 | **19.14** |
| Private working set (MB) | 7.26 | 7.10 | 7.30 | **7.26** |
| Working set (MB) | 27.18 | 25.02 | 27.20 | **27.18** |
| Threads | 12 | 12 | 12 | **12** |
| Handles | 274 | 249 | 274 | **274** |
| CPU (million cycles/s) | 0.488 | 0.405 | 0.238 | **0.405** |

| Time to visible window (ms) | Run 1 | Run 2 | Run 3 | Median |
|---|---|---|---|---|
| First launch of the run | 660 | 600 | 664 | **660** |
| Second launch | 165 | 158 | 194 | **165** |
| Third launch | 183 | 150 | 155 | **155** |

## Reading the numbers

- Memory is stable: private memory varies by about 3 % between runs. Hiding to
  the tray does not reduce it.
- CPU use is tiny and noisy (a factor of two between runs). Use it to spot large
  regressions, not small gains.
- The first launch uses a new copy of the file, so it probably includes a
  security scan. It is not a cold start after a reboot.
- The "5–15 MB of RAM at idle" in the README matches only the private working
  set.

## Not measured

- Activity switched on. v1.3.0 moves the mouse even while the PC is in use, so
  this needs an idle machine and approval.
- Cold start after a reboot, long sessions, and Windows 10.

## Method

Save the script below as `measure.ps1` and run:

```
powershell -NoProfile -ExecutionPolicy Bypass -File measure.ps1 -Exe <path> -Sha256 <expected hash>
```

A run takes about a minute. The script refuses to start if OpenAlive is already
running or the hash does not match. It works on a temporary copy with its own
`config.json`, with autostart off, and ends only the process it started. Use the same script, machine and
settings to compare a C++ build, and repeat v1.3.0 in the same session.

```powershell
param([Parameter(Mandatory)][string]$Exe, [string]$Sha256 = '', [int]$Launches = 3)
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
function Start-App {
  $sw = [Diagnostics.Stopwatch]::StartNew()
  $p = Start-Process $copy -PassThru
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
    $a = Start-App
    Start-Sleep -Milliseconds 500
    $null = [Native]::PostMessage($a.W, 0x10, [IntPtr]::Zero, [IntPtr]::Zero)   # WM_CLOSE: real exit
    if (-not $a.P.WaitForExit(5000)) { throw 'App did not exit on close' }
    $a.Ms
  }
  Set-Config $true
  $a = Start-App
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
```
