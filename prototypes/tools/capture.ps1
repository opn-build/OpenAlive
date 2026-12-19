# Saves one PNG per variant and mode. Reads only the windows it opens.
param([Parameter(Mandatory)][string]$Bin, [Parameter(Mandatory)][string]$Out)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class Cap {
  [StructLayout(LayoutKind.Sequential)] public struct R { public int L, T, Rr, B; }
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out R r);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
}
'@
New-Item -ItemType Directory -Force $Out | Out-Null
$modes = [ordered]@{
  'light'    = '--theme light --active'
  'dark'     = '--theme dark --active'
  'dark-off' = '--theme dark'
  'contrast' = '--high-contrast --active'
}
$running = @()
try {
  foreach ($v in 'native', 'd2d') { foreach ($m in $modes.Keys) {
    $p = Start-Process (Join-Path $Bin "prototype_$v.exe") -ArgumentList ("--close-exits --ignore-idle --interval 5 " + $modes[$m]) -PassThru
    $running += [pscustomobject]@{ P = $p; Name = "$v-$m" }
  } }
  Start-Sleep 15   # two dry-run actions, so the log has content
  foreach ($r in $running) {
    $r.P.Refresh(); $h = $r.P.MainWindowHandle; $b = New-Object Cap+R
    $null = [Cap]::GetWindowRect($h, [ref]$b)
    $bmp = New-Object Drawing.Bitmap ($b.Rr - $b.L), ($b.B - $b.T)
    $g = [Drawing.Graphics]::FromImage($bmp); $dc = $g.GetHdc()
    $ok = [Cap]::PrintWindow($h, $dc, 2)
    $g.ReleaseHdc($dc); $g.Dispose()
    $bmp.Save((Join-Path $Out "$($r.Name).png")); $bmp.Dispose()
    "$($r.Name) $ok"
    $null = [Cap]::PostMessage($h, 0x10, [IntPtr]::Zero, [IntPtr]::Zero)
  }
  foreach ($r in $running) { if (-not $r.P.WaitForExit(5000)) { "$($r.Name) did not exit" } else { "exit $($r.P.ExitCode)" } }
} finally { foreach ($r in $running) { if (-not $r.P.HasExited) { $r.P.Kill() } } }
