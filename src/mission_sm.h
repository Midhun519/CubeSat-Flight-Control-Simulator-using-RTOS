#ifndef MISSION_SM_H
#define MISSION_SM_H

#include <stdbool.h>
#include <stdint.h>

enum mission_mode {
    MODE_BOOT = 0,
    MODE_SAFE = 1,
    MODE_NOMINAL = 2,
};

enum mission_reason {
    REASON_BOOT_INIT = 0,
    REASON_BOOT_COMPLETE,
    REASON_GROUND_CMD,
    REASON_FAULT_LOW_BATTERY,
    REASON_FAULT_OVERHEAT,
    REASON_FAULT_TASK_HANG,
    REASON_FAULT_COMMS,
};

/* Bitmask flags for latched critical faults */
#define FAULT_BIT_LOW_BATTERY (1U << 0)
#define FAULT_BIT_OVERHEAT    (1U << 1)
#define FAULT_BIT_TASK_HANG   (1U << 2)
#define FAULT_BIT_COMMS       (1U << 3)

enum mission_status {
    MISSION_OK = 0,
    MISSION_ERR_NULL = -1,
    MISSION_ERR_INVALID_MODE = -2,
    MISSION_ERR_FORBIDDEN = -3,
    MISSION_ERR_FAULT_LATCHED = -4,
    MISSION_ERR_SAME_STATE = -5,
};

struct mission_sm {
    enum mission_mode mode;
    enum mission_reason last_reason;
    uint32_t latched_faults;
    uint32_t transition_count;
};

void mission_init(struct mission_sm *sm);
int mission_request_mode(struct mission_sm *sm, enum mission_mode target,
                         enum mission_reason reason);
void mission_latch_fault(struct mission_sm *sm, uint32_t fault_bit,
                         enum mission_reason reason);
void mission_clear_faults(struct mission_sm *sm);

const char *mission_mode_str(enum mission_mode mode);
const char *mission_reason_str(enum mission_reason reason);

#endif /* MISSION_SM_H */
