#ifndef SUBSYSTEM_MSG_H
#define SUBSYSTEM_MSG_H

#include <stdint.h>

enum subsystem_id {
    SUBSYS_POWER = 1,
    SUBSYS_THERMAL = 2,
};

struct sensor_msg {
    enum subsystem_id source;
    uint32_t seq;
    int64_t timestamp_ms;
    union {
        int32_t batt_mv;
        int32_t temp_c;
    } data;
};

#endif /* SUBSYSTEM_MSG_H */
