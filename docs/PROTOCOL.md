# MIRRORX wire protocol

TCP port: `47990`. All integer fields are little-endian. The current protocol version is `2`.

## Packet framing

| Field | Size | Description |
|---|---:|---|
| magic | 4 bytes | `0x5852494D` |
| type | 2 bytes | Packet type |
| payload length | 4 bytes | Unsigned payload length; maximum 16 MiB |
| payload | N bytes | Type-specific payload |

## Packet types

- `1 Hello` (14 bytes): `uint32 pin`, `uint16 version`, `uint16 displayIndex`, `uint16 fps`, `uint32 bitrateKbps`.
  - `displayIndex`: 0–15.
  - `fps`: 15, 30, or 60.
  - `bitrateKbps`: 1,000–50,000.
- `2 Video`: `uint32 width`, `uint32 height`, `uint64 ptsUs`, then H.264 Annex-B bytes.
- `3 Input` (14 bytes): `uint8 kind`, `uint8 action`, `float x`, `float y`, `int32 code`.
  - kind 0: pointer move; normalized x/y.
  - kind 1: mouse button; code 1 left, 2 right; action 1 down, 0 up.
  - kind 2: wheel; code is signed wheel delta.
  - kind 3: Windows virtual key; action 1 down, 0 up.
  - kind 4: Unicode UTF-16 code unit; action 1 key down, 0 key up.
- `4 Status`: UTF-8 status string.

The C++ protocol header contains compile-time size assertions for every fixed-size wire structure. This is a development protocol, not a stable public specification.

## Remote relay transport

Remote mode does not change the framed MIRRORX packet format above. The Windows PC's relay agent bridges its loopback TCP connection to a binary WebSocket connection. The Android app sends complete framed packets as binary WebSocket messages and reads the reverse byte stream through a buffered input stream. The relay forwards binary payloads unchanged.

The relay endpoint is `/ws?role=pc|android&code=NNNNNNNN`. The PC role must register first; Android joins an online PC using the same 8-digit temporary code. The public endpoint must use WSS (TLS). The relay is a transport bridge, not an end-to-end encrypted media service.
