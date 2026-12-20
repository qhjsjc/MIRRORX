# MIRRORX remote power-on (Windows shutdown / S5)

## Intended user flow

1. The tablet sends a wake request to the configured home-router WOL facility.
2. The router emits a Wake-on-LAN magic packet on the home Ethernet LAN.
3. The Windows PC starts from shutdown (S5), provided its motherboard, Ethernet adapter, firmware, and standby power support it.
4. Windows starts the MIRRORX background service automatically.
5. The PC service reconnects to the MIRRORX remote transport and the tablet opens the desktop in full-screen mode.

## Important architecture boundary

The PC cannot receive a wake command from its own Windows application while it is shut down. A cloud relay also cannot directly broadcast a magic packet onto a private home LAN. The home router (or another always-on device inside that LAN) must perform the final LAN-side wake operation.

Router remote-WOL implementations are vendor/model-specific. There is no universal HTTP endpoint or credential format. Do not send router administrator passwords to a generic relay and do not guess undocumented router API endpoints. The MIRRORX router adapter must be implemented and tested for the exact router model/firmware before tablet-side wake can be marked complete.

## PC-side preparation

Run scripts/configure-wol.bat as Administrator. Select the wired Ethernet adapter connected to the router. The PowerShell helper attempts to enable the adapter's Magic Packet setting and Windows wake permission. Driver property names differ, so review any warnings and verify the settings in Device Manager.

Also:
- Enable Wake-on-LAN, PCIe wake, or Wake from S5 in BIOS/UEFI (names vary).
- Keep the PC connected to AC power and the router by Ethernet.
- Disable Windows Fast Startup if the NIC/firmware does not wake reliably from full shutdown.
- Check that the router's remote-WOL function targets this PC's wired NIC MAC address.
- Test S5 wake from the router's own app/admin interface before integrating MIRRORX.

## Required router information

To implement the actual MIRRORX tablet button, identify:
- router manufacturer and exact model;
- firmware version;
- whether its remote-WOL feature is available outside the home LAN;
- whether the router provides a documented local/cloud API, or only a vendor mobile app.

Until this is known, MIRRORX can prepare Windows for WOL but cannot safely or reliably automate the router-specific wake request.

## Validation

A successful Windows script run only means that Windows accepted some adapter settings. It does not prove that the hardware wakes from S5. Confirm with a real shutdown test initiated by the router's supported remote-WOL feature.
