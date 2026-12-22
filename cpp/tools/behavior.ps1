# Drives the test shell with window messages and checks what it does. No input is
# simulated. Takes about a minute and a half.
param([Parameter(Mandatory)][string]$Exe)
$ErrorActionPreference = 'Stop'
Add-Type @'
using System; using System.Text; using System.Runtime.InteropServices;
public static class U {
  [StructLayout(LayoutKind.Sequential)] public struct R { public int L, T, Rr, B; }
  [StructLayout(LayoutKind.Sequential)] struct Id { public int Size; public IntPtr Window; public uint Number; public Guid Guid; }
  [StructLayout(LayoutKind.Sequential)] struct Gui { public int Size, Flags; public IntPtr Active, Focus, Capture, Menu, Move, Caret; public R Rect; }
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr FindWindow(string c, string t);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern IntPtr FindWindowEx(IntPtr p, IntPtr a, string c, string t);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern uint RegisterWindowMessage(string s);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern IntPtr SendMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll", CharSet=CharSet.Unicode, EntryPoint="SendMessageW")] static extern IntPtr SendText(IntPtr h, uint m, IntPtr w, StringBuilder l);
  [DllImport("user32.dll", CharSet=CharSet.Unicode, EntryPoint="SendMessageW")] static extern IntPtr SendText(IntPtr h, uint m, IntPtr w, string l);
  [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h, int id);
  [DllImport("user32.dll")] static extern int GetDlgCtrlID(IntPtr h);
  [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint p);
  [DllImport("user32.dll")] static extern bool GetGUIThreadInfo(uint thread, ref Gui g);
  [DllImport("user32.dll")] static extern IntPtr GetDC(IntPtr h);
  [DllImport("user32.dll")] static extern int ReleaseDC(IntPtr h, IntPtr dc);
  [DllImport("user32.dll")] static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f);
  [DllImport("gdi32.dll")] static extern IntPtr CreateCompatibleDC(IntPtr dc);
  [DllImport("gdi32.dll")] static extern IntPtr CreateCompatibleBitmap(IntPtr dc, int w, int h);
  [DllImport("gdi32.dll")] static extern IntPtr SelectObject(IntPtr dc, IntPtr o);
  [DllImport("gdi32.dll")] static extern bool DeleteObject(IntPtr o);
  [DllImport("gdi32.dll")] static extern bool DeleteDC(IntPtr dc);
  [DllImport("gdi32.dll")] static extern int GetPixel(IntPtr dc, int x, int y);
  // The client area only: next to its left edge there is always background.
  public static int Background(IntPtr h) { IntPtr s = GetDC(IntPtr.Zero), dc = CreateCompatibleDC(s), b = CreateCompatibleBitmap(s, 20, 320), o = SelectObject(dc, b);
    PrintWindow(h, dc, 1); int c = GetPixel(dc, 3, 300); SelectObject(dc, o); DeleteObject(b); DeleteDC(dc); ReleaseDC(IntPtr.Zero, s); return c; }
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern int GetGuiResources(IntPtr p, int kind);
  [DllImport("kernel32.dll")] public static extern bool QueryProcessCycleTime(IntPtr h, out ulong c);
  [DllImport("shell32.dll")] static extern int Shell_NotifyIconGetRect(ref Id id, out R r);
  public static bool HasIcon(IntPtr window) { var id = new Id { Size = Marshal.SizeOf(typeof(Id)), Window = window, Number = 1 }; R r; return Shell_NotifyIconGetRect(ref id, out r) == 0; }
  public static IntPtr Find(uint process, string type) {
    for (IntPtr h = IntPtr.Zero; (h = FindWindowEx(IntPtr.Zero, h, type, null)) != IntPtr.Zero;) {
      uint p; GetWindowThreadProcessId(h, out p); if (p == process && IsWindowVisible(h)) return h; }
    return IntPtr.Zero; }
  public static string Text(IntPtr h) { var s = new StringBuilder(1024); SendText(h, 0xD, (IntPtr)1024, s); return s.ToString(); }
  public static void Type(IntPtr h, string s) { SendText(h, 0xC, IntPtr.Zero, s); }
  static IntPtr Focus(IntPtr w) { uint p; var g = new Gui(); g.Size = Marshal.SizeOf(typeof(Gui)); GetGUIThreadInfo(GetWindowThreadProcessId(w, out p), ref g); return g.Focus; }
  public static int FocusId(IntPtr w) { return GetDlgCtrlID(Focus(w)); }
  public static void Key(IntPtr w, int key) { PostMessage(Focus(w), 0x100, (IntPtr)key, IntPtr.Zero); }
}
'@
# The numbers of ControlId in platform/ui/main_window.hpp.
$id = @{ tabs = 100; themeToggle = 101; badge = 102; next = 103; log = 104; workStart = 108; saveSchedule = 117; scheduleMessage = 118
         pixels = 121; key = 126; language = 129; autostart = 133; theme = 131; saveSettings = 135; settingsMessage = 136; updateCheck = 141 }
