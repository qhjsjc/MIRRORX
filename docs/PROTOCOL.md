# MIRRORX wire protocol (prototype)

TCP port: `47990`. All integer fields are little-endian.

## Packet framing

| Field | Size | Description |
|---|---:|---|
| magic | 4 bytes | `0x5852494D` (`MIRX` in little-endian byte order) |
| type | 2 bytes | Packet type |
| payload length | 4 bytes | Unsigned payload length; maximum 16 MiB |
| payload | N bytes | Type-specific payload |

## Packet types

- `1 Hello`: `uint32` six-digit pairing PIN, then `uint16` protocol version.
- `2 Video`: `uint32 width`, `uint32 height`, `uint64 ptsUs`, then H.264 Annex-B bytes.
- `3 Input`: packed `InputPacket` from `pc-server/include/Protocol.h`.
- `4 Status`: UTF-8 status string.

## Safety requirements before release

Validate packet lengths and enum values before allocation or dispatch. Add authenticated key exchange, encrypted sessions, replay protection, rate limits, and explicit consent before enabling remote input on untrusted networks.

This is a development protocol, not a stable public specification.