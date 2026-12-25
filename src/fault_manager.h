#ifndef FAULT_MANAGER_H
#define FAULT_MANAGER_H

#include <stdbool.h>
#include <stdint.h>
#include "mission_sm.h"

#define BATT_LOW_THRESHOLD_MV   7000
#define TEMP_HIGH_THRESHOLD_C   60
#define TEMP_VALID_MIN_C        (-40)
#define TEMP_VALID_MAX_C        125

enum fault_severity {
    SEVERITY_NONE = 0,
    SEVERITY_WARNING = 1,
    SEVERITY_CRITICAL = 2,
};

struct fault_eval_result {
    enum fault_severity severity;
    uint32_t fault_bit;
    enum mission_reason reason;
    bool safe_mode_requested;
};

struct fault_eval_result fault_eval_power(int32_t batt_mv);
struct fault_eval_result fault_eval_thermal(int32_t temp_c);
struct fault_eval_result fault_eval_task_hang(bool task_faulted);
struct fault_eval_result fault_eval_comms(uint32_t new_drops, uint32_t new_malformed);

#endif /* FAULT_MANAGER_H */
