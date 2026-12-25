#include "cmd_handler.h"

#include <string.h>

static void build_ack(const struct proto_packet *cmd, uint8_t cmd_id,
                      uint8_t status, const uint8_t *extra, uint16_t extra_len,
                      struct proto_packet *ack_out)
{
    memset(ack_out, 0, sizeof(*ack_out));
    ack_out->version = PROTO_VERSION;
    ack_out->type = PROTO_TYPE_ACK;
    ack_out->app_id = cmd->app_id;
    ack_out->seq = cmd->seq;
    ack_out->payload[0] = cmd_id;
    ack_out->payload[1] = status;
    uint16_t len = 2;
    if (extra != NULL && extra_len > 0 && (len + extra_len) <= PROTO_MAX_PAYLOAD) {
        memcpy(&ack_out->payload[2], extra, extra_len);
        len = (uint16_t)(len + extra_len);
    }
    ack_out->payload_len = len;
}

int cmd_handle_packet(const struct proto_packet *cmd, struct cmd_context *ctx,
                      struct proto_packet *ack_out)
{
    if (cmd == NULL || ctx == NULL || ctx->mission == NULL || ack_out == NULL) {
        return -1;
    }

    if (cmd->type != PROTO_TYPE_CMD) {
        build_ack(cmd, 0x00, ACK_ERR_BAD_PKT_TYPE, NULL, 0, ack_out);
        return ACK_ERR_BAD_PKT_TYPE;
    }

    if (cmd->payload_len < 1) {
        build_ack(cmd, 0x00, ACK_ERR_BAD_LEN, NULL, 0, ack_out);
        return ACK_ERR_BAD_LEN;
    }

    uint8_t cmd_id = cmd->payload[0];

    switch (cmd_id) {
    case CMD_PING:
        build_ack(cmd, cmd_id, ACK_OK, NULL, 0, ack_out);
        return ACK_OK;

    case CMD_GET_STATUS: {
        uint8_t extra[5] = {
            (uint8_t)ctx->mission->mode,
            (uint8_t)(ctx->mission->latched_faults & 0xFFU),
            (uint8_t)((ctx->batt_mv >> 8) & 0xFF),
            (uint8_t)(ctx->batt_mv & 0xFF),
            (uint8_t)(ctx->temp_c & 0xFF),
        };
        build_ack(cmd, cmd_id, ACK_OK, extra, sizeof(extra), ack_out);
        return ACK_OK;
    }

    case CMD_SET_MODE: {
        if (cmd->payload_len < 2) {
            build_ack(cmd, cmd_id, ACK_ERR_BAD_LEN, NULL, 0, ack_out);
            return ACK_ERR_BAD_LEN;
        }
        enum mission_mode target = (enum mission_mode)cmd->payload[1];
        int rc = mission_request_mode(ctx->mission, target, REASON_GROUND_CMD);
        if (rc == MISSION_OK) {
            build_ack(cmd, cmd_id, ACK_OK, NULL, 0, ack_out);
            return ACK_OK;
        }
        if (rc == MISSION_ERR_FAULT_LATCHED) {
            build_ack(cmd, cmd_id, ACK_ERR_FAULT_LATCHED, NULL, 0, ack_out);
            return ACK_ERR_FAULT_LATCHED;
        }
        if (rc == MISSION_ERR_INVALID_MODE) {
            build_ack(cmd, cmd_id, ACK_ERR_BAD_PARAM, NULL, 0, ack_out);
            return ACK_ERR_BAD_PARAM;
        }
        build_ack(cmd, cmd_id, ACK_ERR_FORBIDDEN, NULL, 0, ack_out);
        return ACK_ERR_FORBIDDEN;
    }

    case CMD_CLEAR_FAULTS:
        mission_clear_faults(ctx->mission);
        ctx->inject_fault_req = 0;
        build_ack(cmd, cmd_id, ACK_OK, NULL, 0, ack_out);
        return ACK_OK;

    case CMD_INJECT_FAULT:
        if (cmd->payload_len < 2) {
            build_ack(cmd, cmd_id, ACK_ERR_BAD_LEN, NULL, 0, ack_out);
            return ACK_ERR_BAD_LEN;
        }
        if (cmd->payload[1] < 1 || cmd->payload[1] > 3) {
            build_ack(cmd, cmd_id, ACK_ERR_BAD_PARAM, NULL, 0, ack_out);
            return ACK_ERR_BAD_PARAM;
        }
        ctx->inject_fault_req = cmd->payload[1];
        build_ack(cmd, cmd_id, ACK_OK, NULL, 0, ack_out);
        return ACK_OK;

    default:
        build_ack(cmd, cmd_id, ACK_ERR_UNKNOWN_CMD, NULL, 0, ack_out);
        return ACK_ERR_UNKNOWN_CMD;
    }
}
