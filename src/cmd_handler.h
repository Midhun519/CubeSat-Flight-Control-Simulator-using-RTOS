#ifndef CMD_HANDLER_H
#define CMD_HANDLER_H

#include <stdint.h>
#include "mission_sm.h"
#include "protocol.h"

enum obc_cmd_id {
    CMD_PING          = 0x01,
    CMD_GET_STATUS    = 0x02,
    CMD_SET_MODE      = 0x03, /* payload[1] = target enum mission_mode */
    CMD_CLEAR_FAULTS  = 0x04,
    CMD_INJECT_FAULT  = 0x05, /* payload[1] = fault_code (1=low_batt, 2=overheat, 3=task_hang) */
};

enum ack_code {
    ACK_OK                = 0x00,
    ACK_ERR_BAD_PKT_TYPE  = 0x01,
    ACK_ERR_BAD_LEN       = 0x02,
    ACK_ERR_UNKNOWN_CMD   = 0x03,
    ACK_ERR_BAD_PARAM     = 0x04,
    ACK_ERR_FORBIDDEN     = 0x05,
    ACK_ERR_FAULT_LATCHED = 0x06,
};

struct cmd_context {
    struct mission_sm *mission;
    int32_t batt_mv;
    int32_t temp_c;
    uint32_t queue_drops;
    uint32_t malformed_rx;
    uint32_t inject_fault_req; /* non-zero if CMD_INJECT_FAULT was requested */
};

/* Processes a decoded CMD packet and populates an ACK response packet. */
int cmd_handle_packet(const struct proto_packet *cmd, struct cmd_context *ctx,
                      struct proto_packet *ack_out);

#endif /* CMD_HANDLER_H */
