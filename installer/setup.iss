; OpenAlive (C++) - Inno Setup 6.5+ script, see docs/adr/0026-installer.md
; No administrator rights. Installs in %LOCALAPPDATA%\OpenAlive, over v1.3.0 too.
;
; cpp/tools/package.sh passes /DAppVersion and /DAppExe. The other names change only to
; try the installer without touching the real application.

#ifndef AppVersion
  #error Build it with cpp/tools/package.sh
#endif
#ifndef AppName
  #define AppName "OpenAlive"
#endif
#ifndef AppGuid
  #define AppGuid "6F4E2A1B-8C3D-4E5F-9A7B-2C1D3E4F5A6B"
#endif
; The one of the single instance, in cpp/platform/single_instance.hpp.
#ifndef AppInstance
  #define AppInstance "OpenAliveSingleInstance_v1"
#endif
#define AppPublisher "opn-build"
#define AppURL       "https://github.com/opn-build/OpenAlive"
#define AppExeName   "OpenAlive.exe"

[Setup]
AppId={{{#AppGuid}}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#AppPublisher}
AppPublisherURL={#AppURL}
AppSupportURL={#AppURL}
AppUpdatesURL={#AppURL}/releases
AppMutex={#AppInstance}

DefaultDirName={localappdata}\{#AppName}
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes

PrivilegesRequired=lowest
MinVersion=10.0
ArchitecturesAllowed=x64compatible
ShowLanguageDialog=yes

SetupIconFile=..\assets\icon.ico
UninstallDisplayIcon={app}\{#AppExeName}

OutputDir=Output
OutputBaseFilename={#AppName}_Setup_v{#AppVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

VersionInfoVersion={#AppVersion}
VersionInfoCompany={#AppPublisher}
VersionInfoDescription={#AppName} Setup
VersionInfoProductName={#AppName}
VersionInfoProductVersion={#AppVersion}

; In the order of the list of the app.
[Languages]
Name: "es";   MessagesFile: "compiler:Languages\Spanish.isl"
Name: "en";   MessagesFile: "compiler:Default.isl"
Name: "ptBR"; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"
Name: "fr";   MessagesFile: "compiler:Languages\French.isl"
Name: "ja";   MessagesFile: "compiler:Languages\Japanese.isl"
Name: "zhCN"; MessagesFile: "Languages\ChineseSimplified.isl"
Name: "ko";   MessagesFile: "compiler:Languages\Korean.isl"
; Inno Setup has no Haitian Creole: this wizard is in English and the app in Creole.
Name: "ht";   MessagesFile: "compiler:Default.isl"

[LangOptions]
ht.LanguageName=Kreyòl ayisyen

; AppLang is the code of config.json; UpdateNotice says what the app
; explains in a tooltip (ADR 0027).
[CustomMessages]
es.AppLang=es
en.AppLang=en
ptBR.AppLang=pt-BR
fr.AppLang=fr
ja.AppLang=ja
zhCN.AppLang=zh-CN
ko.AppLang=ko
ht.AppLang=ht
es.UpdateNotice=Avisar de nuevas versiones (consulta GitHub una vez al día)
en.UpdateNotice=Notify me of new versions (checks GitHub once a day)
ptBR.UpdateNotice=Avisar sobre novas versões (consulta o GitHub uma vez por dia)
fr.UpdateNotice=M'avertir des nouvelles versions (consulte GitHub 1 fois par jour)
ja.UpdateNotice=新しいバージョンを通知する（1日1回 GitHub を確認）
zhCN.UpdateNotice=有新版本时通知我（每天检查一次 GitHub）
ko.UpdateNotice=새 버전 알림 (하루에 한 번 GitHub 확인)
ht.UpdateNotice=Avèti m lè gen nouvo vèsyon (tcheke GitHub yon fwa pa jou)

[Tasks]
Name: "updatenotice"; Description: "{cm:UpdateNotice}"
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#AppExe}"; DestDir: "{app}"; DestName: "{#AppExeName}"; Flags: ignoreversion

[InstallDelete]
; The shortcut of v1.3.0, which was in Spanish for everyone.
Type: files; Name: "{group}\Desinstalar {#AppName}.lnk"

[Icons]
Name: "{group}\{#AppName}";                       Filename: "{app}\{#AppExeName}"
Name: "{group}\{cm:UninstallProgram,{#AppName}}"; Filename: "{uninstallexe}"
Name: "{userdesktop}\{#AppName}";                 Filename: "{app}\{#AppExeName}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#AppExeName}"; Description: "{cm:LaunchProgram,{#AppName}}"; Flags: nowait postinstall skipifsilent

[UninstallRun]
Filename: "reg.exe"; Parameters: "delete ""HKCU\Software\Microsoft\Windows\CurrentVersion\Run"" /v {#AppName} /f"; Flags: runhidden; RunOnceId: "RemoveAutostart"

[UninstallDelete]
Type: files; Name: "{app}\setup.json"

[Code]
var
  NoticeShown: Boolean;

function ConfigPath(): String;
begin
  Result := ExpandConstant('{app}\config.json');
end;

// When updating, the option starts as the app has it. The app always writes the key
// with one space; without the key, as in v1.3.0, the option stays checked.
procedure CurPageChanged(CurPageID: Integer);
var
  Json: AnsiString;
begin
  if (CurPageID <> wpSelectTasks) or NoticeShown then exit;
  NoticeShown := True;
  if not LoadStringFromFile(ConfigPath(), Json) then exit;
  if Pos('"update_check": false', String(Json)) > 0 then
    WizardSelectTasks('!updatenotice')
  else
    WizardSelectTasks('updatenotice');
end;

// The app reads the choices at its next start and deletes the file.
procedure CurStepChanged(CurStep: TSetupStep);
var
  Notice: String;
begin
  if CurStep <> ssPostInstall then exit;
  if WizardSilent() and FileExists(ConfigPath()) then exit;
  if WizardIsTaskSelected('updatenotice') then Notice := 'true' else Notice := 'false';
  if not SaveStringToFile(ExpandConstant('{app}\setup.json'),
      '{"language":"' + ExpandConstant('{cm:AppLang}') + '","update_check":' + Notice + '}', False) then
    Log('Could not write setup.json');
end;
