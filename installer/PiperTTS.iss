; Piper TTS - SAPI 5 edition. Compiled by `python build.py installer`:
;   ISCC /DMyAppVersion=<ver> /DStageDir=<dist\stage> /DOutputDir=<dist> installer\PiperTTS.iss
; The [Files] list mirrors dist\stage file by file. A file that a SAPI program still held while `build.py stage`
; ran is left there renamed to *.old: explicit names and Excludes: "*.old" keep those out of the setup.
#ifndef MyAppVersion
  #define MyAppVersion "0.0.0"
#endif
#ifndef StageDir
  #define StageDir "..\dist\stage"
#endif
#ifndef OutputDir
  #define OutputDir "..\dist"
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
CloseApplications=yes
CloseApplicationsFilter=*.exe,*.dll
RestartApplications=no

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "defaultvoice"; Description: "Make Piper TTS my default Windows voice"; Flags: unchecked

[Dirs]
Name: "{commonappdata}\Piper TTS"; Permissions: users-modify
Name: "{commonappdata}\Piper TTS\voices"; Permissions: users-modify

[Files]
Source: "{#StageDir}\bin\x64\PiperSapi.dll"; DestDir: "{app}\bin\x64"; Flags: ignoreversion regserver 64bit restartreplace uninsrestartdelete
Source: "{#StageDir}\bin\x86\PiperSapi.dll"; DestDir: "{app}\bin\x86"; Flags: ignoreversion regserver 32bit restartreplace uninsrestartdelete
Source: "{#StageDir}\bin\PiperSapiHost.exe"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#StageDir}\bin\PiperVoiceSettings.exe"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#StageDir}\bin\piper.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#StageDir}\bin\onnxruntime.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#StageDir}\bin\onnxruntime_providers_shared.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#StageDir}\bin\msvcp140.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#StageDir}\bin\msvcp140_1.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#StageDir}\bin\vcruntime140.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#StageDir}\bin\vcruntime140_1.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#StageDir}\espeak-ng-data\*"; Excludes: "*.old"; DestDir: "{app}\espeak-ng-data"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#StageDir}\LICENSES\*"; Excludes: "*.old"; DestDir: "{app}\LICENSES"; Flags: ignoreversion
Source: "{#StageDir}\voices\{#BundledVoice}.onnx"; DestDir: "{commonappdata}\Piper TTS\voices"; Flags: ignoreversion
Source: "{#StageDir}\voices\{#BundledVoice}.onnx.json"; DestDir: "{commonappdata}\Piper TTS\voices"; Flags: ignoreversion
Source: "{#StageDir}\voices\{#BundledVoice}.MODEL_CARD"; DestDir: "{commonappdata}\Piper TTS\voices"; Flags: ignoreversion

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
Filename: "{app}\bin\PiperSapiHost.exe"; Parameters: "--shutdown-all --voices-dir ""{commonappdata}\Piper TTS\voices"""; Flags: runhidden waituntilterminated; RunOnceId: "StopPiperHosts"

[UninstallDelete]
Type: dirifempty; Name: "{commonappdata}\Piper TTS\voices"
Type: dirifempty; Name: "{commonappdata}\Piper TTS"

[Code]
var
  ResultCode: Integer;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  { On an upgrade, stop the running hosts so piper.dll and the host exe can be replaced. }
  if (CurStep = ssInstall) and FileExists(ExpandConstant('{app}\bin\PiperSapiHost.exe')) then
    Exec(ExpandConstant('{app}\bin\PiperSapiHost.exe'),
         '--shutdown-all --voices-dir "' + ExpandConstant('{commonappdata}\Piper TTS\voices') + '"',
         '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
end;
