#include "fault_manager.h"

struct fault_eval_result fault_eval_power(int32_t batt_mv)
{
    struct fault_eval_result r = { .severity = SEVERITY_NONE };
    if (batt_mv < BATT_LOW_THRESHOLD_MV) {
        r.severity = SEVERITY_CRITICAL;
        r.fault_bit = FAULT_BIT_LOW_BATTERY;
        r.reason = REASON_FAULT_LOW_BATTERY;
        r.safe_mode_requested = true;
    }
    return r;
}

struct fault_eval_result fault_eval_thermal(int32_t temp_c)
{
    struct fault_eval_result r = { .severity = SEVERITY_NONE };
    if (temp_c < TEMP_VALID_MIN_C || temp_c > TEMP_VALID_MAX_C ||
        temp_c > TEMP_HIGH_THRESHOLD_C) {
        r.severity = SEVERITY_CRITICAL;
        r.fault_bit = FAULT_BIT_OVERHEAT;
        r.reason = REASON_FAULT_OVERHEAT;
        r.safe_mode_requested = true;
    }
    return r;
}

struct fault_eval_result fault_eval_task_hang(bool task_faulted)
{
    struct fault_eval_result r = { .severity = SEVERITY_NONE };
    if (task_faulted) {
        r.severity = SEVERITY_CRITICAL;
        r.fault_bit = FAULT_BIT_TASK_HANG;
        r.reason = REASON_FAULT_TASK_HANG;
        r.safe_mode_requested = true;
    }
    return r;
}

struct fault_eval_result fault_eval_comms(uint32_t new_drops, uint32_t new_malformed)
{
    struct fault_eval_result r = { .severity = SEVERITY_NONE };
    if (new_drops > 0 || new_malformed > 0) {
        r.severity = SEVERITY_WARNING;
        r.fault_bit = FAULT_BIT_COMMS;
        r.reason = REASON_FAULT_COMMS;
        r.safe_mode_requested = false;
    }
    return r;
}
