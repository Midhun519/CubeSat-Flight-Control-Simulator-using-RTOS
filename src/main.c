#include <zephyr/kernel.h>
#include <zephyr/version.h>
#include <zephyr/logging/log.h>
#include "subsystem_msg.h"
#include "health_monitor.h"
#include "protocol.h"
#include "virtual_bus.h"
#include "mission_sm.h"

LOG_MODULE_REGISTER(main, LOG_LEVEL_INF);

#define POWER_STACK_SIZE     1024
#define THERMAL_STACK_SIZE   1024
#define TELEMETRY_STACK_SIZE 1536
#define FAULT_STACK_SIZE     1024

#define FAULT_PRIORITY       3   /* highest app priority: reacts immediately */
#define POWER_PRIORITY       5
#define THERMAL_PRIORITY     6
#define TELEMETRY_PRIORITY   7

#define POWER_PERIOD_MS      500
#define THERMAL_PERIOD_MS    1000
#define FAULT_PERIOD_MS      250

#define INJECT_THERMAL_HANG_AFTER_TICKS 3

struct obc_status {
    int32_t last_batt_mv;
    int32_t last_temp_c;
    uint32_t queue_drops;
};

K_MSGQ_DEFINE(sensor_msgq, sizeof(struct sensor_msg), 8, 4);
K_MUTEX_DEFINE(status_mutex);
K_MUTEX_DEFINE(mission_mutex);
K_MUTEX_DEFINE(bus_mutex);

static struct obc_status g_status;
static struct mission_sm g_mission;
static struct virtual_bus g_bus;
static uint16_t g_tx_seq;

static void record_queue_drop(void)
{
    k_mutex_lock(&status_mutex, K_FOREVER);
    g_status.queue_drops++;
    k_mutex_unlock(&status_mutex);
}

static void transmit_packet(uint8_t type, uint8_t app_id,
                            const uint8_t *payload, uint16_t payload_len)
{
    uint8_t frame[PROTO_MAX_FRAME_SIZE];
    struct proto_packet pkt = {
        .version = PROTO_VERSION,
        .type = type,
        .app_id = app_id,
        .payload_len = payload_len,
    };

    k_mutex_lock(&bus_mutex, K_FOREVER);
    pkt.seq = g_tx_seq;
    g_tx_seq = proto_seq_next(g_tx_seq);

    if (payload != NULL && payload_len > 0 && payload_len <= PROTO_MAX_PAYLOAD) {
        for (uint16_t i = 0; i < payload_len; i++) {
            pkt.payload[i] = payload[i];
        }
    }

    int len = proto_encode(&pkt, frame, sizeof(frame));
    if (len > 0) {
        int brc = vbus_send(&g_bus, frame, (size_t)len, k_uptime_get());
        if (brc != BUS_OK) {
            LOG_WRN("[BUS] tx drop/err=%d seq=%u", brc, pkt.seq);
        }
    }
    k_mutex_unlock(&bus_mutex);
}

static void power_task(void *p1, void *p2, void *p3)
{
    ARG_UNUSED(p1);
    ARG_UNUSED(p2);
    ARG_UNUSED(p3);

    uint32_t count = 0;
    int64_t next_wake = k_uptime_get();

    while (1) {
        health_heartbeat(HEALTH_TASK_POWER);
        count++;
        struct sensor_msg msg = {
            .source = SUBSYS_POWER,
            .seq = count,
            .timestamp_ms = k_uptime_get(),
            .data.batt_mv = 8400 - (int32_t)(count * 5),
        };

        int ret = k_msgq_put(&sensor_msgq, &msg, K_NO_WAIT);
        if (ret != 0) {
            record_queue_drop();
            LOG_WRN("[PWR] queue full, dropped seq=%u (err=%d)", count, ret);
        }

        next_wake += POWER_PERIOD_MS;
        k_sleep(K_TIMEOUT_ABS_MS(next_wake));
    }
}

static void thermal_task(void *p1, void *p2, void *p3)
{
    ARG_UNUSED(p1);
    ARG_UNUSED(p2);
    ARG_UNUSED(p3);

    uint32_t count = 0;
    int64_t next_wake = k_uptime_get();

    while (1) {
        health_heartbeat(HEALTH_TASK_THERMAL);
        count++;
        struct sensor_msg msg = {
            .source = SUBSYS_THERMAL,
            .seq = count,
            .timestamp_ms = k_uptime_get(),
            .data.temp_c = 22 + (int32_t)(count % 5),
        };

        int ret = k_msgq_put(&sensor_msgq, &msg, K_NO_WAIT);
        if (ret != 0) {
            record_queue_drop();
            LOG_WRN("[THM] queue full, dropped seq=%u (err=%d)", count, ret);
        }

        if (count == INJECT_THERMAL_HANG_AFTER_TICKS) {
            LOG_WRN("[INJ] Simulating hung thermal_task at uptime=%lld ms!",
                    k_uptime_get());
            k_sleep(K_FOREVER);
        }

        next_wake += THERMAL_PERIOD_MS;
        k_sleep(K_TIMEOUT_ABS_MS(next_wake));
    }
}

