# CubeSat OBC Custom Binary Protocol Specification (v1)

> **Note:** This is a small custom binary protocol for learning and simulation. It is **not** CCSDS-compliant.

## Wire Format (Big-Endian / Network Byte Order)

| Offset | Field | Size | Description |
|-------:|-------|-----:|-------------|
| 0 | Start Marker | 2 B | Fixed sync bytes: `0xEB`, `0x90` |
| 2 | Version | 1 B | Protocol version: `0x01` |
| 3 | Packet Type | 1 B | `1` = CMD, `2` = TLM, `3` = ACK, `4` = FAULT |
| 4 | App ID | 1 B | Subsystem/application identifier (e.g., `1` = PWR, `2` = THM, `3` = MISSION) |
| 5 | Sequence Number | 2 B | Unsigned 16-bit counter, big-endian. Wraps naturally `0xFFFF -> 0x0000`. |
| 7 | Payload Length | 2 B | Unsigned 16-bit byte count (`0` to `64`), big-endian |
| 9 | Payload | 0..64 B | Application-specific binary payload |
| 9+N | CRC-16 | 2 B | CRC-16/CCITT-FALSE over bytes `[2 .. 9+N-1]` (excludes start marker), big-endian |

- **Header size:** 9 bytes
- **Maximum payload size:** 64 bytes
- **CRC size:** 2 bytes
- **Maximum frame size:** 75 bytes (`9 + 64 + 2`)

## CRC-16 Parameters (CCITT-FALSE)
- Polynomial: `0x1021`
- Initial value: `0xFFFF`
- Input/output reflection: None
- Final XOR: `0x0000`
- Check vector: `"123456789"` -> `0x29B1`

## Error Handling
Decoder rejects frames with explicit status codes:
- `PROTO_ERR_NULL` — null pointer argument
- `PROTO_ERR_BUF_TOO_SMALL` — buffer shorter than minimum frame or declared length
- `PROTO_ERR_BAD_SYNC` — start marker != `0xEB 0x90`
- `PROTO_ERR_BAD_VERSION` — version != `0x01`
- `PROTO_ERR_BAD_TYPE` — packet type not in `{1, 2, 3, 4}`
- `PROTO_ERR_PAYLOAD_TOO_LARGE` — declared payload length > 64
- `PROTO_ERR_BAD_CRC` — computed CRC-16 does not match trailer CRC-16
