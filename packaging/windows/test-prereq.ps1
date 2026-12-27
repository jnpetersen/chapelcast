# CI only: lets the installed ChapelCast install one prerequisite, then shows its log.
param([Parameter(Mandatory)][string]$Id)
$p = Start-Process "$env:ProgramFiles\ChapelCast\ChapelCast.exe" -ArgumentList "--install $Id" -PassThru
if (-not $p.WaitForExit(330000)) { $p.Kill(); 'timed out' }
$log = (Get-ChildItem "$env:LOCALAPPDATA\ChapelCast" -Recurse -Filter *.log | Sort-Object LastWriteTime)[-1].FullName
Get-Content $log -Encoding utf8 | Select-Object -Last 25
"exit code: $($p.ExitCode)"
Get-CimInstance Win32_SoundDevice | Select-Object Name, Status | Format-Table | Out-String
exit $p.ExitCode
