; Piper TTS - SAPI 5 edition. Compiled by `python build.py installer`:
;   ISCC /DMyAppVersion=<ver> /DStageDir=<dist\stage> /DOutputDir=<dist> /DSourceZip=<dist\PiperTTS-Source-<ver>.zip>
;        installer\PiperTTS.iss
; The [Files] list mirrors dist\stage file by file, plus the source zip (made just before, outside the stage). A file
; that a SAPI program still held while `build.py stage` ran is left there renamed to *.old: explicit names and
; Excludes: "*.old" keep those out of the setup.
#ifndef MyAppVersion
  #define MyAppVersion "0.0.0"
#endif
#ifndef StageDir
  #define StageDir "..\dist\stage"
#endif
#ifndef OutputDir
  #define OutputDir "..\dist"
#endif
#ifndef SourceZip
  #define SourceZip OutputDir + "\PiperTTS-Source-" + MyAppVersion + ".zip"
#endif
#define MyAppName "Piper TTS"
#define EngineClsid "{{D845E8A9-1AB1-43D1-911B-81B81F7BCD0F}"
#define BundledVoice "en_GB-northern_english_male-medium"
#define TokenKey "SOFTWARE\Microsoft\Speech\Voices\Tokens\PiperTTS"

[Setup]
AppId={{44A89756-09F7-42AD-8D7F-9EB08FBB32F2}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher=Piper TTS SAPI 5 edition
AppComments=Piper neural text to speech as a Windows SAPI 5 voice
VersionInfoVersion={#MyAppVersion}
DefaultDirName={autopf}\Piper TTS
DefaultGroupName=Piper TTS
DisableProgramGroupPage=yes
DisableWelcomePage=no
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
OutputDir={#OutputDir}
OutputBaseFilename=PiperTTS-Setup-{#MyAppVersion}
Compression=lzma2/ultra64
SolidCompression=yes
LZMAUseSeparateProcess=yes
WizardStyle=modern
LicenseFile={#StageDir}\LICENSES\GPL-3.0.txt
InfoBeforeFile=info-before.txt
SetupIconFile=piper.ico
UninstallDisplayIcon={app}\bin\PiperVoiceSettings.exe
UninstallDisplayName={#MyAppName}
; Setup may close the host and the Settings window, never a SAPI program (a screen reader) because it holds
; PiperSapi.dll: that DLL is replaced at the next restart instead (restartreplace).
CloseApplications=yes
CloseApplicationsFilter=*.exe,*.dll
CloseApplicationsFilterExcludes=PiperSapi.dll
RestartApplications=no

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "defaultvoice"; Description: "Make Piper TTS my default Windows voice"; Flags: unchecked

[Dirs]
; Users may add voices: Modify on the voices folder only (PrepareToInstall refuses links at either path).
Name: "{commonappdata}\Piper TTS"
Name: "{commonappdata}\Piper TTS\voices"; Permissions: users-modify

[Files]
Source: "{#StageDir}\bin\x64\PiperSapi.dll"; DestDir: "{app}\bin\x64"; Flags: ignoreversion regserver 64bit restartreplace uninsrestartdelete
Source: "{#StageDir}\bin\x86\PiperSapi.dll"; DestDir: "{app}\bin\x86"; Flags: ignoreversion regserver 32bit restartreplace uninsrestartdelete
; The host's files: a host that a SAPI program starts again between the shutdown in CurStepChanged and the copy (or
; the uninstaller's delete) holds them, so they too are replaced or deleted at the next restart instead of failing.
; piper.dll before PiperSapiHost.exe: an old host runs with either piper.dll, a new host needs the new one (it cancels
; through it). A screen reader starts a host again within seconds of a shutdown, so a host may start between two copies.
Source: "{#StageDir}\bin\piper.dll"; DestDir: "{app}\bin"; Flags: ignoreversion restartreplace uninsrestartdelete
Source: "{#StageDir}\bin\PiperSapiHost.exe"; DestDir: "{app}\bin"; Flags: ignoreversion restartreplace uninsrestartdelete
Source: "{#StageDir}\bin\PiperVoiceSettings.exe"; DestDir: "{app}\bin"; Flags: ignoreversion restartreplace uninsrestartdelete
Source: "{#StageDir}\bin\onnxruntime.dll"; DestDir: "{app}\bin"; Flags: ignoreversion restartreplace uninsrestartdelete
Source: "{#StageDir}\bin\onnxruntime_providers_shared.dll"; DestDir: "{app}\bin"; Flags: ignoreversion restartreplace uninsrestartdelete
Source: "{#StageDir}\bin\msvcp140.dll"; DestDir: "{app}\bin"; Flags: ignoreversion restartreplace uninsrestartdelete
Source: "{#StageDir}\bin\msvcp140_1.dll"; DestDir: "{app}\bin"; Flags: ignoreversion restartreplace uninsrestartdelete
Source: "{#StageDir}\bin\vcruntime140.dll"; DestDir: "{app}\bin"; Flags: ignoreversion restartreplace uninsrestartdelete
Source: "{#StageDir}\bin\vcruntime140_1.dll"; DestDir: "{app}\bin"; Flags: ignoreversion restartreplace uninsrestartdelete
Source: "{#StageDir}\espeak-ng-data\*"; Excludes: "*.old"; DestDir: "{app}\espeak-ng-data"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#StageDir}\LICENSES\*"; Excludes: "*.old"; DestDir: "{app}\LICENSES"; Flags: ignoreversion
; The normalization bias dictionaries (spec 3.4a); the uninstaller removes them, and the folder with {app}.
Source: "{#StageDir}\bias\*.json"; DestDir: "{app}\bias"; Flags: ignoreversion
; The GPL source offer (LICENSES\README.txt points here). `build.py source-zip` makes it from a git checkout only.
Source: "{#SourceZip}"; DestDir: "{app}\source"; Flags: ignoreversion skipifsourcedoesntexist
; comparetimestamp: a newer copy of the bundled voice that the user put there is kept.
; InstallBundledVoice: left out when the user has removed it and has other voices (spec 3.6, 1.7).
Source: "{#StageDir}\voices\{#BundledVoice}.onnx"; DestDir: "{commonappdata}\Piper TTS\voices"; Flags: ignoreversion comparetimestamp; Check: InstallBundledVoice
Source: "{#StageDir}\voices\{#BundledVoice}.onnx.json"; DestDir: "{commonappdata}\Piper TTS\voices"; Flags: ignoreversion comparetimestamp; Check: InstallBundledVoice
Source: "{#StageDir}\voices\{#BundledVoice}.MODEL_CARD"; DestDir: "{commonappdata}\Piper TTS\voices"; Flags: ignoreversion comparetimestamp; Check: InstallBundledVoice

[Registry]
Root: HKLM64; Subkey: "{#TokenKey}"; Flags: uninsdeletekey
Root: HKLM64; Subkey: "{#TokenKey}"; ValueType: string; ValueName: ""; ValueData: "Piper TTS"
Root: HKLM64; Subkey: "{#TokenKey}"; ValueType: string; ValueName: "809"; ValueData: "Piper TTS"
Root: HKLM64; Subkey: "{#TokenKey}"; ValueType: string; ValueName: "CLSID"; ValueData: "{#EngineClsid}"
Root: HKLM64; Subkey: "{#TokenKey}"; ValueType: string; ValueName: "InstallDir"; ValueData: "{app}"
Root: HKLM64; Subkey: "{#TokenKey}"; ValueType: string; ValueName: "VoicesDir"; ValueData: "{commonappdata}\Piper TTS\voices"
Root: HKLM64; Subkey: "{#TokenKey}"; ValueType: string; ValueName: "DefaultVoice"; ValueData: "{#BundledVoice}"
Root: HKLM64; Subkey: "{#TokenKey}\Attributes"; ValueType: string; ValueName: "Name"; ValueData: "Piper TTS"
Root: HKLM64; Subkey: "{#TokenKey}\Attributes"; ValueType: string; ValueName: "Vendor"; ValueData: "Piper (OHF-Voice)"
Root: HKLM64; Subkey: "{#TokenKey}\Attributes"; ValueType: string; ValueName: "Language"; ValueData: "809;409"
Root: HKLM64; Subkey: "{#TokenKey}\Attributes"; ValueType: string; ValueName: "Gender"; ValueData: "Male"
Root: HKLM64; Subkey: "{#TokenKey}\Attributes"; ValueType: string; ValueName: "Age"; ValueData: "Adult"
Root: HKLM64; Subkey: "{#TokenKey}\Attributes"; ValueType: string; ValueName: "Version"; ValueData: "{#MyAppVersion}"
Root: HKLM64; Subkey: "{#TokenKey}\UI\EngineProperties"; ValueType: string; ValueName: "CLSID"; ValueData: "{#EngineClsid}"
Root: HKLM32; Subkey: "{#TokenKey}"; Flags: uninsdeletekey
Root: HKLM32; Subkey: "{#TokenKey}"; ValueType: string; ValueName: ""; ValueData: "Piper TTS"
Root: HKLM32; Subkey: "{#TokenKey}"; ValueType: string; ValueName: "809"; ValueData: "Piper TTS"
Root: HKLM32; Subkey: "{#TokenKey}"; ValueType: string; ValueName: "CLSID"; ValueData: "{#EngineClsid}"
Root: HKLM32; Subkey: "{#TokenKey}"; ValueType: string; ValueName: "InstallDir"; ValueData: "{app}"
Root: HKLM32; Subkey: "{#TokenKey}"; ValueType: string; ValueName: "VoicesDir"; ValueData: "{commonappdata}\Piper TTS\voices"
Root: HKLM32; Subkey: "{#TokenKey}"; ValueType: string; ValueName: "DefaultVoice"; ValueData: "{#BundledVoice}"
Root: HKLM32; Subkey: "{#TokenKey}\Attributes"; ValueType: string; ValueName: "Name"; ValueData: "Piper TTS"
Root: HKLM32; Subkey: "{#TokenKey}\Attributes"; ValueType: string; ValueName: "Vendor"; ValueData: "Piper (OHF-Voice)"
Root: HKLM32; Subkey: "{#TokenKey}\Attributes"; ValueType: string; ValueName: "Language"; ValueData: "809;409"
Root: HKLM32; Subkey: "{#TokenKey}\Attributes"; ValueType: string; ValueName: "Gender"; ValueData: "Male"
Root: HKLM32; Subkey: "{#TokenKey}\Attributes"; ValueType: string; ValueName: "Age"; ValueData: "Adult"
Root: HKLM32; Subkey: "{#TokenKey}\Attributes"; ValueType: string; ValueName: "Version"; ValueData: "{#MyAppVersion}"
Root: HKLM32; Subkey: "{#TokenKey}\UI\EngineProperties"; ValueType: string; ValueName: "CLSID"; ValueData: "{#EngineClsid}"

[Icons]
Name: "{group}\Piper TTS Voice Settings"; Filename: "{app}\bin\PiperVoiceSettings.exe"
Name: "{group}\Uninstall Piper TTS"; Filename: "{uninstallexe}"

[Run]
Filename: "{app}\bin\PiperVoiceSettings.exe"; Parameters: "--set-default"; Flags: runhidden runasoriginaluser waituntilterminated; Tasks: defaultvoice
Filename: "{app}\bin\PiperVoiceSettings.exe"; Description: "Open Piper TTS Voice Settings"; Flags: postinstall nowait skipifsilent runasoriginaluser

[UninstallRun]
Filename: "{app}\bin\PiperSapiHost.exe"; Parameters: "--shutdown-all --voices-dir ""{commonappdata}\Piper TTS\voices"""; Flags: runhidden waituntilterminated skipifdoesntexist; RunOnceId: "StopPiperHosts"

[InstallDelete]
; An upgrade drops the older versions' source zips; [Files] then installs this version's.
Type: files; Name: "{app}\source\PiperTTS-Source-*.zip"

[UninstallDelete]
Type: dirifempty; Name: "{commonappdata}\Piper TTS\voices"
Type: dirifempty; Name: "{commonappdata}\Piper TTS"

[Code]
const
  WM_CLOSE = $0010;   { FILE_ATTRIBUTE_REPARSE_POINT ($400) is predefined }
  SettingsWindowTitle = 'Piper TTS Voice Settings';

var
  ResultCode: Integer;
  BundledVoiceDecided, BundledVoiceWanted: Boolean;

function GetFileAttributesW(lpFileName: String): DWORD;
  external 'GetFileAttributesW@kernel32.dll stdcall';

{ True when Path exists and is a junction or a symbolic link (one whose target is gone included). }
function IsLink(const Path: String): Boolean;
var
  Attributes: DWORD;
begin
  Attributes := GetFileAttributesW(Path);
  Result := (Attributes <> $FFFFFFFF) and ((Attributes and FILE_ATTRIBUTE_REPARSE_POINT) <> 0);
end;

function LinkMessage(const Folder: String): String;
begin
  Result := 'The folder ' + Folder + ' is a link, which Piper TTS cannot use. Remove it and run Setup again.';
end;

{ Runs before [Dirs]. Any user may create folders in ProgramData: a link made at either path would carry the voices
  folder's Users Modify (and the voice files) to wherever it points. A non-empty result stops Setup (exit code 7). }
function DataFolderLinkMessage(): String;
var
  Data: String;
begin
  Data := ExpandConstant('{commonappdata}\Piper TTS');
  if IsLink(Data) then
    Result := LinkMessage(Data)
  else if IsLink(Data + '\voices') then
    Result := LinkMessage(Data + '\voices')
  else
    Result := '';
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  Result := DataFolderLinkMessage();
end;

{ The [Files] check of the bundled voice (spec 3.6, 1.7): its files are installed when the voices folder already holds
  its model (they are updated as before) or holds no model of another voice (a first install, an emptied folder). A user
  who removed the bundled voice and has other voices does not get it back. Decided once, at the first call, so the
  three files go together; Setup's log says which way. }
function InstallBundledVoice(): Boolean;
var
  Voices: String;
  Found: TFindRec;
  Other: Boolean;
begin
  if not BundledVoiceDecided then begin
    Voices := ExpandConstant('{commonappdata}\Piper TTS\voices');
    Other := False;
    if not FileExists(Voices + '\{#BundledVoice}.onnx') and FindFirst(Voices + '\*.onnx', Found) then begin
      try
        repeat
          { the pattern also matches short names ("a.onnx_old"): the name itself must end in ".onnx" }
          if ((Found.Attributes and FILE_ATTRIBUTE_DIRECTORY) = 0) and
             (CompareText(ExtractFileExt(Found.Name), '.onnx') = 0) then
            Other := True;
        until Other or not FindNext(Found);
      finally
        FindClose(Found);
      end;
    end;
    BundledVoiceWanted := not Other;
    BundledVoiceDecided := True;
    if BundledVoiceWanted then
      Log('The bundled voice is installed.')
    else
      Log('The bundled voice is left out: it is not in the voices folder and another voice is.');
  end;
  Result := BundledVoiceWanted;
end;

procedure CurStepChanged(CurStep: TSetupStep);
var
  Problem: String;
begin
  { On an upgrade, stop the running hosts so piper.dll and the host exe can be replaced (it waits for them to exit). }
  if (CurStep = ssInstall) and FileExists(ExpandConstant('{app}\bin\PiperSapiHost.exe')) then
    Exec(ExpandConstant('{app}\bin\PiperSapiHost.exe'),
         '--shutdown-all --voices-dir "' + ExpandConstant('{commonappdata}\Piper TTS\voices') + '"',
         '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
  { The links again, right before [Dirs]: the voices folder's Users Modify lets a user replace it with a link while the
    pages after PrepareToInstall and the shutdown above wait. Abort here ends Setup before anything is installed. }
  if CurStep = ssInstall then begin
    Problem := DataFolderLinkMessage();
    if Problem <> '' then begin
      Log(Problem);
      SuppressibleMsgBox(Problem, mbCriticalError, MB_OK, IDOK);
      Abort;
    end;
  end;
end;

{ The Settings window runs from bin: close it, as its Cancel button would (nothing is saved), so that its exe can be
  deleted. A window still there after 3 s only keeps the exe until the next restart (uninsrestartdelete). Not from
  InitializeUninstall: that runs before Uninstall asks "Are you sure", and a No there must leave the window, and what
  is not yet saved in it, alone. }
procedure CloseSettingsWindow();
var
  Wnd, Posted: HWND;
  Waited: Integer;
begin
  Posted := 0;
  Waited := 0;
  Wnd := FindWindowByWindowName(SettingsWindowTitle);
  while (Wnd <> 0) and (Waited < 3000) do begin
    if Wnd <> Posted then begin   { once per window: a second one open is closed too }
      PostMessage(Wnd, WM_CLOSE, 0, 0);
      Posted := Wnd;
    end;
    Sleep(100);
    Waited := Waited + 100;
    Wnd := FindWindowByWindowName(SettingsWindowTitle);
  end;
  if Posted <> 0 then begin
    if Wnd = 0 then
      Log('The Piper TTS Voice Settings window was closed.')
    else
      Log('The Piper TTS Voice Settings window is still open: its exe is deleted at the next restart.');
  end;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usUninstall then
    CloseSettingsWindow();
end;
