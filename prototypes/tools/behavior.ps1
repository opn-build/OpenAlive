# Drives one prototype through window messages and checks its trace.
# No mouse or keyboard input is simulated: messages go only to the prototype.
param([Parameter(Mandatory)][string]$Bin, [Parameter(Mandatory)][ValidateSet('native','d2d')][string]$Variant,
  [Parameter(Mandatory)][string]$Out, [int]$MenuDelay = 0)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System; using System.Text; using System.Runtime.InteropServices;
public static class U {
  [StructLayout(LayoutKind.Sequential)] public struct R { public int L, T, Rr, B; }
  public delegate bool EnumProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll")] static extern bool EnumWindows(EnumProc cb, IntPtr l);
  [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern int GetClassName(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr FindWindowEx(IntPtr p, IntPtr a, string c, string t);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern uint RegisterWindowMessage(string s);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out R r);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  public static IntPtr Find(uint pid, string cls) {
    IntPtr found = IntPtr.Zero;
    EnumWindows((h, l) => { uint p; GetWindowThreadProcessId(h, out p); var s = new StringBuilder(64); GetClassName(h, s, 64);
      if (p == pid && s.ToString() == cls) { found = h; return false; } return true; }, IntPtr.Zero);
    return found; }
}
'@
New-Item -ItemType Directory -Force $Out | Out-Null
$exe = Join-Path $Bin "prototype_$Variant.exe"
$trace = Join-Path $Out "$Variant.trace"
$script:bad = 0
function Post($h, [uint32]$m, [int]$w = 0, [int]$l = 0) { $null = [U]::PostMessage($h, $m, [IntPtr]$w, [IntPtr]$l) }
function Lines { $s = [IO.File]::Open($trace, 'Open', 'Read', 'ReadWrite'); $r = New-Object IO.StreamReader $s
  try { @($r.ReadToEnd() -split "`n" | Where-Object { $_ }) } finally { $r.Dispose() } }
function Since([int]$n) { @(Lines | Select-Object -Skip $n | ForEach-Object { ($_ -split ' ', 3)[2] }) }
function Check([bool]$ok, [string]$what) { if (-not $ok) { $script:bad++ }; '{0} {1}' -f ($(if ($ok) { 'ok  ' } else { 'FAIL' })), $what }
function Shot($h, $name) { $b = New-Object U+R; $null = [U]::GetWindowRect($h, [ref]$b)
  $bmp = New-Object Drawing.Bitmap ([math]::Max(1, $b.Rr - $b.L)), ([math]::Max(1, $b.B - $b.T))
  $g = [Drawing.Graphics]::FromImage($bmp); $dc = $g.GetHdc(); $null = [U]::PrintWindow($h, $dc, 2)
  $g.ReleaseHdc($dc); $g.Dispose(); $bmp.Save((Join-Path $Out "$Variant-$name.png")); $bmp.Dispose() }
function Open([string]$arguments) {
  $script:p = Start-Process $exe -ArgumentList "--test-hooks --trace `"$trace`" $arguments" -PassThru
  Start-Sleep 2; $script:w = [U]::Find($p.Id, 'OpenAlivePrototype') }
function Close-App { Post $w 0x8003 0 0x201; Start-Sleep -Milliseconds 300; Post $w 0x10
  if (-not $p.WaitForExit(5000)) { Check $false 'exits on close'; $p.Kill() } }

try {
  # 1. Off: sleeps; keyboard switches it on.
  Open '--close-exits --ignore-idle --interval 5 --theme dark'
  Check ((Lines)[-1] -match 'sleep forever') 'off: the timer thread sleeps with no timer'
  $n = (Lines).Count; Start-Sleep 5
  Check ((Lines).Count -eq $n) 'off: no wake-up in 5 s'
  $target = if ($Variant -eq 'native') { [U]::FindWindowEx($w, [IntPtr]::Zero, 'Button', [NullString]::Value) } else { [U]::FindWindowEx($w, [IntPtr]::Zero, 'OpenAliveD2dView', [NullString]::Value) }
  Post $target 0x100 0x20; Post $target 0x101 0x20
  Start-Sleep 1
  Check ((Since $n) -contains 'status 0') 'keyboard: Space on the badge switches it on'

  # 2. Activity continues while the menu is open.
  Start-Sleep $MenuDelay
  $n = (Lines).Count
  Post $w 0x8003 0 0x205; Start-Sleep 1
  $menu = [U]::Find($p.Id, '#32768')
  if ($menu -ne [IntPtr]::Zero) { Shot $menu 'menu-dark' }
  Start-Sleep 8; Post $w 0x1F; Start-Sleep 1
  $s = Since $n; $open = [array]::IndexOf($s, 'menu open'); $shut = [array]::IndexOf($s, 'menu closed')
  $during = if ($shut -gt $open) { @($s[$open..$shut]) } else { @() }
  Check (($during -contains 'action') -and ($during -contains 'ui action')) 'menu open: actions and window updates continue'

  # 3. Lock and unlock.
  Post $w 0x8009 2 1; Start-Sleep 1; $n = (Lines).Count; Start-Sleep 8
  $s = Since $n
  Check (($s -notcontains 'action') -and ($s -match 'locked')) 'locked: no action, state read again after one interval'
  $n = (Lines).Count; Post $w 0x8009 2 0; Start-Sleep 8
  Check ((Since $n) -contains 'action') 'unlocked: actions resume'

  # 4. System notices wake the thread.
  foreach ($x in @(@(0x218, 0x12, 'resume'), @(0x1E, 0, 'time'), @(0x2B1, 7, 'session'))) {
    $n = (Lines).Count; Post $w $x[0] $x[1]; Start-Sleep -Milliseconds 400; $s = Since $n
    Check (($s -contains "notice $($x[2])") -and ($s -match '^sleep')) "notice $($x[2]): computes again"
  }

  # 5. Tray: icon notice, hide, restore, theme change.
  $n = (Lines).Count; Post $w ([U]::RegisterWindowMessage('TaskbarCreated')); Start-Sleep -Milliseconds 300
  Check (-not ((Since $n) -match 'failed')) 'TaskbarCreated: icon kept'
  Post $w 0x112 0xF020; Start-Sleep 1
  Check (-not [U]::IsWindowVisible($w)) 'minimize hides to the tray'
  Post $w 0x8003 0 0x201; Start-Sleep 1
  Check ([U]::IsWindowVisible($w)) 'tray click shows the window'
  Shot $w 'restored'
  Post $w 0x8009 3 0; Start-Sleep -Milliseconds 500; Shot $w 'switched-light'
  Close-App

  # 6. Schedule: a boundary that arrives alone, then a clock change.
  $now = Get-Date; $end = $now.AddSeconds(8)
  if ($end.Minute -eq $now.Minute) { $end = $now.AddSeconds(60 - $now.Second) }
  $start = $now.AddMinutes(-2)
  if ($start.Date -eq $end.Date) {
    Open ("--close-exits --active --ignore-idle --interval 3600 --work {0:HH:mm}-{1:HH:mm}" -f $start, $end)
    $wait = ($end.Date.AddHours($end.Hour).AddMinutes($end.Minute) - (Get-Date)).TotalSeconds
    Start-Sleep -Milliseconds ([int](1000 * [math]::Max(0, $wait)) + 1500)
    $s = Since 0
    Check ($s -contains 'status 1') 'schedule: status changes at the boundary without polling'
    Shot $w 'outside'
    $n = (Lines).Count; Post $w 0x8009 1 -2; Start-Sleep 1
    Check ((Since $n) -contains 'status 0') 'clock moved back: status follows at once'
    Close-App
  } else { Check $false 'schedule skipped: too close to midnight' }

  # 7. Without undocumented calls.
  Open '--close-exits --theme dark --no-undocumented'
  Post $w 0x8003 0 0x205; Start-Sleep 1
  $menu = [U]::Find($p.Id, '#32768')
  if ($menu -ne [IntPtr]::Zero) { Shot $menu 'menu-documented' }
  Post $w 0x1F; Start-Sleep 1; Close-App
} finally { if ($p -and -not $p.HasExited) { $p.Kill() } }
"$Variant failures: $bad"
