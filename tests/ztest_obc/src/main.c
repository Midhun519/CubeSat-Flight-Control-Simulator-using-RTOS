#include <zephyr/kernel.h>
#include <zephyr/ztest.h>

#include "protocol.h"
#include "virtual_bus.h"
#include "mission_sm.h"
#include "cmd_handler.h"
#include "fault_manager.h"

/* Real RTOS IPC queue used to verify Zephyr k_msgq overflow handling */
K_MSGQ_DEFINE(test_q, sizeof(uint32_t), 4, 4);

ZTEST_SUITE(cubesat_obc_suite, NULL, NULL, NULL, NULL, NULL);

ZTEST(cubesat_obc_suite, test_protocol_crc_and_roundtrip)
{
    const uint8_t vec[] = "123456789";
    zassert_equal(proto_crc16(vec, 9), 0x29B1U, "CRC-16 vector mismatch");

    struct proto_packet tx = {
        .version = PROTO_VERSION,
        .type = PROTO_TYPE_CMD,
        .app_id = 3,
        .seq = 0xFFFF,
        .payload_len = 2,
        .payload = { CMD_SET_MODE, MODE_NOMINAL },
    };
    uint8_t buf[PROTO_MAX_FRAME_SIZE];
    int len = proto_encode(&tx, buf, sizeof(buf));
    zassert_true(len > 0, "encode failed");

    struct proto_packet rx;
    zassert_equal(proto_decode(buf, (size_t)len, &rx), PROTO_OK, "decode failed");
    zassert_equal(rx.seq, 0xFFFF, "seq mismatch");
    zassert_equal(proto_seq_next(rx.seq), 0x0000, "seq wrap failed");

    buf[9] ^= 0x01;
    zassert_equal(proto_decode(buf, (size_t)len, &rx), PROTO_ERR_BAD_CRC,
                  "corrupt frame must fail CRC");
}

ZTEST(cubesat_obc_suite, test_vbus_delay_and_faults)
{
    struct virtual_bus bus;
    vbus_init(&bus);
    struct bus_fault_config cfg = {
        .drop_every_n = 2,
        .delay_ms = 50,
    };
    vbus_set_faults(&bus, &cfg);

    uint8_t frame[PROTO_MAX_FRAME_SIZE] = { PROTO_SYNC_BYTE_0, PROTO_SYNC_BYTE_1, 0x01 };
    zassert_equal(vbus_send(&bus, frame, 12, 100), BUS_OK, "tx 1 failed");
    zassert_equal(vbus_send(&bus, frame, 12, 100), BUS_DROPPED_BY_FAULT, "tx 2 should drop");

    uint8_t rx[PROTO_MAX_FRAME_SIZE];
    size_t rx_len = 0;
    zassert_equal(vbus_recv(&bus, rx, sizeof(rx), &rx_len, 120), BUS_EMPTY, "too early");
    zassert_equal(vbus_recv(&bus, rx, sizeof(rx), &rx_len, 150), BUS_OK, "should be ready");
}

ZTEST(cubesat_obc_suite, test_fdir_latch_and_cmd_recovery)
{
    struct mission_sm sm;
    mission_init(&sm);
    zassert_equal(mission_request_mode(&sm, MODE_NOMINAL, REASON_BOOT_COMPLETE),
                  MISSION_OK, "BOOT->NOMINAL should succeed");

    struct fault_eval_result f = fault_eval_power(6500);
    zassert_true(f.safe_mode_requested, "low battery must request SAFE");
    mission_latch_fault(&sm, f.fault_bit, f.reason);
    zassert_equal(sm.mode, MODE_SAFE, "must enter SAFE");

    struct cmd_context ctx = { .mission = &sm, .batt_mv = 6500, .temp_c = 25 };
    struct proto_packet cmd = {
        .version = PROTO_VERSION,
        .type = PROTO_TYPE_CMD,
        .app_id = 3,
        .seq = 1,
        .payload_len = 2,
        .payload = { CMD_SET_MODE, MODE_NOMINAL },
    };
    struct proto_packet ack;
    zassert_equal(cmd_handle_packet(&cmd, &ctx, &ack), ACK_ERR_FAULT_LATCHED,
                  "NOMINAL must be blocked while fault latched");

    cmd.payload_len = 1;
    cmd.payload[0] = CMD_CLEAR_FAULTS;
    zassert_equal(cmd_handle_packet(&cmd, &ctx, &ack), ACK_OK, "clear faults failed");

    cmd.payload_len = 2;
    cmd.payload[0] = CMD_SET_MODE;
    cmd.payload[1] = MODE_NOMINAL;
    zassert_equal(cmd_handle_packet(&cmd, &ctx, &ack), ACK_OK, "recovery should succeed");
    zassert_equal(sm.mode, MODE_NOMINAL, "expected NOMINAL");
}

ZTEST(cubesat_obc_suite, test_zephyr_msgq_overflow)
{
    k_msgq_purge(&test_q);
    for (uint32_t i = 0; i < 4; i++) {
        zassert_equal(k_msgq_put(&test_q, &i, K_NO_WAIT), 0, "queue put should succeed");
    }
    uint32_t extra = 99;
    zassert_not_equal(k_msgq_put(&test_q, &extra, K_NO_WAIT), 0,
                      "5th put must fail when queue is full");
    zassert_equal(k_msgq_num_used_get(&test_q), 4, "queue should contain 4 items");
}
