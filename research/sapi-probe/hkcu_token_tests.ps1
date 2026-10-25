param([switch]$Inner)
# THROWAWAY research script (hkcu_token_tests.ps1). Run with no arguments: re-runs itself in 64-bit and 32-bit Windows PowerShell.
if (-not $Inner) {
  $ps64 = "$env:WINDIR\System32\WindowsPowerShell\v1.0\powershell.exe"
  $ps32 = "$env:WINDIR\SysWOW64\WindowsPowerShell\v1.0\powershell.exe"
  & $ps64 -NoProfile -ExecutionPolicy Bypass -File $PSCommandPath -Inner
  & $ps32 -NoProfile -ExecutionPolicy Bypass -File $PSCommandPath -Inner
  return
}
# (helper body used by hkcu_token_tests.ps1; run in a 64-bit PowerShell and again in a 32-bit one)
# Self-cleaning: creates HKCU\SOFTWARE\Microsoft\Speech\Voices\Tokens\ZZ_* keys, tests, removes them (and the Tokens key if it did not exist before).
$bits = if ([Environment]::Is64BitProcess) {"64-bit"} else {"32-bit"}
$tokensKey = 'HKCU:\SOFTWARE\Microsoft\Speech\Voices\Tokens'
$existedBefore = Test-Path $tokensKey
$defs = [ordered]@{
  'ZZ_UT_whitelisted_SpMMAudioOut' = '{A8C680EB-3D32-11D2-9EE7-00C04F797396}'   # listed under HKLM\...\Speech\UserTokens
  'ZZ_UT_David_engine'             = '{179F3D56-1B0B-42B2-A962-59B7EF59FE1B}'   # Microsoft David engine, NOT listed
  'ZZ_UT_random_clsid'             = '{63816A5F-67E4-4C7A-9FC8-100117F5D386}'   # an arbitrary third-party CLSID
}
try {
  foreach ($k in $defs.Keys) {
    $p = Join-Path $tokensKey $k
    New-Item -Path (Join-Path $p 'Attributes') -Force | Out-Null
    Set-ItemProperty -Path $p -Name '(default)' -Value $k
    Set-ItemProperty -Path $p -Name 'CLSID' -Value $defs[$k]
    $a = Join-Path $p 'Attributes'
    Set-ItemProperty -Path $a -Name Name -Value $k; Set-ItemProperty -Path $a -Name Language -Value '409'
    Set-ItemProperty -Path $a -Name Gender -Value 'Male'; Set-ItemProperty -Path $a -Name Age -Value 'Adult'; Set-ItemProperty -Path $a -Name Vendor -Value 'ZZ'
  }
  Write-Output "--- $bits PowerShell"
  $v = New-Object -ComObject SAPI.SpVoice
  $n = $v.GetVoices().Count
  $hit = @($v.GetVoices() | Where-Object { $_.Id -like '*ZZ_UT_*' }).Count
  Write-Output "standard voice enumeration (SPCAT_VOICES, HKLM): $n voices, $hit of them are my HKCU test tokens  -> HKCU tokens are NOT enumerated"
  $cat = New-Object -ComObject SAPI.SpObjectTokenCategory
  $cat.SetId('HKEY_CURRENT_USER\SOFTWARE\Microsoft\Speech\Voices', $false)
  $cnt = @($cat.EnumerateTokens() | Where-Object { $_.Id -like '*ZZ_UT_*' }).Count
  Write-Output "explicit HKCU category id enumeration: $cnt of my test tokens listed"
  foreach ($t in $cat.EnumerateTokens()) {
    if ($t.Id -notlike '*ZZ_UT_*') { continue }
    $nm = $t.Id -replace '.*\\',''
    try { $o = $t.CreateInstance(); Write-Output ("  {0,-34} CLSID {1} -> CreateInstance OK" -f $nm, $defs[$nm]) }
    catch { Write-Output ("  {0,-34} CLSID {1} -> CreateInstance FAILED 0x{2:X8}" -f $nm, $defs[$nm], $_.Exception.HResult) }
  }
}
finally {
  foreach ($k in $defs.Keys) { Remove-Item (Join-Path $tokensKey $k) -Recurse -Force -ErrorAction SilentlyContinue }
  if (-not $existedBefore -and (Test-Path $tokensKey) -and -not @(Get-ChildItem $tokensKey).Count) { Remove-Item $tokensKey -Force }
  Write-Output "(cleanup done; HKCU Tokens key exists=$(Test-Path $tokensKey))"
}
