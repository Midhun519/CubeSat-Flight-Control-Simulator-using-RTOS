#include "../src/protocol.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_crc16_vector(void)
{
    const uint8_t msg[] = "123456789";
    uint16_t crc = proto_crc16(msg, 9);
    assert(crc == 0x29B1U);
    printf("[PASS] CRC-16/CCITT-FALSE standard vector (0x%04X)\n", crc);
}

static void test_round_trip(void)
{
    struct proto_packet tx = {
        .version = PROTO_VERSION,
        .type = PROTO_TYPE_TLM,
        .app_id = 1,
        .seq = 0x1234,
        .payload_len = 4,
        .payload = { 0x20, 0xCB, 0x00, 0x17 },
    };
    uint8_t buf[PROTO_MAX_FRAME_SIZE];
    int len = proto_encode(&tx, buf, sizeof(buf));
    assert(len == (PROTO_HEADER_SIZE + 4 + PROTO_CRC_SIZE));

    struct proto_packet rx;
    assert(proto_decode(buf, (size_t)len, &rx) == PROTO_OK);
    assert(rx.version == tx.version);
    assert(rx.type == tx.type);
    assert(rx.app_id == tx.app_id);
    assert(rx.seq == tx.seq);
    assert(rx.payload_len == tx.payload_len);
    assert(memcmp(rx.payload, tx.payload, tx.payload_len) == 0);
    printf("[PASS] Round-trip encode/decode (len=%d)\n", len);
}

static void test_boundary_payloads(void)
{
    uint8_t buf[PROTO_MAX_FRAME_SIZE];
    struct proto_packet tx = {
        .version = PROTO_VERSION,
        .type = PROTO_TYPE_ACK,
        .app_id = 3,
        .seq = 0xFFFF,
        .payload_len = 0,
    };
    struct proto_packet rx;

    /* 0-byte payload + max uint16 sequence number */
    int len = proto_encode(&tx, buf, sizeof(buf));
    assert(len == PROTO_MIN_FRAME_SIZE);
    assert(proto_decode(buf, (size_t)len, &rx) == PROTO_OK);
    assert(rx.payload_len == 0);
    assert(rx.seq == 0xFFFF);

    /* Sequence wraparound */
    assert(proto_seq_next(0xFFFF) == 0x0000);

    /* Max-size (64-byte) payload */
    tx.type = PROTO_TYPE_CMD;
    tx.seq = proto_seq_next(tx.seq);
    tx.payload_len = PROTO_MAX_PAYLOAD;
    for (size_t i = 0; i < PROTO_MAX_PAYLOAD; i++) {
        tx.payload[i] = (uint8_t)i;
    }
    len = proto_encode(&tx, buf, sizeof(buf));
    assert(len == PROTO_MAX_FRAME_SIZE);
    assert(proto_decode(buf, (size_t)len, &rx) == PROTO_OK);
    assert(rx.seq == 0x0000);
    assert(memcmp(rx.payload, tx.payload, PROTO_MAX_PAYLOAD) == 0);

    /* Oversize payload (>64) rejected */
    tx.payload_len = PROTO_MAX_PAYLOAD + 1;
    assert(proto_encode(&tx, buf, sizeof(buf)) == PROTO_ERR_PAYLOAD_TOO_LARGE);

    printf("[PASS] Boundary payloads (0B, 64B, oversize) & seq wraparound\n");
}

static void test_malformed_frames(void)
{
    struct proto_packet tx = {
        .version = PROTO_VERSION,
        .type = PROTO_TYPE_FAULT,
        .app_id = 2,
        .seq = 7,
        .payload_len = 2,
        .payload = { 0xAA, 0x55 },
    };
    struct proto_packet rx;
    uint8_t buf[PROTO_MAX_FRAME_SIZE];
    int len = proto_encode(&tx, buf, sizeof(buf));
    assert(len > 0);

    /* Truncated buffer */
    assert(proto_decode(buf, (size_t)(len - 1), &rx) == PROTO_ERR_BUF_TOO_SMALL);
    assert(proto_decode(buf, 4, &rx) == PROTO_ERR_BUF_TOO_SMALL);

    /* Bad sync marker */
    uint8_t bad_sync[PROTO_MAX_FRAME_SIZE];
    memcpy(bad_sync, buf, (size_t)len);
    bad_sync[0] ^= 0xFF;
    assert(proto_decode(bad_sync, (size_t)len, &rx) == PROTO_ERR_BAD_SYNC);

    /* Bad version */
    uint8_t bad_ver[PROTO_MAX_FRAME_SIZE];
    memcpy(bad_ver, buf, (size_t)len);
    bad_ver[2] = 0x02;
    assert(proto_decode(bad_ver, (size_t)len, &rx) == PROTO_ERR_BAD_VERSION);

    /* Bad packet type */
    uint8_t bad_type[PROTO_MAX_FRAME_SIZE];
    memcpy(bad_type, buf, (size_t)len);
    bad_type[3] = 0x99;
    assert(proto_decode(bad_type, (size_t)len, &rx) == PROTO_ERR_BAD_TYPE);

    /* Single-bit corruption in payload -> CRC mismatch */
    uint8_t flipped[PROTO_MAX_FRAME_SIZE];
    memcpy(flipped, buf, (size_t)len);
    flipped[9] ^= 0x01;
    assert(proto_decode(flipped, (size_t)len, &rx) == PROTO_ERR_BAD_CRC);

    /* Null pointer handling */
    assert(proto_decode(NULL, (size_t)len, &rx) == PROTO_ERR_NULL);
    assert(proto_encode(&tx, NULL, sizeof(buf)) == PROTO_ERR_NULL);

    printf("[PASS] All malformed-frame and bit-flip CRC rejection tests\n");
}

int main(void)
{
    test_crc16_vector();
    test_round_trip();
    test_boundary_payloads();
    test_malformed_frames();
    printf("All protocol unit tests PASSED.\n");
    return 0;
}
