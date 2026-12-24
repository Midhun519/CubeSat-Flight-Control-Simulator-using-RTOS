# Flight Software Packet Protocol v0

All multi-byte integer fields use big-endian byte order.

## Packet layout

```text
+--------+---------+--------+---------+----------+---------+---------+-----+
| SOF(1) | VER(1)  | TYPE(1)| APP(2)  | SEQ(2)   | LEN(2)  | PAYLOAD | CRC2|
+--------+---------+--------+---------+----------+---------+---------+-----+
```

- `SOF`: `0x7E`
- `VER`: protocol version, initially `0x01`
- `TYPE`: command, telemetry, acknowledgement, or fault
- `APP`: subsystem/application identifier
- `SEQ`: monotonically increasing sequence number
- `LEN`: payload length in bytes
- `CRC`: CRC-16 over all fields from `VER` through the payload

## Initial packet types

| Type | Value | Purpose |
|---|---:|---|
| Command | `0x01` | Request an action or mode transition |
| Telemetry | `0x02` | Report subsystem or system state |
| Acknowledgement | `0x03` | Accept or reject a command |
| Fault | `0x04` | Report detected failure |

## Decoder requirements

The decoder must reject packets with an invalid start byte, unsupported version, impossible payload length, invalid CRC, or repeated sequence number where replay protection applies.