static void fault_manager_task(void *p1, void *p2, void *p3)
{
    ARG_UNUSED(p1);
    ARG_UNUSED(p2);
    ARG_UNUSED(p3);

    bool hang_reported = false;
    int64_t next_wake = k_uptime_get();

    while (1) {
        if (!hang_reported && health_is_task_faulted(HEALTH_TASK_THERMAL)) {
            hang_reported = true;
            enum mission_mode old_mode;
            enum mission_mode new_mode;
            uint32_t latched;

            k_mutex_lock(&mission_mutex, K_FOREVER);
            old_mode = g_mission.mode;
            mission_latch_fault(&g_mission, FAULT_BIT_TASK_HANG,
                                REASON_FAULT_TASK_HANG);
            new_mode = g_mission.mode;
            latched = g_mission.latched_faults;
            k_mutex_unlock(&mission_mutex);

            LOG_ERR("[FDIR] Mode %s -> %s (reason=%s, latched=0x%02X)",
                    mission_mode_str(old_mode), mission_mode_str(new_mode),
                    mission_reason_str(REASON_FAULT_TASK_HANG), latched);

            uint8_t fault_payload[2] = { (uint8_t)REASON_FAULT_TASK_HANG, (uint8_t)latched };
            transmit_packet(PROTO_TYPE_FAULT, 3, fault_payload, sizeof(fault_payload));
        }

        next_wake += FAULT_PERIOD_MS;
        k_sleep(K_TIMEOUT_ABS_MS(next_wake));
    }
}

static void telemetry_task(void *p1, void *p2, void *p3)
{
    ARG_UNUSED(p1);
    ARG_UNUSED(p2);
    ARG_UNUSED(p3);

    struct sensor_msg msg;

    while (1) {
        int ret = k_msgq_get(&sensor_msgq, &msg, K_MSEC(500));
        health_heartbeat(HEALTH_TASK_TELEMETRY);

        if (ret == 0) {
            struct obc_status snap;
            k_mutex_lock(&status_mutex, K_FOREVER);
            if (msg.source == SUBSYS_POWER) {
                g_status.last_batt_mv = msg.data.batt_mv;
            } else if (msg.source == SUBSYS_THERMAL) {
                g_status.last_temp_c = msg.data.temp_c;
            }
            snap = g_status;
            k_mutex_unlock(&status_mutex);

            enum mission_mode mode;
            uint32_t latched;
            k_mutex_lock(&mission_mutex, K_FOREVER);
            mode = g_mission.mode;
            latched = g_mission.latched_faults;
            k_mutex_unlock(&mission_mutex);

            /* Encode binary telemetry payload: batt_mv (2B BE), temp_c (1B), mode (1B) */
            uint8_t payload[4] = {
                (uint8_t)((snap.last_batt_mv >> 8) & 0xFF),
                (uint8_t)(snap.last_batt_mv & 0xFF),
                (uint8_t)(snap.last_temp_c & 0xFF),
                (uint8_t)mode,
            };
            transmit_packet(PROTO_TYPE_TLM, (uint8_t)msg.source, payload, sizeof(payload));

            LOG_INF("[TLM] mode=%s latched=0x%02X | batt=%d mV temp=%d C drops=%u",
                    mission_mode_str(mode), latched,
                    snap.last_batt_mv, snap.last_temp_c, snap.queue_drops);
        }

        /* Drain virtual bus and verify CRC-16 on received frames */
        uint8_t rx_frame[PROTO_MAX_FRAME_SIZE];
        size_t rx_len = 0;
        while (1) {
            int brc;
            k_mutex_lock(&bus_mutex, K_FOREVER);
            brc = vbus_recv(&g_bus, rx_frame, sizeof(rx_frame), &rx_len, k_uptime_get());
            k_mutex_unlock(&bus_mutex);

            if (brc != BUS_OK) {
                break;
            }

            struct proto_packet decoded;
            int prc = proto_decode(rx_frame, rx_len, &decoded);
            if (prc == PROTO_OK && decoded.type == PROTO_TYPE_FAULT) {
                LOG_ERR("[GS-RX] FAULT frame seq=%u len=%u CRC OK",
                        decoded.seq, decoded.payload_len);
            } else if (prc != PROTO_OK) {
                LOG_WRN("[GS-RX] Corrupt/invalid frame rejected (err=%d)", prc);
            }
        }
    }
}

int main(void)
{
    vbus_init(&g_bus);
    mission_init(&g_mission);

    int rc = mission_request_mode(&g_mission, MODE_NOMINAL, REASON_BOOT_COMPLETE);
    LOG_INF("CubeSat OBC Simulator booting (Zephyr %s) | mode=%s (rc=%d)",
            KERNEL_VERSION_STRING, mission_mode_str(g_mission.mode), rc);
    return 0;
}

K_THREAD_DEFINE(fault_tid, FAULT_STACK_SIZE, fault_manager_task, NULL, NULL, NULL,
                FAULT_PRIORITY, 0, 100);
K_THREAD_DEFINE(power_tid, POWER_STACK_SIZE, power_task, NULL, NULL, NULL,
                POWER_PRIORITY, 0, 50);
K_THREAD_DEFINE(thermal_tid, THERMAL_STACK_SIZE, thermal_task, NULL, NULL, NULL,
                THERMAL_PRIORITY, 0, 50);
K_THREAD_DEFINE(telemetry_tid, TELEMETRY_STACK_SIZE, telemetry_task, NULL, NULL, NULL,
                TELEMETRY_PRIORITY, 0, 50);
