# THROWAWAY: verify multi-LCID Language attribute matching + query operators using a private HKCU category.
$root = 'HKCU:\Software\ZZSapiAttrTest\Voices\Tokens'
function Mk($n, $lang, $gender, $age, $vendor) {
  $p = Join-Path $root $n
  New-Item -Path (Join-Path $p 'Attributes') -Force | Out-Null
  Set-ItemProperty -Path $p -Name '(default)' -Value "Voice $n"
  Set-ItemProperty -Path $p -Name 'CLSID' -Value '{00000000-0000-0000-0000-000000000000}'
  $a = Join-Path $p 'Attributes'
  Set-ItemProperty -Path $a -Name Name -Value $n
  if ($lang) { Set-ItemProperty -Path $a -Name Language -Value $lang }
  Set-ItemProperty -Path $a -Name Gender -Value $gender
  Set-ItemProperty -Path $a -Name Age -Value $age
  Set-ItemProperty -Path $a -Name Vendor -Value $vendor
}
try {
  Mk 'A' '409;9'  'Female' 'Adult' 'V1'
  Mk 'B' '809'    'Male'   'Child' 'V2'
  Mk 'C' '411;9'  'Female' 'Adult' 'V2'
  Mk 'NoLang' ''  'Male'   'Adult' 'V3'
  $cat = New-Object -ComObject SAPI.SpObjectTokenCategory
  $cat.SetId('HKEY_CURRENT_USER\Software\ZZSapiAttrTest\Voices', $false)
  function Q($req, $opt) {
    $r = @(); foreach ($t in $cat.EnumerateTokens($req, $opt)) { $r += ($t.Id -replace '.*\\','') }
    "{0,-36} opt={1,-12} -> {2}" -f ('req="' + $req + '"'), ('"' + $opt + '"'), ($r -join ',')
  }
  "Tokens: A(Language=409;9 F Adult V1)  B(809 M Child V2)  C(411;9 F Adult V2)  NoLang(no Language attr, M Adult V3)"
  Q '' ''
  Q 'Language=409' ''
  Q 'Language=9' ''
  Q 'Language=809' ''
  Q 'Language=411' ''
  Q 'Language=409;Gender=Female' ''
  Q 'Language=9;Age!=Child' ''
  Q 'Gender=Female;Vendor=V2' ''
  Q 'Language=9' 'Vendor=V2'
  Q 'Name=B' ''
  Q 'Name=b' ''
  Q 'Language' ''
  Q 'Age!=Child' ''
}
finally {
  Remove-Item 'HKCU:\Software\ZZSapiAttrTest' -Recurse -Force -ErrorAction SilentlyContinue
  'cleanup: ' + (-not (Test-Path 'HKCU:\Software\ZZSapiAttrTest'))
}
