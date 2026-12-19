# Opens the test shell with a config.json of its own and saves a picture of each tab.
# Reads only its window. It does not send input: tabs change with window messages.
param([Parameter(Mandatory)][string]$Exe, [Parameter(Mandatory)][string]$Out, [string[]]$Languages = @('es'), [string]$Theme = 'light')
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class C {
  [StructLayout(LayoutKind.Sequential)] public struct R { public int L, T, Rr, B; }
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out R r);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f);
  [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h, int id);
  [DllImport("user32.dll")] public static extern IntPtr SendMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr FindWindow(string c, string t);
}
'@
New-Item -ItemType Directory -Force $Out | Out-Null
$dir = Join-Path $env:TEMP ('openalive-capture-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory $dir | Out-Null
$copy = Join-Path $dir 'shell.exe'; Copy-Item $Exe $copy
try { foreach ($language in $Languages) {
  @{ language = $language; schedule_enabled = $true; work_start = '00:00'; work_end = '23:59'; lunch_enabled = $false
     start_active = $true; mouse_interval_seconds = 5; minimize_on_close = $false } | ConvertTo-Json | Set-Content (Join-Path $dir 'config.json') -Encoding ASCII
  $p = Start-Process $copy -ArgumentList $Theme -PassThru; $null = $p.Handle; Start-Sleep 13
  $w = [C]::FindWindow('OpenAliveMain', [NullString]::Value); $tabs = [C]::GetDlgItem($w, 100)
  foreach ($i in 0..3) {
    if ($i) { $null = [C]::SendMessage($tabs, 0x100, [IntPtr]0x27, [IntPtr]0); Start-Sleep -Milliseconds 300 }
    $r = New-Object C+R; $null = [C]::GetWindowRect($w, [ref]$r)
    $bmp = New-Object Drawing.Bitmap ($r.Rr - $r.L), ($r.B - $r.T)
    $g = [Drawing.Graphics]::FromImage($bmp); $dc = $g.GetHdc(); $null = [C]::PrintWindow($w, $dc, 2)
    $g.ReleaseHdc($dc); $g.Dispose(); $bmp.Save((Join-Path $Out "$language-$i.png")); $bmp.Dispose() }
  $null = [C]::PostMessage($w, 0x10, [IntPtr]0, [IntPtr]0)
  if (-not $p.WaitForExit(5000)) { "$language did not close"; $p.Kill() }
} } finally { if ($p -and -not $p.HasExited) { $p.Kill() }; Start-Sleep -Milliseconds 300; Remove-Item $dir -Recurse }
