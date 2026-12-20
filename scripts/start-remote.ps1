param(
    [Parameter(Mandatory = $false)]
    [string]$RelayUrl = "https://mirrorx-relay.onrender.com"
)

$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot -Parent
$server = Join-Path $root "build\pc-server\Release\mirrorx-server.exe"
$agent = Join-Path $root "build\pc-agent\mirrorx-relay-agent.exe"
if (-not (Test-Path $server)) { $server = Join-Path $root "mirrorx-server.exe" }
if (-not (Test-Path $agent)) { $agent = Join-Path $root "mirrorx-relay-agent.exe" }

if (-not (Test-Path $server)) { throw "MIRRORX server executable not found. Build the Windows package first." }
if (-not (Test-Path $agent)) { throw "MIRRORX relay agent not found. Build the Windows package first." }
if ($RelayUrl -notmatch '^https://') { throw "Relay URL must use HTTPS." }

$code = Get-Random -Minimum 10000000 -Maximum 99999999
Write-Host ""
Write-Host "MIRRORX remote connection code: $code" -ForegroundColor Green
Write-Host "Enter this code in the MIRRORX Android app."
Write-Host "Keep this window open while the remote session is active."
Write-Host ""

$serverProcess = Start-Process -FilePath $server -ArgumentList "--pin=$code", "--loopback" -PassThru
try {
    $ready = $false
    for ($i = 0; $i -lt 30; $i++) {
        if ($serverProcess.HasExited) { throw "MIRRORX server exited before it was ready." }
        $probe = $null
        try {
            $probe = [System.Net.Sockets.TcpClient]::new()
            $probe.Connect("127.0.0.1", 47990)
            $ready = $true
            break
        } catch {
            Start-Sleep -Milliseconds 300
        } finally {
            if ($probe) { $probe.Dispose() }
        }
    }
    if (-not $ready) { throw "MIRRORX local server did not start on port 47990." }

    & $agent --url=$RelayUrl --code=$code
} finally {
    if ($serverProcess -and -not $serverProcess.HasExited) {
        Stop-Process -Id $serverProcess.Id -Force
    }
}
