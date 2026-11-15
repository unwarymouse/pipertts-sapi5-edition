#Requires -RunAsAdministrator
# Silent install -> files, registry, ACL checks -> speech from 64-bit and 32-bit PowerShell -> the same setup again
# (a repair) while a host from the install folder runs -> silent uninstall -> cleanup checks; then a second
# install/uninstall showing that a voice the user added survives the uninstall, and that Setup leaves the bundled voice
# out when that voice is not in the voices folder and another one is (spec 3.6, 1.7).
# Run from an elevated 64-bit PowerShell after `python build.py stage` and `python build.py installer`:
#     powershell -ExecutionPolicy Bypass -File tools\test_installer.ps1 [-Setup <path to PiperTTS-Setup-x.y.z.exe>] [-Force]
# A dev registration (python build.py register-dev) is removed for the test and put back at the end. Programs are
# never closed: a file in use (by NVDA, say) stays where it is, and the checks below fail on it. An installed
# Piper TTS stops the test (exit code 3): it would be installed over and then uninstalled, unless -Force is given.
param([string]$Setup = "", [switch]$Force)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$version = (Get-Content "$root\VERSION" -Raw).Trim()
if (-not $Setup) { $Setup = "$root\dist\PiperTTS-Setup-$version.exe" }
if (-not (Test-Path $Setup)) { throw "installer not found: $Setup" }
if (-not [Environment]::Is64BitProcess) { throw "run this from 64-bit PowerShell" }
$uninstKey = 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\{44A89756-09F7-42AD-8D7F-9EB08FBB32F2}_is1'
if ((Test-Path $uninstKey) -and -not $Force) { Write-Host "Piper TTS is installed; uninstall it first or pass -Force"; exit 3 }
$fail = 0
function Check($ok, $what) { if ($ok) { Write-Host "  ok   $what" } else { Write-Host "  FAIL $what"; $script:fail++ } }
function Reg([string]$path, [string]$name) { try { (Get-ItemProperty -LiteralPath $path -Name $name -ErrorAction Stop).$name } catch { $null } }
function Snapshot([string]$path) {   # a registry tree as text: key names, value names, kinds and data
    if (-not (Test-Path -LiteralPath $path)) { return "(absent)" }
    $keys = @(Get-Item -LiteralPath $path) + @(Get-ChildItem -LiteralPath $path -Recurse)
    ($keys | ForEach-Object { $k = $_; $k.Name; $k.GetValueNames() | ForEach-Object { "  $_ = $($k.GetValueKind($_)): $($k.GetValue($_, $null, 'DoNotExpandEnvironmentNames') -join ',')" } }) -join "`n"
}
function UsersMayModify([string]$dir) {   # BUILTIN\Users by SID, so the check holds on any Windows language
    try { $rules = (Get-Acl -LiteralPath $dir).Access } catch { return $false }
    foreach ($r in $rules) {
        try { $sid = $r.IdentityReference.Translate([Security.Principal.SecurityIdentifier]).Value } catch { continue }
        if ($sid -eq 'S-1-5-32-545' -and "$($r.AccessControlType)" -eq 'Allow' -and "$($r.FileSystemRights)" -match 'Modify|FullControl') { return $true }
    }
    $false
}
function OurHosts { @(Get-Process PiperSapiHost -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$app\*" }) }
function PendingForApp {   # entries under the install folder that Windows renames or deletes at the next restart
    @(Reg 'HKLM:\SYSTEM\CurrentControlSet\Control\Session Manager' 'PendingFileRenameOperations' | Where-Object { $_ -and $_.IndexOf($app, [StringComparison]::OrdinalIgnoreCase) -ge 0 })
}
function ExpectBundled {   # what Setup does with the bundled voice: installed unless it is absent and another voice is there
    $other = @(Get-ChildItem $voices -File -Filter '*.onnx' -ErrorAction SilentlyContinue | Where-Object { $_.Extension -eq '.onnx' -and $_.Name -ne "$bundled.onnx" })
    (Test-Path "$voices\$bundled.onnx") -or $other.Count -eq 0
}
function CheckBundled([bool]$expected) {
    if ($expected) { Check (Test-Path "$voices\$bundled.onnx") "bundled voice in ProgramData" }
    else { Check (-not (Test-Path "$voices\$bundled.onnx") -and -not (Test-Path "$voices\$bundled.onnx.json")) "bundled voice left out: it was not there and another voice is" }
}
function CheckStage([bool]$withVoice = $true) {   # the stage, file by file (voices\ goes to ProgramData), and nothing else
    if (-not (Test-Path $stage)) { Write-Host "  (no ${stage}: the file-by-file comparison is skipped)"; return }
    $staged = @(Get-ChildItem $stage -Recurse -File | Where-Object { $_.Name -notlike '*.old' -and ($withVoice -or $_.FullName.Substring($stage.Length + 1) -notlike 'voices\*') })
    $differ = @($staged | Where-Object {
        $rel = $_.FullName.Substring($stage.Length + 1)
        $dest = if ($rel -like 'voices\*') { Join-Path $voices $rel.Substring(7) } else { Join-Path $app $rel }
        -not (Test-Path -LiteralPath $dest) -or (Get-Item -LiteralPath $dest).Length -ne $_.Length
    } | ForEach-Object { $_.FullName.Substring($stage.Length + 1) })
    Check ($differ.Count -eq 0) "all $($staged.Count) staged files installed, same sizes$(if ($differ) { ': not so for ' + ($differ -join ', ') })"
    $extra = @(Get-ChildItem $app -Recurse -File | Where-Object { $_.Name -notlike 'unins*' -and $_.FullName -notlike "$app\source\*" -and -not (Test-Path -LiteralPath (Join-Path $stage $_.FullName.Substring($app.Length + 1))) } | ForEach-Object { $_.FullName.Substring($app.Length + 1) })
    Check ($extra.Count -eq 0) "nothing installed that the stage lacks$(if ($extra) { ': ' + ($extra -join ', ') })"
    # the source zip comes from dist\, not from the stage (build.py installer makes it first)
    $zip = "$root\dist\PiperTTS-Source-$version.zip"
    if (Test-Path $zip) { Check ((Test-Path "$app\source\PiperTTS-Source-$version.zip") -and (Get-Item "$app\source\PiperTTS-Source-$version.zip").Length -eq (Get-Item $zip).Length) "the source zip is installed in source\" }
}
function Install([string]$log) {
    # /NOCLOSEAPPLICATIONS: Setup must never close a program holding one of its files (NVDA holding PiperSapi.dll)
    $p = Start-Process -FilePath $Setup -ArgumentList '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', '/NOCLOSEAPPLICATIONS', "/LOG=`"$log`"" -Wait -PassThru
    $p.ExitCode
}
function Uninstall([string]$log) {
    $unins = Get-ChildItem "$app\unins*.exe" -ErrorAction SilentlyContinue | Select-Object -First 1
    if (-not $unins) { return "no uninstaller in $app" }
    # the uninstaller never closes programs: a file in use is left behind (PiperSapi.dll: deleted at the next restart)
    $p = Start-Process -FilePath $unins.FullName -ArgumentList '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', "/LOG=`"$log`"" -Wait -PassThru
    # the exit code comes from the uninstaller's copy in TEMP, which then deletes unins000.exe and the empty folder
    $deadline = (Get-Date).AddSeconds(60)
    while ((Test-Path $unins.FullName) -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 250 }
    Start-Sleep -Seconds 2
    $p.ExitCode
}

$token64 = 'HKLM:\SOFTWARE\Microsoft\Speech\Voices\Tokens\PiperTTS'
$token32 = 'HKLM:\SOFTWARE\WOW6432Node\Microsoft\Speech\Voices\Tokens\PiperTTS'
$clsid = '{D845E8A9-1AB1-43D1-911B-81B81F7BCD0F}'
$com64 = "Registry::HKEY_CLASSES_ROOT\CLSID\$clsid"
$com32 = "Registry::HKEY_CLASSES_ROOT\WOW6432Node\CLSID\$clsid"
$bundled = 'en_GB-northern_english_male-medium'
$app = Join-Path $env:ProgramFiles 'Piper TTS'          # the default; the Apps & Features entry says where it went
$data = Join-Path $env:ProgramData 'Piper TTS'
$voices = Join-Path $data 'voices'
$startMenu = Join-Path ([Environment]::GetFolderPath('CommonPrograms')) 'Piper TTS'
$stage = "$root\dist\stage"
$userKey = 'HKCU:\Software\Piper TTS'
$ps32 = "$env:WINDIR\SysWOW64\WindowsPowerShell\v1.0\powershell.exe"
$ps64 = "$env:WINDIR\System32\WindowsPowerShell\v1.0\powershell.exe"
$logs = "$env:TEMP\piper-install.log", "$env:TEMP\piper-uninstall.log", "$env:TEMP\piper-install-2.log", "$env:TEMP\piper-uninstall-2.log", "$env:TEMP\piper-repair.log"
$speak = { param($wav) Add-Type -AssemblyName System.Speech; $s = New-Object System.Speech.Synthesis.SpeechSynthesizer; $names = $s.GetInstalledVoices() | % { $_.VoiceInfo.Name }; if ($names -notcontains 'Piper TTS') { Write-Output 'MISSING'; exit 0 }; $s.SelectVoice('Piper TTS'); $s.SetOutputToWaveFile($wav); $s.Speak('The installer test is speaking through Piper TTS.'); $s.Dispose(); Write-Output 'SPOKE' }
$speakSrc = $speak.ToString()
$devRemoved = $false
$markerKey = 'Software\Piper TTS\InstallerTest'
$userKeyCreated = -not (Test-Path $userKey)
$fake = "$voices\installer-test_user-x_low.onnx", "$voices\installer-test_user-x_low.onnx.json"

try {
    # a dev registration would shadow the installer's token: remove it first. Its host (NVDA's, say) is asked to exit,
    # or it would answer the installed engine on the same pipe; NVDA's engine starts it again when it next speaks.
    $devInstall = Reg $token64 'InstallDir'
    if ((Test-Path $token64) -and ($devInstall -like "*dist\stage*")) {
        $devVoices = Reg $token64 'VoicesDir'
        $stopper = Join-Path $devInstall 'bin\PiperSapiHost.exe'
        if ($devVoices -and (Test-Path $stopper)) { & $stopper --shutdown-all --voices-dir $devVoices }
        Write-Host "removing the dev registration"; & python "$root\build.py" unregister-dev | Out-Null
        if ($LASTEXITCODE) { throw "python build.py unregister-dev failed ($LASTEXITCODE)" }
        $devRemoved = $true
    }
    # the user's own settings (and a marker beside them) must come through install and uninstall untouched
    $marker = [Microsoft.Win32.Registry]::CurrentUser.CreateSubKey($markerKey)
    $marker.SetValue('Marker', [guid]::NewGuid().ToString()); $marker.Close()
    $userBefore = Snapshot $userKey
    $userVoices = @(Get-ChildItem $voices -File -ErrorAction SilentlyContinue | Where-Object { $_.Name -notlike "$bundled.*" } | ForEach-Object { $_.FullName })
    $dataExisted = Test-Path $data

    Write-Host "1. silent install"
    $expectBundled = ExpectBundled
    $code = Install $logs[0]
    Check ($code -eq 0) "setup exit code 0 (got $code)"
    $location = Reg $uninstKey 'InstallLocation'
    if ($location) { $app = $location.TrimEnd('\') }
    foreach ($f in 'bin\x64\PiperSapi.dll','bin\x86\PiperSapi.dll','bin\PiperSapiHost.exe','bin\PiperVoiceSettings.exe','bin\piper.dll','bin\onnxruntime.dll','bin\msvcp140.dll','bin\vcruntime140_1.dll','espeak-ng-data\phontab','LICENSES\GPL-3.0.txt','bias\common.json') { Check (Test-Path "$app\$f") "installed $f" }
    CheckBundled $expectBundled
    CheckStage $expectBundled
    Check (@(Get-ChildItem $app -Recurse -File -Filter '*.old' -ErrorAction SilentlyContinue).Count -eq 0) "no retired *.old file installed"
    Check ((Reg $token64 'CLSID') -eq $clsid) "64-bit token"
    Check ((Reg $token32 'CLSID') -eq $clsid) "32-bit token"
    Check ((Reg $token64 'InstallDir') -eq $app -and (Reg $token32 'InstallDir') -eq $app) "token InstallDir is $app (both views)"
    Check ((Reg $token64 'VoicesDir') -eq $voices -and (Reg $token32 'VoicesDir') -eq $voices) "token VoicesDir is $voices (both views)"
    Check ((Reg "$token64\UI\EngineProperties" 'CLSID') -eq $clsid) "Settings button key (64)"
    Check ((Reg "$token32\UI\EngineProperties" 'CLSID') -eq $clsid) "Settings button key (32)"
    Check ((Reg "$token64\Attributes" 'Language') -eq '809;409') "Language attribute"
    Check ((Reg "$com64\InprocServer32" '(default)') -eq "$app\bin\x64\PiperSapi.dll") "COM class (64) is bin\x64\PiperSapi.dll"
    Check ((Reg "$com32\InprocServer32" '(default)') -eq "$app\bin\x86\PiperSapi.dll") "COM class (32) is bin\x86\PiperSapi.dll"
    Check (UsersMayModify $voices) "Users may modify the voices folder"
    Check ((Reg $uninstKey 'DisplayName') -eq 'Piper TTS' -and (Reg $uninstKey 'DisplayVersion') -eq $version) "Apps & Features entry: Piper TTS $version"
    Check ((Test-Path "$startMenu\Piper TTS Voice Settings.lnk") -and (Test-Path "$startMenu\Uninstall Piper TTS.lnk")) "Start menu shortcuts"

    Write-Host "2. speak from 64-bit and 32-bit hosts"
    $w64 = "$env:TEMP\piper-install-64.wav"; $w32 = "$env:TEMP\piper-install-32.wav"
    Remove-Item $w64, $w32 -ErrorAction SilentlyContinue
    $r64 = & $ps64 -NoProfile -Command "& { $speakSrc } '$w64'"
    $r32 = & $ps32 -NoProfile -Command "& { $speakSrc } '$w32'"
    Check (($r64 -join '') -match 'SPOKE' -and (Test-Path $w64) -and (Get-Item $w64).Length -gt 100000) "64-bit host spoke ($r64)"
    Check (($r32 -join '') -match 'SPOKE' -and (Test-Path $w32) -and (Get-Item $w32).Length -gt 100000) "32-bit host spoke ($r32)"
    $running = @(Get-Process PiperSapiHost -ErrorAction SilentlyContinue | ForEach-Object { $_.Path })
    Check ((OurHosts).Count -gt 0) "a host process from $app\bin is running (running: $(if ($running) { $running -join ', ' } else { 'none' }))"

    Write-Host "3. repair: the same setup again while that host runs"
    $pendingBefore = PendingForApp
    $expectBundled = ExpectBundled
    $code = Install $logs[4]
    Check ($code -eq 0) "setup exit code 0 (got $code)"
    CheckBundled $expectBundled
    CheckStage $expectBundled
    Check ((OurHosts).Count -eq 0) "Setup stopped the host before replacing its files"
    $pendingNew = @(PendingForApp | Where-Object { $pendingBefore -notcontains $_ })
    Check ($pendingNew.Count -eq 0) "nothing left to replace at the next restart$(if ($pendingNew) { ': ' + ($pendingNew -join ', ') })"
    Remove-Item $w64 -ErrorAction SilentlyContinue   # speech again, which also leaves a host for the uninstall to stop
    $r64 = & $ps64 -NoProfile -Command "& { $speakSrc } '$w64'"
    Check (($r64 -join '') -match 'SPOKE' -and (Test-Path $w64) -and (Get-Item $w64).Length -gt 100000) "64-bit host spoke after the repair ($r64)"
    Check ((OurHosts).Count -gt 0) "a host process from $app\bin is running again"

    Write-Host "4. silent uninstall"
    $code = Uninstall $logs[1]
    Check ($code -eq 0) "uninstaller exit code 0 (got $code)"
    Check (-not (Test-Path $token64)) "64-bit token removed"
    Check (-not (Test-Path $token32)) "32-bit token removed"
    Check (-not (Test-Path $com64)) "COM class (64) removed"
    Check (-not (Test-Path $com32)) "COM class (32) removed"
    Check (-not (Test-Path "$app\bin\PiperSapiHost.exe")) "program files removed"
    Check (-not (Test-Path $app)) "install folder removed"
    Check (-not (Test-Path "$voices\$bundled.onnx")) "bundled voice removed"
    Check (-not (Test-Path $uninstKey)) "Apps & Features entry removed"
    Check (-not (Test-Path $startMenu)) "Start menu folder removed"
    Check ((OurHosts).Count -eq 0) "no host process left"
    Check ((Snapshot $userKey) -eq $userBefore) "HKCU\Software\Piper TTS unchanged (the user's settings stay)"
    if ($userVoices.Count -eq 0) { Check (-not (Test-Path $voices)) "the emptied ProgramData\Piper TTS\voices folder is gone" }
    else { Check (@($userVoices | Where-Object { -not (Test-Path -LiteralPath $_) }).Count -eq 0) "the $($userVoices.Count) voice files the user had are still there" }
    if (-not $dataExisted) { Check (-not (Test-Path $data)) "ProgramData\Piper TTS is gone" }

    Write-Host "5. with a voice of the user's there, the bundled voice is left out, and the user's survives the uninstall"
    New-Item -ItemType Directory -Force -Path $voices | Out-Null
    foreach ($f in $fake) { Set-Content -LiteralPath $f -Value 'installer test' }
    $code = Install $logs[2]
    Check ($code -eq 0) "setup exit code 0 (got $code)"
    CheckBundled $false
    Check (UsersMayModify $voices) "Users may modify the voices folder that was there before Setup"
    $code = Uninstall $logs[3]
    Check ($code -eq 0) "uninstaller exit code 0 (got $code)"
    Check ((Test-Path $fake[0]) -and (Test-Path $fake[1])) "the user's voice files are still in $voices"
    Check (-not (Test-Path "$voices\$bundled.onnx")) "bundled voice removed"
    Check (-not (Test-Path $token64) -and -not (Test-Path $app)) "token and install folder removed"
} catch {
    Write-Host "  FAIL $($_.Exception.Message) (line $($_.InvocationInfo.ScriptLineNumber))"; $fail++
} finally {
    # leave the machine as it was found: no test voice files, no marker, the dev registration back in place
    Remove-Item -LiteralPath $fake -Force -ErrorAction SilentlyContinue
    foreach ($d in $voices, $data) { if ((Test-Path $d) -and -not (Get-ChildItem $d -Force)) { Remove-Item -LiteralPath $d -Force } }
    [Microsoft.Win32.Registry]::CurrentUser.DeleteSubKeyTree($markerKey, $false)
    $parent = [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey('Software\Piper TTS')
    if ($parent) {
        $empty = $parent.SubKeyCount -eq 0 -and $parent.ValueCount -eq 0; $parent.Close()
        if ($userKeyCreated -and $empty) { [Microsoft.Win32.Registry]::CurrentUser.DeleteSubKey('Software\Piper TTS', $false) }
    }
    if ($devRemoved) {
        if (Test-Path $token64) { Write-Host "  note: Piper TTS is still installed, so the dev registration was not put back" }
        else {
            Write-Host "restoring the dev registration"; & python "$root\build.py" register-dev | Out-Null
            if ($LASTEXITCODE) { Write-Host "  FAIL python build.py register-dev exited $LASTEXITCODE"; $fail++ }
        }
    }
}
Write-Host "logs: $($logs -join ', ')"
Write-Host ($(if ($fail) { "INSTALLER TEST FAIL ($fail)" } else { "INSTALLER TEST PASS" }))
exit $(if ($fail) { 1 } else { 0 })
