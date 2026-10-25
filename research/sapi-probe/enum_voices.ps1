param([switch]$Inner)
# THROWAWAY research script (enum_voices.ps1). Run with no arguments: re-runs itself in 64-bit and 32-bit Windows PowerShell.
if (-not $Inner) {
  $ps64 = "$env:WINDIR\System32\WindowsPowerShell\v1.0\powershell.exe"
  $ps32 = "$env:WINDIR\SysWOW64\WindowsPowerShell\v1.0\powershell.exe"
  & $ps64 -NoProfile -ExecutionPolicy Bypass -File $PSCommandPath -Inner
  & $ps32 -NoProfile -ExecutionPolicy Bypass -File $PSCommandPath -Inner
  return
}
# (helper body used by enum_voices.ps1; executed once per PowerShell bitness)
$bits = if ([Environment]::Is64BitProcess) {"64-bit"} else {"32-bit"}
Write-Output "--- host: $bits PowerShell"
try {
  $v = New-Object -ComObject SAPI.SpVoice
  Write-Output ("Default voice (HKCU DefaultTokenId): " + $v.Voice.GetDescription())
  $toks = $v.GetVoices()
  Write-Output ("SAPI.SpVoice.GetVoices() count = " + $toks.Count)
  foreach ($t in $toks) {
    $v.Voice = $t      # instantiates that voice's engine in this process (loads the 32- or 64-bit engine DLL)
    $ui = $v.IsUISupported("EngineProperties")
    Write-Output ("  {0,-62} Settings-button(IsUISupported EngineProperties)={1}" -f $t.GetDescription(), $ui)
    Write-Output ("     Id=" + $t.Id)
  }
} catch { Write-Output ("SAPI COM error: " + $_.Exception.Message) }
try {
  Add-Type -AssemblyName System.Speech
  $s = New-Object System.Speech.Synthesis.SpeechSynthesizer
  Write-Output "System.Speech GetInstalledVoices():"
  foreach ($iv in $s.GetInstalledVoices()) { Write-Output ("  Name=" + $iv.VoiceInfo.Name + " | enabled=" + $iv.Enabled + " | culture=" + $iv.VoiceInfo.Culture + " | id=" + $iv.VoiceInfo.Id) }
  $s.Dispose()
} catch { Write-Output ("System.Speech error: " + $_.Exception.Message) }