$dir = Join-Path $env:TEMP ('openalive-shell-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory $dir | Out-Null
$shell = Join-Path $dir 'shell.exe'; Copy-Item $Exe $shell
$config = Join-Path $dir 'config.json'
$key = 'HKCU:\Software\OpenAliveShellTest'
$bad = 0
function Check([bool]$ok, [string]$what) { if (-not $ok) { $script:bad++ }; '{0} {1}' -f $(if ($ok) { 'ok  ' } else { 'FAIL' }), $what }
function Until([scriptblock]$test, [int]$ms = 3000) { $t = [Diagnostics.Stopwatch]::StartNew(); while ($t.ElapsedMilliseconds -lt $ms) { if (& $test) { return $true }; Start-Sleep -Milliseconds 50 }; [bool](& $test) }
function Item([string]$name) { [U]::GetDlgItem($script:main, $id[$name]) }
function Text([string]$name) { [U]::Text((Item $name)) }
function Click([string]$name) { $null = [U]::SendMessage((Item $name), 0xF5, [IntPtr]0, [IntPtr]0) }
function Host([uint32]$m, [int]$w = 0, [int]$l = 0) { $null = [U]::PostMessage($script:h, $m, [IntPtr]$w, [IntPtr]$l) }
function Tray([int]$event) { Host 0x8002 1 $event }
function Close { $null = [U]::PostMessage($script:main, 0x10, [IntPtr]0, [IntPtr]0) }
function Visible { [U]::IsWindowVisible($script:main) }
function Has([string]$type) { [U]::Find($p.Id, $type) -ne [IntPtr]::Zero }
function Answer([int]$button) { $null = Until { Has '#32770' }; $null = [U]::PostMessage([U]::Find($p.Id, '#32770'), 0x111, [IntPtr]$button, [IntPtr]0); $null = Until { -not (Has '#32770') } }
function Tab([int]$direction) { $null = [U]::PostMessage((Item 'tabs'), 0x100, [IntPtr]$direction, [IntPtr]0); Start-Sleep -Milliseconds 250 }
function Selected { [int][U]::SendMessage((Item 'tabs'), 0x130B, [IntPtr]0, [IntPtr]0) }
function Saved { Get-Content $config -Raw -Encoding UTF8 | ConvertFrom-Json }
function Actions { @((Text 'log') -split "`n" | Where-Object { $_ -match 'Mouse' }).Count }
function Open([hashtable]$settings) {
  if ($settings) { $settings | ConvertTo-Json | Set-Content $config -Encoding ASCII }
  $script:p = Start-Process $shell -PassThru; $null = $p.Handle
  $null = Until { [U]::Find($p.Id, 'OpenAliveMain') -ne [IntPtr]::Zero } 5000
  $script:main = [U]::Find($p.Id, 'OpenAliveMain'); $script:h = [U]::FindWindow('OpenAliveShellTestHost', [NullString]::Value) }
try {
  New-Item $key -Force | Out-Null
  Set-ItemProperty $key OpenAlive '"C:\old place\openalive.exe"'

  # Off, with a damaged config.json
  Set-Content $config '{ "mouse_move_pixels": 9, ' -NoNewline -Encoding ASCII
  Open $null
  Check (Visible) 'start: the window is visible'
  Check ([U]::HasIcon($h)) 'start: the icon is in the tray'
  Check ((Get-ItemProperty $key).OpenAlive -eq "`"$shell`"") 'autostart: an old path is changed to this program'

  # Keyboard
  $seen = foreach ($i in 1..3) { [U]::FocusId($main); [U]::Key($main, 9); Start-Sleep -Milliseconds 150 }
  Check ("$seen" -eq '100 101 102') "keyboard: Tab goes through the status page ($seen)"
  foreach ($i in 1..3) { if ([U]::FocusId($main) -eq 102) { break }; [U]::Key($main, 9); Start-Sleep -Milliseconds 150 }
  [U]::Key($main, 13); Start-Sleep -Milliseconds 300
  Check ((Text 'badge') -ceq 'Active' -and (Text 'log') -match 'Manual toggle . Active') 'keyboard: Enter on the button switches the app on'
  Click 'badge'; Start-Sleep -Milliseconds 200
  Check ((Text 'badge') -ceq 'Inactive') 'mouse: the button switches it off'

  # Settings
  Tab 0x27; Tab 0x27
  [U]::Type((Item 'pixels'), '501'); Click 'saveSettings'
  Check ((Text 'settingsMessage') -match '500' -and -not (Test-Path "$config.damaged")) 'settings: a value out of range is refused'
  [U]::Type((Item 'pixels'), '77'); Click 'saveSettings'
  Check ((Saved).mouse_move_pixels -eq 77 -and (Saved).language -eq 'en' -and (Text 'settingsMessage') -match 'Settings saved') 'settings: saved to config.json'
  Check ((Get-Content "$config.damaged" -Raw) -eq '{ "mouse_move_pixels": 9, ') 'settings: the damaged file was kept'
  Check (-not (Get-ItemProperty $key).OpenAlive) 'autostart: removed when saving it off'
  Click 'autostart'; Click 'saveSettings'
  Check ((Get-ItemProperty $key).OpenAlive -eq "`"$shell`"") 'autostart: written when saving it on'
  $null = [U]::SendMessage((Item 'language'), 0x14E, [IntPtr]0, [IntPtr]0); Click 'saveSettings'
  Check ((Text 'settingsMessage') -match 'Idioma aplicado' -and (Text 'saveSettings') -match 'Guardar') 'settings: the language changes at once'
  foreach ($t in @(@(2, 'dark', 0x181B16), @(1, 'light', 0xF5F6F4), @(2, 'dark', 0x181B16))) {
    $null = [U]::SendMessage((Item 'theme'), 0x14E, [IntPtr]$t[0], [IntPtr]0); Click 'saveSettings'; Start-Sleep -Milliseconds 200
    Check ((Saved).theme -eq $t[1] -and [U]::Background($main) -eq $t[2]) "theme: $($t[1]) is saved and used at once" }
  foreach ($t in @(@('light', 1, 0xF5F6F4), @('dark', 2, 0x181B16))) {
    Click 'themeToggle'; Start-Sleep -Milliseconds 200
    $choice = [U]::SendMessage((Item 'theme'), 0x147, [IntPtr]0, [IntPtr]0).ToInt32()
    Check ((Saved).theme -eq $t[0] -and $choice -eq $t[1] -and [U]::Background($main) -eq $t[2]) "theme: the button by the tabs saves $($t[0]) and the form shows it" }
  Set-ItemProperty $config IsReadOnly $true
  Click 'autostart'; Click 'saveSettings'
  Check ((Text 'settingsMessage') -match 'No se pudo guardar.*5') "settings: a read-only file is reported"
  Set-ItemProperty $config IsReadOnly $false

  # Unsaved changes
  [U]::Type((Item 'pixels'), '88'); Tab 0x25; Answer 2
  Check ((Selected) -eq 2 -and (Text 'pixels') -eq '88') 'unsaved: Cancel stays on the tab'
  Close; $null = Until { -not (Visible) }
  Check (-not (Visible) -and -not (Has '#32770')) 'close: hides in the tray without asking'
  Tray 0x205; $null = Until { Has '#32768' }
  Host 0x100 0x26  # Up: the last item
  Host 0x100 0x0D
  $asked = Until { Has '#32770' }
  Check ($asked -and (Visible)) 'exit: shows the window and asks'
  Answer 2; Check (-not $p.HasExited) 'exit: Cancel keeps the app open'

  # Tray
  foreach ($e in @(@(0x201, 'left click'), @(0x401, 'Enter or space'))) {
    Close; $null = Until { -not (Visible) }; Tray $e[0]
    Check (Until { Visible }) "icon: $($e[1]) shows the window" }
  foreach ($e in @(@(0x205, 'right click'), @(0x7B, 'menu key'))) {
    Tray $e[0]; Check (Until { Has '#32768' }) "icon: $($e[1]) opens the menu"
    Host 0x1F; $null = Until { -not (Has '#32768') } }
  Close; $null = Until { -not (Visible) }
  $second = Start-Process $shell -PassThru; $null = $second.Handle
  Check ($second.WaitForExit(4000) -and $second.ExitCode -eq 2 -and (Until { Visible })) 'second instance: exits and the first one shows its window'
  Close; $null = Until { -not (Visible) }; Start-Sleep 1
  # Windows itself runs something in the process now and then, so not all have to be zero.
  $samples = foreach ($i in 1..6) { $a = [uint64]0; $b = [uint64]0; $null = [U]::QueryProcessCycleTime($p.Handle, [ref]$a)
    Start-Sleep 2; $null = [U]::QueryProcessCycleTime($p.Handle, [ref]$b); $b - $a }
  Check (@($samples | Where-Object { $_ }).Count -le 2) "off in the tray: no regular activity (cycles every 2 s: $samples)"

  # Resources
  $count = { [U]::GetGuiResources($p.Handle, 0), [U]::GetGuiResources($p.Handle, 1) }
  $cycle = { Tray 0x201; $null = Until { Visible } 1000; Close; $null = Until { -not (Visible) } 1000; Tray 0x205; Start-Sleep -Milliseconds 40; Host 0x1F; Start-Sleep -Milliseconds 20 }
  foreach ($i in 1..10) { & $cycle }; Start-Sleep -Milliseconds 500; $warm = & $count
  foreach ($i in 1..100) { & $cycle }; Start-Sleep -Milliseconds 500; $end = & $count
  Check ($end[0] -le $warm[0] + 2 -and $end[1] -le $warm[1] + 2) "100 times shown, hidden and menu: GDI $($warm[0]) -> $($end[0]), USER $($warm[1]) -> $($end[1])"
  $created = [U]::RegisterWindowMessage('TaskbarCreated'); foreach ($i in 1..100) { Host $created }
  Start-Sleep 1; Check ((& $count)[0] -le $warm[0] + 2 -and [U]::HasIcon($h)) 'icon: added again 100 times'
  [U]::Type((Item 'pixels'), '77'); Host 0x12
  Check ($p.WaitForExit(5000)) 'it closes'

  # On
  Open @{ start_active = $true; mouse_interval_seconds = 5; minimize_on_close = $true; theme = 'dark' }
  Check (Until { [U]::Background($main) -eq 0x181B16 }) 'theme: dark from the start'
  Check (Until { (Actions) -eq 1 } 8000) 'on: the first action is in the log'
  $first = Text 'log'
  Tray 0x205; $null = Until { Has '#32768' }
  Check (Until { (Actions) -eq 2 -and (Text 'log') -ne $first } 8000) 'on: actions continue with the menu open'
  Host 0x1F; $null = Until { -not (Has '#32768') }
  Tab 0x27; [U]::Type((Item 'workStart'), '07:00'); Tab 0x25; $null = Until { Has '#32770' }
  $before = Text 'log'
  Check ((Until { (Text 'log') -ne $before } 8000) -and (Has '#32770')) 'on: actions continue while the app asks'
  Answer 6; Start-Sleep -Milliseconds 300
  Check ((Saved).work_start -eq '07:00' -and (Selected) -eq 0) 'unsaved: Yes saves and changes the tab'
  Check (-not (Saved).tray_hint_shown) 'balloon: not shown yet'
  Close; $null = Until { -not (Visible) }; Start-Sleep 1  # reading at once could keep the app from replacing the file
  Check (Until { (Saved).tray_hint_shown }) 'balloon: shown once and remembered'
  Host 0x12; Check ($p.WaitForExit(5000) -and $p.ExitCode -eq 0) 'it closes while on'

  # The choices of the installer, and the notice of new versions (ADR 0025 and 0026)
  function Release([string]$tag) { "{`"tag_name`":`"$tag`",`"html_url`":`"https://github.com/opn-build/OpenAlive/releases/tag/$tag`"}" | Set-Content (Join-Path $dir 'release.json') -Encoding ASCII }
  Release 'v9.0.0'
  '{"language":"es","update_check":true}' | Set-Content (Join-Path $dir 'setup.json') -Encoding ASCII
  Open @{ start_active = $true; mouse_interval_seconds = 5; language = 'en' }
  Check ((Saved).language -eq 'es' -and (Saved).update_check -and -not (Test-Path (Join-Path $dir 'setup.json'))) 'installer: its choices are saved and setup.json is deleted'
  Check ((Text 'updateCheck') -match '^Avisarme cuando') 'installer: the app is in its language'
  Click 'updateCheck'; $off = -not (Saved).update_check; Click 'updateCheck'; Start-Sleep 2
  Check ($off -and (Saved).update_check) 'updates: the option is saved at once'
  Check ((Saved).update_checked -eq 0 -and -not (Saved).update_notified) 'updates: nothing is asked while active'
  Click 'badge'; Start-Sleep 1  # reading the file at the same time would keep the app from replacing it
  Check ((Saved).update_notified -eq 'v9.0.0' -and (Saved).update_checked -gt 0) 'updates: asks and tells when it stops being active'
  $asked = (Saved).update_checked; Release 'v9.1.0'; Start-Sleep 1
  Click 'updateCheck'; Click 'updateCheck'; Start-Sleep 1
  Check ((Saved).update_checked -eq $asked -and (Saved).update_notified -eq 'v9.0.0') 'updates: not asked again the same day'
  Host 0x12; $null = $p.WaitForExit(5000)
} finally {
  if ($p -and -not $p.HasExited) { $p.Kill(); $null = $p.WaitForExit(2000) }
  Remove-Item $key -Recurse -ErrorAction Ignore
  Start-Sleep -Milliseconds 300; Remove-Item $dir -Recurse -Force -ErrorAction Ignore
}
if ($bad) { "$bad failed"; exit 1 } else { 'all passed' }
