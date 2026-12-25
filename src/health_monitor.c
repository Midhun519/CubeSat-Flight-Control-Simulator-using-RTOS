#include "health_monitor.h"

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(health, LOG_LEVEL_INF);

#define HEALTH_STACK_SIZE 1024
#define HEALTH_PRIORITY   4   /* Higher than Power (5), Thermal (6), Telemetry (7) */
#define HEALTH_PERIOD_MS  250

struct task_health {
    const char *name;
    uint32_t expected_period_ms;
    uint32_t timeout_ms;
    int64_t last_beat_ms;
    uint32_t beat_count;
    bool faulted;
};

K_MUTEX_DEFINE(health_mutex);

static struct task_health g_tasks[HEALTH_TASK_COUNT] = {
    [HEALTH_TASK_POWER] = {
        .name = "power_task",
        .expected_period_ms = 500,
        .timeout_ms = 1200,
        .last_beat_ms = 0,
        .beat_count = 0,
        .faulted = false,
    },
    [HEALTH_TASK_THERMAL] = {
        .name = "thermal_task",
        .expected_period_ms = 1000,
        .timeout_ms = 2200,
        .last_beat_ms = 0,
        .beat_count = 0,
        .faulted = false,
    },
    [HEALTH_TASK_TELEMETRY] = {
        .name = "telemetry_task",
        .expected_period_ms = 1000,
        .timeout_ms = 2500,
        .last_beat_ms = 0,
        .beat_count = 0,
        .faulted = false,
    },
};

void health_heartbeat(enum health_task_id id)
{
    if (id < 0 || id >= HEALTH_TASK_COUNT) {
        return;
    }

    int64_t now = k_uptime_get();

    k_mutex_lock(&health_mutex, K_FOREVER);
    g_tasks[id].last_beat_ms = now;
    g_tasks[id].beat_count++;
    k_mutex_unlock(&health_mutex);
}

bool health_is_task_faulted(enum health_task_id id)
{
    if (id < 0 || id >= HEALTH_TASK_COUNT) {
        return true;
    }

    bool faulted;
    k_mutex_lock(&health_mutex, K_FOREVER);
    faulted = g_tasks[id].faulted;
    k_mutex_unlock(&health_mutex);
    return faulted;
}

static void health_monitor_task(void *p1, void *p2, void *p3)
{
    ARG_UNUSED(p1);
    ARG_UNUSED(p2);
    ARG_UNUSED(p3);

    int64_t next_wake = k_uptime_get();

    while (1) {
        int64_t now = k_uptime_get();

        k_mutex_lock(&health_mutex, K_FOREVER);
        for (int i = 0; i < HEALTH_TASK_COUNT; i++) {
            int64_t elapsed = now - g_tasks[i].last_beat_ms;
            if (!g_tasks[i].faulted && elapsed > g_tasks[i].timeout_ms) {
                g_tasks[i].faulted = true;
                int64_t last_ms = g_tasks[i].last_beat_ms;
                uint32_t limit_ms = g_tasks[i].timeout_ms;
                uint32_t beats = g_tasks[i].beat_count;
                const char *name = g_tasks[i].name;
                k_mutex_unlock(&health_mutex);

                LOG_ERR("[HLT] FAULT: %s missed heartbeat! "
                        "beats=%u last=%lld ms now=%lld ms elapsed=%lld ms (limit=%u ms)",
                        name, beats, last_ms, now, elapsed, limit_ms);

                k_mutex_lock(&health_mutex, K_FOREVER);
            }
        }
        k_mutex_unlock(&health_mutex);

        next_wake += HEALTH_PERIOD_MS;
        k_sleep(K_TIMEOUT_ABS_MS(next_wake));
    }
}

K_THREAD_DEFINE(health_tid, HEALTH_STACK_SIZE, health_monitor_task, NULL, NULL, NULL,
                HEALTH_PRIORITY, 0, 0);
