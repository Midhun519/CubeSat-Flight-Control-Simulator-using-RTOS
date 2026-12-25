#include "mission_sm.h"

#include <stddef.h>

void mission_init(struct mission_sm *sm)
{
    if (sm == NULL) {
        return;
    }
    sm->mode = MODE_BOOT;
    sm->last_reason = REASON_BOOT_INIT;
    sm->latched_faults = 0U;
    sm->transition_count = 0U;
}

static bool is_valid_mode(enum mission_mode mode)
{
    return (mode == MODE_BOOT || mode == MODE_SAFE || mode == MODE_NOMINAL);
}

int mission_request_mode(struct mission_sm *sm, enum mission_mode target,
                         enum mission_reason reason)
{
    if (sm == NULL) {
        return MISSION_ERR_NULL;
    }
    if (!is_valid_mode(target)) {
        return MISSION_ERR_INVALID_MODE;
    }
    if (target == sm->mode) {
        return MISSION_ERR_SAME_STATE;
    }

    /* Returning to BOOT via normal transition is forbidden */
    if (target == MODE_BOOT) {
        return MISSION_ERR_FORBIDDEN;
    }

    /* Entering NOMINAL requires zero latched critical faults */
    if (target == MODE_NOMINAL && sm->latched_faults != 0U) {
        return MISSION_ERR_FAULT_LATCHED;
    }

    sm->mode = target;
    sm->last_reason = reason;
    sm->transition_count++;
    return MISSION_OK;
}

void mission_latch_fault(struct mission_sm *sm, uint32_t fault_bit,
                         enum mission_reason reason)
{
    if (sm == NULL || fault_bit == 0U) {
        return;
    }

    sm->latched_faults |= fault_bit;

    if (sm->mode != MODE_SAFE) {
        sm->mode = MODE_SAFE;
        sm->last_reason = reason;
        sm->transition_count++;
    } else {
        sm->last_reason = reason;
    }
}

void mission_clear_faults(struct mission_sm *sm)
{
    if (sm == NULL) {
        return;
    }
    sm->latched_faults = 0U;
}

const char *mission_mode_str(enum mission_mode mode)
{
    switch (mode) {
    case MODE_BOOT:    return "BOOT";
    case MODE_SAFE:    return "SAFE";
    case MODE_NOMINAL: return "NOMINAL";
    default:           return "UNKNOWN";
    }
}

const char *mission_reason_str(enum mission_reason reason)
{
    switch (reason) {
    case REASON_BOOT_INIT:          return "BOOT_INIT";
    case REASON_BOOT_COMPLETE:      return "BOOT_COMPLETE";
    case REASON_GROUND_CMD:         return "GROUND_CMD";
    case REASON_FAULT_LOW_BATTERY:  return "FAULT_LOW_BATTERY";
    case REASON_FAULT_OVERHEAT:     return "FAULT_OVERHEAT";
    case REASON_FAULT_TASK_HANG:    return "FAULT_TASK_HANG";
    case REASON_FAULT_COMMS:        return "FAULT_COMMS";
    default:                        return "UNKNOWN";
    }
}
