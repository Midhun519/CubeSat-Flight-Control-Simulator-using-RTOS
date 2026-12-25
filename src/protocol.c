#include "protocol.h"

#include <string.h>

static void write_be16(uint8_t *dst, uint16_t val)
{
    dst[0] = (uint8_t)((val >> 8) & 0xFFU);
    dst[1] = (uint8_t)(val & 0xFFU);
}

static uint16_t read_be16(const uint8_t *src)
{
    return (uint16_t)(((uint16_t)src[0] << 8) | (uint16_t)src[1]);
}

static int is_valid_type(uint8_t type)
{
    return (type >= PROTO_TYPE_CMD && type <= PROTO_TYPE_FAULT);
}

/* CRC-16/CCITT-FALSE: poly 0x1021, init 0xFFFF, no reflection, xorout 0x0000 */
uint16_t proto_crc16(const uint8_t *data, size_t len)
{
    uint16_t crc = 0xFFFFU;

    if (data == NULL) {
        return crc;
    }

    for (size_t i = 0; i < len; i++) {
        crc ^= (uint16_t)data[i] << 8;
        for (int bit = 0; bit < 8; bit++) {
            if ((crc & 0x8000U) != 0U) {
                crc = (uint16_t)((crc << 1) ^ 0x1021U);
            } else {
                crc = (uint16_t)(crc << 1);
            }
        }
    }

    return crc;
}

int proto_encode(const struct proto_packet *pkt, uint8_t *out_buf, size_t out_cap)
{
    if (pkt == NULL || out_buf == NULL) {
        return PROTO_ERR_NULL;
    }

    if (pkt->version != PROTO_VERSION) {
        return PROTO_ERR_BAD_VERSION;
    }

    if (!is_valid_type(pkt->type)) {
        return PROTO_ERR_BAD_TYPE;
    }

    if (pkt->payload_len > PROTO_MAX_PAYLOAD) {
        return PROTO_ERR_PAYLOAD_TOO_LARGE;
    }

    size_t frame_len = PROTO_HEADER_SIZE + pkt->payload_len + PROTO_CRC_SIZE;
    if (out_cap < frame_len) {
        return PROTO_ERR_BUF_TOO_SMALL;
    }

    out_buf[0] = PROTO_SYNC_BYTE_0;
    out_buf[1] = PROTO_SYNC_BYTE_1;
    out_buf[2] = pkt->version;
    out_buf[3] = pkt->type;
    out_buf[4] = pkt->app_id;
    write_be16(&out_buf[5], pkt->seq);
    write_be16(&out_buf[7], pkt->payload_len);

    if (pkt->payload_len > 0) {
        memcpy(&out_buf[9], pkt->payload, pkt->payload_len);
    }

    /* CRC covers bytes [2 .. 9 + payload_len - 1] (everything after sync bytes) */
    uint16_t crc = proto_crc16(&out_buf[2], (PROTO_HEADER_SIZE - 2) + pkt->payload_len);
    write_be16(&out_buf[9 + pkt->payload_len], crc);

    return (int)frame_len;
}

int proto_decode(const uint8_t *in_buf, size_t in_len, struct proto_packet *out_pkt)
{
    if (in_buf == NULL || out_pkt == NULL) {
        return PROTO_ERR_NULL;
    }

    if (in_len < PROTO_MIN_FRAME_SIZE) {
        return PROTO_ERR_BUF_TOO_SMALL;
    }

    if (in_buf[0] != PROTO_SYNC_BYTE_0 || in_buf[1] != PROTO_SYNC_BYTE_1) {
        return PROTO_ERR_BAD_SYNC;
    }

    uint8_t version = in_buf[2];
    if (version != PROTO_VERSION) {
        return PROTO_ERR_BAD_VERSION;
    }

    uint8_t type = in_buf[3];
    if (!is_valid_type(type)) {
        return PROTO_ERR_BAD_TYPE;
    }

    uint16_t payload_len = read_be16(&in_buf[7]);
    if (payload_len > PROTO_MAX_PAYLOAD) {
        return PROTO_ERR_PAYLOAD_TOO_LARGE;
    }

    size_t expected_len = PROTO_HEADER_SIZE + payload_len + PROTO_CRC_SIZE;
    if (in_len < expected_len) {
        return PROTO_ERR_BUF_TOO_SMALL;
    }

    uint16_t computed_crc = proto_crc16(&in_buf[2], (PROTO_HEADER_SIZE - 2) + payload_len);
    uint16_t received_crc = read_be16(&in_buf[9 + payload_len]);
    if (computed_crc != received_crc) {
        return PROTO_ERR_BAD_CRC;
    }

    memset(out_pkt, 0, sizeof(*out_pkt));
    out_pkt->version = version;
    out_pkt->type = type;
    out_pkt->app_id = in_buf[4];
    out_pkt->seq = read_be16(&in_buf[5]);
    out_pkt->payload_len = payload_len;

    if (payload_len > 0) {
        memcpy(out_pkt->payload, &in_buf[9], payload_len);
    }

    return PROTO_OK;
}
