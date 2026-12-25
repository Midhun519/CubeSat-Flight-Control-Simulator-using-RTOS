#ifndef HEALTH_MONITOR_H
#define HEALTH_MONITOR_H

#include <stdbool.h>
#include <stdint.h>

enum health_task_id {
    HEALTH_TASK_POWER = 0,
    HEALTH_TASK_THERMAL = 1,
    HEALTH_TASK_TELEMETRY = 2,
    HEALTH_TASK_COUNT = 3,
};

void health_heartbeat(enum health_task_id id);
bool health_is_task_faulted(enum health_task_id id);

#endif /* HEALTH_MONITOR_H */
