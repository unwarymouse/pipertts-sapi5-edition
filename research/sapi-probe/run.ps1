[CmdletBinding(PositionalBinding=$false)]
param(
  [Parameter(Mandatory, Position=0)][ValidateSet('64','32')][string]$Bits,
  [Parameter(Mandatory, Position=1)][string]$Tag,     # log/wav file tag
  [string]$Amp = '500',
  [int]$TimeoutSec = 60,
  [string]$Env1 = '',                                 # optional extra env, e.g. SAPIPROBE_MSGBOX=1
  [Parameter(ValueFromRemainingArguments)][string[]]$ClientArgs
)
# THROWAWAY: run sapiclient.exe (x64 or x86) UN-ELEVATED (via explorer.exe, because COM ignores HKCU
# class registrations in elevated processes), with SAPIPROBE_LOG pointing at a fresh log; print client output + engine log.
$base = $PSScriptRoot
$logs = Join-Path $base 'logs'; New-Item -ItemType Directory -Force $logs | Out-Null
$log  = Join-Path $logs "$Tag.log";   Remove-Item $log  -Force -ErrorAction SilentlyContinue
$wav  = Join-Path $logs "$Tag.wav";   Remove-Item $wav  -Force -ErrorAction SilentlyContinue
$out  = Join-Path $logs "$Tag.out";   Remove-Item $out  -Force -ErrorAction SilentlyContinue
$done = Join-Path $logs "$Tag.done";  Remove-Item $done -Force -ErrorAction SilentlyContinue
$argf = Join-Path $logs "$Tag.args"
$exe  = Join-Path $base ("out\x{0}\sapiclient.exe" -f $(if ($Bits -eq '64') {'64'} else {'86'}))
$argsList = @($ClientArgs | ForEach-Object { $_ -replace '@@WAV@@', $wav })
[System.IO.File]::WriteAllLines($argf, $argsList, (New-Object System.Text.UTF8Encoding($false)))
$cmdf = Join-Path $logs "$Tag.cmd"
$extra = if ($Env1) { "set $Env1`r`n" } else { '' }
$cmd = "@echo off`r`nchcp 65001 >nul`r`nset SAPIPROBE_LOG=$log`r`nset SAPIPROBE_AMP=$Amp`r`n$extra`"$exe`" @$argf > `"$out`" 2>&1`r`necho exit=%errorlevel% > `"$done`"`r`nexit`r`n"
[System.IO.File]::WriteAllText($cmdf, $cmd, [System.Text.Encoding]::ASCII)
Start-Process -FilePath 'explorer.exe' -ArgumentList "`"$cmdf`""
$t0 = Get-Date
while (-not (Test-Path $done) -and ((Get-Date) - $t0).TotalSeconds -lt $TimeoutSec) { Start-Sleep -Milliseconds 200 }
if (-not (Test-Path $done)) { "!!! TIMEOUT after $TimeoutSec s (client still running?)" } else { "client " + (Get-Content $done) }
"=== CLIENT ($Bits-bit, unelevated) $Tag :: $($argsList -join ' | ')"
if (Test-Path $out) { Get-Content $out -Encoding UTF8 } else { "(no client output)" }
"=== ENGINE LOG ($Tag)"
if (Test-Path $log) { Get-Content $log -Encoding UTF8 } else { "(no engine log -> engine DLL never loaded)" }
if (Test-Path $wav) {
  $b = [System.IO.File]::ReadAllBytes($wav)
  if ($b.Length -ge 44) {
    "=== WAV: $($b.Length) bytes; fmtTag=$([BitConverter]::ToUInt16($b,20)) ch=$([BitConverter]::ToUInt16($b,22)) sps=$([BitConverter]::ToUInt32($b,24)) bits=$([BitConverter]::ToUInt16($b,34)) ; data bytes=$([BitConverter]::ToUInt32($b,40))"
  } else { "=== WAV: $($b.Length) bytes (too short)" }
}
