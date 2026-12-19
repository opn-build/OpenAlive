# Tab and arrow keys, posted only to the prototype. Saves what the focus looks like.
param([Parameter(Mandatory)][string]$Bin, [Parameter(Mandatory)][string]$Out)
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class K {
 [StructLayout(LayoutKind.Sequential)] public struct G { public int cb, flags; public IntPtr active, focus, capture, menu, move, caret; public int l,t,r,b; }
 [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, IntPtr p);
 [DllImport("user32.dll")] public static extern bool GetGUIThreadInfo(uint t, ref G g);
 [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
 [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f);
}
'@
New-Item -ItemType Directory -Force $Out | Out-Null
foreach ($v in 'native', 'd2d') {
  $p = Start-Process (Join-Path $Bin "prototype_$v.exe") -ArgumentList '--close-exits --theme dark' -PassThru
  Start-Sleep 2; $p.Refresh(); $w = $p.MainWindowHandle; $tid = [K]::GetWindowThreadProcessId($w, [IntPtr]::Zero)
  function Key([int]$code) { $g = New-Object K+G; $g.cb = [Runtime.InteropServices.Marshal]::SizeOf($g)
    $null = [K]::GetGUIThreadInfo($tid, [ref]$g); $null = [K]::PostMessage($g.focus, 0x100, [IntPtr]$code, [IntPtr]0)
    Start-Sleep -Milliseconds 300 }
  function Shot($n) { $b = New-Object Drawing.Bitmap 440, 320; $g = [Drawing.Graphics]::FromImage($b); $dc = $g.GetHdc()
    $null = [K]::PrintWindow($w, $dc, 2); $g.ReleaseHdc($dc); $b.Save((Join-Path $Out "$v-$n.png")) }
  Key 9; Shot 'key1-tab'; Key 9; Shot 'key2-tab'
  Key 9; Key 0x27; Shot 'key3-right'
  $null = [K]::PostMessage($w, 0x10, [IntPtr]0, [IntPtr]0)
  if (-not $p.WaitForExit(4000)) { $p.Kill(); "$v did not exit" }
}
