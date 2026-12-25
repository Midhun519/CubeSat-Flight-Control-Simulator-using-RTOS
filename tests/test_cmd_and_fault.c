#include "../src/cmd_handler.h"
#include "../src/fault_manager.h"

#include <assert.h>
#include <stdio.h>

static void test_cmd_handler(void)
{
    struct mission_sm sm;
    mission_init(&sm);
    assert(mission_request_mode(&sm, MODE_NOMINAL, REASON_BOOT_COMPLETE) == MISSION_OK);

    struct cmd_context ctx = {
        .mission = &sm,
        .batt_mv = 8350,
        .temp_c = 24,
    };
    struct proto_packet cmd = {
        .version = PROTO_VERSION,
        .type = PROTO_TYPE_CMD,
        .app_id = 3,
        .seq = 1,
    };
    struct proto_packet ack;

    /* PING -> ACK_OK */
    cmd.payload_len = 1;
    cmd.payload[0] = CMD_PING;
    assert(cmd_handle_packet(&cmd, &ctx, &ack) == ACK_OK);
    assert(ack.type == PROTO_TYPE_ACK);
    assert(ack.seq == 1);
    assert(ack.payload[0] == CMD_PING);
    assert(ack.payload[1] == ACK_OK);

    /* GET_STATUS -> returns mode, latched, batt, temp */
    cmd.seq = 2;
    cmd.payload[0] = CMD_GET_STATUS;
    assert(cmd_handle_packet(&cmd, &ctx, &ack) == ACK_OK);
    assert(ack.payload_len == 7);
    assert(ack.payload[2] == MODE_NOMINAL);

    /* Latch low battery fault, confirm SET_MODE NOMINAL blocked */
    mission_latch_fault(&sm, FAULT_BIT_LOW_BATTERY, REASON_FAULT_LOW_BATTERY);
    cmd.seq = 3;
    cmd.payload_len = 2;
    cmd.payload[0] = CMD_SET_MODE;
    cmd.payload[1] = MODE_NOMINAL;
    assert(cmd_handle_packet(&cmd, &ctx, &ack) == ACK_ERR_FAULT_LATCHED);

    /* CLEAR_FAULTS then SET_MODE NOMINAL -> ACK_OK */
    cmd.seq = 4;
    cmd.payload_len = 1;
    cmd.payload[0] = CMD_CLEAR_FAULTS;
    assert(cmd_handle_packet(&cmd, &ctx, &ack) == ACK_OK);

    cmd.seq = 5;
    cmd.payload_len = 2;
    cmd.payload[0] = CMD_SET_MODE;
    cmd.payload[1] = MODE_NOMINAL;
    assert(cmd_handle_packet(&cmd, &ctx, &ack) == ACK_OK);
    assert(sm.mode == MODE_NOMINAL);

    /* Unknown command -> ACK_ERR_UNKNOWN_CMD */
    cmd.seq = 6;
    cmd.payload_len = 1;
    cmd.payload[0] = 0xFE;
    assert(cmd_handle_packet(&cmd, &ctx, &ack) == ACK_ERR_UNKNOWN_CMD);

    /* Forbidden mode transition -> BOOT */
    cmd.seq = 7;
    cmd.payload_len = 2;
    cmd.payload[0] = CMD_SET_MODE;
    cmd.payload[1] = MODE_BOOT;
    assert(cmd_handle_packet(&cmd, &ctx, &ack) == ACK_ERR_FORBIDDEN);

    printf("[PASS] Command handler (PING, GET_STATUS, SET_MODE, CLEAR_FAULTS, errors)\n");
}

static void test_fault_manager(void)
{
    assert(fault_eval_power(8000).severity == SEVERITY_NONE);
    assert(fault_eval_power(6500).safe_mode_requested == true);
    assert(fault_eval_power(6500).fault_bit == FAULT_BIT_LOW_BATTERY);

    assert(fault_eval_thermal(25).severity == SEVERITY_NONE);
    assert(fault_eval_thermal(75).safe_mode_requested == true);
    assert(fault_eval_thermal(-99).safe_mode_requested == true); /* invalid reading */

    assert(fault_eval_task_hang(false).severity == SEVERITY_NONE);
    assert(fault_eval_task_hang(true).safe_mode_requested == true);

    assert(fault_eval_comms(0, 0).severity == SEVERITY_NONE);
    assert(fault_eval_comms(1, 0).severity == SEVERITY_WARNING);
    assert(fault_eval_comms(0, 1).safe_mode_requested == false);

    printf("[PASS] Fault manager rules (low batt, overheat, invalid temp, hang, comms)\n");
}

int main(void)
{
    test_cmd_handler();
    test_fault_manager();
    printf("All command & fault manager unit tests PASSED.\n");
    return 0;
}
