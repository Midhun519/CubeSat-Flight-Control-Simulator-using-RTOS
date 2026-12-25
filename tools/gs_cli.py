#!/usr/bin/env python3
"""Minimal Ground Station CLI for the CubeSat OBC Simulator custom binary protocol.

Matches docs/PROTOCOL.md (NOT CCSDS-compliant):
  [0xEB, 0x90] [ver:1] [type:1] [app_id:1] [seq:2 BE] [len:2 BE] [payload:0..64] [crc16:2 BE]
"""

import argparse
import struct
import sys

SYNC = b"\xEB\x90"
VERSION = 0x01
HEADER_SIZE = 9
CRC_SIZE = 2
MAX_PAYLOAD = 64

PKT_TYPES = {
    1: "CMD",
    2: "TLM",
    3: "ACK",
    4: "FAULT",
}
TYPE_BY_NAME = {v: k for k, v in PKT_TYPES.items()}


def crc16_ccitt_false(data: bytes) -> int:
    crc = 0xFFFF
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            if crc & 0x8000:
                crc = ((crc << 1) ^ 0x1021) & 0xFFFF
            else:
                crc = (crc << 1) & 0xFFFF
    return crc


def encode_packet(pkt_type: int, app_id: int, seq: int, payload: bytes = b"") -> bytes:
    if pkt_type not in PKT_TYPES:
        raise ValueError(f"invalid packet type: {pkt_type}")
    if len(payload) > MAX_PAYLOAD:
        raise ValueError(f"payload too large: {len(payload)} > {MAX_PAYLOAD}")
    body = struct.pack(">BBBHH", VERSION, pkt_type, app_id & 0xFF, seq & 0xFFFF, len(payload)) + payload
    crc = crc16_ccitt_false(body)
    return SYNC + body + struct.pack(">H", crc)


def decode_packet(frame: bytes) -> dict:
    if len(frame) < HEADER_SIZE + CRC_SIZE:
        raise ValueError("frame too short")
    if frame[:2] != SYNC:
        raise ValueError("bad sync marker")
    version, pkt_type, app_id, seq, payload_len = struct.unpack(">BBBHH", frame[2:HEADER_SIZE])
    if version != VERSION:
        raise ValueError(f"unsupported version: {version}")
    if pkt_type not in PKT_TYPES:
        raise ValueError(f"invalid packet type: {pkt_type}")
    if payload_len > MAX_PAYLOAD or len(frame) < HEADER_SIZE + payload_len + CRC_SIZE:
        raise ValueError("invalid or truncated payload length")
    body = frame[2:HEADER_SIZE + payload_len]
    (rx_crc,) = struct.unpack(">H", frame[HEADER_SIZE + payload_len:HEADER_SIZE + payload_len + CRC_SIZE])
    calc_crc = crc16_ccitt_false(body)
    if calc_crc != rx_crc:
        raise ValueError(f"CRC mismatch: calc=0x{calc_crc:04X} rx=0x{rx_crc:04X}")
    payload = frame[HEADER_SIZE:HEADER_SIZE + payload_len]
    return {
        "version": version,
        "type": PKT_TYPES[pkt_type],
        "app_id": app_id,
        "seq": seq,
        "payload_hex": payload.hex().upper(),
        "crc": f"0x{rx_crc:04X}",
    }


def self_test() -> int:
    assert crc16_ccitt_false(b"123456789") == 0x29B1
    raw = encode_packet(TYPE_BY_NAME["CMD"], app_id=3, seq=42, payload=b"\x01\x02")
    decoded = decode_packet(raw)
    assert decoded["type"] == "CMD"
    assert decoded["app_id"] == 3
    assert decoded["seq"] == 42
    assert decoded["payload_hex"] == "0102"
    bad = bytearray(raw)
    bad[9] ^= 0x01
    try:
        decode_packet(bytes(bad))
        raise AssertionError("expected CRC error")
    except ValueError as exc:
        assert "CRC mismatch" in str(exc)
    print("[PASS] Python gs_cli self-test (CRC-16 vector, encode/decode, corruption reject)")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="CubeSat OBC Ground Station CLI")
    sub = parser.add_subparsers(dest="cmd", required=True)

    sub.add_parser("selftest", help="Run protocol encode/decode self-test")

    enc = sub.add_parser("encode", help="Encode a packet to hex")
    enc.add_argument("--type", choices=sorted(TYPE_BY_NAME.keys()), required=True)
    enc.add_argument("--app-id", type=int, default=3)
    enc.add_argument("--seq", type=int, default=0)
    enc.add_argument("--payload", default="", help="Hex payload bytes (e.g. 0102)")

    dec = sub.add_parser("decode", help="Decode a hex frame")
    dec.add_argument("hex_frame")

    args = parser.parse_args()
    if args.cmd == "selftest":
        return self_test()
    if args.cmd == "encode":
        raw = encode_packet(TYPE_BY_NAME[args.type], args.app_id, args.seq, bytes.fromhex(args.payload))
        print(raw.hex().upper())
        return 0
    if args.cmd == "decode":
        print(decode_packet(bytes.fromhex(args.hex_frame)))
        return 0
    return 1


if __name__ == "__main__":
    sys.exit(main())
