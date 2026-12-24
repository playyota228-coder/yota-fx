# Installs Yota Haze into the common VST3 folder (asks for admin rights once).
# Run from the project folder after a build:  powershell -ExecutionPolicy Bypass -File .\install.ps1
param([string]$Source = "$PSScriptRoot\build\plugin\bin\YotaHaze.vst3")

$dest = "$env:CommonProgramFiles\VST3\Yota FX"
if (-not (Test-Path "$Source\Contents\x86_64-win\YotaHaze.vst3")) {
    Write-Host "Plugin not built yet: $Source" -ForegroundColor Red
    exit 1
}

$admin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole(
    [Security.Principal.WindowsBuiltInRole]::Administrator)
if (-not $admin) {
    $argLine = "-NoProfile -ExecutionPolicy Bypass -File `"$PSCommandPath`" -Source `"$Source`""
    $p = Start-Process powershell -Verb RunAs -ArgumentList $argLine -Wait -PassThru
    exit $p.ExitCode
}

New-Item -ItemType Directory -Force $dest | Out-Null
$target = Join-Path $dest 'YotaHaze.vst3'
if (Test-Path $target) { Remove-Item -Recurse -Force $target }
Copy-Item -Recurse $Source $target
Write-Host "Installed: $target" -ForegroundColor Green
Write-Host "FL Studio: Options > Manage plugins > Find more plugins, then add 'Yota Haze' to the master insert."
Start-Sleep -Seconds 2
exit 0
