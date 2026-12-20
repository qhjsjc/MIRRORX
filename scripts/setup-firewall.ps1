param([switch]$Remove)

$ErrorActionPreference = "Stop"
$ruleName = "MIRRORX Private Wi-Fi TCP 47990"
$identity = [Security.Principal.WindowsIdentity]::GetCurrent()
$principal = [Security.Principal.WindowsPrincipal]::new($identity)
$isAdmin = $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)

if (-not $isAdmin) {
    $scriptPath = $PSCommandPath
    $argumentList = "-NoProfile -ExecutionPolicy Bypass -File `"$scriptPath`""
    if ($Remove) { $argumentList += " -Remove" }
    Start-Process -FilePath "powershell.exe" -Verb RunAs -ArgumentList $argumentList
    exit
}

if ($Remove) {
    Get-NetFirewallRule -DisplayName $ruleName -ErrorAction SilentlyContinue | Remove-NetFirewallRule
    Write-Host "MIRRORX Private Wi-Fi firewall rule removed."
    exit 0
}

$root = Split-Path $PSScriptRoot -Parent
$serverPath = Join-Path $root "build\pc-server\Release\mirrorx-server.exe"
if (-not (Test-Path $serverPath)) { $serverPath = Join-Path $root "mirrorx-server.exe" }
if (-not (Test-Path $serverPath)) {
    throw "MIRRORX server executable not found. Build the source checkout or download the Windows bundle."
}

Get-NetFirewallRule -DisplayName $ruleName -ErrorAction SilentlyContinue | Remove-NetFirewallRule
New-NetFirewallRule -DisplayName $ruleName -Description "Allow MIRRORX only from the local subnet on Private networks." -Direction Inbound -Action Allow -Enabled True -Profile Private -Protocol TCP -LocalPort 47990 -Program $serverPath -RemoteAddress LocalSubnet | Out-Null

Write-Host "MIRRORX firewall rule installed."
Write-Host "Allowed: TCP 47990, Private profile, local subnet only."
Write-Host "Public networks and router port forwarding remain unchanged."
