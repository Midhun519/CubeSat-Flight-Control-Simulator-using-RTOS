#include "../src/virtual_bus.h"

#include <assert.h>
#include <stdio.h>

static int encode_sample(uint16_t seq, uint8_t *out_buf)
{
    struct proto_packet pkt = {
        .version = PROTO_VERSION,
        .type = PROTO_TYPE_TLM,
        .app_id = 1,
        .seq = seq,
        .payload_len = 2,
        .payload = { 0x12, 0x34 },
    };
    return proto_encode(&pkt, out_buf, PROTO_MAX_FRAME_SIZE);
}

static void test_normal_and_delay(void)
{
    struct virtual_bus bus;
    vbus_init(&bus);
    struct bus_fault_config cfg = { .delay_ms = 100 };
    vbus_set_faults(&bus, &cfg);

    uint8_t frame[PROTO_MAX_FRAME_SIZE];
    int len = encode_sample(1, frame);
    assert(len > 0);
    assert(vbus_send(&bus, frame, (size_t)len, 1000) == BUS_OK);

    uint8_t rx[PROTO_MAX_FRAME_SIZE];
    size_t rx_len = 0;
    assert(vbus_recv(&bus, rx, sizeof(rx), &rx_len, 1050) == BUS_EMPTY);
    assert(vbus_recv(&bus, rx, sizeof(rx), &rx_len, 1100) == BUS_OK);

    struct proto_packet decoded;
    assert(proto_decode(rx, rx_len, &decoded) == PROTO_OK);
    assert(decoded.seq == 1);
    printf("[PASS] Delay injection (held until t=1100 ms)\n");
}

static void test_loss_corruption_duplicate(void)
{
    struct virtual_bus bus;
    vbus_init(&bus);
    struct bus_fault_config cfg = {
        .drop_every_n = 2,
        .corrupt_every_n = 3,
        .dup_every_n = 1,
        .delay_ms = 0,
    };
    vbus_set_faults(&bus, &cfg);

    uint8_t frame[PROTO_MAX_FRAME_SIZE];
    int len = encode_sample(10, frame);
    assert(len > 0);

    /* tx 1: ok + dup = 2 frames delivered */
    assert(vbus_send(&bus, frame, (size_t)len, 0) == BUS_OK);
    /* tx 2: dropped by fault */
    assert(vbus_send(&bus, frame, (size_t)len, 0) == BUS_DROPPED_BY_FAULT);
    /* tx 3: corrupted + dup = 2 frames delivered (both fail CRC) */
    assert(vbus_send(&bus, frame, (size_t)len, 0) == BUS_OK);

    assert(bus.stats.dropped_by_fault == 1);
    assert(bus.stats.corrupted_frames == 1);
    assert(bus.stats.duplicated_frames == 2);

    uint8_t rx[PROTO_MAX_FRAME_SIZE];
    size_t rx_len = 0;
    struct proto_packet decoded;
    int crc_ok = 0, crc_bad = 0;

    while (vbus_recv(&bus, rx, sizeof(rx), &rx_len, 0) == BUS_OK) {
        int rc = proto_decode(rx, rx_len, &decoded);
        if (rc == PROTO_OK) {
            crc_ok++;
        } else if (rc == PROTO_ERR_BAD_CRC) {
            crc_bad++;
        }
    }

    assert(crc_ok == 2);
    assert(crc_bad == 2);
    printf("[PASS] Loss + corruption + duplicate (ok=%d, bad_crc=%d, drops=%u)\n",
           crc_ok, crc_bad, bus.stats.dropped_by_fault);
}

int main(void)
{
    test_normal_and_delay();
    test_loss_corruption_duplicate();
    printf("All virtual bus unit tests PASSED.\n");
    return 0;
}
