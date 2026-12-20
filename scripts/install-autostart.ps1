$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
$Server = Join-Path $Root "mirrorx-server.exe"
if (-not (Test-Path $Server)) { throw "mirrorx-server.exe not found in $Root" }
$PinFile = Join-Path $Root "mirrorx-pairing-pin.txt"
if (Test-Path $PinFile) {
  $Pin = (Get-Content $PinFile -Raw).Trim()
} else {
  $Pin = Get-Random -Minimum 100000 -Maximum 1000000
  Set-Content -Path $PinFile -Value $Pin -NoNewline
}
if ($Pin -notmatch '^\d{6}$') { throw "Invalid pairing PIN file. Delete mirrorx-pairing-pin.txt and run setup again." }
$TaskName = "MIRRORX Server"
$Action = New-ScheduledTaskAction -Execute $Server -Argument "--pin=$Pin" -WorkingDirectory $Root
$Trigger = New-ScheduledTaskTrigger -AtLogOn -User "$env:USERDOMAIN\$env:USERNAME"
$Principal = New-ScheduledTaskPrincipal -UserId "$env:USERDOMAIN\$env:USERNAME" -LogonType Interactive -RunLevel Limited
Register-ScheduledTask -TaskName $TaskName -Action $Action -Trigger $Trigger -Principal $Principal -Description "Start MIRRORX screen sharing server when this Windows user signs in." -Force | Out-Null
Start-ScheduledTask -TaskName $TaskName
$Ip = Get-NetIPAddress -AddressFamily IPv4 | Where-Object { $_.IPAddress -notlike "127.*" -and $_.PrefixOrigin -ne "WellKnown" } | Select-Object -First 1 -ExpandProperty IPAddress
Write-Host ""
Write-Host "MIRRORX auto-start is installed."
Write-Host "Pairing PIN: $Pin"
Write-Host "PC address (same Wi-Fi): $Ip"
Write-Host "Port: 47990"
Write-Host "The server will start at each Windows sign-in."
