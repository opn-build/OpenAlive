; OpenAlive (Go) — Inno Setup 6.5+ script
; No admin required  |  Installs to %LOCALAPPDATA%\OpenAlive
; The Go build is a single native exe (no runtime, no onedir folder).
; The language picked in the setup wizard becomes the app language: it is
; written to config.json next to the exe, keeping any other saved setting.
;
; build_release.sh passes /DAppVersion=<main.go Version> and /O<release dir>.

#define AppName      "OpenAlive"
#ifndef AppVersion
  #define AppVersion "1.4.0"
#endif
#define AppPublisher "opn-build"
#define AppURL       "https://github.com/opn-build/OpenAlive-Releases"
#define AppExeName   "OpenAlive.exe"

[Setup]
AppId={{6F4E2A1B-8C3D-4E5F-9A7B-2C1D3E4F5A6B}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#AppPublisher}
AppPublisherURL={#AppURL}
AppSupportURL={#AppURL}
AppUpdatesURL={#AppURL}/releases
; Same name as the app's single-instance mutex: setup asks to close a
; running OpenAlive before replacing the exe.
AppMutex=OpenAliveSingleInstance_v1

DefaultDirName={localappdata}\{#AppName}
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
DisableDirPage=yes

PrivilegesRequired=lowest
MinVersion=10.0
ArchitecturesAllowed=x64compatible

ShowLanguageDialog=yes

SetupIconFile=..\assets\icon.ico
UninstallDisplayIcon={app}\{#AppExeName}

OutputDir=Output
OutputBaseFilename={#AppName}_Setup_v{#AppVersion}
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern

VersionInfoVersion={#AppVersion}
VersionInfoCompany={#AppPublisher}
VersionInfoDescription={#AppName} Setup
VersionInfoProductName={#AppName}
VersionInfoProductVersion={#AppVersion}

; Same order as the app's language list (internal/ui langOptions).
[Languages]
Name: "es";   MessagesFile: "compiler:Languages\Spanish.isl"
Name: "en";   MessagesFile: "compiler:Default.isl"
Name: "ptBR"; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"
Name: "fr";   MessagesFile: "compiler:Languages\French.isl"
Name: "ja";   MessagesFile: "compiler:Languages\Japanese.isl"
Name: "zhCN"; MessagesFile: "Languages\ChineseSimplified.isl"
Name: "ko";   MessagesFile: "compiler:Languages\Korean.isl"
; Inno Setup has no Haitian Creole translation: the wizard is in English,
; the app itself starts in Kreyòl.
Name: "ht";   MessagesFile: "compiler:Default.isl"

[LangOptions]
ht.LanguageName=Kreyòl ayisyen

; AppLang is the code the app expects in config.json (i18n order).
[CustomMessages]
es.AppLang=es
en.AppLang=en
ptBR.AppLang=pt-BR
fr.AppLang=fr
ja.AppLang=ja
zhCN.AppLang=zh-CN
ko.AppLang=ko
ht.AppLang=ht

[Tasks]
Name: "desktopicon"; \
  Description: "{cm:CreateDesktopIcon}"; \
  GroupDescription: "{cm:AdditionalIcons}"; \
  Flags: unchecked

[Files]
; Single native exe produced by build_release.sh
Source: "..\build\OpenAlive.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\{#AppName}";                          Filename: "{app}\{#AppExeName}"
Name: "{group}\{cm:UninstallProgram,{#AppName}}";    Filename: "{uninstallexe}"
Name: "{userdesktop}\{#AppName}";                    Filename: "{app}\{#AppExeName}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#AppExeName}"; \
  Description: "{cm:LaunchProgram,{#AppName}}"; \
  Flags: nowait postinstall skipifsilent

[UninstallRun]
Filename: "reg.exe"; \
  Parameters: "delete ""HKCU\Software\Microsoft\Windows\CurrentVersion\Run"" /v {#AppName} /f"; \
  Flags: runhidden; RunOnceId: "RemoveAutostart"

[UninstallDelete]
Type: files; Name: "{app}\config.json"

[Code]
// SetJSONLanguage returns json with its "language" value set to lang. The
// file is the flat object written by the app (encoding/json, indented), so a
// plain scan for the key is enough; a missing key is added after the "{".
function SetJSONLanguage(json, lang: String): String;
var
  p, q: Integer;
  rest: String;
begin
  p := Pos('"language"', json);
  if p = 0 then begin
    p := Pos('{', json);
    if p = 0 then begin
      Result := '{"language": "' + lang + '"}';
      exit;
    end;
    rest := Copy(json, p + 1, MaxInt);
    if Copy(Trim(rest), 1, 1) = '}' then
      Result := Copy(json, 1, p) + #13#10 + '  "language": "' + lang + '"' + #13#10 + rest
    else
      Result := Copy(json, 1, p) + #13#10 + '  "language": "' + lang + '",' + rest;
    exit;
  end;
  // Skip the key, then find the opening and closing quotes of its value.
  rest := Copy(json, p + 10, MaxInt);
  q := Pos('"', rest);
  if q = 0 then begin
    Result := json;
    exit;
  end;
  p := p + 10 + q;  // first char of the value
  rest := Copy(json, p, MaxInt);
  q := Pos('"', rest);
  if q = 0 then begin
    Result := json;
    exit;
  end;
  Result := Copy(json, 1, p - 1) + lang + Copy(json, p + q - 1, MaxInt);
end;

procedure WriteAppLanguage();
var
  path, lang: String;
  json: AnsiString;
begin
  path := ExpandConstant('{app}\config.json');
  lang := ExpandConstant('{cm:AppLang}');
  if FileExists(path) and LoadStringFromFile(path, json) then
    json := SetJSONLanguage(String(json), lang)
  else
    json := '{' + #13#10 + '  "language": "' + lang + '"' + #13#10 + '}' + #13#10;
  if not SaveStringToFile(path, json, False) then
    Log('Could not write ' + path);
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssPostInstall then
    WriteAppLanguage();
end;
