param(
  [Parameter(Mandatory)][ValidateSet('Install','Remove','Status')][string]$Action,
  [string]$Model = 'Both',          # Both | Apartment | Free | Neutral | None
  [switch]$NoUiKey
)
# THROWAWAY: per-user (HKCU) registration of the sapiprobe engine + a probe voice token.
$base  = $PSScriptRoot
$clsid = '{63816A5F-67E4-4C7A-9FC8-100117F5D386}'
$k64   = "HKCU:\Software\Classes\CLSID\$clsid"
$k32   = "HKCU:\Software\Classes\WOW6432Node\CLSID\$clsid"
$tok   = 'HKCU:\SOFTWARE\Microsoft\Speech\Voices\Tokens\ZZ_SapiProbe'
$state = Join-Path $base 'reg_state.json'

function Reg-Clsid($key, $dll, $model) {
  New-Item -Path $key -Force | Out-Null
  Set-ItemProperty -Path $key -Name '(default)' -Value 'SapiProbe (throwaway research engine)'
  $ip = Join-Path $key 'InprocServer32'
  New-Item -Path $ip -Force | Out-Null
  Set-ItemProperty -Path $ip -Name '(default)' -Value $dll
  if ($model -ne 'None') { Set-ItemProperty -Path $ip -Name 'ThreadingModel' -Value $model }
}

if ($Action -eq 'Install') {
  if (-not (Test-Path $state)) {
    $s = @{ wowExisted = (Test-Path 'HKCU:\Software\Classes\WOW6432Node'); tokensExisted = (Test-Path 'HKCU:\SOFTWARE\Microsoft\Speech\Voices\Tokens') }
    $s | ConvertTo-Json | Set-Content $state
  }
  Reg-Clsid $k64 (Join-Path $base 'out\x64\sapiprobe.dll') $Model
  Reg-Clsid $k32 (Join-Path $base 'out\x86\sapiprobe.dll') $Model
  New-Item -Path $tok -Force | Out-Null
  Set-ItemProperty -Path $tok -Name '(default)' -Value 'ZZ SapiProbe Voice'
  Set-ItemProperty -Path $tok -Name '409'       -Value 'ZZ SapiProbe Voice'
  Set-ItemProperty -Path $tok -Name 'CLSID'     -Value $clsid
  Set-ItemProperty -Path $tok -Name 'ProbeData' -Value 'token-value-ok'
  $a = Join-Path $tok 'Attributes'; New-Item -Path $a -Force | Out-Null
  Set-ItemProperty -Path $a -Name 'Name'     -Value 'ZZ SapiProbe'
  Set-ItemProperty -Path $a -Name 'Gender'   -Value 'Male'
  Set-ItemProperty -Path $a -Name 'Age'      -Value 'Adult'
  Set-ItemProperty -Path $a -Name 'Language' -Value '409;9'
  Set-ItemProperty -Path $a -Name 'Vendor'   -Value 'ZZProbe'
  Set-ItemProperty -Path $a -Name 'Version'  -Value '1.0'
  if (-not $NoUiKey) {
    $u = Join-Path $tok 'UI\EngineProperties'; New-Item -Path $u -Force | Out-Null
    Set-ItemProperty -Path $u -Name 'CLSID' -Value $clsid
  }
  "installed (ThreadingModel=$Model, UI key=$(-not $NoUiKey))"
}
elseif ($Action -eq 'Remove') {
  foreach ($k in @($tok, $k64, $k32)) { if (Test-Path $k) { Remove-Item $k -Recurse -Force } }
  if (Test-Path $state) {
    $s = Get-Content $state -Raw | ConvertFrom-Json
    if (-not $s.wowExisted) {
      $w = 'HKCU:\Software\Classes\WOW6432Node\CLSID'
      if ((Test-Path $w) -and -not @(Get-ChildItem $w).Count) { Remove-Item $w -Force }
      $w = 'HKCU:\Software\Classes\WOW6432Node'
      if ((Test-Path $w) -and -not @(Get-ChildItem $w).Count -and -not (Get-Item $w).ValueCount) { Remove-Item $w -Force }
    }
    if (-not $s.tokensExisted) {
      $t = 'HKCU:\SOFTWARE\Microsoft\Speech\Voices\Tokens'
      if ((Test-Path $t) -and -not @(Get-ChildItem $t).Count) { Remove-Item $t -Force }
    }
    Remove-Item $state -Force
  }
  "removed"
}
else {
  foreach ($k in @($tok, $k64, $k32)) { "{0,-90} {1}" -f $k, (Test-Path $k) }
}
