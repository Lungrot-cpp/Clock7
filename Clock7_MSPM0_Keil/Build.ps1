$ErrorActionPreference = 'Stop'
$projectFile = Join-Path $PSScriptRoot 'Project\Clock7.uvprojx'
$buildLog = Join-Path $PSScriptRoot 'Output\build.log'
$keilExe = 'D:\Keil\Keil_v5\UV4\UV4.exe'
if (!(Test-Path -LiteralPath $keilExe)) { throw 'Keil not found. Update keilExe in Build.ps1.' }
$arguments = '-r "{0}" -j0 -o "{1}"' -f $projectFile,$buildLog
$buildProcess = Start-Process -FilePath $keilExe -ArgumentList $arguments -WindowStyle Hidden -PassThru -Wait
$resultText = Get-Content -LiteralPath $buildLog -Raw
Write-Output $resultText
if ($buildProcess.ExitCode -gt 1 -or $resultText -notmatch '0 Error\(s\), 0 Warning\(s\)') { throw 'Build did not finish with zero errors and warnings. See Output\build.log.' }
Write-Output 'Built Output\Clock7.hex. No board was programmed.'
