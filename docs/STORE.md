# Microsoft Store

How to prepare a submission. The decision is in
[ADR 0029](adr/0029-microsoft-store.md).

## Package

The name `OpenAlive` is reserved in Partner Center, and `installer/msix/AppxManifest.xml`
has the values of its **Product identity** page.

1. Build with `sh cpp/tools/package_store.sh`.
2. Upload `Releases/<version>/OpenAlive_Store_v<version>.msix`. It is not signed: the
   Store signs it.

The manifest declares 7 of the 8 languages of the app. Haitian Creole (`ht`) is not one
of the languages of the Microsoft Store, which only has `fr-ht`, and that is French. The
app still offers it in Settings.

## Checks before a submission

With developer mode on and any other OpenAlive closed, in PowerShell:

```powershell
Add-AppxPackage -Register cpp\build\store\AppxManifest.xml
```

- [ ] Settings are kept after closing and opening the app.
- [ ] The box to start with Windows changes OpenAlive in Settings > Apps > Startup, and
      the app starts after signing in again.
- [ ] Turned on in Windows with the app closed, the box is checked when it opens. Changed
      in Windows with the app open, saving another setting keeps it and corrects the box.
- [ ] Turned off in Windows, checking the box in the app and saving reports the error once
      and unchecks the box. Saving another setting does not report it again.
- [ ] Measure the startup with the package installed: the app asks Windows about the
      startup task before showing the window, and waits up to 3 seconds.
- [ ] The Support tab has no notice of new versions.
- [ ] Tray icon, second start, and the pointer moves when the status is Active.
- [ ] Uninstalling leaves nothing in `%LOCALAPPDATA%\Packages`.
- [ ] The Windows App Certification Kit passes.

## Listing

**Short description**

> Keeps your session active during your work hours, from the system tray.

**Description**

> OpenAlive keeps your Windows session active while you are away from the keyboard. At the
> interval you set, it moves the pointer a short distance. It can also press a key you
> choose.
>
> - You can set work hours and a lunch break. It does nothing outside those hours or
>   during lunch
> - It waits while you are using the PC or the session is locked
> - Light and dark themes, 8 languages
> - Uses about 3 MB of memory in the tray
> - No accounts, ads or telemetry
>
> Free and open source (GPL v3). Follow the rules of your workplace about
> locking your PC.

**Privacy policy:** `PRIVACY.md`, at a public address.

## Notes for certification

> OpenAlive is an open source Win32 utility. Source: https://github.com/opn-build/OpenAlive
>
> Main function: when the user turns it on, it calls SendInput at the chosen interval to
> move the pointer a short distance and back, and optionally to press one key, so that
> the session does not become idle. It does nothing while the user is using the PC,
> outside the chosen hours or while the session is locked. It does not read what is typed.
>
> To test: turn it on with the button of the Status tab, set the interval to 5 seconds in
> Settings and leave the mouse still. The activity log shows each action. Closing the
> window may leave the app in the tray; right-click its icon to exit.
>
> runFullTrust: it is a Win32 desktop app that needs SendInput, a tray icon and the time
> of the last input. It does not ask for administrator rights.
>
> ShellExecuteW, which the certification kit lists under blocked executables, only opens
> the Ko-fi page and the source code in the browser, when the user clicks. The app starts
> no other program.
>
> Startup: the startup task is off until the user checks the box in Settings.
>
> The Support tab opens a Ko-fi page in the browser for voluntary donations. Nothing is
> given or unlocked in return.
