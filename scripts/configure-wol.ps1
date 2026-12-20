# Run from an elevated PowerShell window.
$ErrorActionPreference = "Stop"
$principal = New-Object Security.Principal.WindowsPrincipal([Security.Principal.WindowsIdentity]::GetCurrent())
if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    throw "Open PowerShell as Administrator and run this script again."
}
$adapters = @(Get-NetAdapter -Physical | Where-Object { $_.Status -ne "Disabled" })
if ($adapters.Count -eq 0) { throw "No enabled physical network adapters were found." }
Write-Host "Physical network adapters:"
for ($i = 0; $i -lt $adapters.Count; $i++) {
    Write-Host ("[{0}] {1} - {2} ({3})" -f $i, $adapters[$i].Name, $adapters[$i].InterfaceDescription, $adapters[$i].Status)
}
$choice = Read-Host "Enter the number for the PC's wired Ethernet adapter"
$index = 0
if (-not [int]::TryParse($choice, [ref]$index) -or $index -lt 0 -or $index -ge $adapters.Count) { throw "Invalid adapter selection." }
$adapter = $adapters[$index]
if ($adapter.Name -match "Wi-Fi|Wireless" -or $adapter.InterfaceDescription -match "Wi-Fi|Wireless|802\.11") {
    throw "The selected adapter appears to be wireless. Select the wired Ethernet adapter."
}
Write-Host ("Configuring Wake-on-LAN for: {0}" -f $adapter.Name) -ForegroundColor Cyan
$properties = @(Get-NetAdapterAdvancedProperty -Name $adapter.Name -AllProperties -ErrorAction SilentlyContinue)
$wolProperties = @($properties | Where-Object { $_.DisplayName -match "Wake.*Magic|Magic.*Packet|Shutdown.*Wake|Wake.*Shutdown" })
if ($wolProperties.Count -eq 0) {
    Write-Warning "No recognizable Wake-on-LAN advanced property was found. Check the adapter driver and vendor utility."
} else {
    foreach ($property in $wolProperties) {
        $enabledValue = @($property.ValidDisplayValues | Where-Object { $_ -match "^(Enabled|On|활성화)$" } | Select-Object -First 1)
        if ($enabledValue.Count -gt 0) {
            try {
                Set-NetAdapterAdvancedProperty -Name $adapter.Name -DisplayName $property.DisplayName -DisplayValue $enabledValue[0] -NoRestart -ErrorAction Stop
                Write-Host ("Enabled: {0}" -f $property.DisplayName)
            } catch { Write-Warning ("Could not change {0}: {1}" -f $property.DisplayName, $_.Exception.Message) }
        } else {
            Write-Host ("Review manually in adapter properties: {0} (current: {1})" -f $property.DisplayName, $property.DisplayValue)
        }
    }
}
try {
    Set-NetAdapterPowerManagement -Name $adapter.Name -WakeOnMagicPacket Enabled -ErrorAction Stop
    Write-Host "Wake on Magic Packet power management enabled."
} catch { Write-Warning ("Power-management setting could not be changed automatically: {0}" -f $_.Exception.Message) }
try {
    powercfg /deviceenablewake "$($adapter.InterfaceDescription)" | Out-Null
    Write-Host "Windows wake permission enabled for the adapter."
} catch { Write-Warning "Windows could not enable wake permission automatically. Check Device Manager." }
Write-Host ""
Write-Host "Current wake-capable devices:"
powercfg /devicequery wake_armed
Write-Host ""
Write-Host "Next: enable Wake-on-LAN / Wake from S5 in BIOS/UEFI and configure the router's remote WOL target."
Write-Warning "Do not assume S5 wake works until it has been tested with the PC shut down."
