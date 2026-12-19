# Memory and CPU of the test shell while it is in the tray, three times off and once
# on. Same measures as docs/baseline.md.
param([Parameter(Mandatory)][string]$Exe)
$ErrorActionPreference = 'Stop'
Add-Type 'using System; using System.Runtime.InteropServices; public static class N {
  [DllImport("kernel32.dll")] public static extern bool QueryProcessCycleTime(IntPtr h, out ulong c);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr FindWindow(string c, string t);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l); }'
foreach ($arguments in '', '', '', '--on --interval 5') {
  $p = if ($arguments) { Start-Process $Exe -ArgumentList $arguments -PassThru } else { Start-Process $Exe -PassThru }
  try {
    $null = $p.Handle; Start-Sleep 3
    $a = [uint64]0; $b = [uint64]0
    $null = [N]::QueryProcessCycleTime($p.Handle, [ref]$a); Start-Sleep 10
    $null = [N]::QueryProcessCycleTime($p.Handle, [ref]$b); $p.Refresh()
    $r = Get-CimInstance Win32_PerfRawData_PerfProc_Process -Filter "IDProcess=$($p.Id)"
    [pscustomobject]@{ State = $(if ($arguments) { 'on' } else { 'off' }); PrivateMB = [math]::Round($p.PrivateMemorySize64 / 1MB, 2)
      PrivateWSMB = [math]::Round($r.WorkingSetPrivate / 1MB, 2); Threads = $p.Threads.Count; Handles = $p.HandleCount
      MCyclesPerSecond = [math]::Round(($b - $a) / 10e6, 3); ExeMB = [math]::Round((Get-Item $Exe).Length / 1MB, 2) }
    $null = [N]::PostMessage([N]::FindWindow('OpenAliveShellTestHost', [NullString]::Value), 0x12, [IntPtr]0, [IntPtr]0)
    if (-not $p.WaitForExit(5000)) { throw 'it did not close' }
  } finally { if (-not $p.HasExited) { $p.Kill() } }
}
