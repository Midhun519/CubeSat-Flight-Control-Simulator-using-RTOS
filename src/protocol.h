#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stddef.h>
#include <stdint.h>

#define PROTO_SYNC_BYTE_0    0xEB
#define PROTO_SYNC_BYTE_1    0x90
#define PROTO_VERSION        0x01

#define PROTO_HEADER_SIZE    9
#define PROTO_CRC_SIZE       2
#define PROTO_MAX_PAYLOAD    64
#define PROTO_MIN_FRAME_SIZE (PROTO_HEADER_SIZE + PROTO_CRC_SIZE)
#define PROTO_MAX_FRAME_SIZE (PROTO_HEADER_SIZE + PROTO_MAX_PAYLOAD + PROTO_CRC_SIZE)

enum proto_pkt_type {
    PROTO_TYPE_CMD   = 1,
    PROTO_TYPE_TLM   = 2,
    PROTO_TYPE_ACK   = 3,
    PROTO_TYPE_FAULT = 4,
};

enum proto_status {
    PROTO_OK = 0,
    PROTO_ERR_NULL = -1,
    PROTO_ERR_BUF_TOO_SMALL = -2,
    PROTO_ERR_BAD_SYNC = -3,
    PROTO_ERR_BAD_VERSION = -4,
    PROTO_ERR_BAD_TYPE = -5,
    PROTO_ERR_PAYLOAD_TOO_LARGE = -6,
    PROTO_ERR_BAD_CRC = -7,
};

struct proto_packet {
    uint8_t version;
    uint8_t type;
    uint8_t app_id;
    uint16_t seq;
    uint16_t payload_len;
    uint8_t payload[PROTO_MAX_PAYLOAD];
};

uint16_t proto_crc16(const uint8_t *data, size_t len);

/* Returns encoded frame length (>0) on success, or negative proto_status on error. */
int proto_encode(const struct proto_packet *pkt, uint8_t *out_buf, size_t out_cap);

/* Returns PROTO_OK (0) on success, or negative proto_status on error. */
int proto_decode(const uint8_t *in_buf, size_t in_len, struct proto_packet *out_pkt);

/* Helper for uint16 sequence counter wraparound (0xFFFF -> 0x0000). */
static inline uint16_t proto_seq_next(uint16_t seq)
{
    return (uint16_t)(seq + 1U);
}

#endif /* PROTOCOL_H */
