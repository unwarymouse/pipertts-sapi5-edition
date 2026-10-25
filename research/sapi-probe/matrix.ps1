param([string[]]$Models = @('Both','Apartment','Free','Neutral','None'), [string[]]$Bits = @('64'))
# THROWAWAY: threading-model x client-apartment matrix. One summary line per combination.
$d = $PSScriptRoot
foreach ($m in $Models) {
  & "$d\probe_reg.ps1" -Action Install -Model $m | Out-Null
  foreach ($b in $Bits) {
    foreach ($apt in @('sta','mta')) {
      $tag = "mx_${m}_${b}_${apt}"
      $o = & "$d\run.ps1" $b $tag -Amp 0 -TimeoutSec 20 "scenario=speak" "text=Hi there." "flags=0" $apt
      $txt = $o -join "`n"
      $speakRet = ([regex]::Match($txt, 'Speak returned hr=(0x[0-9a-fA-F]+)')).Groups[1].Value
      $sawEnd   = $txt -match 'saw END_INPUT_STREAM'
      $ctor     = ([regex]::Match($txt, '\[pid \d+ tid (\d+) ([A-Za-z]+)\] \[inst 1\] CONSTRUCT'))
      $sp       = ([regex]::Match($txt, '\[pid \d+ tid (\d+) ([A-Za-z]+)\] \[inst 1\] SPEAK BEGIN'))
      $setTok   = ([regex]::Match($txt, '\[pid \d+ tid (\d+) ([A-Za-z]+)\] \[inst 1\] SetObjectToken'))
      $qimiss   = ([regex]::Matches($txt, 'QueryInterface MISS iid=\{([0-9A-F-]+)\}') | ForEach-Object { $_.Groups[1].Value } | Sort-Object -Unique) -join ','
      $timeout  = $txt -match 'TIMEOUT'
      $clsNotReg= $txt -match '0x80040154|0x80040111|0x80004002|0x80040155'
      "{0,-9} {1}-bit client={2}: Speak hr={3,-10} END_seen={4,-5} | engine CONSTRUCT tid={5} {6} | SetObjectToken {7} | SPEAK tid={8} {9} | QIMISS={10}{11}" -f `
        $m, $b, $apt.ToUpper(), $speakRet, $sawEnd, $ctor.Groups[1].Value, $ctor.Groups[2].Value, $setTok.Groups[2].Value, $sp.Groups[1].Value, $sp.Groups[2].Value, $qimiss, $(if ($timeout) {' [TIMEOUT]'} else {''})
      Get-Process sapiclient -ErrorAction SilentlyContinue | ForEach-Object { Stop-Process -Id $_.Id -Force }
    }
  }
}
